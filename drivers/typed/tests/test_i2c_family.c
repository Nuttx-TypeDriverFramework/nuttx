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
#include <nuttx/typed/backend/i2c.h>
#include <nuttx/typed/backend/i2c_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/i2c.h>
#include <nuttx/typed/platform.h>

static os_i2c_bus *test_i2c_reg(const os_device_desc *dev, os_i2c_backend *hw)
{
  if (os_i2c_register_device(dev, hw).code != OS_OK)
    {
      return NULL;
    }
  return __atomic_load_n(&hw->owner, __ATOMIC_ACQUIRE);
}
#include <nuttx/typed/provider.h>
#include <nuttx/typed/types.h>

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

#define I2C_ADDR_EEPROM 0x50u
#define I2C_ADDR_RTC    0x68u
#define I2C_ADDR_SENSOR 0x48u
#define I2C_ADDR_ABSENT 0x3Au

#define MOCK_EEPROM_BYTES 256u
#define I2C_TEST_CACHE_LINE 32u

struct mock_i2c_clk_cfg
{
  uint32_t id;
};

static uint32_t g_i2c_clk_enables;
static uint32_t g_i2c_clk_disables;

static os_result mock_i2c_clk_enable(const struct mock_i2c_clk_cfg *cfg)
{
  (void)cfg;
  g_i2c_clk_enables++;
  return OS_RESULT_OK;
}

static os_result mock_i2c_clk_disable(const struct mock_i2c_clk_cfg *cfg)
{
  (void)cfg;
  g_i2c_clk_disables++;
  return OS_RESULT_OK;
}

static os_result mock_i2c_clk_rate(const struct mock_i2c_clk_cfg *cfg, uint64_t *out)
{
  (void)cfg;
  *out = UINT64_C(64000000);
  return OS_RESULT_OK;
}

OS_CLOCK_PROVIDER(g_mock_i2c_clk_prov,
                  struct mock_i2c_clk_cfg,
                  mock_i2c_clk_enable,
                  mock_i2c_clk_disable,
                  mock_i2c_clk_rate);

/* Simulated write-back cached RAM vs physical RAM for DMA cache/canary checks */
typedef struct i2c_dma_sim_mem
{
  _Alignas(64) os_i2c_bus i2c_dev;
  _Alignas(64) uint8_t bounce_pool[4u * 64u];
  _Alignas(64) uint8_t wb_tx[256u];
  _Alignas(64) uint8_t wb_rx[256u];
} i2c_dma_sim_mem;

static i2c_dma_sim_mem g_i2c_cpu_cache;
static _Alignas(64) uint8_t g_i2c_phys_ram[sizeof(i2c_dma_sim_mem)];
static _Alignas(32) uint8_t g_i2c_dtcm[512u];
static _Alignas(32) uint8_t g_i2c_ro_flash[128u];

static uint32_t g_i2c_clean_calls;
static uint32_t g_i2c_inval_calls;

static void i2c_sim_clean(uintptr_t addr, size_t len)
{
  uintptr_t cpu_base = (uintptr_t)&g_i2c_cpu_cache;
  uintptr_t line_mask = (uintptr_t)I2C_TEST_CACHE_LINE - 1u;
  uintptr_t start;
  uintptr_t end;

  g_i2c_clean_calls++;
  if (len == 0u || addr < cpu_base ||
      (addr - cpu_base) + len > sizeof(g_i2c_cpu_cache))
    {
      return;
    }

  start = (addr - cpu_base) & ~line_mask;
  end = ((addr - cpu_base) + len + line_mask) & ~line_mask;
  if (end > sizeof(g_i2c_cpu_cache))
    {
      end = sizeof(g_i2c_cpu_cache);
    }
  memcpy(&g_i2c_phys_ram[start],
         ((const uint8_t *)&g_i2c_cpu_cache) + start,
         end - start);
}

static void i2c_sim_inval(uintptr_t addr, size_t len)
{
  uintptr_t cpu_base = (uintptr_t)&g_i2c_cpu_cache;
  uintptr_t line_mask = (uintptr_t)I2C_TEST_CACHE_LINE - 1u;
  uintptr_t start;
  uintptr_t end;

  g_i2c_inval_calls++;
  if (len == 0u || addr < cpu_base ||
      (addr - cpu_base) + len > sizeof(g_i2c_cpu_cache))
    {
      return;
    }

  start = (addr - cpu_base) & ~line_mask;
  end = ((addr - cpu_base) + len + line_mask) & ~line_mask;
  if (end > sizeof(g_i2c_cpu_cache))
    {
      end = sizeof(g_i2c_cpu_cache);
    }
  memcpy(((uint8_t *)&g_i2c_cpu_cache) + start,
         &g_i2c_phys_ram[start],
         end - start);
}

static void i2c_sim_clean_inval(uintptr_t addr, size_t len)
{
  i2c_sim_clean(addr, len);
}

static const os_cache_ops g_i2c_sim_cache_ops =
{
  .clean            = i2c_sim_clean,
  .invalidate       = i2c_sim_inval,
  .clean_invalidate = i2c_sim_clean_inval
};

typedef struct recorded_step
{
  uint16_t addr;
  os_i2c_msg_dir dir;
  uint32_t step_flags;
  uint32_t len;
  uint8_t tier; /* 0=poll, 1=irq, 2=dma */
} recorded_step;

typedef struct mock_i2c_hw
{
  os_i2c_backend base;
  os_i2c_bus *bus;
  spinlock_t lock;

  uint32_t poll_calls;
  uint32_t irq_calls;
  uint32_t dma_calls;
  uint32_t abort_calls;
  uint32_t recover_calls;
  uint32_t shutdown_calls;

  bool bus_stuck;
  bool stick_bus_on_abort;
  bool hold_next_irq;
  bool stall_poll;
  HANDLE enter_event;
  HANDLE abort_entered_event;
  HANDLE abort_release_event;

  /* Fault injection */
  bool inject_error;
  bool stick_bus_on_inject;
  bool complete_in_isr;
  uint32_t fail_on_dma_call;
  os_result injected_res;

  /* Recorded steps */
  recorded_step log[32];
  uint32_t log_len;
  bool saw_bad_dma_addr;

  /* Simulated AT24Cxx EEPROM at I2C_ADDR_EEPROM (2-byte address prefix) */
  uint8_t eeprom[MOCK_EEPROM_BYTES];
  uint16_t eeprom_ptr;
  uint8_t eeprom_addr_bytes;
  bool eeprom_in_frame;

  /* Simulated RTC registers at I2C_ADDR_RTC (1-byte register pointer) */
  uint8_t rtc_regs[16];
  uint8_t rtc_ptr;
  bool rtc_in_frame;

  /* Captured raw wire TX stream for DMA TX verification */
  uint8_t captured_tx[512];
  uint32_t captured_tx_len;

  /* Per-slave 4-byte register bank for 16-slave stress addresses 0x10..0x1F */
  uint8_t stress_regs[16][4];
} mock_i2c_hw;

static mock_i2c_hw g_mock_i2c;

static void mock_i2c_record_step(mock_i2c_hw *hw,
                                 const os_i2c_step_desc *step,
                                 uint8_t tier)
{
  if (hw->log_len < 32u)
    {
      hw->log[hw->log_len].addr = step->addr;
      hw->log[hw->log_len].dir = step->dir;
      hw->log[hw->log_len].step_flags = step->step_flags;
      hw->log[hw->log_len].len = step->len;
      hw->log[hw->log_len].tier = tier;
      hw->log_len++;
    }
}

static os_result mock_i2c_exec_wire_locked(mock_i2c_hw *hw,
                                           const os_i2c_step_desc *step,
                                           const uint8_t *tx_buf,
                                           uint8_t *rx_buf)
{
  uint32_t i;

  if (hw->inject_error)
    {
      os_result r = hw->injected_res;
      hw->inject_error = false;
      if (hw->stick_bus_on_inject)
        {
          hw->bus_stuck = true;
          hw->stick_bus_on_inject = false;
        }
      return r;
    }

  if (step->addr == I2C_ADDR_ABSENT)
    {
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_I2C, 0u, OS_I2C_ERR_NACK_ADDR };
    }

  if (step->addr == I2C_ADDR_EEPROM)
    {
      if ((step->step_flags & OS_I2C_STEP_START) != 0u)
        {
          if (step->dir == OS_I2C_DIR_WRITE)
            {
              hw->eeprom_addr_bytes = 0u;
              hw->eeprom_in_frame = true;
            }
        }

      if (step->dir == OS_I2C_DIR_WRITE)
        {
          for (i = 0u; i < step->len; i++)
            {
              uint8_t b = tx_buf[i];
              if (hw->captured_tx_len < sizeof(hw->captured_tx))
                {
                  hw->captured_tx[hw->captured_tx_len++] = b;
                }
              if (hw->eeprom_addr_bytes == 0u)
                {
                  hw->eeprom_ptr = (uint16_t)((uint16_t)b << 8u);
                  hw->eeprom_addr_bytes = 1u;
                }
              else if (hw->eeprom_addr_bytes == 1u)
                {
                  hw->eeprom_ptr = (uint16_t)(hw->eeprom_ptr | b);
                  hw->eeprom_addr_bytes = 2u;
                }
              else
                {
                  hw->eeprom[hw->eeprom_ptr % MOCK_EEPROM_BYTES] = b;
                  hw->eeprom_ptr++;
                }
            }
        }
      else
        {
          for (i = 0u; i < step->len; i++)
            {
              rx_buf[i] = hw->eeprom[hw->eeprom_ptr % MOCK_EEPROM_BYTES];
              hw->eeprom_ptr++;
            }
        }

      if ((step->step_flags & OS_I2C_STEP_STOP) != 0u)
        {
          hw->eeprom_in_frame = false;
        }
      return OS_RESULT_OK;
    }

  if (step->addr == I2C_ADDR_RTC)
    {
      if ((step->step_flags & OS_I2C_STEP_START) != 0u &&
          step->dir == OS_I2C_DIR_WRITE)
        {
          hw->rtc_in_frame = false;
        }

      if (step->dir == OS_I2C_DIR_WRITE)
        {
          for (i = 0u; i < step->len; i++)
            {
              uint8_t b = tx_buf[i];
              if (!hw->rtc_in_frame)
                {
                  hw->rtc_ptr = (uint8_t)(b & 0x0Fu);
                  hw->rtc_in_frame = true;
                }
              else
                {
                  hw->rtc_regs[hw->rtc_ptr & 0x0Fu] = b;
                  hw->rtc_ptr = (uint8_t)((hw->rtc_ptr + 1u) & 0x0Fu);
                }
            }
        }
      else
        {
          for (i = 0u; i < step->len; i++)
            {
              rx_buf[i] = hw->rtc_regs[hw->rtc_ptr & 0x0Fu];
              hw->rtc_ptr = (uint8_t)((hw->rtc_ptr + 1u) & 0x0Fu);
            }
        }

      if ((step->step_flags & OS_I2C_STEP_STOP) != 0u)
        {
          hw->rtc_in_frame = false;
        }
      return OS_RESULT_OK;
    }

  if (step->addr >= 0x10u && step->addr <= 0x1Fu)
    {
      uint32_t idx = (uint32_t)(step->addr - 0x10u);
      if (step->dir == OS_I2C_DIR_WRITE)
        {
          for (i = 0u; i < step->len && i < 4u; i++)
            {
              hw->stress_regs[idx][i] = tx_buf[i];
            }
        }
      else
        {
          for (i = 0u; i < step->len; i++)
            {
              rx_buf[i] = i < 4u
                          ? (uint8_t)(hw->stress_regs[idx][i] ^
                                      (uint8_t)step->addr)
                          : 0xEEu;
            }
        }
      return OS_RESULT_OK;
    }

  /* Default slave (e.g. I2C_ADDR_SENSOR): capture TX, return pattern on RX */
  if (step->dir == OS_I2C_DIR_WRITE)
    {
      for (i = 0u; i < step->len; i++)
        {
          if (hw->captured_tx_len < sizeof(hw->captured_tx))
            {
              hw->captured_tx[hw->captured_tx_len++] = tx_buf[i];
            }
        }
    }
  else
    {
      for (i = 0u; i < step->len; i++)
        {
          rx_buf[i] = (uint8_t)((i + 0x21u) & 0xFFu);
        }
    }

  return OS_RESULT_OK;
}

static os_result mock_i2c_step_poll(os_i2c_backend *b,
                                    const os_i2c_step_desc *step,
                                    const uint8_t *tx_buf,
                                    uint8_t *rx_buf,
                                    os_deadline deadline,
                                    const volatile bool *abort_flag)
{
  mock_i2c_hw *hw = OS_CONTAINER_OF(b, mock_i2c_hw, base);
  irqstate_t flags;
  os_result res;

  if (hw->enter_event != NULL)
    {
      SetEvent(hw->enter_event);
    }

  while (hw->stall_poll)
    {
      if (abort_flag != NULL && *abort_flag)
        {
          return (os_result){ OS_CANCELLED, OS_DOMAIN_I2C, 0u, 0u };
        }
      if (deadline.monotonic_ns == 0u ||
          (deadline.monotonic_ns != UINT64_MAX &&
           os_typed_now_ns() >= deadline.monotonic_ns))
        {
          return (os_result){ OS_TIMEOUT, OS_DOMAIN_I2C, 0u, 0u };
        }
      Sleep(1);
    }

  flags = spin_lock_irqsave(&hw->lock);
  hw->poll_calls++;
  mock_i2c_record_step(hw, step, 0u);
  res = mock_i2c_exec_wire_locked(hw, step, tx_buf, rx_buf);
  spin_unlock_irqrestore(&hw->lock, flags);
  return res;
}

static os_result mock_i2c_step_irq(os_i2c_backend *b,
                                   const os_i2c_step_desc *step,
                                   const uint8_t *tx_buf,
                                   uint8_t *rx_buf)
{
  mock_i2c_hw *hw = OS_CONTAINER_OF(b, mock_i2c_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  bool hold = hw->hold_next_irq;
  os_result res;

  hw->irq_calls++;
  mock_i2c_record_step(hw, step, 1u);

  if (hold)
    {
      hw->hold_next_irq = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      if (hw->enter_event != NULL)
        {
          SetEvent(hw->enter_event);
        }
      return OS_RESULT_OK;
    }

  res = mock_i2c_exec_wire_locked(hw, step, tx_buf, rx_buf);
  spin_unlock_irqrestore(&hw->lock, flags);
  os_i2c_backend_step_done(hw->bus, res);
  return OS_RESULT_OK;
}

static os_result mock_i2c_step_dma(os_i2c_backend *b,
                                   const os_i2c_step_desc *step,
                                   uintptr_t safe_dma_addr)
{
  mock_i2c_hw *hw = OS_CONTAINER_OF(b, mock_i2c_hw, base);
  uintptr_t phys_base = (uintptr_t)g_i2c_phys_ram;
  uintptr_t phys_end = phys_base + sizeof(g_i2c_phys_ram);
  irqstate_t flags;
  os_result res;

  flags = spin_lock_irqsave(&hw->lock);
  hw->dma_calls++;
  mock_i2c_record_step(hw, step, 2u);

  if (safe_dma_addr < phys_base || safe_dma_addr + (size_t)step->len > phys_end)
    {
      hw->saw_bad_dma_addr = true;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_DMA_UNREACHABLE, OS_DOMAIN_I2C, 0u, OS_I2C_ERR_DMA };
    }

  if (hw->fail_on_dma_call > 0u && hw->dma_calls == hw->fail_on_dma_call)
    {
      res = hw->injected_res;
    }
  else
    {
      res = mock_i2c_exec_wire_locked(
          hw,
          step,
          step->dir == OS_I2C_DIR_WRITE ? (const uint8_t *)safe_dma_addr : NULL,
          step->dir == OS_I2C_DIR_READ ? (uint8_t *)safe_dma_addr : NULL);
    }
  spin_unlock_irqrestore(&hw->lock, flags);

  if (hw->complete_in_isr)
    {
      bool prev_isr = g_host_in_isr;
      g_host_in_isr = true;
      os_i2c_backend_step_done(hw->bus, res);
      g_host_in_isr = prev_isr;
    }
  else
    {
      os_i2c_backend_step_done(hw->bus, res);
    }
  return OS_RESULT_OK;
}

static os_result mock_i2c_recover_bus(os_i2c_backend *b, os_deadline deadline,
                                       const volatile bool *abort_flag)
{
  (void)abort_flag;
  mock_i2c_hw *hw = OS_CONTAINER_OF(b, mock_i2c_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  (void)deadline;
  hw->recover_calls++;
  hw->bus_stuck = false;
  hw->eeprom_in_frame = false;
  hw->rtc_in_frame = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static bool mock_i2c_is_bus_busy(os_i2c_backend *b)
{
  mock_i2c_hw *hw = OS_CONTAINER_OF(b, mock_i2c_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  bool stuck = hw->bus_stuck;
  spin_unlock_irqrestore(&hw->lock, flags);
  return stuck;
}

static void mock_i2c_abort(os_i2c_backend *b)
{
  mock_i2c_hw *hw = OS_CONTAINER_OF(b, mock_i2c_hw, base);
  HANDLE entered;
  HANDLE release;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->abort_calls++;
  if (hw->stick_bus_on_abort)
    {
      hw->bus_stuck = true;
      hw->stick_bus_on_abort = false;
    }
  entered = hw->abort_entered_event;
  release = hw->abort_release_event;
  spin_unlock_irqrestore(&hw->lock, flags);

  if (entered != NULL)
    {
      SetEvent(entered);
    }
  if (release != NULL)
    {
      WaitForSingleObject(release, 2000u);
    }
}

static os_result mock_i2c_shutdown(os_i2c_backend *b)
{
  mock_i2c_hw *hw = OS_CONTAINER_OF(b, mock_i2c_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->shutdown_calls++;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static const os_i2c_backend_ops g_mock_i2c_full_ops =
{
  .step_poll   = mock_i2c_step_poll,
  .step_irq    = mock_i2c_step_irq,
  .step_dma    = mock_i2c_step_dma,
  .recover_bus = mock_i2c_recover_bus,
  .is_bus_busy = mock_i2c_is_bus_busy,
  .abort       = mock_i2c_abort,
  .shutdown    = mock_i2c_shutdown
};

static const os_i2c_backend_ops g_mock_i2c_dma_poll_fallback_ops =
{
  .step_poll   = mock_i2c_step_poll,
  .step_irq    = NULL,
  .step_dma    = mock_i2c_step_dma,
  .recover_bus = mock_i2c_recover_bus,
  .is_bus_busy = mock_i2c_is_bus_busy,
  .abort       = mock_i2c_abort,
  .shutdown    = mock_i2c_shutdown
};

static const os_i2c_backend_ops g_mock_i2c_poll_only_ops =
{
  .step_poll   = mock_i2c_step_poll,
  .step_irq    = NULL,
  .step_dma    = NULL,
  .recover_bus = mock_i2c_recover_bus,
  .is_bus_busy = mock_i2c_is_bus_busy,
  .abort       = NULL,
  .shutdown    = mock_i2c_shutdown
};

struct mock_i2c_drv_cfg
{
  uint32_t id;
};

static os_result mock_i2c_probe(const os_device_desc *dev,
                                const struct mock_i2c_drv_cfg *cfg)
{
  (void)cfg;
  g_mock_i2c.base.ops = &g_mock_i2c_full_ops;
  g_mock_i2c.bus = test_i2c_reg(dev, &g_mock_i2c.base);
  return g_mock_i2c.bus != NULL ?
         OS_RESULT_OK :
         ((os_result){ OS_CONFIG_CONFLICT, OS_DOMAIN_I2C, 0u, 0u });
}

OS_DRIVER(g_mock_i2c_driver, struct mock_i2c_drv_cfg, mock_i2c_probe);

static void reset_mock_i2c(void)
{
  memset(&g_mock_i2c, 0, sizeof(g_mock_i2c));
  spin_lock_init(&g_mock_i2c.lock);
  g_mock_i2c.base.ops = &g_mock_i2c_full_ops;
  memset(g_mock_i2c.eeprom, 0xFF, sizeof(g_mock_i2c.eeprom));
  g_mock_i2c.rtc_regs[0] = 0x59u; /* sec */
  g_mock_i2c.rtc_regs[1] = 0x34u; /* min */
  g_mock_i2c.rtc_regs[2] = 0x12u; /* hour */
  g_mock_i2c.rtc_regs[3] = 0x05u; /* dow */
}

/* Worker thread helpers for concurrency, abort, and close-quiesce tests */
typedef struct i2c_worker_ctx
{
  os_i2c h;
  os_deadline deadline;
  uint8_t tx[8];
  uint8_t rx[8];
  uint32_t tx_len;
  uint32_t rx_len;
  os_result res;
} i2c_worker_ctx;

static DWORD WINAPI i2c_write_thread(LPVOID arg)
{
  i2c_worker_ctx *ctx = (i2c_worker_ctx *)arg;
  ctx->res = os_i2c_write(ctx->h, ctx->tx, ctx->tx_len, ctx->deadline);
  return 0;
}

static DWORD WINAPI i2c_write_read_thread(LPVOID arg)
{
  i2c_worker_ctx *ctx = (i2c_worker_ctx *)arg;
  ctx->res = os_i2c_write_read(ctx->h, ctx->tx, ctx->tx_len,
                               ctx->rx, ctx->rx_len, ctx->deadline);
  return 0;
}

/* ============================================================================
 * Test 1: Multi-slave open, address bounds, duplicate BUSY, generation,
 *         session-level close, get_info, and registration validation
 * ============================================================================
 */
static int test_i2c_sessions_and_lifecycle(void)
{
  os_i2c_bus i2c_storage;
  os_i2c_family_config_t fam_cfg =
  {
    .speed_hz = 400000u,
    .max_sessions = 2u,
    .auto_recover = true,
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
  os_i2c_family_config_t bad_cfg;
  struct mock_i2c_clk_cfg clk_cfg = { 1u };
  os_resource clk_res =
  {
    .kind        = OS_RESOURCE_CLOCK,
    .provider    = &g_mock_i2c_clk_prov.base,
    .config      = (const uint8_t *)&clk_cfg,
    .config_size = sizeof(clk_cfg)
  };
  os_device_desc bus_dev;
  os_i2c_slave_config slv_bad_lo  = { 0x00u };
  os_i2c_slave_config slv_bad_lo7 = { 0x07u };
  os_i2c_slave_config slv_bad_hi  = { 0x78u };
  os_i2c_slave_config slv_bad_hi2 = { 0x7Fu };
  os_i2c_slave_config slv_bad_10b = { 0x150u };
  os_i2c_slave_config slv_eep     = { I2C_ADDR_EEPROM };
  os_i2c_slave_config slv_rtc     = { I2C_ADDR_RTC };
  os_i2c_slave_config slv_sen     = { I2C_ADDR_SENSOR };
  os_i2c h_eep = OS_I2C_INVALID;
  os_i2c h_rtc = OS_I2C_INVALID;
  os_i2c h_tmp = OS_I2C_INVALID;
  os_i2c_info info;
  os_i2c_state st;
  uint8_t dummy = 0xAAu;

  os_i2c_family_reset();
  reset_mock_i2c();
  g_i2c_clk_enables = 0u;
  g_i2c_clk_disables = 0u;
  memset(&i2c_storage, 0, sizeof(i2c_storage));
  memset(&bus_dev, 0, sizeof(bus_dev));

  bus_dev.name = "i2c3";
  bus_dev.family = OS_FAMILY_I2C;
  bus_dev.init_level = OS_INIT_LEVEL_BUS;
  bus_dev.driver = &g_mock_i2c_driver;
  bus_dev.runtime = (uint8_t *)&i2c_storage;
  bus_dev.resources = &clk_res;
  bus_dev.resource_count = 1u;
  bus_dev.state = OS_DEVICE_STATE_READY;

  /* Negative backend registrations */
  bad_cfg = fam_cfg;
  bad_cfg.speed_hz = 0u;
  bus_dev.family_config = (uint8_t *)&bad_cfg;
  TEST_CHECK(test_i2c_reg(&bus_dev, &g_mock_i2c.base) == NULL);

  bad_cfg = fam_cfg;
  bad_cfg.dma.tx_mode = OS_TRANSPORT_DMA;
  bad_cfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  bus_dev.family_config = (uint8_t *)&bad_cfg;
  TEST_CHECK(test_i2c_reg(&bus_dev, &g_mock_i2c.base) == NULL);

  g_mock_i2c.base.ops = &g_mock_i2c_poll_only_ops; /* step_irq == NULL */
  bus_dev.family_config = (uint8_t *)&fam_cfg;
  TEST_CHECK(test_i2c_reg(&bus_dev, &g_mock_i2c.base) == NULL);

  /* Valid registration */
  g_mock_i2c.base.ops = &g_mock_i2c_full_ops;
  g_mock_i2c.bus = test_i2c_reg(&bus_dev, &g_mock_i2c.base);
  TEST_CHECK(g_mock_i2c.bus != NULL);

  /* Reserved 7-bit address rejection */
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_bad_lo, &h_tmp).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_bad_lo7, &h_tmp).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_bad_hi, &h_tmp).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_bad_hi2, &h_tmp).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_bad_10b, &h_tmp).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(g_i2c_clk_enables == 0u);

  /* Multi-slave concurrent open */
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_eep, &h_eep).code == OS_OK);
  TEST_CHECK(h_eep.v != 0u);
  TEST_CHECK(g_i2c_clk_enables == 1u);

  /* Duplicate address -> OS_BUSY */
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_eep, &h_tmp).code == OS_BUSY);
  TEST_CHECK(h_tmp.v == 0u);

  /* Second distinct slave -> OK, clock NOT enabled a second time */
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_rtc, &h_rtc).code == OS_OK);
  TEST_CHECK(g_i2c_clk_enables == 1u);

  /* Third slave exceeds max_sessions (2) -> OS_NO_MEMORY */
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_sen, &h_tmp).code == OS_NO_MEMORY);

  /* os_i2c_get_info per session */
  memset(&info, 0, sizeof(info));
  TEST_CHECK(os_i2c_get_info(h_eep, &info).code == OS_OK);
  TEST_CHECK(info.speed_hz == 400000u && info.addr == I2C_ADDR_EEPROM && info.auto_recover);
  TEST_CHECK(os_i2c_get_info(h_rtc, &info).code == OS_OK);
  TEST_CHECK(info.speed_hz == 400000u && info.addr == I2C_ADDR_RTC && info.auto_recover);
  TEST_CHECK(os_i2c_get_info(OS_I2C_INVALID, &info).code == OS_NOT_FOUND);

  /* Close slave A: bus stays alive (no shutdown, no clock disable); old handle rejected */
  TEST_CHECK(os_i2c_close(h_eep, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock_i2c.shutdown_calls == 0u);
  TEST_CHECK(g_i2c_clk_disables == 0u);
  TEST_CHECK(os_i2c_write(h_eep, &dummy, 1u, OS_DEADLINE_MS(50)).code == OS_NOT_FOUND);
  TEST_CHECK(os_i2c_abort(h_eep).code == OS_NOT_FOUND);
  TEST_CHECK(os_i2c_get_info(h_eep, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_i2c_get_state(h_eep, &st).code == OS_NOT_FOUND);
  TEST_CHECK(os_i2c_close(h_eep, OS_DEADLINE_MS(50)).code == OS_NOT_FOUND);

  /* Re-opening EEPROM succeeds with bumped generation; stale handle still fails */
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_eep, &h_tmp).code == OS_OK);
  TEST_CHECK(h_tmp.v != h_eep.v);
  TEST_CHECK(os_i2c_probe(h_eep, OS_DEADLINE_MS(50)).code == OS_NOT_FOUND);
  TEST_CHECK(os_i2c_probe(h_tmp, OS_DEADLINE_MS(50)).code == OS_OK);

  /* Close both -> last close triggers shutdown + clock disable */
  TEST_CHECK(os_i2c_close(h_tmp, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock_i2c.shutdown_calls == 0u);
  TEST_CHECK(g_i2c_clk_disables == 0u);

  TEST_CHECK(os_i2c_close(h_rtc, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock_i2c.shutdown_calls == 1u);
  TEST_CHECK(g_i2c_clk_disables == 1u);

  os_i2c_family_reset();
  return 0;
}

/* ============================================================================
 * Test 2: probe, write, read, write_read (Repeated-START), NO_START EEPROM
 *         zero-copy framing, and negative msg validation
 * ============================================================================
 */
static int test_i2c_framing_and_eeprom_nostart(void)
{
  os_i2c_bus i2c_storage;
  os_i2c_family_config_t fam_cfg =
  {
    .speed_hz = 400000u,
    .max_sessions = 4u,
    .auto_recover = false,
    .dma = { OS_TRANSPORT_IRQ, 0u, 1u, 0u, OS_TRANSPORT_IRQ, 0u, 1u, 0u, true }
  };
  os_device_desc bus_dev;
  os_i2c_slave_config slv_eep = { I2C_ADDR_EEPROM };
  os_i2c_slave_config slv_rtc = { I2C_ADDR_RTC };
  os_i2c_slave_config slv_abs = { I2C_ADDR_ABSENT };
  os_i2c h_eep = OS_I2C_INVALID;
  os_i2c h_rtc = OS_I2C_INVALID;
  os_i2c h_abs = OS_I2C_INVALID;
  uint8_t reg = 0x00u;
  uint8_t rtc_out[4] = { 0u };
  uint8_t word_addr[2] = { 0x00u, 0x40u };
  uint8_t page_wr[64];
  uint8_t page_rd[64];
  os_i2c_msg msgs[2];
  os_result res;
  uint32_t i;

  os_i2c_family_reset();
  reset_mock_i2c();
  memset(&i2c_storage, 0, sizeof(i2c_storage));
  memset(&bus_dev, 0, sizeof(bus_dev));

  bus_dev.name = "i2c3";
  bus_dev.family = OS_FAMILY_I2C;
  bus_dev.init_level = OS_INIT_LEVEL_BUS;
  bus_dev.driver = &g_mock_i2c_driver;
  bus_dev.family_config = (uint8_t *)&fam_cfg;
  bus_dev.runtime = (uint8_t *)&i2c_storage;
  bus_dev.state = OS_DEVICE_STATE_READY;

  g_mock_i2c.bus = test_i2c_reg(&bus_dev, &g_mock_i2c.base);
  TEST_CHECK(g_mock_i2c.bus != NULL);

  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_eep, &h_eep).code == OS_OK);
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_rtc, &h_rtc).code == OS_OK);
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_abs, &h_abs).code == OS_OK);

  /* 1. os_i2c_probe: present slave -> OK, absent slave -> NACK_ADDR */
  g_mock_i2c.log_len = 0u;
  TEST_CHECK(os_i2c_probe(h_eep, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_mock_i2c.log_len == 1u);
  TEST_CHECK(g_mock_i2c.log[0].dir == OS_I2C_DIR_WRITE);
  TEST_CHECK(g_mock_i2c.log[0].len == 0u);
  TEST_CHECK(g_mock_i2c.log[0].step_flags == (OS_I2C_STEP_START | OS_I2C_STEP_STOP));

  res = os_i2c_probe(h_abs, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR);
  TEST_CHECK(os_i2c_result_detail(res) == OS_I2C_ERR_NACK_ADDR);

  /* 2. os_i2c_write_read: true Combined Repeated-START */
  g_mock_i2c.log_len = 0u;
  TEST_CHECK(os_i2c_write_read(h_rtc, &reg, 1u, rtc_out, 4u, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_mock_i2c.log_len == 2u);
  TEST_CHECK(g_mock_i2c.log[0].dir == OS_I2C_DIR_WRITE &&
             g_mock_i2c.log[0].len == 1u &&
             g_mock_i2c.log[0].step_flags == OS_I2C_STEP_START);
  TEST_CHECK(g_mock_i2c.log[1].dir == OS_I2C_DIR_READ &&
             g_mock_i2c.log[1].len == 4u &&
             g_mock_i2c.log[1].step_flags == (OS_I2C_STEP_START | OS_I2C_STEP_STOP));
  TEST_CHECK(rtc_out[0] == 0x59u && rtc_out[1] == 0x34u &&
             rtc_out[2] == 0x12u && rtc_out[3] == 0x05u);

  /* 3. NO_START zero-copy EEPROM page write: [2B word_addr] + [64B data] */
  for (i = 0u; i < 64u; i++)
    {
      page_wr[i] = (uint8_t)((i * 13u + 0x5Au) & 0xFFu);
    }
  memset(page_rd, 0, sizeof(page_rd));

  msgs[0] = (os_i2c_msg){ OS_I2C_DIR_WRITE, OS_I2C_MSG_NONE,     word_addr, NULL, 2u };
  msgs[1] = (os_i2c_msg){ OS_I2C_DIR_WRITE, OS_I2C_MSG_NO_START, page_wr,   NULL, 64u };
  g_mock_i2c.log_len = 0u;
  TEST_CHECK(os_i2c_transfer(h_eep, msgs, 2u, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_mock_i2c.log_len == 2u);
  TEST_CHECK(g_mock_i2c.log[0].step_flags == (OS_I2C_STEP_START | OS_I2C_STEP_RELOAD));
  TEST_CHECK(g_mock_i2c.log[0].len == 2u);
  TEST_CHECK(g_mock_i2c.log[1].step_flags == OS_I2C_STEP_STOP); /* NO START! */
  TEST_CHECK(g_mock_i2c.log[1].len == 64u);

  /* Read back 64 bytes from EEPROM @ 0x0040 via write_read */
  TEST_CHECK(os_i2c_write_read(h_eep, word_addr, 2u, page_rd, 64u, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(memcmp(page_wr, page_rd, 64u) == 0);

  /* 4. Standalone write & read */
  {
    uint8_t wr[3] = { 0x00u, 0x10u, 0xABu };
    uint8_t rd = 0u;
    TEST_CHECK(os_i2c_write(h_eep, wr, 3u, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(os_i2c_write(h_eep, wr, 2u, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(os_i2c_read(h_eep, &rd, 1u, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(rd == 0xABu);
  }

  /* 5. Negative os_i2c_transfer message validation */
  msgs[0] = (os_i2c_msg){ OS_I2C_DIR_WRITE, OS_I2C_MSG_NO_START, word_addr, NULL, 2u };
  TEST_CHECK(os_i2c_transfer(h_eep, msgs, 1u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  msgs[0] = (os_i2c_msg){ OS_I2C_DIR_WRITE, OS_I2C_MSG_NONE,     word_addr, NULL,    2u };
  msgs[1] = (os_i2c_msg){ OS_I2C_DIR_READ,  OS_I2C_MSG_NO_START, NULL,      page_rd, 4u };
  TEST_CHECK(os_i2c_transfer(h_eep, msgs, 2u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  msgs[0] = (os_i2c_msg){ OS_I2C_DIR_WRITE, OS_I2C_MSG_STOP,     word_addr, NULL, 2u };
  msgs[1] = (os_i2c_msg){ OS_I2C_DIR_WRITE, OS_I2C_MSG_NO_START, page_wr,   NULL, 4u };
  TEST_CHECK(os_i2c_transfer(h_eep, msgs, 2u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  msgs[0] = (os_i2c_msg){ OS_I2C_DIR_READ, OS_I2C_MSG_STOP, NULL, page_rd, 0u };
  TEST_CHECK(os_i2c_transfer(h_eep, msgs, 1u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  msgs[0] = (os_i2c_msg){ OS_I2C_DIR_WRITE, 0x80u, word_addr, NULL, 2u };
  TEST_CHECK(os_i2c_transfer(h_eep, msgs, 1u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  TEST_CHECK(os_i2c_close(h_abs, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_i2c_close(h_rtc, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_i2c_close(h_eep, OS_DEADLINE_MS(100)).code == OS_OK);
  os_i2c_family_reset();
  return 0;
}

/* ============================================================================
 * Test 3: ADR-005 Three-tier dispatch, DMA short-packet step_irq fast-path
 *         (<= 16B) vs step_poll fallback, long-packet os_dma_stream with
 *         unaligned head/body/tail Bounce & cross-chunk RELOAD + cache canaries
 * ============================================================================
 */
static int test_i2c_dma_tiers_bounce_reload_and_canaries(void)
{
  os_memory_window wins[3];
  os_dma_heap_desc heap;
  os_memory_topology topo;
  os_i2c_family_config_t dma_cfg =
  {
    .speed_hz = 400000u,
    .max_sessions = 4u,
    .auto_recover = true,
    .dma =
    {
      .tx_mode = OS_TRANSPORT_DMA,
      .tx_master_id = 1u,
      .tx_align_bytes = 1u,
      .tx_max_step_bytes = 65535u,
      .rx_mode = OS_TRANSPORT_DMA,
      .rx_master_id = 1u,
      .rx_align_bytes = 1u,
      .rx_max_step_bytes = 65535u,
      .allow_bounce = true
    }
  };
  os_device_desc bus_dev;
  os_i2c_slave_config slv_eep = { I2C_ADDR_EEPROM };
  os_i2c_slave_config slv_sen = { I2C_ADDR_SENSOR };
  os_i2c h_eep = OS_I2C_INVALID;
  os_i2c h_sen = OS_I2C_INVALID;
  uint8_t short16[16];
  uint8_t short16_rx[16];
  uint8_t word_addr[2] = { 0x00u, 0x20u };
  os_i2c_msg msgs[2];
  uint32_t i;

  os_i2c_family_reset();
  os_dma_reset();
  reset_mock_i2c();
  memset(&g_i2c_cpu_cache, 0, sizeof(g_i2c_cpu_cache));
  memset(g_i2c_phys_ram, 0x77, sizeof(g_i2c_phys_ram));
  g_i2c_clean_calls = 0u;
  g_i2c_inval_calls = 0u;

  wins[0].name = "axi_sram_wb";
  wins[0].cpu_base = (uintptr_t)&g_i2c_cpu_cache;
  wins[0].dma_base = (uintptr_t)g_i2c_phys_ram;
  wins[0].size = sizeof(g_i2c_cpu_cache);
  wins[0].master_mask = (UINT64_C(1) << 1);
  wins[0].access = OS_MEMORY_ACCESS_RW;
  wins[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[0].cache_line_bytes = I2C_TEST_CACHE_LINE;

  wins[1].name = "dtcm";
  wins[1].cpu_base = (uintptr_t)g_i2c_dtcm;
  wins[1].dma_base = (uintptr_t)g_i2c_dtcm;
  wins[1].size = sizeof(g_i2c_dtcm);
  wins[1].master_mask = 0ULL; /* Not reachable by DMA master 1 */
  wins[1].access = OS_MEMORY_ACCESS_RW;
  wins[1].cache_policy = OS_CACHE_POLICY_NONE;
  wins[1].cache_line_bytes = 0u;

  wins[2].name = "flash_ro";
  wins[2].cpu_base = (uintptr_t)(g_i2c_ro_flash + 32u);
  wins[2].dma_base = (uintptr_t)(g_i2c_ro_flash + 32u);
  wins[2].size = 64u;
  wins[2].master_mask = (UINT64_C(1) << 1);
  wins[2].access = OS_MEMORY_ACCESS_READ | OS_MEMORY_ACCESS_EXECUTE;
  wins[2].cache_policy = OS_CACHE_POLICY_NONE;
  wins[2].cache_line_bytes = 0u;

  memset(&heap, 0, sizeof(heap));
  heap.name = "axi_dma_heap";
  heap.cpu_base = (uintptr_t)g_i2c_cpu_cache.bounce_pool;
  heap.size = 96u; /* 32B hdr + 64B usable -> tests 4-chunk RELOAD framing (64+64+64+8) */
  heap.master_mask = (UINT64_C(1) << 1);
  heap.preference = 0u;
  heap.use_krn_heap = false;

  memset(&topo, 0, sizeof(topo));
  topo.windows = wins;
  topo.window_count = 3u;
  topo.cache_ops = &g_i2c_sim_cache_ops;
  topo.heaps = &heap;
  topo.heap_count = 1u;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  memset(&bus_dev, 0, sizeof(bus_dev));
  bus_dev.name = "i2c_dma0";
  bus_dev.family = OS_FAMILY_I2C;
  bus_dev.init_level = OS_INIT_LEVEL_BUS;
  bus_dev.driver = &g_mock_i2c_driver;
  bus_dev.family_config = (uint8_t *)&dma_cfg;
  bus_dev.runtime = (uint8_t *)&g_i2c_cpu_cache.i2c_dev;
  bus_dev.state = OS_DEVICE_STATE_READY;

  g_mock_i2c.bus = test_i2c_reg(&bus_dev, &g_mock_i2c.base);
  TEST_CHECK(g_mock_i2c.bus != NULL);
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_eep, &h_eep).code == OS_OK);
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_sen, &h_sen).code == OS_OK);

  /* 1. Short packet boundary (len == 0 and len == 16) -> step_irq, NOT step_dma or step_poll */
  for (i = 0u; i < 16u; i++)
    {
      short16[i] = (uint8_t)(0x40u + i);
    }
  g_mock_i2c.poll_calls = 0u;
  g_mock_i2c.irq_calls = 0u;
  g_mock_i2c.dma_calls = 0u;
  TEST_CHECK(os_i2c_probe(h_eep, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_i2c_write(h_sen, short16, OS_I2C_DMA_MIN_BYTES, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_i2c_read(h_sen, short16_rx, OS_I2C_DMA_MIN_BYTES, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_mock_i2c.irq_calls == 3u);
  TEST_CHECK(g_mock_i2c.poll_calls == 0u);
  TEST_CHECK(g_mock_i2c.dma_calls == 0u);

  /* 2. Boundary len == 17 (> OS_I2C_DMA_MIN_BYTES) -> step_dma */
  for (i = 0u; i < 64u; i++)
    {
      g_i2c_cpu_cache.wb_tx[i] = (uint8_t)(0xA0u + i);
    }
  g_mock_i2c.irq_calls = 0u;
  g_mock_i2c.dma_calls = 0u;
  g_mock_i2c.captured_tx_len = 0u;
  TEST_CHECK(os_i2c_write(h_sen, g_i2c_cpu_cache.wb_tx,
                          OS_I2C_DMA_MIN_BYTES + 1u,
                          OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(!g_mock_i2c.saw_bad_dma_addr);
  TEST_CHECK(g_mock_i2c.irq_calls == 0u);
  TEST_CHECK(g_mock_i2c.dma_calls == 1u);
  TEST_CHECK(g_mock_i2c.captured_tx_len == 17u);
  TEST_CHECK(memcmp(g_mock_i2c.captured_tx, g_i2c_cpu_cache.wb_tx, 17u) == 0);

  /* 3. Uniform-tier NO_START EEPROM page write (v3 C2-P2-14): 2B addr + 64B WB data both use step_dma */
  g_i2c_dtcm[0] = word_addr[0];
  g_i2c_dtcm[1] = word_addr[1];
  msgs[0] = (os_i2c_msg){ OS_I2C_DIR_WRITE, OS_I2C_MSG_NONE,     g_i2c_dtcm,            NULL, 2u };
  msgs[1] = (os_i2c_msg){ OS_I2C_DIR_WRITE, OS_I2C_MSG_NO_START, g_i2c_cpu_cache.wb_tx, NULL, 64u };
  g_mock_i2c.log_len = 0u;
  TEST_CHECK(os_i2c_transfer(h_eep, msgs, 2u, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_mock_i2c.log_len == 2u);
  TEST_CHECK(g_mock_i2c.log[0].tier == 2u &&
             g_mock_i2c.log[0].step_flags == (OS_I2C_STEP_START | OS_I2C_STEP_RELOAD) &&
             g_mock_i2c.log[0].len == 2u);
  TEST_CHECK(g_mock_i2c.log[1].tier == 2u &&
             g_mock_i2c.log[1].step_flags == OS_I2C_STEP_STOP &&
             g_mock_i2c.log[1].len == 64u);
  TEST_CHECK(memcmp(&g_mock_i2c.eeprom[0x20u], g_i2c_cpu_cache.wb_tx, 64u) == 0);

  /* 4. Unaligned WB RX buffer [12..112) (100 bytes):
   *    os_dma_stream splits into:
   *      Chunk 0: [12..32)  = 20B head bounce       -> START | RELOAD
   *      Chunk 1: [32..96)  = 64B aligned zero-copy -> RELOAD (no START, no STOP)
   *      Chunk 2: [96..112) = 16B tail bounce       -> STOP   (no START, no RELOAD)
   *    Canary bytes [0..12) and [112..160) MUST remain 0xC3!
   */
  for (i = 0u; i < 100u; i++)
    {
      g_mock_i2c.eeprom[(0x20u + i) % MOCK_EEPROM_BYTES] = (uint8_t)((i * 11u + 0x07u) & 0xFFu);
    }
  memset(g_i2c_cpu_cache.wb_rx, 0xC3, 160u);
  g_mock_i2c.log_len = 0u;
  TEST_CHECK(os_i2c_write_read(h_eep, word_addr, 2u,
                               &g_i2c_cpu_cache.wb_rx[12], 100u,
                               OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(!g_mock_i2c.saw_bad_dma_addr);
  TEST_CHECK(g_mock_i2c.log_len == 4u);
  /* Step 0: 2B addr via step_irq (START, SOFTEND) */
  TEST_CHECK(g_mock_i2c.log[0].tier == 1u &&
             g_mock_i2c.log[0].dir == OS_I2C_DIR_WRITE &&
             g_mock_i2c.log[0].step_flags == OS_I2C_STEP_START &&
             g_mock_i2c.log[0].len == 2u);
  /* Step 1: 20B head bounce via step_dma (START | RELOAD) */
  TEST_CHECK(g_mock_i2c.log[1].tier == 2u &&
             g_mock_i2c.log[1].dir == OS_I2C_DIR_READ &&
             g_mock_i2c.log[1].step_flags == (OS_I2C_STEP_START | OS_I2C_STEP_RELOAD) &&
             g_mock_i2c.log[1].len == 20u);
  /* Step 2: 64B aligned body via step_dma (RELOAD only) */
  TEST_CHECK(g_mock_i2c.log[2].tier == 2u &&
             g_mock_i2c.log[2].dir == OS_I2C_DIR_READ &&
             g_mock_i2c.log[2].step_flags == OS_I2C_STEP_RELOAD &&
             g_mock_i2c.log[2].len == 64u);
  /* Step 3: 16B tail bounce via step_dma (STOP only) */
  TEST_CHECK(g_mock_i2c.log[3].tier == 2u &&
             g_mock_i2c.log[3].dir == OS_I2C_DIR_READ &&
             g_mock_i2c.log[3].step_flags == OS_I2C_STEP_STOP &&
             g_mock_i2c.log[3].len == 16u);

  for (i = 0u; i < 12u; i++)
    {
      TEST_CHECK(g_i2c_cpu_cache.wb_rx[i] == 0xC3u);
    }
  for (i = 0u; i < 100u; i++)
    {
      TEST_CHECK(g_i2c_cpu_cache.wb_rx[12u + i] == (uint8_t)((i * 11u + 0x07u) & 0xFFu));
    }
  for (i = 112u; i < 160u; i++)
    {
      TEST_CHECK(g_i2c_cpu_cache.wb_rx[i] == 0xC3u);
    }

  /* 5. Unreachable DTCM TX of 200B -> 4 bounce chunks (64+64+64+8) with RELOAD */
  for (i = 0u; i < 200u; i++)
    {
      g_i2c_dtcm[i] = (uint8_t)((i * 17u + 0x13u) & 0xFFu);
    }
  g_mock_i2c.log_len = 0u;
  g_mock_i2c.captured_tx_len = 0u;
  TEST_CHECK(os_i2c_write(h_sen, g_i2c_dtcm, 200u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(!g_mock_i2c.saw_bad_dma_addr);
  TEST_CHECK(g_mock_i2c.log_len == 4u);
  TEST_CHECK(g_mock_i2c.log[0].step_flags == (OS_I2C_STEP_START | OS_I2C_STEP_RELOAD) && g_mock_i2c.log[0].len == 64u);
  TEST_CHECK(g_mock_i2c.log[1].step_flags == OS_I2C_STEP_RELOAD && g_mock_i2c.log[1].len == 64u);
  TEST_CHECK(g_mock_i2c.log[2].step_flags == OS_I2C_STEP_RELOAD && g_mock_i2c.log[2].len == 64u);
  TEST_CHECK(g_mock_i2c.log[3].step_flags == OS_I2C_STEP_STOP   && g_mock_i2c.log[3].len == 8u);
  TEST_CHECK(g_mock_i2c.captured_tx_len == 200u);
  TEST_CHECK(memcmp(g_mock_i2c.captured_tx, g_i2c_dtcm, 200u) == 0);

  /* 6. Read-only Flash RX buffer rejected BEFORE emitting START on segment 0 */
  g_mock_i2c.log_len = 0u;
  TEST_CHECK(os_i2c_write_read(h_eep, word_addr, 2u,
                               g_i2c_ro_flash + 32u, 32u,
                               OS_DEADLINE_MS(100)).code == OS_PERMISSION_DENIED);
  TEST_CHECK(g_mock_i2c.log_len == 0u);

  /* 6b. ISR-context multi-step bounced DMA TX & RX regression:
   *     Every DMA step completion runs with up_interrupt_context() == true.
   *     Verifies zero OS_INVALID_CONTEXT, exact data/canaries, zero bounce-heap
   *     leaks, and zero active DMA mappings afterward.
   */
  {
    os_dma_heap_info hinfo;
    os_result isr_res;

    g_mock_i2c.complete_in_isr = true;

    /* Multi-step bounced DTCM TX (200B -> 64+64+64+8 RELOAD) in ISR context */
    for (i = 0u; i < 200u; i++)
      {
        g_i2c_dtcm[i] = (uint8_t)((i * 23u + 0x3Du) & 0xFFu);
      }
    g_mock_i2c.log_len = 0u;
    g_mock_i2c.captured_tx_len = 0u;
    g_mock_i2c.dma_calls = 0u;
    TEST_CHECK(os_i2c_write(h_sen, g_i2c_dtcm, 200u, OS_DEADLINE_MS(200)).code == OS_OK);
    TEST_CHECK(!g_mock_i2c.saw_bad_dma_addr);
    TEST_CHECK(g_mock_i2c.dma_calls == 4u && g_mock_i2c.log_len == 4u);
    TEST_CHECK(g_mock_i2c.captured_tx_len == 200u);
    TEST_CHECK(memcmp(g_mock_i2c.captured_tx, g_i2c_dtcm, 200u) == 0);
    TEST_CHECK(os_dma_get_heap_info(0u, &hinfo, NULL, 0u).code == OS_OK && hinfo.alloc_count == 0u);
    /* Re-applying topology succeeds only when g_active_mappings == 0 */
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

    /* Multi-step unaligned WB RX [12..112) (head 20B bounce + 64B ZC + tail 16B bounce) in ISR */
    memset(g_i2c_cpu_cache.wb_rx, 0xC3, 160u);
    g_mock_i2c.log_len = 0u;
    g_mock_i2c.dma_calls = 0u;
    TEST_CHECK(os_i2c_write_read(h_eep, word_addr, 2u,
                                 &g_i2c_cpu_cache.wb_rx[12], 100u,
                                 OS_DEADLINE_MS(200)).code == OS_OK);
    TEST_CHECK(!g_mock_i2c.saw_bad_dma_addr);
    TEST_CHECK(g_mock_i2c.dma_calls == 3u && g_mock_i2c.log_len == 4u);
    for (i = 0u; i < 12u; i++)
      {
        TEST_CHECK(g_i2c_cpu_cache.wb_rx[i] == 0xC3u);
      }
    for (i = 0u; i < 100u; i++)
      {
        TEST_CHECK(g_i2c_cpu_cache.wb_rx[12u + i] == (uint8_t)((i * 11u + 0x07u) & 0xFFu));
      }
    for (i = 112u; i < 160u; i++)
      {
        TEST_CHECK(g_i2c_cpu_cache.wb_rx[i] == 0xC3u);
      }
    TEST_CHECK(os_dma_get_heap_info(0u, &hinfo, NULL, 0u).code == OS_OK && hinfo.alloc_count == 0u);
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

    /* Mid-stream bounced DMA error from ISR on step 2 -> OS_IO_ERROR, zero leaks */
    g_mock_i2c.dma_calls = 0u;
    g_mock_i2c.fail_on_dma_call = 2u;
    g_mock_i2c.injected_res = (os_result){ OS_IO_ERROR, OS_DOMAIN_I2C, 0u, OS_I2C_ERR_NACK_DATA };
    isr_res = os_i2c_write(h_sen, g_i2c_dtcm, 200u, OS_DEADLINE_MS(200));
    TEST_CHECK(isr_res.code == OS_IO_ERROR &&
               os_i2c_result_detail(isr_res) == OS_I2C_ERR_NACK_DATA &&
               g_mock_i2c.dma_calls == 2u);
    g_mock_i2c.fail_on_dma_call = 0u;
    g_mock_i2c.complete_in_isr = false;
    TEST_CHECK(os_dma_get_heap_info(0u, &hinfo, NULL, 0u).code == OS_OK && hinfo.alloc_count == 0u);
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  }

  TEST_CHECK(os_i2c_close(h_sen, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_i2c_close(h_eep, OS_DEADLINE_MS(100)).code == OS_OK);
  os_i2c_family_reset();

  /* 7. DMA mode with step_irq == NULL -> short packet (<= 16B) falls back to step_poll */
  reset_mock_i2c();
  g_mock_i2c.base.ops = &g_mock_i2c_dma_poll_fallback_ops;
  memset(&g_i2c_cpu_cache.i2c_dev, 0, sizeof(g_i2c_cpu_cache.i2c_dev));
  g_mock_i2c.bus = test_i2c_reg(&bus_dev, &g_mock_i2c.base);
  TEST_CHECK(g_mock_i2c.bus != NULL);
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_sen, &h_sen).code == OS_OK);

  g_mock_i2c.poll_calls = 0u;
  g_mock_i2c.dma_calls = 0u;
  TEST_CHECK(os_i2c_probe(h_sen, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_i2c_write(h_sen, short16, 16u, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_mock_i2c.poll_calls == 2u && g_mock_i2c.dma_calls == 0u);

  TEST_CHECK(os_i2c_write(h_sen, g_i2c_cpu_cache.wb_tx, 32u, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_mock_i2c.poll_calls == 2u && g_mock_i2c.dma_calls == 1u);

  TEST_CHECK(os_i2c_close(h_sen, OS_DEADLINE_MS(100)).code == OS_OK);
  os_i2c_family_reset();
  os_dma_reset();
  return 0;
}

/* ============================================================================
 * Test 4: Fine-grained errors (NACK_ADDR, NACK_DATA, ARLO, BERR, TIMEOUT),
 *         os_i2c_result_detail, os_i2c_get_state, auto_recover, and
 *         NO-SILENT-REPLAY safety invariant
 * ============================================================================
 */
static int test_i2c_errors_auto_recover_and_no_replay(void)
{
  os_i2c_bus i2c_storage;
  os_i2c_family_config_t cfg_auto =
  {
    .speed_hz = 100000u,
    .max_sessions = 4u,
    .auto_recover = true,
    .dma = { OS_TRANSPORT_IRQ, 0u, 1u, 0u, OS_TRANSPORT_IRQ, 0u, 1u, 0u, true }
  };
  os_i2c_family_config_t cfg_manual =
  {
    .speed_hz = 100000u,
    .max_sessions = 4u,
    .auto_recover = false,
    .dma = { OS_TRANSPORT_IRQ, 0u, 1u, 0u, OS_TRANSPORT_IRQ, 0u, 1u, 0u, true }
  };
  os_device_desc bus_dev;
  os_i2c_slave_config slv = { I2C_ADDR_SENSOR };
  os_i2c h = OS_I2C_INVALID;
  os_i2c_state st;
  uint8_t payload[4] = { 1u, 2u, 3u, 4u };
  os_result res;

  /* Non-I2C result returns OS_I2C_ERR_NONE */
  TEST_CHECK(os_i2c_result_detail((os_result){ OS_IO_ERROR, OS_DOMAIN_SPI, 0u, 3u }) == OS_I2C_ERR_NONE);

  /* Part A: auto_recover == true */
  os_i2c_family_reset();
  reset_mock_i2c();
  memset(&i2c_storage, 0, sizeof(i2c_storage));
  memset(&bus_dev, 0, sizeof(bus_dev));

  bus_dev.name = "i2c3";
  bus_dev.family = OS_FAMILY_I2C;
  bus_dev.init_level = OS_INIT_LEVEL_BUS;
  bus_dev.driver = &g_mock_i2c_driver;
  bus_dev.family_config = (uint8_t *)&cfg_auto;
  bus_dev.runtime = (uint8_t *)&i2c_storage;
  bus_dev.state = OS_DEVICE_STATE_READY;

  g_mock_i2c.bus = test_i2c_reg(&bus_dev, &g_mock_i2c.base);
  TEST_CHECK(g_mock_i2c.bus != NULL);

  /* 1. first_open on stuck bus -> auto-recovers 1 time */
  g_mock_i2c.bus_stuck = true;
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv, &h).code == OS_OK);
  TEST_CHECK(g_mock_i2c.recover_calls == 1u);
  TEST_CHECK(!g_mock_i2c.bus_stuck);
  TEST_CHECK(os_i2c_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.recover_count == 1u && !st.bus_busy);

  /* 2. Pre-transfer stuck bus -> recovers BEFORE sending, then succeeds */
  g_mock_i2c.bus_stuck = true;
  g_mock_i2c.irq_calls = 0u;
  TEST_CHECK(os_i2c_write(h, payload, 4u, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_mock_i2c.recover_calls == 2u);
  TEST_CHECK(g_mock_i2c.irq_calls == 1u);
  TEST_CHECK(os_i2c_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.tx_count == 1u && st.recover_count == 2u);

  /* 3. Fine-grained error classification & counters:
   *    [P2-1] Clean NACK_ADDR / NACK_DATA (bus IDLE) MUST NOT invoke abort() or recover_bus()!
   */
  g_mock_i2c.abort_calls = 0u;
  g_mock_i2c.recover_calls = 0u;
  g_mock_i2c.inject_error = true;
  g_mock_i2c.injected_res = (os_result){ OS_IO_ERROR, OS_DOMAIN_I2C, 0u, OS_I2C_ERR_NACK_ADDR };
  res = os_i2c_write(h, payload, 4u, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && os_i2c_result_detail(res) == OS_I2C_ERR_NACK_ADDR);
  TEST_CHECK(g_mock_i2c.abort_calls == 0u);
  TEST_CHECK(g_mock_i2c.recover_calls == 0u);

  g_mock_i2c.inject_error = true;
  g_mock_i2c.injected_res = (os_result){ OS_IO_ERROR, OS_DOMAIN_I2C, 0u, OS_I2C_ERR_NACK_DATA };
  res = os_i2c_write(h, payload, 4u, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && os_i2c_result_detail(res) == OS_I2C_ERR_NACK_DATA);
  TEST_CHECK(g_mock_i2c.abort_calls == 0u);
  TEST_CHECK(g_mock_i2c.recover_calls == 0u);

  g_mock_i2c.inject_error = true;
  g_mock_i2c.injected_res = (os_result){ OS_IO_ERROR, OS_DOMAIN_I2C, 0u, OS_I2C_ERR_BUS_ERROR };
  res = os_i2c_write(h, payload, 4u, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && os_i2c_result_detail(res) == OS_I2C_ERR_BUS_ERROR);
  TEST_CHECK(g_mock_i2c.abort_calls == 1u);

  /* 4. Mid-transaction ARLO with stuck bus:
   *    MUST abort + recover bus back to IDLE, MUST NOT silently replay!
   */
  g_mock_i2c.irq_calls = 0u;
  g_mock_i2c.recover_calls = 0u;
  g_mock_i2c.abort_calls = 0u;
  g_mock_i2c.inject_error = true;
  g_mock_i2c.stick_bus_on_inject = true;
  g_mock_i2c.injected_res = (os_result){ OS_IO_ERROR, OS_DOMAIN_I2C, 0u, OS_I2C_ERR_ARBITRATION_LOST };
  res = os_i2c_write(h, payload, 4u, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && os_i2c_result_detail(res) == OS_I2C_ERR_ARBITRATION_LOST);
  TEST_CHECK(g_mock_i2c.irq_calls == 1u);     /* NEVER replayed! */
  TEST_CHECK(g_mock_i2c.abort_calls == 1u);
  TEST_CHECK(g_mock_i2c.recover_calls == 1u); /* Bus restored to clean IDLE */
  TEST_CHECK(!g_mock_i2c.bus_stuck);

  /* 5. Mid-transaction TIMEOUT with stuck bus:
   *    MUST abort + recover bus back to IDLE, MUST NOT silently replay!
   */
  g_mock_i2c.irq_calls = 0u;
  g_mock_i2c.recover_calls = 0u;
  g_mock_i2c.abort_calls = 0u;
  g_mock_i2c.hold_next_irq = true;
  g_mock_i2c.stick_bus_on_abort = true;
  res = os_i2c_write(h, payload, 4u, OS_DEADLINE_MS(20));
  TEST_CHECK(res.code == OS_TIMEOUT);
  TEST_CHECK(g_mock_i2c.irq_calls == 1u);     /* NEVER replayed! */
  TEST_CHECK(g_mock_i2c.abort_calls == 1u);
  /* v3 C2-P2-15: expired deadline skips immediate recovery in i2c_handle_fail */
  TEST_CHECK(g_mock_i2c.recover_calls == 0u);
  TEST_CHECK(g_mock_i2c.bus_stuck);
  /* Explicit or deferred pre-recovery restores bus to clean IDLE */
  TEST_CHECK(os_i2c_recover_bus(h, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_mock_i2c.recover_calls == 1u);
  TEST_CHECK(!g_mock_i2c.bus_stuck);

  /* Verify state counters */
  TEST_CHECK(os_i2c_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.tx_count == 1u);
  TEST_CHECK(st.nack_addr_count == 1u);
  TEST_CHECK(st.nack_data_count == 1u);
  TEST_CHECK(st.arlo_count == 1u);
  TEST_CHECK(st.berr_count == 1u);
  TEST_CHECK(st.timeout_count == 1u);
  TEST_CHECK(st.recover_count == 4u);
  TEST_CHECK(!st.bus_busy);

  /* Subsequent fresh transfer succeeds immediately on recovered bus */
  TEST_CHECK(os_i2c_write(h, payload, 4u, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_i2c_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  os_i2c_family_reset();

  /* Part B: auto_recover == false -> stuck bus returns BUS_STUCK until explicit os_i2c_recover_bus */
  reset_mock_i2c();
  memset(&i2c_storage, 0, sizeof(i2c_storage));
  bus_dev.family_config = (uint8_t *)&cfg_manual;
  g_mock_i2c.bus = test_i2c_reg(&bus_dev, &g_mock_i2c.base);
  TEST_CHECK(g_mock_i2c.bus != NULL);

  g_mock_i2c.bus_stuck = true;
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv, &h).code == OS_OK);
  TEST_CHECK(g_mock_i2c.recover_calls == 0u);
  TEST_CHECK(os_i2c_get_state(h, &st).code == OS_OK && st.bus_busy);

  res = os_i2c_write(h, payload, 4u, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && os_i2c_result_detail(res) == OS_I2C_ERR_BUS_STUCK);
  TEST_CHECK(g_mock_i2c.recover_calls == 0u);

  TEST_CHECK(os_i2c_recover_bus(h, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_mock_i2c.recover_calls == 1u);
  TEST_CHECK(os_i2c_get_state(h, &st).code == OS_OK && !st.bus_busy && st.recover_count == 1u);
  TEST_CHECK(os_i2c_write(h, payload, 4u, OS_DEADLINE_MS(100)).code == OS_OK);

  TEST_CHECK(os_i2c_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  os_i2c_family_reset();
  return 0;
}

/* ============================================================================
 * Test 5: Multi-slave arbitration, cross-thread abort (in-flight + waiter +
 *         poll mode), and os_i2c_close quiescing in-flight operations
 * ============================================================================
 */
static int test_i2c_arbitration_abort_and_close_quiesce(void)
{
  os_i2c_bus i2c_storage;
  os_i2c_family_config_t irq_cfg =
  {
    .speed_hz = 400000u,
    .max_sessions = 4u,
    .auto_recover = true,
    .dma = { OS_TRANSPORT_IRQ, 0u, 1u, 0u, OS_TRANSPORT_IRQ, 0u, 1u, 0u, true }
  };
  os_i2c_family_config_t poll_cfg =
  {
    .speed_hz = 100000u,
    .max_sessions = 2u,
    .auto_recover = false,
    .dma = { OS_TRANSPORT_POLL, 0u, 1u, 0u, OS_TRANSPORT_POLL, 0u, 1u, 0u, true }
  };
  os_device_desc bus_dev;
  os_i2c_slave_config slv_a = { I2C_ADDR_RTC };
  os_i2c_slave_config slv_b = { I2C_ADDR_SENSOR };
  os_i2c h_a = OS_I2C_INVALID;
  os_i2c h_b = OS_I2C_INVALID;
  i2c_worker_ctx w1;
  i2c_worker_ctx w2;
  HANDLE th1;
  HANDLE th2;
  uint8_t dummy = 0x00u;

  os_i2c_family_reset();
  reset_mock_i2c();
  memset(&i2c_storage, 0, sizeof(i2c_storage));
  memset(&bus_dev, 0, sizeof(bus_dev));

  bus_dev.name = "i2c3";
  bus_dev.family = OS_FAMILY_I2C;
  bus_dev.init_level = OS_INIT_LEVEL_BUS;
  bus_dev.driver = &g_mock_i2c_driver;
  bus_dev.family_config = (uint8_t *)&irq_cfg;
  bus_dev.runtime = (uint8_t *)&i2c_storage;
  bus_dev.state = OS_DEVICE_STATE_READY;

  g_mock_i2c.bus = test_i2c_reg(&bus_dev, &g_mock_i2c.base);
  TEST_CHECK(g_mock_i2c.bus != NULL);
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_a, &h_a).code == OS_OK);
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_b, &h_b).code == OS_OK);

  /* 1. Slave A holds bus; Slave B times out on short deadline, then succeeds FIFO */
  g_mock_i2c.enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_mock_i2c.hold_next_irq = true;
  memset(&w1, 0, sizeof(w1));
  w1.h = h_a;
  w1.tx[0] = 0x00u;
  w1.tx_len = 1u;
  w1.rx_len = 2u;
  w1.deadline = OS_DEADLINE_MS(2000);

  th1 = CreateThread(NULL, 0u, i2c_write_read_thread, &w1, 0u, NULL);
  TEST_CHECK(th1 != NULL);
  TEST_CHECK(WaitForSingleObject(g_mock_i2c.enter_event, 1000u) == WAIT_OBJECT_0);

  TEST_CHECK(os_i2c_write(h_b, &dummy, 1u, OS_DEADLINE_MS(20)).code == OS_TIMEOUT);

  memset(&w2, 0, sizeof(w2));
  w2.h = h_b;
  w2.tx[0] = 0x77u;
  w2.tx_len = 1u;
  w2.deadline = OS_DEADLINE_MS(2000);
  th2 = CreateThread(NULL, 0u, i2c_write_thread, &w2, 0u, NULL);
  TEST_CHECK(th2 != NULL);
  Sleep(20);

  os_i2c_backend_step_done(g_mock_i2c.bus, OS_RESULT_OK);
  TEST_CHECK(WaitForSingleObject(th1, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th2, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th1);
  CloseHandle(th2);
  TEST_CHECK(w1.res.code == OS_OK);
  TEST_CHECK(w2.res.code == OS_OK);

  /* 2. Cross-thread abort wakes contended waiter B without disturbing active A,
   *    then cross-thread abort cancels active A and recovers stuck bus (no replay).
   */
  ResetEvent(g_mock_i2c.enter_event);
  g_mock_i2c.hold_next_irq = true;
  g_mock_i2c.stick_bus_on_abort = true;
  g_mock_i2c.recover_calls = 0u;
  g_mock_i2c.abort_calls = 0u;

  memset(&w1, 0, sizeof(w1));
  w1.h = h_a;
  w1.tx[0] = 0x01u;
  w1.tx_len = 1u;
  w1.deadline = OS_DEADLINE_MS(3000);

  memset(&w2, 0, sizeof(w2));
  w2.h = h_b;
  w2.tx[0] = 0x02u;
  w2.tx_len = 1u;
  w2.deadline = OS_DEADLINE_MS(3000);

  th1 = CreateThread(NULL, 0u, i2c_write_thread, &w1, 0u, NULL);
  TEST_CHECK(th1 != NULL);
  TEST_CHECK(WaitForSingleObject(g_mock_i2c.enter_event, 1000u) == WAIT_OBJECT_0);

  th2 = CreateThread(NULL, 0u, i2c_write_thread, &w2, 0u, NULL);
  TEST_CHECK(th2 != NULL);
  Sleep(20);

  TEST_CHECK(os_i2c_abort(h_b).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(th2, 500u) == WAIT_OBJECT_0);
  CloseHandle(th2);
  TEST_CHECK(w2.res.code == OS_CANCELLED);
  TEST_CHECK(g_mock_i2c.abort_calls == 0u); /* Slave A untouched */

  TEST_CHECK(os_i2c_abort(h_a).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(th1, 1000u) == WAIT_OBJECT_0);
  CloseHandle(th1);
  TEST_CHECK(w1.res.code == OS_CANCELLED);
  TEST_CHECK(g_mock_i2c.abort_calls == 1u);
  /* Wave 4A [W4-I2C]: OS_CANCELLED skips blocking 50 ms out_fail recovery;
   * next transfer's i2c_pre_recover() restores the stuck bus before START.
   */
  TEST_CHECK(g_mock_i2c.recover_calls == 0u);
  TEST_CHECK(g_mock_i2c.bus_stuck);

  /* 3. os_i2c_close while transfer is in-flight aborts and drains cleanly */
  ResetEvent(g_mock_i2c.enter_event);
  g_mock_i2c.hold_next_irq = true;
  memset(&w1, 0, sizeof(w1));
  w1.h = h_a;
  w1.tx[0] = 0x05u;
  w1.tx_len = 1u;
  w1.deadline = OS_DEADLINE_MS(3000);

  th1 = CreateThread(NULL, 0u, i2c_write_thread, &w1, 0u, NULL);
  TEST_CHECK(th1 != NULL);
  TEST_CHECK(WaitForSingleObject(g_mock_i2c.enter_event, 1000u) == WAIT_OBJECT_0);
  TEST_CHECK(g_mock_i2c.recover_calls == 1u);
  TEST_CHECK(!g_mock_i2c.bus_stuck);

  TEST_CHECK(os_i2c_close(h_a, OS_DEADLINE_MS(1000)).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(th1, 1000u) == WAIT_OBJECT_0);
  CloseHandle(th1);
  TEST_CHECK(w1.res.code == OS_CANCELLED);

  CloseHandle(g_mock_i2c.enter_event);
  g_mock_i2c.enter_event = NULL;

  TEST_CHECK(os_i2c_close(h_b, OS_DEADLINE_MS(200)).code == OS_OK);
  os_i2c_family_reset();

  /* 4. Pure OS_TRANSPORT_POLL mode: timeout & cross-thread poll_abort */
  reset_mock_i2c();
  g_mock_i2c.base.ops = &g_mock_i2c_poll_only_ops;
  memset(&i2c_storage, 0, sizeof(i2c_storage));
  bus_dev.family_config = (uint8_t *)&poll_cfg;
  g_mock_i2c.bus = test_i2c_reg(&bus_dev, &g_mock_i2c.base);
  TEST_CHECK(g_mock_i2c.bus != NULL);
  TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_b, &h_b).code == OS_OK);

  g_mock_i2c.stall_poll = true;
  TEST_CHECK(os_i2c_write(h_b, &dummy, 1u, OS_DEADLINE_MS(15)).code == OS_TIMEOUT);

  g_mock_i2c.enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  memset(&w2, 0, sizeof(w2));
  w2.h = h_b;
  w2.tx[0] = 0xAAu;
  w2.tx_len = 1u;
  w2.deadline = OS_DEADLINE_MS(2000);
  th2 = CreateThread(NULL, 0u, i2c_write_thread, &w2, 0u, NULL);
  TEST_CHECK(th2 != NULL);
  TEST_CHECK(WaitForSingleObject(g_mock_i2c.enter_event, 1000u) == WAIT_OBJECT_0);
  TEST_CHECK(os_i2c_abort(h_b).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(th2, 1000u) == WAIT_OBJECT_0);
  CloseHandle(th2);
  CloseHandle(g_mock_i2c.enter_event);
  g_mock_i2c.enter_event = NULL;
  g_mock_i2c.stall_poll = false;
  TEST_CHECK(w2.res.code == OS_CANCELLED);

  TEST_CHECK(os_i2c_close(h_b, OS_DEADLINE_MS(200)).code == OS_OK);
  os_i2c_family_reset();
  return 0;
}

/* ============================================================================
 * Test 6: Full DTB decode + os_platform_boot + alias/path open + clock park
 * ============================================================================
 */
typedef struct fdt_buf
{
  uint8_t sblk[2048];
  size_t slen;
  uint8_t str[512];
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

static const os_dtb_field_desc g_i2c_clk_fields[] =
{
  { "id", OS_DTB_FIELD_U32, offsetof(struct mock_i2c_clk_cfg, id), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_i2c_hw_fields[] =
{
  { "id", OS_DTB_FIELD_U32, offsetof(struct mock_i2c_drv_cfg, id), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_i2c_dma_fields[] =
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

static const os_dtb_field_desc g_i2c_fam_fields[] =
{
  { "speed_hz", OS_DTB_FIELD_U32, offsetof(os_i2c_family_config_t, speed_hz), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "max_sessions", OS_DTB_FIELD_U32, offsetof(os_i2c_family_config_t, max_sessions), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "auto_recover", OS_DTB_FIELD_BOOL, offsetof(os_i2c_family_config_t, auto_recover), sizeof(bool), NULL, 0u, 0u, 0u, 0u },
  { "dma", OS_DTB_FIELD_STRUCT, offsetof(os_i2c_family_config_t, dma), sizeof(os_family_dma_caps), g_i2c_dma_fields, 8u, sizeof(os_family_dma_caps), 0u, 0u }
};

static const uint8_t k_i2c_test_fp[OS_DTB_FINGERPRINT_BYTES] =
{
  0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u, 0x28u,
  0x29u, 0x2Au, 0x2Bu, 0x2Cu, 0x2Du, 0x2Eu, 0x2Fu, 0x30u,
  0x31u, 0x32u, 0x33u, 0x34u, 0x35u, 0x36u, 0x37u, 0x38u,
  0x39u, 0x3Au, 0x3Bu, 0x3Cu, 0x3Du, 0x3Eu, 0x3Fu, 0x40u
};

static int test_i2c_dtb_boot_alias_and_path(void)
{
  static fdt_buf fb;
  static uint8_t dtb_blob[4096];
  static os_i2c_bus i2c_pool[2];
  static os_device_desc dev_pool[4];
  static os_resource res_pool[8];
  static _Alignas(16) uint8_t arena[4096];
  uint32_t crc_off = 0u;
  uint32_t dtb_size;

  const os_driver_entry drivers[] =
  {
    { .compatible = "mock,i2c", .driver = &g_mock_i2c_driver, .hw_fields = g_i2c_hw_fields, .hw_field_count = 1u, .family = OS_FAMILY_I2C }
  };
  const os_provider_entry providers[] =
  {
    { "mock_i2c_clk", &g_mock_i2c_clk_prov.base, g_i2c_clk_fields, 1u }
  };
  const os_family_entry families[] =
  {
    {
      .name = "i2c",
      .family = OS_FAMILY_I2C,
      .family_config_size = sizeof(os_i2c_family_config_t),
      .family_config_align = _Alignof(os_i2c_family_config_t),
      .family_fields = g_i2c_fam_fields,
      .family_field_count = 4u,
      .flags = OS_FAMILY_FLAG_SESSION_PARKED,
      .dev_pool = (uint8_t *)i2c_pool,
      .dev_align = _Alignof(os_i2c_bus),
      .dev_stride = sizeof(os_i2c_bus),
      .dev_capacity = 2u,
      .reset = os_i2c_family_reset
    }
  };
  os_alias_entry aliases[] =
  {
    { .alias = "i2c_ext", .family = OS_FAMILY_I2C, .optional = false, .target = NULL, .compatible = NULL },
    { .alias = "i2c_opt", .family = OS_FAMILY_I2C, .optional = true,  .target = NULL, .compatible = NULL }
  };
  os_platform_boot_desc boot_desc;
  const os_i2c_alias alias_ext = { "i2c_ext", false };
  const os_i2c_alias alias_opt = { "i2c_opt", true };
  os_i2c_slave_config slv_eep = { I2C_ADDR_EEPROM };
  os_i2c_slave_config slv_rtc = { I2C_ADDR_RTC };
  os_i2c h1 = OS_I2C_INVALID;
  os_i2c h2 = OS_I2C_INVALID;
  os_i2c_info info;

  reset_mock_i2c();
  g_i2c_clk_enables = 0u;
  g_i2c_clk_disables = 0u;
  memset(&fb, 0, sizeof(fb));
  memset(i2c_pool, 0, sizeof(i2c_pool));
  memset(dev_pool, 0, sizeof(dev_pool));
  memset(res_pool, 0, sizeof(res_pool));
  memset(arena, 0, sizeof(arena));

  fb_begin(&fb, "");
  fb_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
  crc_off = (uint32_t)(fb.slen + 12u);
  fb_prop_u32(&fb, "crc32", 0u);
  fb_prop_bytes(&fb, "firmware-fingerprint", k_i2c_test_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_prop_str(&fb, "board", "test-i2c-board");

  fb_begin(&fb, "chosen");
  fb_end(&fb);

  fb_begin(&fb, "aliases");
  fb_prop_str(&fb, "i2c_ext", "i2c3");
  fb_end(&fb);

  fb_begin(&fb, "providers");
  fb_prop_u32(&fb, "count", 1u);
  fb_begin(&fb, "mock_i2c_clk");
  fb_prop_u32(&fb, "phandle", 1u);
  fb_prop_str(&fb, "symbol", "mock_i2c_clk");
  fb_prop_u32(&fb, "kind", OS_RESOURCE_CLOCK);
  fb_end(&fb);
  fb_end(&fb);

  fb_begin(&fb, "devices");
  fb_prop_u32(&fb, "count", 1u);
  fb_begin(&fb, "i2c3");
  fb_prop_u32(&fb, "phandle", 10u);
  fb_prop_str(&fb, "compatible", "mock,i2c");
  fb_prop_str(&fb, "family", "i2c");
  fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);

  fb_begin(&fb, "resources");
  fb_prop_u32(&fb, "count", 1u);
  fb_begin(&fb, "item-0");
  fb_prop_u32(&fb, "provider", 1u);
  fb_prop_u32(&fb, "kind", OS_RESOURCE_CLOCK);
  fb_begin(&fb, "config");
  fb_prop_u32(&fb, "id", 3u);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);

  fb_begin(&fb, "family-config");
  fb_prop_u32(&fb, "speed_hz", 400000u);
  fb_prop_u32(&fb, "max_sessions", 4u);
  fb_prop_u32(&fb, "auto_recover", 1u);
  fb_begin(&fb, "dma");
  fb_prop_u32(&fb, "tx_mode", OS_TRANSPORT_IRQ);
  fb_prop_u32(&fb, "tx_master_id", 0u);
  fb_prop_u32(&fb, "tx_align_bytes", 1u);
  fb_prop_u32(&fb, "tx_max_step_bytes", 0u);
  fb_prop_u32(&fb, "rx_mode", OS_TRANSPORT_IRQ);
  fb_prop_u32(&fb, "rx_master_id", 0u);
  fb_prop_u32(&fb, "rx_align_bytes", 1u);
  fb_prop_u32(&fb, "rx_max_step_bytes", 0u);
  fb_end(&fb);
  fb_end(&fb);

  fb_begin(&fb, "hw-config");
  fb_prop_u32(&fb, "id", 3u);
  fb_end(&fb);

  fb_end(&fb); /* i2c3 */
  fb_end(&fb); /* devices */

  fb_end(&fb); /* root */
  fb_w32(&fb, FDT_END);

  dtb_size = finalize_fdt(&fb, crc_off, dtb_blob, sizeof(dtb_blob));
  TEST_CHECK(dtb_size > 0u);

  memset(&boot_desc, 0, sizeof(boot_desc));
  boot_desc.drivers = drivers;
  boot_desc.driver_count = 1u;
  boot_desc.providers = providers;
  boot_desc.provider_count = 1u;
  boot_desc.families = families;
  boot_desc.family_count = 1u;
  boot_desc.devices = dev_pool;
  boot_desc.device_capacity = 4u;
  boot_desc.resource_pool = res_pool;
  boot_desc.resource_capacity = 8u;
  boot_desc.config_arena = arena;
  boot_desc.config_arena_bytes = sizeof(arena);
  boot_desc.aliases = aliases;
  boot_desc.alias_count = 2u;
  memcpy(boot_desc.expected_fingerprint, k_i2c_test_fp, OS_DTB_FINGERPRINT_BYTES);

  TEST_CHECK(os_platform_boot(dtb_blob, dtb_size, &boot_desc).code == OS_OK);
  /* Verify clock was enabled during probe and parked after probe */
  TEST_CHECK(g_i2c_clk_enables == 1u && g_i2c_clk_disables == 1u);

  /* Open via required alias & path, optional alias returns OS_NOT_FOUND */
  TEST_CHECK(os_i2c_open(&alias_opt, &slv_eep, &h1).code == OS_NOT_FOUND);
  TEST_CHECK(os_i2c_open(&alias_ext, &slv_eep, &h1).code == OS_OK);
  TEST_CHECK(g_i2c_clk_enables == 2u && g_i2c_clk_disables == 1u);
  TEST_CHECK(os_i2c_open_path("/dev/typed/i2c3", &slv_rtc, &h2).code == OS_OK);
  TEST_CHECK(os_i2c_get_info(h1, &info).code == OS_OK);
  TEST_CHECK(info.speed_hz == 400000u && info.addr == I2C_ADDR_EEPROM && info.auto_recover);
  TEST_CHECK(os_i2c_probe(h1, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_i2c_probe(h2, OS_DEADLINE_MS(100)).code == OS_OK);

  TEST_CHECK(os_i2c_close(h1, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_i2c_close(h2, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_i2c_clk_disables == 2u);

  /* Reboot resets I2C family via teardown_active_boot_resources() */
  TEST_CHECK(os_platform_boot(dtb_blob, dtb_size, &boot_desc).code == OS_OK);
  TEST_CHECK(os_i2c_open_path("/dev/typed/i2c_ext", &slv_eep, &h1).code == OS_OK);
  TEST_CHECK(os_i2c_close(h1, OS_DEADLINE_MS(100)).code == OS_OK);

  os_i2c_family_reset();
  return 0;
}

/* ============================================================================
 * Test 7: [P1-1] Concurrent dual-session os_i2c_close(A) & os_i2c_close(B)
 *         while both sessions have in-flight operations — zero lost wakeups
 *         and zero stack UAF on per-slot close waiters under ASan
 * ============================================================================
 */
typedef struct i2c_close_worker_ctx
{
  os_i2c h;
  os_deadline deadline;
  HANDLE start_event;
  os_result res;
} i2c_close_worker_ctx;

static DWORD WINAPI i2c_close_thread(LPVOID arg)
{
  i2c_close_worker_ctx *ctx = (i2c_close_worker_ctx *)arg;
  if (ctx->start_event != NULL)
    {
      WaitForSingleObject(ctx->start_event, 2000u);
    }
  ctx->res = os_i2c_close(ctx->h, ctx->deadline);
  return 0;
}

static int test_i2c_concurrent_dual_close_no_lost_wakeup(void)
{
  os_i2c_bus i2c_storage;
  os_i2c_family_config_t irq_cfg =
  {
    .speed_hz = 400000u,
    .max_sessions = 4u,
    .auto_recover = false,
    .dma = { OS_TRANSPORT_IRQ, 0u, 1u, 0u, OS_TRANSPORT_IRQ, 0u, 1u, 0u, true }
  };
  os_device_desc bus_dev;
  os_i2c_slave_config slv_a = { I2C_ADDR_RTC };
  os_i2c_slave_config slv_b = { I2C_ADDR_SENSOR };
  os_i2c h_a = OS_I2C_INVALID;
  os_i2c h_b = OS_I2C_INVALID;
  uint32_t iter;

  /* Part A: Deterministic cross-slot wakeup isolation.
   *   1) W_A holds bus (active_ops_A=1), W_B queues for bus (active_ops_B=1).
   *   2) C_A starts os_i2c_close(A): W_A wakes, enters mock_i2c_abort(), and
   *      pauses on abort_release_event -> C_A is sleeping on slot A's waiter.
   *   3) C_B starts os_i2c_close(B) concurrently: detaches W_B -> W_B exits and
   *      must wake ONLY slot B's waiter! C_B MUST finish OS_OK while W_A/C_A
   *      are still blocked in abort (impossible if close waiter were shared!).
   *   4) Release abort_release_event -> W_A exits, wakes C_A -> C_A finishes
   *      OS_OK and triggers single shutdown().
   */
  {
    i2c_worker_ctx w_a;
    i2c_worker_ctx w_b;
    i2c_close_worker_ctx c_a;
    i2c_close_worker_ctx c_b;
    HANDLE th_wa;
    HANDLE th_wb;
    HANDLE th_ca;
    HANDLE th_cb;

    os_i2c_family_reset();
    reset_mock_i2c();
    memset(&i2c_storage, 0, sizeof(i2c_storage));
    memset(&bus_dev, 0, sizeof(bus_dev));

    bus_dev.name = "i2c3";
    bus_dev.family = OS_FAMILY_I2C;
    bus_dev.init_level = OS_INIT_LEVEL_BUS;
    bus_dev.driver = &g_mock_i2c_driver;
    bus_dev.family_config = (uint8_t *)&irq_cfg;
    bus_dev.runtime = (uint8_t *)&i2c_storage;
    bus_dev.state = OS_DEVICE_STATE_READY;

    g_mock_i2c.bus = test_i2c_reg(&bus_dev, &g_mock_i2c.base);
    TEST_CHECK(g_mock_i2c.bus != NULL);
    TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_a, &h_a).code == OS_OK);
    TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_b, &h_b).code == OS_OK);

    g_mock_i2c.enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    g_mock_i2c.abort_entered_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    g_mock_i2c.abort_release_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    g_mock_i2c.hold_next_irq = true;

    memset(&w_a, 0, sizeof(w_a));
    w_a.h = h_a;
    w_a.tx[0] = 0x11u;
    w_a.tx_len = 1u;
    w_a.deadline = OS_DEADLINE_MS(3000);

    memset(&w_b, 0, sizeof(w_b));
    w_b.h = h_b;
    w_b.tx[0] = 0x22u;
    w_b.tx_len = 1u;
    w_b.deadline = OS_DEADLINE_MS(3000);

    th_wa = CreateThread(NULL, 0u, i2c_write_thread, &w_a, 0u, NULL);
    TEST_CHECK(th_wa != NULL);
    TEST_CHECK(WaitForSingleObject(g_mock_i2c.enter_event, 1000u) == WAIT_OBJECT_0);

    th_wb = CreateThread(NULL, 0u, i2c_write_thread, &w_b, 0u, NULL);
    TEST_CHECK(th_wb != NULL);
    Sleep(20); /* Ensure W_B is queued inside acquire_bus_tx */

    memset(&c_a, 0, sizeof(c_a));
    c_a.h = h_a;
    c_a.deadline = OS_DEADLINE_MS(2000);
    th_ca = CreateThread(NULL, 0u, i2c_close_thread, &c_a, 0u, NULL);
    TEST_CHECK(th_ca != NULL);
    TEST_CHECK(WaitForSingleObject(g_mock_i2c.abort_entered_event, 1000u) == WAIT_OBJECT_0);
    Sleep(15); /* Ensure C_A is waiting on slot A's close waiter */

    /* Now close B concurrently while C_A is blocked waiting on slot A */
    memset(&c_b, 0, sizeof(c_b));
    c_b.h = h_b;
    c_b.deadline = OS_DEADLINE_MS(1000);
    th_cb = CreateThread(NULL, 0u, i2c_close_thread, &c_b, 0u, NULL);
    TEST_CHECK(th_cb != NULL);

    /* C_B and W_B MUST complete promptly even though W_A is still paused! */
    TEST_CHECK(WaitForSingleObject(th_wb, 500u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(th_cb, 500u) == WAIT_OBJECT_0);
    TEST_CHECK(w_b.res.code == OS_CANCELLED);
    TEST_CHECK(c_b.res.code == OS_OK);
    TEST_CHECK(g_mock_i2c.shutdown_calls == 0u); /* Slot A still closing */

    /* Now release W_A from mock_i2c_abort -> C_A completes and shuts down bus */
    SetEvent(g_mock_i2c.abort_release_event);
    TEST_CHECK(WaitForSingleObject(th_wa, 1000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(th_ca, 1000u) == WAIT_OBJECT_0);
    TEST_CHECK(w_a.res.code == OS_CANCELLED);
    TEST_CHECK(c_a.res.code == OS_OK);
    TEST_CHECK(g_mock_i2c.shutdown_calls == 1u);

    CloseHandle(th_wa);
    CloseHandle(th_wb);
    CloseHandle(th_ca);
    CloseHandle(th_cb);
    CloseHandle(g_mock_i2c.enter_event);
    CloseHandle(g_mock_i2c.abort_entered_event);
    CloseHandle(g_mock_i2c.abort_release_event);
    g_mock_i2c.enter_event = NULL;
    g_mock_i2c.abort_entered_event = NULL;
    g_mock_i2c.abort_release_event = NULL;
    os_i2c_family_reset();
  }

  /* Part B: 16-iteration simultaneous dual-close race stress under ASan
   *         (also exercises close timeout while op is held, then clean close)
   */
  for (iter = 0u; iter < 16u; iter++)
    {
      i2c_worker_ctx w_a;
      i2c_worker_ctx w_b;
      i2c_close_worker_ctx c_a;
      i2c_close_worker_ctx c_b;
      HANDLE go_ev;
      HANDLE th_wa;
      HANDLE th_wb;
      HANDLE th_ca;
      HANDLE th_cb;

      os_i2c_family_reset();
      reset_mock_i2c();
      memset(&i2c_storage, 0, sizeof(i2c_storage));
      memset(&bus_dev, 0, sizeof(bus_dev));

      bus_dev.name = "i2c3";
      bus_dev.family = OS_FAMILY_I2C;
      bus_dev.init_level = OS_INIT_LEVEL_BUS;
      bus_dev.driver = &g_mock_i2c_driver;
      bus_dev.family_config = (uint8_t *)&irq_cfg;
      bus_dev.runtime = (uint8_t *)&i2c_storage;
      bus_dev.state = OS_DEVICE_STATE_READY;

      g_mock_i2c.bus = test_i2c_reg(&bus_dev, &g_mock_i2c.base);
      TEST_CHECK(g_mock_i2c.bus != NULL);
      TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_a, &h_a).code == OS_OK);
      TEST_CHECK(os_i2c_open_device(&bus_dev, &slv_b, &h_b).code == OS_OK);

      g_mock_i2c.enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
      go_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
      g_mock_i2c.hold_next_irq = true;

      memset(&w_a, 0, sizeof(w_a));
      w_a.h = h_a;
      w_a.tx[0] = (uint8_t)iter;
      w_a.tx_len = 1u;
      w_a.deadline = OS_DEADLINE_MS(2000);

      memset(&w_b, 0, sizeof(w_b));
      w_b.h = h_b;
      w_b.tx[0] = (uint8_t)(iter ^ 0xFFu);
      w_b.tx_len = 1u;
      w_b.deadline = OS_DEADLINE_MS(2000);

      th_wa = CreateThread(NULL, 0u, i2c_write_thread, &w_a, 0u, NULL);
      TEST_CHECK(th_wa != NULL);
      TEST_CHECK(WaitForSingleObject(g_mock_i2c.enter_event, 1000u) == WAIT_OBJECT_0);

      th_wb = CreateThread(NULL, 0u, i2c_write_thread, &w_b, 0u, NULL);
      TEST_CHECK(th_wb != NULL);
      Sleep(5);

      memset(&c_a, 0, sizeof(c_a));
      c_a.h = h_a;
      c_a.deadline = OS_DEADLINE_MS(2000);
      c_a.start_event = go_ev;

      memset(&c_b, 0, sizeof(c_b));
      c_b.h = h_b;
      c_b.deadline = OS_DEADLINE_MS(2000);
      c_b.start_event = go_ev;

      th_ca = CreateThread(NULL, 0u, i2c_close_thread, &c_a, 0u, NULL);
      th_cb = CreateThread(NULL, 0u, i2c_close_thread, &c_b, 0u, NULL);
      TEST_CHECK(th_ca != NULL && th_cb != NULL);

      SetEvent(go_ev);

      TEST_CHECK(WaitForSingleObject(th_wa, 2000u) == WAIT_OBJECT_0);
      TEST_CHECK(WaitForSingleObject(th_wb, 2000u) == WAIT_OBJECT_0);
      TEST_CHECK(WaitForSingleObject(th_ca, 2000u) == WAIT_OBJECT_0);
      TEST_CHECK(WaitForSingleObject(th_cb, 2000u) == WAIT_OBJECT_0);
      TEST_CHECK(w_a.res.code == OS_CANCELLED);
      TEST_CHECK(w_b.res.code == OS_CANCELLED ||
                 w_b.res.code == OS_OK ||
                 w_b.res.code == OS_NOT_FOUND);
      TEST_CHECK(c_a.res.code == OS_OK);
      TEST_CHECK(c_b.res.code == OS_OK);
      TEST_CHECK(g_mock_i2c.shutdown_calls == 1u);

      CloseHandle(th_wa);
      CloseHandle(th_wb);
      CloseHandle(th_ca);
      CloseHandle(th_cb);
      CloseHandle(go_ev);
      CloseHandle(g_mock_i2c.enter_event);
      g_mock_i2c.enter_event = NULL;
      os_i2c_family_reset();
    }

  return 0;
}

typedef struct i2c_16_worker_ctx
{
  os_i2c h;
  uint16_t addr;
  uint32_t rounds;
  bool ok;
} i2c_16_worker_ctx;

static DWORD WINAPI i2c_16_worker_thread(LPVOID arg)
{
  i2c_16_worker_ctx *ctx = (i2c_16_worker_ctx *)arg;
  uint8_t tx[4];
  uint8_t rx[4];
  uint32_t r;
  uint32_t i;

  ctx->ok = true;
  for (r = 0u; r < ctx->rounds; r++)
    {
      for (i = 0u; i < 4u; i++)
        {
          tx[i] = (uint8_t)((ctx->addr * 5u + r * 11u + i) & 0xFFu);
          rx[i] = 0u;
        }
      if (os_i2c_write_read(ctx->h, tx, sizeof(tx), rx, sizeof(rx),
                            OS_DEADLINE_MS(1000)).code != OS_OK)
        {
          ctx->ok = false;
          return 1u;
        }
      for (i = 0u; i < 4u; i++)
        {
          if (rx[i] != (uint8_t)(tx[i] ^ (uint8_t)ctx->addr))
            {
              ctx->ok = false;
              return 1u;
            }
        }
    }
  return 0u;
}

static int test_i2c_unlimited_16_slaves_stress(void)
{
  enum { SLAVE_COUNT = 16 };
  os_i2c_bus i2c_storage;
  os_i2c_family_config_t fam_cfg =
  {
    .speed_hz = 400000u,
    .max_sessions = 0u, /* Unlimited dynamic intrusive session list */
    .auto_recover = true,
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
  struct mock_i2c_clk_cfg clk_cfg = { 9u };
  os_resource clk_res =
  {
    .kind        = OS_RESOURCE_CLOCK,
    .provider    = &g_mock_i2c_clk_prov.base,
    .config      = (const uint8_t *)&clk_cfg,
    .config_size = sizeof(clk_cfg)
  };
  os_device_desc bus_dev;
  os_i2c handles[SLAVE_COUNT];
  os_i2c stale[SLAVE_COUNT];
  i2c_16_worker_ctx workers[SLAVE_COUNT];
  HANDLE threads[SLAVE_COUNT];
  os_i2c_info info;
  uint8_t tx[4];
  uint8_t rx[4];
  uint32_t i;
  uint32_t j;

  os_i2c_family_reset();
  reset_mock_i2c();
  g_i2c_clk_enables = 0u;
  g_i2c_clk_disables = 0u;
  memset(&i2c_storage, 0, sizeof(i2c_storage));
  memset(&bus_dev, 0, sizeof(bus_dev));

  bus_dev.name = "i2c_unlimited";
  bus_dev.family = OS_FAMILY_I2C;
  bus_dev.init_level = OS_INIT_LEVEL_BUS;
  bus_dev.driver = &g_mock_i2c_driver;
  bus_dev.family_config = (uint8_t *)&fam_cfg;
  bus_dev.runtime = (uint8_t *)&i2c_storage;
  bus_dev.resources = &clk_res;
  bus_dev.resource_count = 1u;
  bus_dev.state = OS_DEVICE_STATE_READY;

  g_mock_i2c.base.ops = &g_mock_i2c_full_ops;
  g_mock_i2c.bus = test_i2c_reg(&bus_dev, &g_mock_i2c.base);
  TEST_CHECK(g_mock_i2c.bus != NULL);

  /* Open 16 distinct 7-bit slave addresses simultaneously on the same I2C bus */
  for (i = 0u; i < SLAVE_COUNT; i++)
    {
      os_i2c_slave_config cfg = { (uint16_t)(0x10u + i) };
      handles[i] = OS_I2C_INVALID;
      TEST_CHECK(os_i2c_open_device(&bus_dev, &cfg, &handles[i]).code == OS_OK);
      TEST_CHECK(handles[i].v != 0u);
      stale[i] = handles[i];
      for (j = 0u; j < i; j++)
        {
          TEST_CHECK(handles[i].v != handles[j].v);
        }
      memset(&info, 0, sizeof(info));
      TEST_CHECK(os_i2c_get_info(handles[i], &info).code == OS_OK);
      TEST_CHECK(info.addr == (uint16_t)(0x10u + i));
    }
  TEST_CHECK(g_i2c_clk_enables == 1u);

  /* Duplicate address on an open slave must still be rejected with OS_BUSY */
  {
    os_i2c_slave_config dup_cfg = { 0x1Au };
    os_i2c dup_h = OS_I2C_INVALID;
    TEST_CHECK(os_i2c_open_device(&bus_dev, &dup_cfg, &dup_h).code == OS_BUSY);
    TEST_CHECK(dup_h.v == 0u);
  }

  /* Concurrent interleaved write_read across all 16 handles */
  for (i = 0u; i < SLAVE_COUNT; i++)
    {
      workers[i].h = handles[i];
      workers[i].addr = (uint16_t)(0x10u + i);
      workers[i].rounds = 8u;
      workers[i].ok = false;
      threads[i] = CreateThread(NULL, 0u, i2c_16_worker_thread,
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
      TEST_CHECK(os_i2c_close(handles[i], OS_DEADLINE_MS(200)).code == OS_OK);
      TEST_CHECK(g_mock_i2c.shutdown_calls == 0u);
      TEST_CHECK(g_i2c_clk_disables == 0u);
    }

  /* Closed handles must be rejected by write/read/get_info/abort/close */
  for (i = 0u; i < SLAVE_COUNT; i += 2u)
    {
      tx[0] = 0x42u;
      TEST_CHECK(os_i2c_write(stale[i], tx, 1u,
                              OS_DEADLINE_MS(50)).code == OS_NOT_FOUND);
      TEST_CHECK(os_i2c_read(stale[i], rx, 1u,
                             OS_DEADLINE_MS(50)).code == OS_NOT_FOUND);
      TEST_CHECK(os_i2c_get_info(stale[i], &info).code == OS_NOT_FOUND);
      TEST_CHECK(os_i2c_abort(stale[i]).code == OS_NOT_FOUND);
      TEST_CHECK(os_i2c_close(stale[i], OS_DEADLINE_MS(50)).code == OS_NOT_FOUND);
    }

  /* Remaining odd handles continue operating cleanly */
  for (i = 1u; i < SLAVE_COUNT; i += 2u)
    {
      uint16_t addr = (uint16_t)(0x10u + i);
      for (j = 0u; j < 4u; j++)
        {
          tx[j] = (uint8_t)(0x60u + i + j);
          rx[j] = 0u;
        }
      TEST_CHECK(os_i2c_write_read(handles[i], tx, 4u, rx, 4u,
                                   OS_DEADLINE_MS(200)).code == OS_OK);
      for (j = 0u; j < 4u; j++)
        {
          TEST_CHECK(rx[j] == (uint8_t)(tx[j] ^ (uint8_t)addr));
        }
    }

  /* Re-open a previously closed address -> new handle != stale; stale rejected */
  {
    os_i2c_slave_config reopen_cfg = { 0x10u };
    os_i2c reopened = OS_I2C_INVALID;
    TEST_CHECK(os_i2c_open_device(&bus_dev, &reopen_cfg, &reopened).code == OS_OK);
    TEST_CHECK(reopened.v != 0u && reopened.v != stale[0].v);
    TEST_CHECK(os_i2c_probe(stale[0], OS_DEADLINE_MS(50)).code == OS_NOT_FOUND);
    TEST_CHECK(os_i2c_probe(reopened, OS_DEADLINE_MS(50)).code == OS_OK);
    TEST_CHECK(os_i2c_close(reopened, OS_DEADLINE_MS(200)).code == OS_OK);
  }

  /* Close remaining odd handles in reverse order -> last close shuts down bus */
  for (i = SLAVE_COUNT - 1u; i < SLAVE_COUNT; i -= 2u)
    {
      TEST_CHECK(os_i2c_close(handles[i], OS_DEADLINE_MS(200)).code == OS_OK);
    }
  TEST_CHECK(g_mock_i2c.shutdown_calls == 1u);
  TEST_CHECK(g_i2c_clk_disables == 1u);

  /* Open 4 handles and reset without closing to verify ASan zero-leak teardown */
  for (i = 0u; i < 4u; i++)
    {
      os_i2c_slave_config cfg = { (uint16_t)(0x10u + i) };
      TEST_CHECK(os_i2c_open_device(&bus_dev, &cfg, &handles[i]).code == OS_OK);
    }
  os_i2c_family_reset();
  return 0;
}

/* =========================================================================
 * Wave 4A Regression Tests: [T-W4-I2C-1], [T-W4-I2C-2], poll_abort isolation,
 *                           padding zero-init, saturation, TLS fault inject
 * =========================================================================
 */

typedef struct w4_i2c_hw
{
  os_i2c_backend base;
  os_i2c_bus    *bus;
  bool           bus_stuck;
  bool           stick_on_abort;
  bool           hold_recover;
  bool           hold_irq;
  bool           stall_poll;
  bool           fail_poll_nodomain;
  bool           fail_irq_nodomain;
  bool           fail_irq_done_nack_nodomain;
  bool           fail_recover_nodomain;
  bool           saw_poll_abort;
  uint32_t       recover_calls;
  uint32_t       abort_calls;
  uint32_t       shutdown_calls;
  HANDLE         entered_ev;
  HANDLE         release_ev;
} w4_i2c_hw;

static bool w4_i2c_is_busy(os_i2c_backend *base)
{
  w4_i2c_hw *hw = OS_CONTAINER_OF(base, w4_i2c_hw, base);
  return __atomic_load_n(&hw->bus_stuck, __ATOMIC_ACQUIRE);
}

static os_result w4_i2c_recover(os_i2c_backend *base,
                                os_deadline deadline,
                                const volatile bool *abort_flag)
{
  w4_i2c_hw *hw = OS_CONTAINER_OF(base, w4_i2c_hw, base);
  (void)deadline;
  (void)abort_flag;
  __atomic_fetch_add(&hw->recover_calls, 1u, __ATOMIC_RELAXED);
  if (hw->hold_recover)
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
  if (hw->fail_recover_nodomain)
    {
      hw->fail_recover_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, (uint32_t)OS_I2C_ERR_BUS_STUCK };
    }
  __atomic_store_n(&hw->bus_stuck, false, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static os_result w4_i2c_step_poll(os_i2c_backend *base,
                                  const os_i2c_step_desc *step,
                                  const uint8_t *tx_buf,
                                  uint8_t *rx_buf,
                                  os_deadline deadline,
                                  const volatile bool *abort_flag)
{
  w4_i2c_hw *hw = OS_CONTAINER_OF(base, w4_i2c_hw, base);
  (void)tx_buf;
  (void)deadline;
  if (hw->fail_poll_nodomain)
    {
      hw->fail_poll_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, (uint32_t)OS_I2C_ERR_BUS_ERROR };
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
  if (rx_buf != NULL && step->len > 0u)
    {
      memset(rx_buf, 0x55u, step->len);
    }
  return OS_RESULT_OK;
}

static os_result w4_i2c_step_irq(os_i2c_backend *base,
                                 const os_i2c_step_desc *step,
                                 const uint8_t *tx_buf,
                                 uint8_t *rx_buf)
{
  w4_i2c_hw *hw = OS_CONTAINER_OF(base, w4_i2c_hw, base);
  (void)tx_buf;
  if (hw->fail_irq_nodomain)
    {
      hw->fail_irq_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, (uint32_t)OS_I2C_ERR_ARBITRATION_LOST };
    }
  if (hw->hold_irq)
    {
      if (hw->entered_ev != NULL)
        {
          SetEvent(hw->entered_ev);
        }
      return OS_RESULT_OK;
    }
  if (hw->fail_irq_done_nack_nodomain)
    {
      hw->fail_irq_done_nack_nodomain = false;
      os_i2c_backend_step_done(
        hw->bus,
        (os_result){ OS_IO_ERROR, 0u, 0u, (uint32_t)OS_I2C_ERR_NACK_ADDR });
      return OS_RESULT_OK;
    }
  if (rx_buf != NULL && step->len > 0u)
    {
      memset(rx_buf, 0x33u, step->len);
    }
  os_i2c_backend_step_done(hw->bus, OS_RESULT_OK);
  return OS_RESULT_OK;
}

static void w4_i2c_abort(os_i2c_backend *base)
{
  w4_i2c_hw *hw = OS_CONTAINER_OF(base, w4_i2c_hw, base);
  __atomic_fetch_add(&hw->abort_calls, 1u, __ATOMIC_RELAXED);
  if (hw->stick_on_abort)
    {
      __atomic_store_n(&hw->bus_stuck, true, __ATOMIC_RELEASE);
    }
}

static os_result w4_i2c_shutdown(os_i2c_backend *base)
{
  w4_i2c_hw *hw = OS_CONTAINER_OF(base, w4_i2c_hw, base);
  __atomic_fetch_add(&hw->shutdown_calls, 1u, __ATOMIC_RELAXED);
  return OS_RESULT_OK;
}

static const os_i2c_backend_ops g_w4_i2c_ops =
{
  .step_poll   = w4_i2c_step_poll,
  .step_irq    = w4_i2c_step_irq,
  .recover_bus = w4_i2c_recover,
  .is_bus_busy = w4_i2c_is_busy,
  .abort       = w4_i2c_abort,
  .shutdown    = w4_i2c_shutdown
};

typedef struct w4_i2c_open_ctx
{
  const os_device_desc *dev;
  os_i2c_slave_config   cfg;
  HANDLE                go_ev;
  os_i2c                h;
  os_result             res;
} w4_i2c_open_ctx;

static DWORD WINAPI w4_i2c_open_thread(LPVOID arg)
{
  w4_i2c_open_ctx *ctx = (w4_i2c_open_ctx *)arg;
  if (ctx->go_ev != NULL)
    {
      (void)WaitForSingleObject(ctx->go_ev, 2000u);
    }
  ctx->res = os_i2c_open_device(ctx->dev, &ctx->cfg, &ctx->h);
  return 0u;
}

static DWORD WINAPI w4_i2c_delayed_set_event(LPVOID arg)
{
  HANDLE ev = (HANDLE)arg;
  Sleep(10u);
  SetEvent(ev);
  return 0u;
}

typedef struct w4_i2c_xfer_ctx
{
  os_i2c    h;
  bool      inject_enomem;
  bool      inject_ecanceled;
  os_result res;
  uint32_t  worker_hits;
} w4_i2c_xfer_ctx;

static DWORD WINAPI w4_i2c_xfer_thread(LPVOID arg)
{
  w4_i2c_xfer_ctx *ctx = (w4_i2c_xfer_ctx *)arg;
  uint8_t tx[2] = { 0x10u, 0x20u };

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

  ctx->res = os_i2c_write(ctx->h, tx, sizeof(tx), OS_DEADLINE_MS(1000));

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

/* [T-W4-I2C-1] first_open slow recover_bus vs os_i2c_family_reset rollback,
 * counter reset on reopen, saturating counters, busy re-register, concurrent
 * duplicate address open & concurrent duplicate close.
 */
static int test_i2c_first_open_slow_recover_reset_rollback_and_counters(void)
{
  static os_i2c_dev idev;
  static os_i2c_family_config_t fcfg;
  static os_device_desc dev;
  static w4_i2c_hw hw;
  struct mock_i2c_clk_cfg clk_cfg = { 1u };
  os_resource res_list[1];
  w4_i2c_open_ctx octx;
  HANDLE th_open;
  HANDLE th_rel;
  os_i2c h = OS_I2C_INVALID;
  os_i2c_state st;
  const os_i2c_slave_config scfg = { 0x50u };
  uint8_t byte = 0x5Au;

  os_i2c_family_reset();
  memset(&idev, 0, sizeof(idev));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev, 0, sizeof(dev));
  memset(&hw, 0, sizeof(hw));
  memset(res_list, 0, sizeof(res_list));
  g_i2c_clk_enables = 0u;
  g_i2c_clk_disables = 0u;

  res_list[0].kind = OS_RESOURCE_CLOCK;
  res_list[0].provider = &g_mock_i2c_clk_prov.base;
  res_list[0].config = (const uint8_t *)&clk_cfg;
  res_list[0].config_size = sizeof(clk_cfg);

  fcfg.speed_hz = 400000u;
  fcfg.auto_recover = true;
  fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;

  dev.name = "i2c_w4_rollback";
  dev.family = OS_FAMILY_I2C;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&idev;
  dev.family_config = (uint8_t *)&fcfg;
  dev.resources = res_list;
  dev.resource_count = 1u;

  hw.base.ops = &g_w4_i2c_ops;
  hw.bus_stuck = true;
  hw.hold_recover = true;
  hw.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  hw.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(hw.entered_ev != NULL && hw.release_ev != NULL);

  hw.bus = test_i2c_reg(&dev, &hw.base);
  TEST_CHECK(hw.bus != NULL);

  memset(&octx, 0, sizeof(octx));
  octx.dev = &dev;
  octx.cfg = scfg;
  th_open = CreateThread(NULL, 0u, w4_i2c_open_thread, &octx, 0u, NULL);
  TEST_CHECK(th_open != NULL);
  TEST_CHECK(WaitForSingleObject(hw.entered_ev, 2000u) == WAIT_OBJECT_0);

  th_rel = CreateThread(NULL, 0u, w4_i2c_delayed_set_event, hw.release_ev, 0u, NULL);
  TEST_CHECK(th_rel != NULL);
  os_i2c_family_reset();

  TEST_CHECK(WaitForSingleObject(th_rel, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_open, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_rel);
  CloseHandle(th_open);

  TEST_CHECK(octx.res.code == OS_UNAVAILABLE);
  TEST_CHECK(octx.h.v == 0u);
  TEST_CHECK(hw.shutdown_calls == 1u);
  TEST_CHECK(g_i2c_clk_enables == 1u && g_i2c_clk_disables == 1u);

  /* Re-register without zeroing idev; verify counters saturate & reset on reopen */
  hw.hold_recover = false;
  hw.bus_stuck = false;
  hw.bus = test_i2c_reg(&dev, &hw.base);
  TEST_CHECK(hw.bus != NULL);
  TEST_CHECK(os_i2c_open_device(&dev, &scfg, &h).code == OS_OK);
  TEST_CHECK(test_i2c_reg(&dev, &hw.base) == NULL);

  idev.bus.tx_count = UINT32_MAX;
  idev.bus.nack_addr_count = UINT32_MAX;
  idev.bus.arlo_count = UINT32_MAX;
  idev.bus.recover_count = UINT32_MAX;

  TEST_CHECK(os_i2c_write(h, &byte, 1u, OS_DEADLINE_MS(100)).code == OS_OK);
  hw.fail_irq_done_nack_nodomain = true;
  TEST_CHECK(os_i2c_write(h, &byte, 1u, OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
  hw.fail_irq_nodomain = true;
  TEST_CHECK(os_i2c_write(h, &byte, 1u, OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
  TEST_CHECK(os_i2c_recover_bus(h, OS_DEADLINE_MS(100)).code == OS_OK);

  TEST_CHECK(os_i2c_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.tx_count == UINT32_MAX);
  TEST_CHECK(st.nack_addr_count == UINT32_MAX);
  TEST_CHECK(st.arlo_count == UINT32_MAX);
  TEST_CHECK(st.recover_count == UINT32_MAX);

  /* Close and reopen -> all 7 counters must be reset to 0 */
  TEST_CHECK(os_i2c_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_i2c_open_device(&dev, &scfg, &h).code == OS_OK);
  TEST_CHECK(os_i2c_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.tx_count == 0u && st.nack_addr_count == 0u &&
             st.nack_data_count == 0u && st.arlo_count == 0u &&
             st.berr_count == 0u && st.timeout_count == 0u &&
             st.recover_count == 0u);

  /* domain == 0 IRQ & step_done errors must normalize AND increment counters */
  {
    os_result r;
    hw.fail_irq_done_nack_nodomain = true;
    r = os_i2c_write(h, &byte, 1u, OS_DEADLINE_MS(100));
    TEST_CHECK(r.code == OS_IO_ERROR && r.domain == OS_DOMAIN_I2C &&
               os_i2c_result_detail(r) == OS_I2C_ERR_NACK_ADDR);
    hw.fail_irq_nodomain = true;
    r = os_i2c_write(h, &byte, 1u, OS_DEADLINE_MS(100));
    TEST_CHECK(r.code == OS_IO_ERROR && r.domain == OS_DOMAIN_I2C &&
               os_i2c_result_detail(r) == OS_I2C_ERR_ARBITRATION_LOST);
    TEST_CHECK(os_i2c_get_state(h, &st).code == OS_OK);
    TEST_CHECK(st.nack_addr_count == 1u && st.arlo_count == 1u);
  }
  TEST_CHECK(os_i2c_close(h, OS_DEADLINE_MS(200)).code == OS_OK);

  /* Concurrent duplicate address open -> 1 OS_OK + 3 OS_BUSY; dup close -> 1 OK + 1 NOT_FOUND */
  {
    w4_i2c_open_ctx race[4];
    HANDLE th[4];
    HANDLE go_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    os_i2c winner = OS_I2C_INVALID;
    uint32_t ok_cnt = 0u;
    uint32_t busy_cnt = 0u;
    uint32_t i;

    TEST_CHECK(go_ev != NULL);
    for (i = 0u; i < 4u; i++)
      {
        memset(&race[i], 0, sizeof(race[i]));
        race[i].dev = &dev;
        race[i].cfg.addr = 0x52u;
        race[i].go_ev = go_ev;
        th[i] = CreateThread(NULL, 0u, w4_i2c_open_thread, &race[i], 0u, NULL);
        TEST_CHECK(th[i] != NULL);
      }
    SetEvent(go_ev);
    for (i = 0u; i < 4u; i++)
      {
        TEST_CHECK(WaitForSingleObject(th[i], 2000u) == WAIT_OBJECT_0);
        CloseHandle(th[i]);
        if (race[i].res.code == OS_OK)
          {
            ok_cnt++;
            winner = race[i].h;
          }
        else if (race[i].res.code == OS_BUSY)
          {
            busy_cnt++;
          }
      }
    CloseHandle(go_ev);
    TEST_CHECK(ok_cnt == 1u && busy_cnt == 3u && winner.v != 0u);

    {
      i2c_close_worker_ctx cctx[2];
      HANDLE cth[2];
      HANDLE cgo = CreateEventW(NULL, TRUE, FALSE, NULL);
      uint32_t c_ok = 0u;
      uint32_t c_nf = 0u;

      TEST_CHECK(cgo != NULL);
      for (i = 0u; i < 2u; i++)
        {
          memset(&cctx[i], 0, sizeof(cctx[i]));
          cctx[i].h = winner;
          cctx[i].deadline = OS_DEADLINE_MS(500);
          cctx[i].start_event = cgo;
          cth[i] = CreateThread(NULL, 0u, i2c_close_thread, &cctx[i], 0u, NULL);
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

  os_i2c_family_reset();
  CloseHandle(hw.entered_ev);
  CloseHandle(hw.release_ev);
  return 0;
}

/* [T-W4-I2C-2] OS_CANCELLED/reset skips 50 ms recover_bus, get_info/get_state
 * zero-initialize padding bytes, poll abort does not post sem or crosstalk,
 * domain == 0 normalization, and worker TLS fault injection.
 */
static int test_i2c_cancel_no_recover_padding_poll_abort_and_domain_norm(void)
{
  static os_i2c_dev idev;
  static os_i2c_family_config_t fcfg;
  static os_device_desc dev;
  static w4_i2c_hw hw;
  os_typed_shared_bus *shared;
  os_i2c h_a = OS_I2C_INVALID;
  os_i2c h_b = OS_I2C_INVALID;
  const os_i2c_slave_config cfg_a = { 0x50u };
  const os_i2c_slave_config cfg_b = { 0x51u };
  w4_i2c_xfer_ctx wa;
  w4_i2c_xfer_ctx wf;
  HANDLE th_a;
  HANDLE th_f;
  uint8_t byte = 0x7Eu;
  os_result res;

  /* Part A: IRQ mode OS_CANCELLED (abort & reset) must NOT invoke recover_bus */
  os_i2c_family_reset();
  memset(&idev, 0, sizeof(idev));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev, 0, sizeof(dev));
  memset(&hw, 0, sizeof(hw));

  fcfg.speed_hz = 400000u;
  fcfg.auto_recover = true;
  fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  dev.name = "i2c_w4_cancel";
  dev.family = OS_FAMILY_I2C;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&idev;
  dev.family_config = (uint8_t *)&fcfg;
  hw.base.ops = &g_w4_i2c_ops;
  hw.stick_on_abort = true;
  hw.hold_irq = true;
  hw.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  hw.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(hw.entered_ev != NULL && hw.release_ev != NULL);

  hw.bus = test_i2c_reg(&dev, &hw.base);
  TEST_CHECK(hw.bus != NULL);
  TEST_CHECK(os_i2c_open_device(&dev, &cfg_a, &h_a).code == OS_OK);

  /* Padding zero-initialization check for get_info and get_state */
  {
    union
    {
      os_i2c_info info;
      uint8_t     raw[sizeof(os_i2c_info)];
    } uinfo;
    union
    {
      os_i2c_state st;
      uint8_t      raw[sizeof(os_i2c_state)];
    } ust;
    size_t k;

    memset(uinfo.raw, 0xA5, sizeof(uinfo.raw));
    TEST_CHECK(os_i2c_get_info(h_a, &uinfo.info).code == OS_OK);
    for (k = offsetof(os_i2c_info, auto_recover) + sizeof(uinfo.info.auto_recover);
         k < sizeof(uinfo.raw); k++)
      {
        TEST_CHECK(uinfo.raw[k] == 0u);
      }

    memset(ust.raw, 0xA5, sizeof(ust.raw));
    TEST_CHECK(os_i2c_get_state(h_a, &ust.st).code == OS_OK);
    for (k = offsetof(os_i2c_state, bus_busy) + sizeof(ust.st.bus_busy);
         k < sizeof(ust.raw); k++)
      {
        TEST_CHECK(ust.raw[k] == 0u);
      }
  }

  /* Abort in-flight IRQ transfer with stick_on_abort=true -> recover_calls==0 */
  memset(&wa, 0, sizeof(wa));
  wa.h = h_a;
  th_a = CreateThread(NULL, 0u, w4_i2c_xfer_thread, &wa, 0u, NULL);
  TEST_CHECK(th_a != NULL);
  TEST_CHECK(WaitForSingleObject(hw.entered_ev, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(os_i2c_abort(h_a).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(th_a, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_a);
  TEST_CHECK(wa.res.code == OS_CANCELLED && wa.res.domain == OS_DOMAIN_I2C);
  TEST_CHECK(hw.abort_calls == 1u);
  TEST_CHECK(hw.recover_calls == 0u);
  TEST_CHECK(hw.bus_stuck);

  /* family_reset during in-flight IRQ transfer also skips out_fail recover */
  hw.bus_stuck = false;
  hw.recover_calls = 0u;
  ResetEvent(hw.entered_ev);
  memset(&wa, 0, sizeof(wa));
  wa.h = h_a;
  th_a = CreateThread(NULL, 0u, w4_i2c_xfer_thread, &wa, 0u, NULL);
  TEST_CHECK(th_a != NULL);
  TEST_CHECK(WaitForSingleObject(hw.entered_ev, 2000u) == WAIT_OBJECT_0);
  os_i2c_family_reset();
  TEST_CHECK(WaitForSingleObject(th_a, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_a);
  TEST_CHECK(wa.res.code == OS_CANCELLED);
  TEST_CHECK(hw.recover_calls == 0u);

  /* Part B: POLL mode abort isolation, zero spurious sem token, TLS fault, domain norm */
  memset(&idev, 0, sizeof(idev));
  fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg.dma.rx_mode = OS_TRANSPORT_POLL;
  hw.bus_stuck = false;
  hw.hold_irq = false;
  hw.stick_on_abort = false;
  hw.saw_poll_abort = false;
  ResetEvent(hw.entered_ev);
  ResetEvent(hw.release_ev);

  hw.bus = test_i2c_reg(&dev, &hw.base);
  TEST_CHECK(hw.bus != NULL);
  shared = (os_typed_shared_bus *)(uintptr_t)hw.bus->sync_storage;
  TEST_CHECK(os_i2c_open_device(&dev, &cfg_a, &h_a).code == OS_OK);
  TEST_CHECK(os_i2c_open_device(&dev, &cfg_b, &h_b).code == OS_OK);

  __atomic_store_n(&hw.stall_poll, true, __ATOMIC_RELEASE);
  memset(&wa, 0, sizeof(wa));
  wa.h = h_a;
  th_a = CreateThread(NULL, 0u, w4_i2c_xfer_thread, &wa, 0u, NULL);
  TEST_CHECK(th_a != NULL);
  TEST_CHECK(WaitForSingleObject(hw.entered_ev, 2000u) == WAIT_OBJECT_0);

  /* Abort sibling session h_b -> must NOT set h_a's poll_abort or post sem */
  TEST_CHECK(os_i2c_abort(h_b).code == OS_OK);
  Sleep(15u);
  TEST_CHECK(WaitForSingleObject(th_a, 0u) == WAIT_TIMEOUT);
  TEST_CHECK(!__atomic_load_n(&hw.saw_poll_abort, __ATOMIC_ACQUIRE));
  TEST_CHECK(nxsem_trywait(&shared->xfer_done_sem) != 0);

  /* TLS fault injection inside real blocked worker on contended h_b */
  memset(&wf, 0, sizeof(wf));
  wf.h = h_b;
  wf.inject_enomem = true;
  th_f = CreateThread(NULL, 0u, w4_i2c_xfer_thread, &wf, 0u, NULL);
  TEST_CHECK(th_f != NULL);
  TEST_CHECK(WaitForSingleObject(th_f, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_f);
  TEST_CHECK(wf.worker_hits > 0u);
  TEST_CHECK(wf.res.code == OS_NO_MEMORY && wf.res.domain == OS_DOMAIN_I2C);

  memset(&wf, 0, sizeof(wf));
  wf.h = h_b;
  wf.inject_ecanceled = true;
  th_f = CreateThread(NULL, 0u, w4_i2c_xfer_thread, &wf, 0u, NULL);
  TEST_CHECK(th_f != NULL);
  TEST_CHECK(WaitForSingleObject(th_f, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_f);
  TEST_CHECK(wf.worker_hits > 0u);
  TEST_CHECK(wf.res.code == OS_IO_ERROR && wf.res.domain == OS_DOMAIN_I2C);

  /* Abort owner h_a -> wakes poll without posting xfer_done_sem */
  TEST_CHECK(os_i2c_abort(h_a).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(th_a, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_a);
  TEST_CHECK(__atomic_load_n(&hw.saw_poll_abort, __ATOMIC_ACQUIRE));
  TEST_CHECK(wa.res.code == OS_CANCELLED && wa.res.domain == OS_DOMAIN_I2C);
  TEST_CHECK(nxsem_trywait(&shared->xfer_done_sem) != 0);

  /* domain == 0 normalization on step_poll and recover_bus */
  __atomic_store_n(&hw.stall_poll, false, __ATOMIC_RELEASE);
  hw.fail_poll_nodomain = true;
  res = os_i2c_write(h_a, &byte, 1u, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_I2C &&
             os_i2c_result_detail(res) == OS_I2C_ERR_BUS_ERROR);

  hw.fail_recover_nodomain = true;
  res = os_i2c_recover_bus(h_a, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_I2C &&
             os_i2c_result_detail(res) == OS_I2C_ERR_BUS_STUCK);

  TEST_CHECK(os_i2c_close(h_a, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_i2c_close(h_b, OS_DEADLINE_MS(200)).code == OS_OK);
  os_i2c_family_reset();
  CloseHandle(hw.entered_ev);
  CloseHandle(hw.release_ev);
  return 0;
}

typedef struct v3_i2c_q_hw
{
  os_i2c_backend base;
  os_result      shutdown_res;
  uint32_t       shutdown_calls;
} v3_i2c_q_hw;

static os_result v3_i2c_step_poll(os_i2c_backend *hw,
                                  const os_i2c_step_desc *step,
                                  const uint8_t *tx, uint8_t *rx,
                                  os_deadline deadline,
                                  const volatile bool *abort_flag)
{
  (void)hw; (void)step; (void)tx; (void)rx; (void)deadline; (void)abort_flag;
  return OS_RESULT_OK;
}

static bool v3_i2c_busy(os_i2c_backend *hw)
{
  (void)hw;
  return false;
}

static void v3_i2c_abort(os_i2c_backend *hw)
{
  (void)hw;
}

static os_result v3_i2c_shutdown(os_i2c_backend *hw)
{
  v3_i2c_q_hw *q = OS_CONTAINER_OF(hw, v3_i2c_q_hw, base);
  q->shutdown_calls++;
  return q->shutdown_res;
}

static int test_v3_i2c_shutdown_quarantine(void)
{
  static const os_i2c_backend_ops k_ops =
  {
    .step_poll   = v3_i2c_step_poll,
    .is_bus_busy = v3_i2c_busy,
    .abort       = v3_i2c_abort,
    .shutdown    = v3_i2c_shutdown
  };
  static os_i2c_dev dev_store;
  v3_i2c_q_hw hw;
  os_i2c_family_config_t fcfg;
  os_device_desc desc;
  os_i2c_slave_config slv = { .addr = 0x50u };
  os_i2c h = OS_I2C_INVALID;

  os_i2c_family_reset();
  memset(&dev_store, 0, sizeof(dev_store));
  memset(&hw, 0, sizeof(hw));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&desc, 0, sizeof(desc));
  hw.base.ops = &k_ops;
  hw.shutdown_res = (os_result){ OS_BUSY, OS_DOMAIN_I2C, 0u, 0u };
  fcfg.speed_hz = 100000u;
  fcfg.max_sessions = 2u;
  fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg.dma.rx_mode = OS_TRANSPORT_POLL;

  desc.name = "v3_i2c_q";
  desc.family = OS_FAMILY_I2C;
  desc.state = OS_DEVICE_STATE_READY;
  desc.family_config = (uint8_t *)&fcfg;
  desc.runtime = (uint8_t *)&dev_store;

  TEST_CHECK(os_i2c_register_device(&desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_i2c_open_device(&desc, &slv, &h).code == OS_OK);
  TEST_CHECK(os_i2c_close(h, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(os_i2c_open_device(&desc, &slv, &h).code == OS_BUSY);
  TEST_CHECK(os_i2c_register_device(&desc, &hw.base).code == OS_BUSY);
  TEST_CHECK(hw.base.owner == &dev_store.bus);
  hw.shutdown_res = OS_RESULT_OK;
  os_i2c_family_reset();
  TEST_CHECK(hw.base.owner == NULL);
  TEST_CHECK(os_i2c_register_device(&desc, &hw.base).code == OS_OK);
  os_i2c_family_reset();
  TEST_CHECK(hw.base.owner == NULL);
  return 0;
}

int main(void)
{
  if (test_i2c_sessions_and_lifecycle() != 0)
    {
      return 1;
    }

  if (test_i2c_framing_and_eeprom_nostart() != 0)
    {
      return 1;
    }

  if (test_i2c_dma_tiers_bounce_reload_and_canaries() != 0)
    {
      return 1;
    }

  if (test_i2c_errors_auto_recover_and_no_replay() != 0)
    {
      return 1;
    }

  if (test_i2c_arbitration_abort_and_close_quiesce() != 0)
    {
      return 1;
    }

  if (test_i2c_dtb_boot_alias_and_path() != 0)
    {
      return 1;
    }

  if (test_i2c_concurrent_dual_close_no_lost_wakeup() != 0)
    {
      return 1;
    }

  if (test_i2c_unlimited_16_slaves_stress() != 0)
    {
      return 1;
    }

  if (test_i2c_first_open_slow_recover_reset_rollback_and_counters() != 0)
    {
      return 1;
    }

  if (test_i2c_cancel_no_recover_padding_poll_abort_and_domain_norm() != 0)
    {
      return 1;
    }

  if (test_v3_i2c_shutdown_quarantine() != 0)
    {
      return 1;
    }

  printf("typed_i2c_family: ALL TESTS PASSED\n");
  return 0;
}
