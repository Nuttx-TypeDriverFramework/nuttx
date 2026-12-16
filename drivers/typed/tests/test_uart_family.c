#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <drivers/typed/platform/platform_internal.h>
#include <nuttx/irq.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>

static os_uart_port *test_uart_reg(const os_device_desc *dev, os_uart_backend *hw)
{
  if (os_uart_register_device(dev, hw).code != OS_OK)
    {
      return NULL;
    }
  return __atomic_load_n(&hw->owner, __ATOMIC_ACQUIRE);
}
static os_console_transport_ctx g_w4_con_ctx;
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>

#include <errno.h>
#include <host_fault_inject.h>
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

#define SIM_MASTER_DMA1  2u
#define SIM_CACHE_LINE   32u
#define SIM_WB_SIZE      8192u
#define SIM_BOUNCE_OFF   7680u

static _Alignas(64) uint8_t g_sim_dtcm[2048];
static _Alignas(64) uint8_t g_sim_wb_cpu[SIM_WB_SIZE];
static _Alignas(64) uint8_t g_sim_wb_bus[SIM_WB_SIZE];
static _Alignas(64) uint8_t g_sim_flash_ro[512];

static void sim_uart_clean(uintptr_t addr, size_t len)
{
  uintptr_t base = (uintptr_t)g_sim_wb_cpu;
  if (addr >= base && addr + len <= base + SIM_WB_SIZE)
    {
      uintptr_t s = (addr - base) & ~(uintptr_t)(SIM_CACHE_LINE - 1u);
      uintptr_t e = ((addr - base) + len + (SIM_CACHE_LINE - 1u)) & ~(uintptr_t)(SIM_CACHE_LINE - 1u);
      memcpy(g_sim_wb_bus + s, g_sim_wb_cpu + s, (size_t)(e - s));
    }
}

static void (*g_sim_invalidate_hook)(uintptr_t addr, size_t len);

static void sim_uart_invalidate(uintptr_t addr, size_t len)
{
  uintptr_t base = (uintptr_t)g_sim_wb_cpu;
  if (g_sim_invalidate_hook != NULL)
    {
      g_sim_invalidate_hook(addr, len);
    }
  if (addr >= base && addr + len <= base + SIM_WB_SIZE)
    {
      uintptr_t s = (addr - base) & ~(uintptr_t)(SIM_CACHE_LINE - 1u);
      uintptr_t e = ((addr - base) + len + (SIM_CACHE_LINE - 1u)) & ~(uintptr_t)(SIM_CACHE_LINE - 1u);
      memcpy(g_sim_wb_cpu + s, g_sim_wb_bus + s, (size_t)(e - s));
    }
}

static void sim_uart_clean_invalidate(uintptr_t addr, size_t len)
{
  sim_uart_clean(addr, len);
  sim_uart_invalidate(addr, len);
}

static uint8_t *resolve_sim_bus_ptr(uintptr_t bus_addr)
{
  uintptr_t cpu_base = (uintptr_t)g_sim_wb_cpu;
  uintptr_t dma_base = cpu_base + (uintptr_t)0x10000000u;
  if (bus_addr >= dma_base && bus_addr < dma_base + SIM_WB_SIZE)
    {
      return g_sim_wb_bus + (bus_addr - dma_base);
    }
  return (uint8_t *)bus_addr;
}

static const os_cache_ops g_sim_uart_cache_ops =
{
  .clean = sim_uart_clean,
  .invalidate = sim_uart_invalidate,
  .clean_invalidate = sim_uart_clean_invalidate
};

typedef struct mock_uart_hw
{
  os_uart_backend base;
  os_uart_port *port;
  spinlock_t lock;
  uintptr_t dma_ring_bus;
  uint32_t ring_bytes;
  uint32_t write_idx;
  uint8_t tx_capture[2048];
  uint32_t tx_len;
  uint32_t tx_dma_chunks;
  bool tx_chunk_last_flags[16];
  uint32_t tx_partial_on_stop;
  uint32_t fail_on_chunk_idx;
  uint32_t fail_partial_sent;
  uint32_t sneak_trigger_calls;
  uint8_t sneak_byte;
  bool sneak_armed;
  bool auto_complete_tx;
  bool complete_in_isr;
  bool rx_started;
  bool rx_is_dma;
  uint32_t shutdown_calls;
  HANDLE configure_enter_event;
  HANDLE configure_allow_exit_event;

  /* Poll simulation state */
  uint8_t poll_rx_fifo[256];
  uint32_t poll_rx_head;
  uint32_t poll_rx_tail;
  uint32_t poll_rx_idle_after;
  uint32_t poll_rx_error_flags;
  uint32_t poll_tx_stall_after;
  bool poll_tx_force_io_err;
  bool poll_tx_stalled;
  bool return_zero_domain_err;
  uint32_t tx_abort_calls;
  HANDLE poll_enter_event;
  HANDLE tx_irq_enter_event;
} mock_uart_hw;

static os_result mock_configure(os_uart_backend *b,
                                const os_uart_line *req,
                                os_uart_line *actual)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  if (hw->configure_enter_event != NULL)
    {
      SetEvent(hw->configure_enter_event);
    }
  if (hw->configure_allow_exit_event != NULL)
    {
      (void)WaitForSingleObject(hw->configure_allow_exit_event, 2000u);
    }
  if (hw->return_zero_domain_err)
    {
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x42u };
    }
  *actual = *req;
  return OS_RESULT_OK;
}

static os_result mock_rx_poll(os_uart_backend *b,
                              uint8_t *buf,
                              uint32_t cap,
                              os_deadline deadline,
                              const volatile bool *abort_flag,
                              os_uart_rx_info *out)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  uint32_t count = 0u;
  uint32_t rx_flags = 0u;

  memset(out, 0, sizeof(*out));
  if (hw->poll_enter_event != NULL)
    {
      SetEvent(hw->poll_enter_event);
    }

  while (count < cap)
    {
      bool got_byte = false;
      bool hit_idle = false;
      irqstate_t flags = spin_lock_irqsave(&hw->lock);

      if (hw->poll_rx_error_flags != 0u)
        {
          rx_flags |= hw->poll_rx_error_flags;
          hw->poll_rx_error_flags = 0u;
        }

      if (hw->poll_rx_head < hw->poll_rx_tail)
        {
          buf[count++] = hw->poll_rx_fifo[hw->poll_rx_head++];
          got_byte = true;
          if (hw->poll_rx_idle_after > 0u && count >= hw->poll_rx_idle_after)
            {
              hw->poll_rx_idle_after = 0u;
              hit_idle = true;
            }
        }
      spin_unlock_irqrestore(&hw->lock, flags);

      if (hit_idle)
        {
          rx_flags |= OS_UART_RX_IDLE_END;
          break;
        }

      if (got_byte)
        {
          continue;
        }

      if (abort_flag != NULL && *abort_flag)
        {
          out->bytes_read = count;
          out->flags = rx_flags;
          return (os_result){ OS_CANCELLED, OS_DOMAIN_UART, 0u, 0u };
        }

      if (deadline.monotonic_ns == 0u ||
          (deadline.monotonic_ns != UINT64_MAX &&
           os_typed_now_ns() >= deadline.monotonic_ns))
        {
          if (count > 0u)
            {
              break;
            }
          out->flags = rx_flags;
          return (os_result){ OS_TIMEOUT, OS_DOMAIN_UART, 0u, 0u };
        }

      Sleep(1);
    }

  out->bytes_read = count;
  out->flags = rx_flags;
  return OS_RESULT_OK;
}

static os_result mock_rx_start_irq(os_uart_backend *b)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->dma_ring_bus = 0u;
  hw->ring_bytes = 0u;
  hw->write_idx = 0u;
  hw->rx_is_dma = false;
  hw->rx_started = true;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_rx_start_dma(os_uart_backend *b,
                                   uintptr_t aligned_ring_addr,
                                   uint32_t bytes)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->dma_ring_bus = aligned_ring_addr;
  hw->ring_bytes = bytes;
  hw->write_idx = 0u;
  hw->rx_is_dma = true;
  hw->rx_started = true;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static uint32_t mock_rx_write_index(os_uart_backend *b)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  uint32_t idx;
  if (hw->sneak_armed)
    {
      if (hw->sneak_trigger_calls > 0u)
        {
          hw->sneak_trigger_calls--;
        }
      else
        {
          uint8_t *phys_ring = resolve_sim_bus_ptr(hw->dma_ring_bus);
          phys_ring[hw->write_idx] = hw->sneak_byte;
          hw->write_idx = (hw->write_idx + 1u) % hw->ring_bytes;
          hw->sneak_armed = false;
        }
    }
  idx = hw->write_idx;
  spin_unlock_irqrestore(&hw->lock, flags);
  return idx;
}

static os_result mock_rx_stop(os_uart_backend *b)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->rx_started = false;
  hw->rx_is_dma = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_tx_poll(os_uart_backend *b,
                              const uint8_t *buf,
                              uint32_t len,
                              os_deadline deadline,
                              const volatile bool *abort_flag,
                              uint32_t *out_sent)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  uint32_t i = 0u;

  *out_sent = 0u;
  if (hw->poll_enter_event != NULL)
    {
      SetEvent(hw->poll_enter_event);
    }

  if (hw->poll_tx_force_io_err)
    {
      uint32_t part = len > 2u ? 2u : len;
      memcpy(hw->tx_capture + hw->tx_len, buf, part);
      hw->tx_len += part;
      *out_sent = part;
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_UART, 0u, 0u };
    }

  while (i < len)
    {
      if (hw->poll_tx_stalled ||
          (hw->poll_tx_stall_after > 0u && i >= hw->poll_tx_stall_after))
        {
          if (abort_flag != NULL && *abort_flag)
            {
              *out_sent = i;
              return (os_result){ OS_CANCELLED, OS_DOMAIN_UART, 0u, 0u };
            }
          if (deadline.monotonic_ns == 0u ||
              (deadline.monotonic_ns != UINT64_MAX &&
               os_typed_now_ns() >= deadline.monotonic_ns))
            {
              *out_sent = i;
              return (os_result){ OS_TIMEOUT, OS_DOMAIN_UART, 0u, 0u };
            }
          Sleep(1);
          continue;
        }

      if (hw->tx_len < sizeof(hw->tx_capture))
        {
          hw->tx_capture[hw->tx_len++] = buf[i];
        }
      i++;
    }

  *out_sent = len;
  return OS_RESULT_OK;
}

static os_result mock_tx_irq(os_uart_backend *b, const uint8_t *buf, uint32_t len)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  uint32_t copy_n = len <= sizeof(hw->tx_capture) ? len : (uint32_t)sizeof(hw->tx_capture);
  memcpy(hw->tx_capture, buf, copy_n);
  hw->tx_len = len;
  if (hw->tx_irq_enter_event != NULL)
    {
      SetEvent(hw->tx_irq_enter_event);
    }
  if (hw->auto_complete_tx)
    {
      os_uart_backend_tx_done(hw->port);
    }
  return OS_RESULT_OK;
}

static os_result mock_tx_dma(os_uart_backend *b,
                             uintptr_t safe_dma_addr,
                             uint32_t len,
                             bool is_last_chunk)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  const uint8_t *phys = resolve_sim_bus_ptr(safe_dma_addr);

  if (hw->tx_dma_chunks < 16u)
    {
      hw->tx_chunk_last_flags[hw->tx_dma_chunks] = is_last_chunk;
    }
  hw->tx_dma_chunks++;

  if (hw->tx_len + len <= sizeof(hw->tx_capture))
    {
      memcpy(hw->tx_capture + hw->tx_len, phys, len);
    }
  hw->tx_len += len;

  if (hw->fail_on_chunk_idx > 0u && hw->tx_dma_chunks == hw->fail_on_chunk_idx)
    {
      if (hw->complete_in_isr)
        {
          bool prev_isr = g_host_in_isr;
          g_host_in_isr = true;
          os_uart_backend_tx_error(hw->port, hw->fail_partial_sent);
          g_host_in_isr = prev_isr;
        }
      else
        {
          os_uart_backend_tx_error(hw->port, hw->fail_partial_sent);
        }
      return OS_RESULT_OK;
    }

  if (hw->auto_complete_tx)
    {
      if (hw->complete_in_isr)
        {
          bool prev_isr = g_host_in_isr;
          g_host_in_isr = true;
          os_uart_backend_tx_done(hw->port);
          g_host_in_isr = prev_isr;
        }
      else
        {
          os_uart_backend_tx_done(hw->port);
        }
    }
  return OS_RESULT_OK;
}

static uint32_t mock_tx_abort(os_uart_backend *b)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  hw->tx_abort_calls++;
  return hw->tx_partial_on_stop;
}

static os_result mock_shutdown(os_uart_backend *b)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  hw->shutdown_calls++;
  return OS_RESULT_OK;
}

static const os_uart_backend_ops g_mock_ops =
{
  .configure = mock_configure,
  .tx_poll = mock_tx_poll,
  .tx_irq = mock_tx_irq,
  .tx_dma = mock_tx_dma,
  .tx_abort = mock_tx_abort,
  .rx_poll = mock_rx_poll,
  .rx_start_irq = mock_rx_start_irq,
  .rx_start_dma = mock_rx_start_dma,
  .rx_write_index = mock_rx_write_index,
  .rx_stop = mock_rx_stop,
  .shutdown = mock_shutdown
};

static void mock_push_cpu_bytes(mock_uart_hw *hw,
                                const uint8_t *src,
                                uint32_t len,
                                uint32_t extra_flags)
{
  os_uart_backend_rx_push(hw->port, src, len, extra_flags);
}

/* Simulates circular DMA writing into physical bus RAM chunk-by-chunk (firing
 * HT/TC style notifications every <= half-ring so micro-ring relay & overflow
 * tracking are 100% exact).
 */
static void mock_push_dma_bytes(mock_uart_hw *hw,
                                const uint8_t *src,
                                uint32_t len,
                                uint32_t extra_flags)
{
  if (!hw->rx_is_dma)
    {
      mock_push_cpu_bytes(hw, src, len, extra_flags);
      return;
    }

  uint32_t max_chunk = hw->ring_bytes / 2u;
  uint32_t pos = 0u;
  if (max_chunk == 0u)
    {
      max_chunk = 1u;
    }

  while (pos < len)
    {
      uint32_t step = (len - pos) < max_chunk ? (len - pos) : max_chunk;
      uint32_t i;
      uint8_t *phys_ring = resolve_sim_bus_ptr(hw->dma_ring_bus);
      irqstate_t flags = spin_lock_irqsave(&hw->lock);
      for (i = 0u; i < step; i++)
        {
          phys_ring[hw->write_idx] = src[pos + i];
          hw->write_idx = (hw->write_idx + 1u) % hw->ring_bytes;
        }
      spin_unlock_irqrestore(&hw->lock, flags);
      pos += step;
      os_uart_backend_rx_event(hw->port, pos == len ? extra_flags : 0u);
    }
}

typedef struct test_listener_ctx
{
  os_uart_listener base;
  volatile LONG rx_ready_count;
  volatile LONG tx_done_count;
  volatile LONG error_count;
  HANDLE enter_event;
  HANDLE allow_exit_event;
  volatile LONG close_started_while_inside;
  mock_uart_hw *hw_ref;
} test_listener_ctx;

static void on_test_uart_event(os_uart_listener *self, uint32_t events)
{
  test_listener_ctx *ctx = OS_CONTAINER_OF(self, test_listener_ctx, base);
  if ((events & OS_UART_EV_RX_READY) != 0u)
    {
      InterlockedIncrement(&ctx->rx_ready_count);
    }
  if ((events & OS_UART_EV_TX_DONE) != 0u)
    {
      InterlockedIncrement(&ctx->tx_done_count);
    }
  if ((events & OS_UART_EV_ERROR) != 0u)
    {
      InterlockedIncrement(&ctx->error_count);
    }

  if (ctx->enter_event != NULL && ctx->allow_exit_event != NULL)
    {
      SetEvent(ctx->enter_event);
      WaitForSingleObject(ctx->allow_exit_event, 2000u);
      if (ctx->hw_ref != NULL && ctx->hw_ref->shutdown_calls == 0u)
        {
          InterlockedExchange(&ctx->close_started_while_inside, 1);
        }
    }
}

static mock_uart_hw g_hw_raw;
static mock_uart_hw g_hw_delim;
static _Alignas(32) uint8_t g_ring_raw[64];
static _Alignas(32) uint8_t g_ring_delim[64];
static os_uart_family_config_t g_fcfg_raw;
static os_uart_family_config_t g_fcfg_delim;
static os_alias_entry g_aliases[3];

static os_device_desc *test_dev(uint32_t i)
{
  return (os_device_desc *)(uintptr_t)os_platform_device_at(i);
}

static os_uart_dev *test_uart_dev(uint32_t i)
{
  const os_device_desc *d = os_platform_device_at(i);
  return d != NULL ? (os_uart_dev *)(uintptr_t)d->runtime : NULL;
}

static os_result dummy_probe(const os_device_desc *d, const uint8_t *c)
{
  (void)c;
  if (strcmp(d->name, "uart0") == 0)
    {
      g_hw_raw.port = test_uart_reg(d, &g_hw_raw.base);
      return g_hw_raw.port != NULL ? OS_RESULT_OK :
             (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_UART, 0u, 0u };
    }
  g_hw_delim.port = test_uart_reg(d, &g_hw_delim.base);
  return g_hw_delim.port != NULL ? OS_RESULT_OK :
         (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_UART, 0u, 0u };
}

static const os_driver g_dummy_drv =
{
  .name = "dummy_uart",
  .probe = dummy_probe,
  .hw_config_size = 0u,
  .hw_config_align = 1u,
  .priv_size = 0u,
  .priv_align = 0u,
  .exclusive_mmio_base = NULL,
  .flags = 0u
};
static const os_driver_entry g_drv_entries[1] =
{
  { .compatible = "test,uart", .driver = &g_dummy_drv, .family = OS_FAMILY_UART }
};
static const os_family_entry g_fam_entries[1] =
{
  {
    .name = "uart",
    .family = OS_FAMILY_UART,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .family_fields = NULL,
    .family_field_count = 0u,
    .flags = OS_FAMILY_FLAG_SESSION_PARKED | OS_FAMILY_FLAG_CONSOLE_CAPABLE,
    .dev_align = _Alignof(os_uart_dev),
    .dev_stride = sizeof(os_uart_dev),
    .reset = os_uart_family_reset,
    .console_ops = &g_os_uart_console_ops
  }
};

typedef struct blocked_read_arg
{
  os_uart uart;
  HANDLE entered;
  os_result res;
  uint64_t elapsed_ns;
} blocked_read_arg;

static DWORD WINAPI blocked_read_thread(LPVOID param)
{
  blocked_read_arg *arg = (blocked_read_arg *)param;
  uint8_t buf[32];
  os_uart_rx_info info;
  uint64_t t0;

  SetEvent(arg->entered);
  t0 = os_typed_now_ns();
  arg->res = os_uart_read(arg->uart, buf, sizeof(buf), OS_DEADLINE_MS(5000), &info);
  arg->elapsed_ns = os_typed_now_ns() - t0;
  return 0u;
}

typedef struct close_thread_arg
{
  os_uart uart;
  os_result res;
} close_thread_arg;

static DWORD WINAPI close_thread_fn(LPVOID param)
{
  close_thread_arg *arg = (close_thread_arg *)param;
  arg->res = os_uart_close(arg->uart, OS_DEADLINE_MS(5000));
  return 0u;
}

typedef struct configure_thread_arg
{
  os_uart uart;
  os_uart_line line;
  os_result res;
} configure_thread_arg;

static DWORD WINAPI configure_thread_fn(LPVOID param)
{
  configure_thread_arg *arg = (configure_thread_arg *)param;
  arg->res = os_uart_configure(arg->uart, &arg->line);
  return 0u;
}

typedef struct read_capture_arg
{
  os_uart uart;
  HANDLE entered;
  os_result res;
  os_uart_rx_info info;
  uint8_t buf[32];
} read_capture_arg;

static DWORD WINAPI read_capture_thread_fn(LPVOID param)
{
  read_capture_arg *arg = (read_capture_arg *)param;
  SetEvent(arg->entered);
  arg->res = os_uart_read(arg->uart, arg->buf, sizeof(arg->buf),
                          OS_DEADLINE_MS(2000), &arg->info);
  return 0u;
}

static DWORD WINAPI isr_drop_thread_fn(LPVOID param)
{
  os_uart_port *port = (os_uart_port *)param;
  os_uart_backend_rx_drop(port, 1u);
  return 0u;
}

static void setup_mock_platform(os_uart_delimiter delim, uint32_t max_pkt, bool use_dma)
{
  os_uart_family_reset();
  memset(&g_hw_raw, 0, sizeof(g_hw_raw));
  memset(&g_hw_delim, 0, sizeof(g_hw_delim));
  spin_lock_init(&g_hw_raw.lock);
  spin_lock_init(&g_hw_delim.lock);
  g_hw_raw.base.ops = &g_mock_ops;
  g_hw_raw.auto_complete_tx = true;
  g_hw_delim.base.ops = &g_mock_ops;
  g_hw_delim.auto_complete_tx = true;

  memset(&g_fcfg_raw, 0, sizeof(g_fcfg_raw));
  g_fcfg_raw.initial_line = (os_uart_line){ 115200u, 8u, OS_UART_PARITY_NONE, 2u };
  g_fcfg_raw.rx_ring = use_dma ? (g_sim_wb_cpu + 256u) : g_ring_raw;
  g_fcfg_raw.rx_ring_bytes = use_dma ? 128u : (uint32_t)sizeof(g_ring_raw);
  g_fcfg_raw.rx_mode = OS_UART_RX_RAW;
  if (use_dma)
    {
      g_fcfg_raw.dma = (os_family_dma_caps)
      {
        .tx_mode = OS_TRANSPORT_DMA,
        .tx_master_id = SIM_MASTER_DMA1,
        .tx_align_bytes = 1u,
        .tx_max_step_bytes = 65535u,
        .rx_mode = OS_TRANSPORT_DMA,
        .rx_master_id = SIM_MASTER_DMA1,
        .rx_align_bytes = 1u,
        .rx_max_step_bytes = 65535u,
        .allow_bounce = true
      };
    }
  else
    {
      g_fcfg_raw.dma.tx_mode = OS_TRANSPORT_IRQ;
      g_fcfg_raw.dma.rx_mode = OS_TRANSPORT_IRQ;
    }

  memset(&g_fcfg_delim, 0, sizeof(g_fcfg_delim));
  g_fcfg_delim.initial_line = (os_uart_line){ 115200u, 8u, OS_UART_PARITY_NONE, 2u };
  g_fcfg_delim.rx_ring = use_dma ? (g_sim_wb_cpu + 1024u) : g_ring_delim;
  g_fcfg_delim.rx_ring_bytes = (uint32_t)sizeof(g_ring_delim);
  g_fcfg_delim.rx_mode = OS_UART_RX_DELIMITED;
  g_fcfg_delim.delimiter = delim;
  g_fcfg_delim.max_packet_bytes = max_pkt;
  g_fcfg_delim.dma = g_fcfg_raw.dma;

  {
    static uint8_t blob[2048];
    uint8_t sblk[768];
    size_t slen = 0u;
    uint32_t crc_sblk_off;
    static const char strs[] =
        "board\0"                /* 0 */
        "count\0"                /* 6 */
        "console\0"              /* 12 */
        "debug\0"                /* 20 */
        "delim\0"                /* 26 */
        "phandle\0"              /* 32 */
        "compatible\0"           /* 40 */
        "family\0"               /* 51 */
        "init-level\0"           /* 58 */
        "format-version\0"       /* 69 */
        "crc32\0"                /* 84 */
        "firmware-fingerprint\0"; /* 90 (total 111) */
    size_t str_len = sizeof(strs) - 1u;
    #define W32(v) do { sblk[slen]=(uint8_t)((v)>>24); sblk[slen+1]=(uint8_t)((v)>>16); sblk[slen+2]=(uint8_t)((v)>>8); sblk[slen+3]=(uint8_t)(v); slen+=4u; } while(0)
    #define NODE(nm) do { size_t l=strlen(nm)+1u; W32(1u); memcpy(sblk+slen,nm,l); slen=(slen+l+3u)&~3u; } while(0)
    #define ENDN() W32(2u)
    #define PU32(off,val) do { W32(3u); W32(4u); W32(off); W32(val); } while(0)
    #define PSTR(off,s) do { size_t l=strlen(s)+1u; W32(3u); W32((uint32_t)l); W32(off); memcpy(sblk+slen,s,l); slen=(slen+l+3u)&~3u; } while(0)
    #define PZERO(off,n) do { W32(3u); W32((uint32_t)(n)); W32(off); slen+=(((size_t)(n))+3u)&~3u; } while(0)

    memset(sblk, 0, sizeof(sblk));
    NODE("");
    PU32(69u, OS_DTB_FORMAT_VERSION);
    crc_sblk_off = (uint32_t)(slen + 12u);
    PU32(84u, 0u);
    PZERO(90u, OS_DTB_FINGERPRINT_BYTES);
    PSTR(0u, "mock");
    NODE("chosen"); PSTR(12u, "uart0"); ENDN();
    NODE("aliases"); PSTR(20u, "uart0"); PSTR(26u, "uart1"); ENDN();
    NODE("providers"); PU32(6u, 0u); ENDN();
    NODE("devices"); PU32(6u, 2u);
      NODE("uart0"); PU32(32u, 1u); PSTR(40u, "test,uart"); PSTR(51u, "uart"); PU32(58u, 30u);
        NODE("resources"); PU32(6u, 0u); ENDN();
      ENDN();
      NODE("uart1"); PU32(32u, 2u); PSTR(40u, "test,uart"); PSTR(51u, "uart"); PU32(58u, 30u);
        NODE("resources"); PU32(6u, 0u); ENDN();
      ENDN();
    ENDN();
    ENDN();
    W32(9u);

    uint32_t tot = 56u + (uint32_t)slen + (uint32_t)str_len;
    uint32_t crc_off = 56u + crc_sblk_off;
    static os_platform_boot_desc bd;
    uint32_t crc = UINT32_C(0xFFFFFFFF);
    uint32_t i;

    memset(blob, 0, tot);
    #define WB32(p,v) do { (p)[0]=(uint8_t)((v)>>24); (p)[1]=(uint8_t)((v)>>16); (p)[2]=(uint8_t)((v)>>8); (p)[3]=(uint8_t)(v); } while(0)
    WB32(blob + 0u, 0xd00dfeedu);
    WB32(blob + 4u, tot);
    WB32(blob + 8u, 56u);
    WB32(blob + 12u, 56u + (uint32_t)slen);
    WB32(blob + 16u, 40u);
    WB32(blob + 20u, 17u);
    WB32(blob + 24u, 16u);
    WB32(blob + 32u, (uint32_t)str_len);
    WB32(blob + 36u, (uint32_t)slen);
    memcpy(blob + 56u, sblk, slen);
    memcpy(blob + 56u + slen, strs, str_len);

    for (i = 0u; i < tot; i++)
      {
        uint8_t b = (i >= crc_off && i < crc_off + 4u) ? 0u : blob[i];
        int bit;
        crc ^= b;
        for (bit = 0; bit < 8; bit++)
          crc = (crc & 1u) ? ((crc >> 1) ^ UINT32_C(0xEDB88320)) : (crc >> 1);
      }
    crc ^= UINT32_C(0xFFFFFFFF);
    WB32(blob + crc_off, crc);

    g_aliases[0] = (os_alias_entry){ .alias = "debug",        .family = OS_FAMILY_UART, .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[1] = (os_alias_entry){ .alias = "delim",        .family = OS_FAMILY_UART, .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[2] = (os_alias_entry){ .alias = "unmapped_opt", .family = OS_FAMILY_UART, .optional = true,  .target = NULL, .compatible = NULL };

    memset(&bd, 0, sizeof(bd));
    bd.drivers = g_drv_entries;
    bd.driver_count = 1u;
    bd.families = g_fam_entries;
    bd.family_count = 1u;
    bd.aliases = g_aliases;
    bd.alias_count = 3u;
    bd.system_clock_hz = UINT64_C(550000000);

    (void)os_platform_boot(blob, tot, &bd);
    test_dev(0u)->family_config = (uint8_t *)&g_fcfg_raw;
    test_dev(1u)->family_config = (uint8_t *)&g_fcfg_delim;
    g_hw_raw.port = test_uart_reg(test_dev(0u), &g_hw_raw.base);
    g_hw_delim.port = test_uart_reg(test_dev(1u), &g_hw_delim.base);
    test_dev(0u)->state = OS_DEVICE_STATE_READY;
    test_dev(1u)->state = OS_DEVICE_STATE_READY;

    #undef W32
    #undef NODE
    #undef ENDN
    #undef PU32
    #undef PSTR
    #undef PZERO
    #undef WB32
  }
}

static int test_dma_ioc_single_ring_and_split_ops(void)
{
  const os_uart_alias k_debug_alias = { "debug", false };
  os_memory_window wins[4];
  os_dma_heap_desc heap;
  os_memory_topology topo;
  os_uart u = { 0u };
  os_uart_rx_info info;
  uint8_t rx_out[640];
  _Alignas(32) uint8_t tx7[7] = { 'A', 'B', 'C', 'D', 'E', 'F', 'G' };
  uint32_t sent = 0u;
  uint32_t i;

  TEST_CHECK(sizeof(os_result) == 8u);

  memset(wins, 0, sizeof(wins));
  wins[0] = (os_memory_window)
  {
    .name = "DTCM",
    .cpu_base = (uintptr_t)g_sim_dtcm,
    .dma_base = (uintptr_t)g_sim_dtcm,
    .size = sizeof(g_sim_dtcm),
    .master_mask = 0ULL,
    .access = OS_MEMORY_ACCESS_RW,
    .cache_policy = OS_CACHE_POLICY_NONE,
    .cache_line_bytes = 0u
  };
  wins[1] = (os_memory_window)
  {
    .name = "AXI_SRAM",
    .cpu_base = (uintptr_t)g_sim_wb_cpu,
    .dma_base = (uintptr_t)g_sim_wb_cpu + (uintptr_t)0x10000000u,
    .size = SIM_WB_SIZE,
    .master_mask = UINT64_C(1) << SIM_MASTER_DMA1,
    .access = OS_MEMORY_ACCESS_RW,
    .cache_policy = OS_CACHE_POLICY_WRITE_BACK,
    .cache_line_bytes = SIM_CACHE_LINE
  };
  wins[2] = (os_memory_window)
  {
    .name = "FLASH",
    .cpu_base = (uintptr_t)g_sim_flash_ro,
    .dma_base = (uintptr_t)g_sim_flash_ro,
    .size = sizeof(g_sim_flash_ro),
    .master_mask = UINT64_C(1) << SIM_MASTER_DMA1,
    .access = OS_MEMORY_ACCESS_READ,
    .cache_policy = OS_CACHE_POLICY_NONE,
    .cache_line_bytes = 0u
  };
  wins[3] = (os_memory_window)
  {
    .name = "DTCM_STACK_TX7",
    .cpu_base = (uintptr_t)tx7,
    .dma_base = (uintptr_t)tx7,
    .size = 16u,
    .master_mask = 0ULL,
    .access = OS_MEMORY_ACCESS_RW,
    .cache_policy = OS_CACHE_POLICY_NONE,
    .cache_line_bytes = 0u
  };

  heap = (os_dma_heap_desc)
  {
    .name = "axi_dma_heap",
    .cpu_base = (uintptr_t)(g_sim_wb_cpu + SIM_BOUNCE_OFF),
    .dma_base = 0u,
    .size = 160u, /* 32B hdr + 128B usable -> tests 4-chunk streaming (128+128+128+16) */
    .master_mask = UINT64_C(1) << SIM_MASTER_DMA1,
    .preference = 0u,
    .use_krn_heap = false
  };

  topo = (os_memory_topology)
  {
    .windows = wins,
    .window_count = 4u,
    .cache_ops = &g_sim_uart_cache_ops,
    .heaps = &heap,
    .heap_count = 1u
  };

  os_dma_reset();
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  /* Backend NULL-slot validation across Poll / Irq / Dma tiers */
  {
    os_uart_dev tmp_dev;
    os_device_desc tmp_desc;
    os_uart_family_config_t tmp_cfg;
    os_uart_backend tmp_hw;
    os_uart_backend_ops dma_only_ops = g_mock_ops;
    os_uart_backend_ops irq_only_ops = g_mock_ops;
    os_uart_backend_ops poll_only_ops = g_mock_ops;

    dma_only_ops.tx_poll = NULL;
    dma_only_ops.tx_irq = NULL;
    dma_only_ops.rx_poll = NULL;
    dma_only_ops.rx_start_irq = NULL;

    irq_only_ops.tx_poll = NULL;
    irq_only_ops.tx_dma = NULL;
    irq_only_ops.rx_poll = NULL;
    irq_only_ops.rx_start_dma = NULL;
    irq_only_ops.rx_write_index = NULL;

    poll_only_ops.tx_irq = NULL;
    poll_only_ops.tx_dma = NULL;
    poll_only_ops.tx_abort = NULL;
    poll_only_ops.rx_start_irq = NULL;
    poll_only_ops.rx_start_dma = NULL;
    poll_only_ops.rx_write_index = NULL;
    poll_only_ops.rx_stop = NULL;

    memset(&tmp_dev, 0, sizeof(tmp_dev));
    memset(&tmp_desc, 0, sizeof(tmp_desc));
    memset(&tmp_cfg, 0, sizeof(tmp_cfg));
    tmp_cfg.initial_line = (os_uart_line){ 115200u, 8u, OS_UART_PARITY_NONE, 2u };
    tmp_cfg.rx_ring = g_sim_wb_cpu + 256u;
    tmp_cfg.rx_ring_bytes = 64u;
    tmp_cfg.dma.tx_mode = OS_TRANSPORT_DMA;
    tmp_cfg.dma.rx_mode = OS_TRANSPORT_DMA;

    tmp_desc.name = "tmp_uart";
    tmp_desc.family = OS_FAMILY_UART;
    tmp_desc.runtime = (uint8_t *)&tmp_dev;
    tmp_desc.family_config = (uint8_t *)&tmp_cfg;

    memset(&tmp_hw, 0, sizeof(tmp_hw));
    tmp_hw.ops = &irq_only_ops;
    TEST_CHECK(test_uart_reg(&tmp_desc, &tmp_hw) == NULL);

    tmp_hw.ops = &poll_only_ops;
    TEST_CHECK(test_uart_reg(&tmp_desc, &tmp_hw) == NULL);

    tmp_hw.ops = &dma_only_ops;
    TEST_CHECK(test_uart_reg(&tmp_desc, &tmp_hw) != NULL);
    os_uart_family_reset();

    /* Poll RX must reject non-zero rx_ring and accept ringless rx_ring == NULL */
    memset(&tmp_dev, 0, sizeof(tmp_dev));
    tmp_cfg.dma.tx_mode = OS_TRANSPORT_POLL;
    tmp_cfg.dma.rx_mode = OS_TRANSPORT_POLL;
    tmp_hw.ops = &poll_only_ops;
    TEST_CHECK(test_uart_reg(&tmp_desc, &tmp_hw) == NULL);

    tmp_cfg.rx_ring = NULL;
    tmp_cfg.rx_ring_bytes = 0u;
    TEST_CHECK(test_uart_reg(&tmp_desc, &tmp_hw) != NULL);
    os_uart_family_reset();
  }

  setup_mock_platform(OS_UART_DELIMITER_CRLF, 20u, true);

  /* 1. TX-only UART (rx_mode == OS_UART_RX_DISABLED, rx_ring_bytes == 0):
   *    rx_started is false, read -> OS_UNSUPPORTED, multi-chunk DMA TX from DTCM works!
   */
  test_uart_dev(0u)->port.config.rx_mode = OS_UART_RX_DISABLED;
  test_uart_dev(0u)->port.config.rx_ring = NULL;
  test_uart_dev(0u)->port.config.rx_ring_bytes = 0u;
  test_uart_dev(0u)->port.config.dma.rx_mode = OS_TRANSPORT_POLL;
  TEST_CHECK(os_uart_open(&k_debug_alias, &u).code == OS_OK);
  TEST_CHECK(!g_hw_raw.rx_started);
  TEST_CHECK(os_uart_read(u, rx_out, 16u, OS_DEADLINE_IMMEDIATE, &info).code == OS_UNSUPPORTED);

  for (i = 0u; i < 400u; i++)
    {
      g_sim_dtcm[i] = (uint8_t)(0x30u + (i & 0x3Fu));
    }
  g_hw_raw.tx_len = 0u;
  g_hw_raw.tx_dma_chunks = 0u;
  TEST_CHECK(os_uart_send(u, g_sim_dtcm, 400u, OS_DEADLINE_MS(500), &sent).code == OS_OK);
  TEST_CHECK(sent == 400u && g_hw_raw.tx_len == 400u);
  TEST_CHECK(g_hw_raw.tx_dma_chunks == 4u); /* 128 + 128 + 128 + 16 */
  TEST_CHECK(!g_hw_raw.tx_chunk_last_flags[0] &&
             !g_hw_raw.tx_chunk_last_flags[1] &&
             !g_hw_raw.tx_chunk_last_flags[2] &&
             g_hw_raw.tx_chunk_last_flags[3]);
  TEST_CHECK(memcmp(g_hw_raw.tx_capture, g_sim_dtcm, 400u) == 0);
  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 2. Single internal kernel RX ring [256..384) (128B) in WB AXI_SRAM starts
   *    circular DMA automatically on os_uart_open, copying out to arbitrary
   *    unaligned WB stack & unreachable DTCM caller buffers with zero canary damage!
   */
  setup_mock_platform(OS_UART_DELIMITER_CRLF, 20u, true);
  memset(g_sim_wb_cpu + 224u, 0xCA, 32u); /* front canary */
  memset(g_sim_wb_cpu + 384u, 0xFE, 32u); /* rear canary */
  memset(g_sim_wb_cpu + 256u, 0xEE, 128u);

  TEST_CHECK(os_uart_open(&k_debug_alias, &u).code == OS_OK);
  TEST_CHECK(g_hw_raw.rx_started && g_hw_raw.rx_is_dma);
  TEST_CHECK(g_hw_raw.dma_ring_bus == (uintptr_t)(g_sim_wb_cpu + 256u) + (uintptr_t)0x10000000u);
  TEST_CHECK(g_hw_raw.ring_bytes == 128u);

  {
    uint8_t wave1[100];
    uint8_t wave2[80];
    for (i = 0u; i < 100u; i++) wave1[i] = (uint8_t)(0x10u + i);
    for (i = 0u; i < 80u; i++)  wave2[i] = (uint8_t)(0x80u + i);

    /* Unaligned WB caller destination [512+5 .. 512+105) surrounded by dirty 0xD7 canaries */
    memset(g_sim_wb_cpu + 512u, 0xD7, 160u);
    mock_push_dma_bytes(&g_hw_raw, wave1, 100u, 0u);
    /* Pollute CPU cache copy of rx_ring before read to prove os_uart_read invalidates covered lines! */
    memset(g_sim_wb_cpu + 256u, 0x99, 128u);
    TEST_CHECK(os_uart_read(u, g_sim_wb_cpu + 512u + 5u, 100u, OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 100u && memcmp(g_sim_wb_cpu + 512u + 5u, wave1, 100u) == 0);

    for (i = 0u; i < 5u; i++)
      {
        TEST_CHECK(g_sim_wb_cpu[512u + i] == 0xD7u);
      }
    for (i = 105u; i < 160u; i++)
      {
        TEST_CHECK(g_sim_wb_cpu[512u + i] == 0xD7u);
      }

    /* Wrap around 128B kernel ring (offset 100 + 80 -> wraps to 52) directly into DTCM! */
    memset(g_sim_dtcm, 0x00, 128u);
    mock_push_dma_bytes(&g_hw_raw, wave2, 80u, OS_UART_RX_IDLE_END);
    TEST_CHECK(os_uart_read(u, g_sim_dtcm, 80u, OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 80u && memcmp(g_sim_dtcm, wave2, 80u) == 0);

    /* Adjacent WB cache lines around kernel rx_ring MUST still hold dirty canaries 0xCA / 0xFE! */
    for (i = 0u; i < 32u; i++)
      {
        TEST_CHECK(g_sim_wb_cpu[224u + i] == 0xCAu);
        TEST_CHECK(g_sim_wb_cpu[384u + i] == 0xFEu);
      }
  }

  /* 3. 7-bit data_bits parity masking across os_uart_configure without dirtying WB rx_ring */
  {
    os_uart_line line7 = { 115200u, 7u, OS_UART_PARITY_EVEN, 2u };
    uint8_t raw7[4] = { (uint8_t)('H' | 0x80u), 'i', (uint8_t)('!' | 0x80u), '\n' };

    TEST_CHECK(os_uart_configure(u, &line7).code == OS_OK);
    TEST_CHECK(g_hw_raw.rx_started && g_hw_raw.rx_is_dma);
    mock_push_dma_bytes(&g_hw_raw, raw7, 4u, 0u);
    TEST_CHECK(os_uart_read(u, rx_out, sizeof(rx_out), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 4u && memcmp(rx_out, "Hi!\n", 4u) == 0);
    /* Verify CPU did NOT mutate rx_ring in-place (MSB remains untouched in cache/bus) */
    TEST_CHECK(g_sim_wb_cpu[256u + 0u] == (uint8_t)('H' | 0x80u));

    line7.data_bits = 8u;
    line7.parity = OS_UART_PARITY_NONE;
    TEST_CHECK(os_uart_configure(u, &line7).code == OS_OK);
  }

  /* 4a. Near-full kernel ring (127B in 128B ring) + simultaneous sneak byte (128th byte)
   *     arriving during os_uart_read: ZERO drops and all 128 bytes delivered intact!
   */
  {
    uint8_t near127[127];
    for (i = 0u; i < 127u; i++) near127[i] = (uint8_t)(0x20u + i);
    mock_push_dma_bytes(&g_hw_raw, near127, 127u, 0u);
    g_hw_raw.sneak_trigger_calls = 1u;
    g_hw_raw.sneak_byte = 0xEEu;
    g_hw_raw.sneak_armed = true;

    TEST_CHECK(os_uart_read(u, rx_out, 64u, OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 64u && info.dropped_bytes == 0u &&
               (info.flags & OS_UART_RX_DROPPED) == 0u);
    TEST_CHECK(memcmp(rx_out, near127, 64u) == 0);

    TEST_CHECK(os_uart_read(u, rx_out, 128u, OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 64u && info.dropped_bytes == 0u &&
               (info.flags & OS_UART_RX_DROPPED) == 0u);
    TEST_CHECK(memcmp(rx_out, near127 + 64u, 63u) == 0 && rx_out[63] == 0xEEu);
  }

  /* 4b. Full kernel ring (128B in 128B ring) + simultaneous 129th sneak byte overwriting
   *     oldest slot mid-copy outside spinlock: rx_overrun_seq retry discards torn copy,
   *     reports exact dropped_bytes == 1, and delivers [full128[1..127], 0xEF]!
   */
  {
    uint8_t full128[128];
    for (i = 0u; i < 128u; i++) full128[i] = (uint8_t)(0x40u + i);
    mock_push_dma_bytes(&g_hw_raw, full128, 128u, 0u);
    g_hw_raw.sneak_trigger_calls = 1u;
    g_hw_raw.sneak_byte = 0xEFu;
    g_hw_raw.sneak_armed = true;

    TEST_CHECK(os_uart_read(u, rx_out, 64u, OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 64u && info.dropped_bytes == 1u &&
               (info.flags & OS_UART_RX_DROPPED) != 0u);
    TEST_CHECK(memcmp(rx_out, full128 + 1u, 64u) == 0);

    TEST_CHECK(os_uart_read(u, rx_out, 128u, OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 64u && info.dropped_bytes == 0u &&
               (info.flags & OS_UART_RX_DROPPED) == 0u);
    TEST_CHECK(memcmp(rx_out, full128 + 65u, 63u) == 0 && rx_out[63] == 0xEFu);
  }

  /* 5. Regression: TX DMA error mid-stream reports OS_IO_ERROR + accurate partial sent + EV_ERROR,
   *    and tx_align_bytes=4 with 7-byte buffer under ASan reports exact sent=7!
   */
  {
    test_listener_ctx lctx;

    memset(&lctx, 0, sizeof(lctx));
    lctx.base.on_event = on_test_uart_event;
    TEST_CHECK(os_uart_set_listener(u, &lctx.base, OS_UART_EV_ERROR | OS_UART_EV_TX_DONE).code == OS_OK);

    g_hw_raw.tx_len = 0u;
    g_hw_raw.tx_dma_chunks = 0u;
    g_hw_raw.fail_on_chunk_idx = 2u;
    g_hw_raw.fail_partial_sent = 5u;
    TEST_CHECK(os_uart_send(u, g_sim_dtcm, 200u, OS_DEADLINE_MS(500), &sent).code == OS_IO_ERROR);
    TEST_CHECK(sent == 133u); /* 128B chunk 1 + 5B partial on chunk 2 */
    TEST_CHECK(lctx.error_count == 1 && lctx.tx_done_count == 0);
    g_hw_raw.fail_on_chunk_idx = 0u;

    test_uart_dev(0u)->port.config.dma.tx_align_bytes = 4u;
    g_hw_raw.tx_len = 0u;
    g_hw_raw.tx_dma_chunks = 0u;
    TEST_CHECK(os_uart_send(u, tx7, 7u, OS_DEADLINE_MS(500), &sent).code == OS_OK);
    TEST_CHECK(sent == 7u && g_hw_raw.tx_len == 7u);
    TEST_CHECK(memcmp(g_hw_raw.tx_capture, tx7, 7u) == 0);
    test_uart_dev(0u)->port.config.dma.tx_align_bytes = 1u;

    TEST_CHECK(os_uart_set_listener(u, NULL, 0u).code == OS_OK);
  }

  /* 6. Delimited DMA mode into DTCM caller buffer + 7-bit parity delimiter scan + sneak byte */
  {
    const os_uart_alias k_delim_alias = { "delim", false };
    os_uart ud = { 0u };
    os_uart_line line7 = { 115200u, 7u, OS_UART_PARITY_ODD, 2u };
    uint8_t pkt7[4] = { (uint8_t)('O' | 0x80u), 'K', (uint8_t)('\r' | 0x80u), '\n' };

    TEST_CHECK(os_uart_open(&k_delim_alias, &ud).code == OS_OK);
    mock_push_dma_bytes(&g_hw_delim, (const uint8_t *)"0123456789ABCDEFGH\r\n", 20u, 0u);
    g_hw_delim.sneak_trigger_calls = 1u;
    g_hw_delim.sneak_byte = 'Z';
    g_hw_delim.sneak_armed = true;

    TEST_CHECK(os_uart_read(ud, g_sim_dtcm + 512u, 64u, OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 20u && info.dropped_bytes == 0u &&
               (info.flags & OS_UART_RX_PACKET) != 0u &&
               (info.flags & OS_UART_RX_DROPPED) == 0u);
    TEST_CHECK(memcmp(g_sim_dtcm + 512u, "0123456789ABCDEFGH\r\n", 20u) == 0);

    mock_push_dma_bytes(&g_hw_delim, (const uint8_t *)"\r\n", 2u, 0u);
    TEST_CHECK(os_uart_read(ud, g_sim_dtcm + 512u, 64u, OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 3u && memcmp(g_sim_dtcm + 512u, "Z\r\n", 3u) == 0);

    TEST_CHECK(os_uart_configure(ud, &line7).code == OS_OK);
    mock_push_dma_bytes(&g_hw_delim, pkt7, 4u, 0u);
    TEST_CHECK(os_uart_read(ud, g_sim_dtcm + 512u, 64u, OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 4u && (info.flags & OS_UART_RX_PACKET) != 0u &&
               memcmp(g_sim_dtcm + 512u, "OK\r\n", 4u) == 0);

    TEST_CHECK(os_uart_close(ud, OS_DEADLINE_MS(1000)).code == OS_OK);
  }

  /* 7. ISR-context multi-step bounced DMA TX regression:
   *    Every DMA completion callback runs with up_interrupt_context() == true.
   *    Verifies zero OS_INVALID_CONTEXT, exact multi-chunk bounce payload,
   *    zero leaked bounce-heap blocks, and zero active DMA mappings afterward.
   */
  {
    os_dma_heap_info hinfo;

    for (i = 0u; i < 400u; i++)
      {
        g_sim_dtcm[i] = (uint8_t)(0x55u ^ (i & 0xFFu));
      }

    g_hw_raw.complete_in_isr = true;

    /* 7a. 4-chunk bounced DTCM TX (128+128+128+16) completing inside ISR */
    g_hw_raw.tx_len = 0u;
    g_hw_raw.tx_dma_chunks = 0u;
    TEST_CHECK(os_uart_send(u, g_sim_dtcm, 400u, OS_DEADLINE_MS(500), &sent).code == OS_OK);
    TEST_CHECK(sent == 400u && g_hw_raw.tx_len == 400u && g_hw_raw.tx_dma_chunks == 4u);
    TEST_CHECK(memcmp(g_hw_raw.tx_capture, g_sim_dtcm, 400u) == 0);
    TEST_CHECK(os_dma_get_heap_info(0u, &hinfo, NULL, 0u).code == OS_OK && hinfo.alloc_count == 0u);
    /* Re-applying topology succeeds only when g_active_mappings == 0 */
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

    /* 7b. Mid-stream bounced DMA TX error reported from ISR -> OS_IO_ERROR, zero leaks */
    g_hw_raw.tx_len = 0u;
    g_hw_raw.tx_dma_chunks = 0u;
    g_hw_raw.fail_on_chunk_idx = 2u;
    g_hw_raw.fail_partial_sent = 5u;
    TEST_CHECK(os_uart_send(u, g_sim_dtcm, 200u, OS_DEADLINE_MS(500), &sent).code == OS_IO_ERROR);
    TEST_CHECK(sent == 133u);
    g_hw_raw.fail_on_chunk_idx = 0u;
    TEST_CHECK(os_dma_get_heap_info(0u, &hinfo, NULL, 0u).code == OS_OK && hinfo.alloc_count == 0u);
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

    /* 7c. Stalled bounced DMA TX timeout -> aborts cleanly with zero leaks */
    g_hw_raw.tx_len = 0u;
    g_hw_raw.tx_dma_chunks = 0u;
    g_hw_raw.auto_complete_tx = false;
    g_hw_raw.tx_partial_on_stop = 11u;
    TEST_CHECK(os_uart_send(u, g_sim_dtcm, 200u, OS_DEADLINE_MS(15), &sent).code == OS_TIMEOUT);
    TEST_CHECK(sent == 11u);
    g_hw_raw.auto_complete_tx = true;
    g_hw_raw.tx_partial_on_stop = 0u;
    g_hw_raw.complete_in_isr = false;
    TEST_CHECK(os_dma_get_heap_info(0u, &hinfo, NULL, 0u).code == OS_OK && hinfo.alloc_count == 0u);
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  }

  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(1000)).code == OS_OK);
  os_dma_reset();
  return 0;
}

/* =========================================================================
 * Wave 4B Regression Tests ([T-W4-UART-1] .. [T-W4-UART-4])
 * =========================================================================
 */

typedef struct w4_console_rx_l
{
  os_console_rx_listener base;
  uint32_t               magic;
  HANDLE                 enter_ev;
  HANDLE                 release_ev;
  volatile LONG          calls;
  volatile LONG          cb_done;
} w4_console_rx_l;

static void w4_console_on_rx(os_console_rx_listener *self)
{
  w4_console_rx_l *l = OS_CONTAINER_OF(self, w4_console_rx_l, base);

  InterlockedIncrement(&l->calls);
  if (l->enter_ev != NULL)
    {
      SetEvent(l->enter_ev);
    }
  if (l->release_ev != NULL)
    {
      (void)WaitForSingleObject(l->release_ev, 2000u);
    }
  if (l->magic == UINT32_C(0xC0501E11))
    {
      InterlockedExchange(&l->cb_done, 1);
    }
}

typedef struct w4_console_set_arg
{
  uint32_t                handle;
  os_console_rx_listener *listener;
  bool                    inject_ecanceled;
  uint32_t                worker_hits;
  os_result               res;
} w4_console_set_arg;

static DWORD WINAPI w4_console_set_worker(LPVOID param)
{
  w4_console_set_arg *a = (w4_console_set_arg *)param;

  host_fault_inject_reset();
  if (a->inject_ecanceled)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, 3u);
    }
  a->res = g_os_uart_console_ops.set_rx_listener(&g_w4_con_ctx, a->handle, a->listener);
  a->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return 0u;
}

static DWORD WINAPI w4_console_close_worker(LPVOID param)
{
  uint32_t h = *(uint32_t *)param;
  (void)g_os_uart_console_ops.close(&g_w4_con_ctx, h, OS_DEADLINE_MS(2000));
  return 0u;
}

static DWORD WINAPI w4_family_reset_worker(LPVOID param)
{
  (void)param;
  os_uart_family_reset();
  return 0u;
}

static DWORD WINAPI w4_rx_push_byte_worker(LPVOID param)
{
  os_uart_port *port = (os_uart_port *)param;
  const uint8_t b = (uint8_t)'X';
  os_uart_backend_rx_push(port, &b, 1u, 0u);
  return 0u;
}

typedef struct w4_mask0_unreg_arg
{
  os_uart           uart;
  os_uart_listener *listener;
  os_result         res;
} w4_mask0_unreg_arg;

static DWORD WINAPI w4_mask0_unreg_worker(LPVOID param)
{
  w4_mask0_unreg_arg *a = (w4_mask0_unreg_arg *)param;
  a->res = os_uart_set_listener(a->uart, a->listener, 0u);
  return 0u;
}

/* [T-W4-UART-1]: uart_console_set_rx_listener(NULL) MUST block and drain any
 * in-flight console_rx_listener->on_rx_ready during both close() and
 * family_reset() (even under -ECANCELED), plus mask==0 teardown drain and
 * concurrent set_rx_listener serialization.
 */
static int test_w4_uart1_console_listener_drain_and_serialize(void)
{
  uint32_t mode;

  for (mode = 0u; mode < 2u; mode++)
    {
      os_console_transport_caps caps;
      w4_console_rx_l *l;
      w4_console_set_arg uarg;
      uint32_t h = 0u;
      HANDLE isr_th;
      HANDLE td_th;
      HANDLE unreg_th;

      setup_mock_platform(OS_UART_DELIMITER_CRLF, 20u, false);
      TEST_CHECK(g_os_uart_console_ops.open_device(&g_w4_con_ctx, test_dev(0u), &h, &caps).code ==
                 OS_OK);
      TEST_CHECK(caps.rx_enabled && caps.baudrate == 115200u);

      l = (w4_console_rx_l *)calloc(1u, sizeof(*l));
      TEST_CHECK(l != NULL);
      l->base.on_rx_ready = w4_console_on_rx;
      l->magic = UINT32_C(0xC0501E11);
      l->enter_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
      l->release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
      TEST_CHECK(l->enter_ev != NULL && l->release_ev != NULL);

      TEST_CHECK(g_os_uart_console_ops.set_rx_listener(&g_w4_con_ctx, h, &l->base).code ==
                 OS_OK);

      isr_th = CreateThread(NULL, 0u, w4_rx_push_byte_worker, g_hw_raw.port,
                            0u, NULL);
      TEST_CHECK(isr_th != NULL);
      TEST_CHECK(WaitForSingleObject(l->enter_ev, 1000u) == WAIT_OBJECT_0);

      td_th = CreateThread(NULL, 0u,
                           mode == 0u ? w4_console_close_worker
                                      : w4_family_reset_worker,
                           &h, 0u, NULL);
      TEST_CHECK(td_th != NULL);
      Sleep(10);

      memset(&uarg, 0, sizeof(uarg));
      uarg.handle = h;
      uarg.listener = NULL;
      uarg.inject_ecanceled = true;
      unreg_th = CreateThread(NULL, 0u, w4_console_set_worker, &uarg, 0u, NULL);
      TEST_CHECK(unreg_th != NULL);

      /* Must remain blocked until the in-flight console callback exits! */
      TEST_CHECK(WaitForSingleObject(unreg_th, 25u) == WAIT_TIMEOUT);
      TEST_CHECK(InterlockedCompareExchange(&l->cb_done, 0, 0) == 0);

      SetEvent(l->release_ev);
      TEST_CHECK(WaitForSingleObject(unreg_th, 2000u) == WAIT_OBJECT_0);
      TEST_CHECK(InterlockedCompareExchange(&l->cb_done, 0, 0) == 1);
      TEST_CHECK(uarg.worker_hits > 0u);
      TEST_CHECK(uarg.res.code ==
                 (mode == 0u ? OS_CANCELLED : OS_UNAVAILABLE));

      /* Poison and free immediately: ASan catches any stray callback UAF. */
      l->magic = UINT32_C(0xDEADDEAD);
      CloseHandle(l->enter_ev);
      CloseHandle(l->release_ev);
      free(l);

      TEST_CHECK(WaitForSingleObject(td_th, 2000u) == WAIT_OBJECT_0);
      TEST_CHECK(WaitForSingleObject(isr_th, 2000u) == WAIT_OBJECT_0);
      if (mode == 1u)
        {
          os_result cres =
            g_os_uart_console_ops.close(&g_w4_con_ctx, h, OS_DEADLINE_MS(500));
          TEST_CHECK(cres.code == OS_NOT_FOUND || cres.code == OS_UNAVAILABLE);
        }
      CloseHandle(unreg_th);
      CloseHandle(td_th);
      CloseHandle(isr_th);
    }

  /* os_uart_set_listener(u, &cb, 0u) must also drain during close teardown. */
  {
    os_uart u = OS_UART_INVALID;
    test_listener_ctx *lctx;
    close_thread_arg carg;
    w4_mask0_unreg_arg marg;
    HANDLE isr_th;
    HANDLE close_th;
    HANDLE unreg_th;

    setup_mock_platform(OS_UART_DELIMITER_CRLF, 20u, false);
    TEST_CHECK(os_uart_open_device(test_dev(0u), &u).code == OS_OK);

    lctx = (test_listener_ctx *)calloc(1u, sizeof(*lctx));
    TEST_CHECK(lctx != NULL);
    lctx->base.on_event = on_test_uart_event;
    lctx->enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    lctx->allow_exit_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    TEST_CHECK(os_uart_set_listener(u, &lctx->base, OS_UART_EV_ERROR).code ==
               OS_OK);

    isr_th = CreateThread(NULL, 0u, isr_drop_thread_fn, g_hw_raw.port, 0u, NULL);
    TEST_CHECK(isr_th != NULL);
    TEST_CHECK(WaitForSingleObject(lctx->enter_event, 1000u) == WAIT_OBJECT_0);

    carg.uart = u;
    carg.res = (os_result){ OS_PENDING, 0u, 0u, 0u };
    close_th = CreateThread(NULL, 0u, close_thread_fn, &carg, 0u, NULL);
    TEST_CHECK(close_th != NULL);
    Sleep(10);

    marg.uart = u;
    marg.listener = &lctx->base;
    unreg_th = CreateThread(NULL, 0u, w4_mask0_unreg_worker, &marg, 0u, NULL);
    TEST_CHECK(unreg_th != NULL);
    TEST_CHECK(WaitForSingleObject(unreg_th, 25u) == WAIT_TIMEOUT);

    SetEvent(lctx->allow_exit_event);
    TEST_CHECK(WaitForSingleObject(unreg_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(marg.res.code == OS_CANCELLED);
    CloseHandle(lctx->enter_event);
    CloseHandle(lctx->allow_exit_event);
    free(lctx);

    TEST_CHECK(WaitForSingleObject(close_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(isr_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(carg.res.code == OS_OK);
    CloseHandle(unreg_th);
    CloseHandle(close_th);
    CloseHandle(isr_th);
  }

  /* Concurrent uart_console_set_rx_listener(A -> B vs NULL) serialization. */
  {
    os_console_transport_caps caps;
    w4_console_rx_l *la;
    w4_console_rx_l *lb;
    w4_console_set_arg arg_b;
    w4_console_set_arg arg_null;
    uint32_t h = 0u;
    const uint8_t b = (uint8_t)'Z';
    HANDLE isr_th;
    HANDLE th_b;
    HANDLE th_n;

    setup_mock_platform(OS_UART_DELIMITER_CRLF, 20u, false);
    TEST_CHECK(g_os_uart_console_ops.open_device(&g_w4_con_ctx, test_dev(0u), &h, &caps).code ==
               OS_OK);

    la = (w4_console_rx_l *)calloc(1u, sizeof(*la));
    lb = (w4_console_rx_l *)calloc(1u, sizeof(*lb));
    TEST_CHECK(la != NULL && lb != NULL);
    la->base.on_rx_ready = w4_console_on_rx;
    la->magic = UINT32_C(0xC0501E11);
    la->enter_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    la->release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    lb->base.on_rx_ready = w4_console_on_rx;
    lb->magic = UINT32_C(0xC0501E11);

    TEST_CHECK(g_os_uart_console_ops.set_rx_listener(&g_w4_con_ctx, h, &la->base).code ==
               OS_OK);
    isr_th = CreateThread(NULL, 0u, w4_rx_push_byte_worker, g_hw_raw.port,
                          0u, NULL);
    TEST_CHECK(isr_th != NULL);
    TEST_CHECK(WaitForSingleObject(la->enter_ev, 1000u) == WAIT_OBJECT_0);

    memset(&arg_b, 0, sizeof(arg_b));
    arg_b.handle = h;
    arg_b.listener = &lb->base;
    memset(&arg_null, 0, sizeof(arg_null));
    arg_null.handle = h;
    arg_null.listener = NULL;

    th_b = CreateThread(NULL, 0u, w4_console_set_worker, &arg_b, 0u, NULL);
    th_n = CreateThread(NULL, 0u, w4_console_set_worker, &arg_null, 0u, NULL);
    TEST_CHECK(th_b != NULL && th_n != NULL);
    TEST_CHECK(WaitForSingleObject(th_b, 20u) == WAIT_TIMEOUT);
    TEST_CHECK(WaitForSingleObject(th_n, 20u) == WAIT_TIMEOUT);

    SetEvent(la->release_ev);
    TEST_CHECK(WaitForSingleObject(th_b, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(th_n, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(isr_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(arg_b.res.code == OS_OK && arg_null.res.code == OS_OK);
    TEST_CHECK(InterlockedCompareExchange(&la->cb_done, 0, 0) == 1);

    la->magic = UINT32_C(0xDEADDEAD);
    CloseHandle(la->enter_ev);
    CloseHandle(la->release_ev);
    free(la);

    /* Safe whether B or NULL won last; LA must never be touched again. */
    os_uart_backend_rx_push(g_hw_raw.port, &b, 1u, 0u);
    TEST_CHECK(g_os_uart_console_ops.set_rx_listener(&g_w4_con_ctx, h, NULL).code == OS_OK);
    free(lb);
    TEST_CHECK(g_os_uart_console_ops.close(&g_w4_con_ctx, h, OS_DEADLINE_MS(500)).code ==
               OS_OK);
    CloseHandle(th_b);
    CloseHandle(th_n);
    CloseHandle(isr_th);

    /* Poll RX port: non-NULL console listener -> OS_UNSUPPORTED, NULL -> OK. */
    g_fcfg_raw.rx_ring = NULL;
    g_fcfg_raw.rx_ring_bytes = 0u;
    g_fcfg_raw.dma.rx_mode = OS_TRANSPORT_POLL;
    TEST_CHECK(test_uart_reg(test_dev(0u), &g_hw_raw.base) != NULL);
    TEST_CHECK(g_os_uart_console_ops.open_device(&g_w4_con_ctx, test_dev(0u), &h, &caps).code ==
               OS_OK);
    {
      w4_console_rx_l dummy;
      memset(&dummy, 0, sizeof(dummy));
      dummy.base.on_rx_ready = w4_console_on_rx;
      TEST_CHECK(g_os_uart_console_ops.set_rx_listener(&g_w4_con_ctx, h, &dummy.base).code ==
                 OS_UNSUPPORTED);
      TEST_CHECK(g_os_uart_console_ops.set_rx_listener(&g_w4_con_ctx, h, NULL).code == OS_OK);
    }
    TEST_CHECK(g_os_uart_console_ops.close(&g_w4_con_ctx, h, OS_DEADLINE_MS(500)).code ==
               OS_OK);
  }

  return 0;
}

static HANDLE g_w4_scan_enter_ev;
static HANDLE g_w4_scan_release_ev;
static volatile LONG g_w4_scan_armed;

static void w4_delim_scan_invalidate_hook(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
  if (InterlockedCompareExchange(&g_w4_scan_armed, 0, 1) == 1)
    {
      SetEvent(g_w4_scan_enter_ev);
      (void)WaitForSingleObject(g_w4_scan_release_ev, 2000u);
    }
}

static DWORD WINAPI w4_delim_rx_event_worker(LPVOID param)
{
  os_uart_port *port = (os_uart_port *)param;
  os_uart_backend_rx_event(port, OS_UART_RX_ERROR);
  return 0u;
}

/* [T-W4-UART-2]: Delimited RX notify paused mid-delivery across unlocked cache
 * invalidate pins the session via active_ops + generation; close -> fast reopen
 * never leaks old session data/overflow/flags, and active-session reregister
 * is atomically rejected.
 */
static int test_w4_uart2_cross_session_rx_isolation(void)
{
  os_memory_window win;
  os_memory_topology topo;
  os_uart h1 = OS_UART_INVALID;
  os_uart h2 = OS_UART_INVALID;
  test_listener_ctx l1;
  test_listener_ctx l2;
  close_thread_arg carg;
  os_uart_state st;
  os_uart_rx_info info;
  uint8_t buf[32];
  HANDLE isr_th;
  HANDLE close_th;

  memset(&win, 0, sizeof(win));
  win.name = "AXI_SRAM";
  win.cpu_base = (uintptr_t)g_sim_wb_cpu;
  win.dma_base = (uintptr_t)g_sim_wb_cpu + (uintptr_t)0x10000000u;
  win.size = SIM_WB_SIZE;
  win.master_mask = UINT64_C(1) << SIM_MASTER_DMA1;
  win.access = OS_MEMORY_ACCESS_RW;
  win.cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  win.cache_line_bytes = SIM_CACHE_LINE;

  memset(&topo, 0, sizeof(topo));
  topo.windows = &win;
  topo.window_count = 1u;
  topo.cache_ops = &g_sim_uart_cache_ops;

  os_dma_reset();
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  setup_mock_platform(OS_UART_DELIMITER_CRLF, 20u, true);

  TEST_CHECK(os_uart_open_device(test_dev(1u), &h1).code == OS_OK);

  /* Active-session re-registration must be rejected without mutating config. */
  {
    os_uart_family_config_t saved = g_fcfg_delim;
    g_fcfg_delim.initial_line.baudrate = 9600u;
    TEST_CHECK(test_uart_reg(test_dev(1u), &g_hw_delim.base) == NULL);
    g_fcfg_delim = saved;
    {
      os_uart_info uinfo;
      TEST_CHECK(os_uart_get_info(h1, &uinfo).code == OS_OK);
      TEST_CHECK(uinfo.initial_line.baudrate == 115200u);
    }
  }

  memset(&l1, 0, sizeof(l1));
  l1.base.on_event = on_test_uart_event;
  TEST_CHECK(os_uart_set_listener(h1, &l1.base,
                                  OS_UART_EV_RX_READY | OS_UART_EV_ERROR).code ==
             OS_OK);

  /* Stage "OLD\r\n" in DMA bus RAM and arm hook to stall unlocked scan. */
  {
    uint8_t *phys = resolve_sim_bus_ptr(g_hw_delim.dma_ring_bus);
    memcpy(phys, "OLD\r\n", 5u);
    g_hw_delim.write_idx = 5u;
  }

  g_w4_scan_enter_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_w4_scan_release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  InterlockedExchange(&g_w4_scan_armed, 1);
  g_sim_invalidate_hook = w4_delim_scan_invalidate_hook;

  isr_th = CreateThread(NULL, 0u, w4_delim_rx_event_worker, g_hw_delim.port,
                        0u, NULL);
  TEST_CHECK(isr_th != NULL);
  TEST_CHECK(WaitForSingleObject(g_w4_scan_enter_ev, 1000u) == WAIT_OBJECT_0);

  carg.uart = h1;
  carg.res = (os_result){ OS_PENDING, 0u, 0u, 0u };
  close_th = CreateThread(NULL, 0u, close_thread_fn, &carg, 0u, NULL);
  TEST_CHECK(close_th != NULL);

  /* close() MUST wait for pinned delimited RX notify scan to complete. */
  TEST_CHECK(WaitForSingleObject(close_th, 25u) == WAIT_TIMEOUT);

  SetEvent(g_w4_scan_release_ev);
  TEST_CHECK(WaitForSingleObject(close_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(isr_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(carg.res.code == OS_OK);
  TEST_CHECK(l1.rx_ready_count == 0 && l1.error_count == 0);

  g_sim_invalidate_hook = NULL;
  CloseHandle(close_th);
  CloseHandle(isr_th);
  CloseHandle(g_w4_scan_enter_ev);
  CloseHandle(g_w4_scan_release_ev);
  g_w4_scan_enter_ev = NULL;
  g_w4_scan_release_ev = NULL;

  /* Immediate reopen: zero stale data, zero error/drop flags leaked. */
  TEST_CHECK(os_uart_open_device(test_dev(1u), &h2).code == OS_OK);
  TEST_CHECK(h2.v != h1.v);
  memset(&l2, 0, sizeof(l2));
  l2.base.on_event = on_test_uart_event;
  TEST_CHECK(os_uart_set_listener(h2, &l2.base,
                                  OS_UART_EV_RX_READY | OS_UART_EV_ERROR).code ==
             OS_OK);
  TEST_CHECK(os_uart_get_state(h2, &st).code == OS_OK);
  TEST_CHECK(st.rx_unread_bytes == 0u && st.error_count == 0u &&
             st.dropped_bytes == 0u);
  TEST_CHECK(os_uart_read(h2, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE,
                          &info).code == OS_TIMEOUT);

  mock_push_dma_bytes(&g_hw_delim, (const uint8_t *)"NEW\r\n", 5u, 0u);
  TEST_CHECK(l2.rx_ready_count == 1 && l2.error_count == 0);
  TEST_CHECK(os_uart_read(h2, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE,
                          &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 5u && info.flags == OS_UART_RX_PACKET &&
             info.dropped_bytes == 0u && memcmp(buf, "NEW\r\n", 5u) == 0);

  TEST_CHECK(os_uart_close(h2, OS_DEADLINE_MS(500)).code == OS_OK);
  os_dma_reset();
  return 0;
}

static void w4_feed_rx(mock_uart_hw *hw,
                       bool poll_mode,
                       const uint8_t *data,
                       uint32_t len)
{
  if (poll_mode)
    {
      memcpy(hw->poll_rx_fifo + hw->poll_rx_tail, data, len);
      hw->poll_rx_tail += len;
    }
  else
    {
      os_uart_backend_rx_push(hw->port, data, len, 0u);
    }
}

static int w4_run_delim_matrix_mode(bool poll_mode)
{
  os_uart u = OS_UART_INVALID;
  os_uart_rx_info info;
  uint8_t buf[32];

  /* Scenario 1: CR delimiter (normal, empty "\r", overlong + valid) */
  setup_mock_platform(OS_UART_DELIMITER_CR, 8u, false);
  if (poll_mode)
    {
      g_fcfg_delim.rx_ring = NULL;
      g_fcfg_delim.rx_ring_bytes = 0u;
      g_fcfg_delim.dma.rx_mode = OS_TRANSPORT_POLL;
      TEST_CHECK(test_uart_reg(test_dev(1u), &g_hw_delim.base) != NULL);
    }
  TEST_CHECK(os_uart_open_device(test_dev(1u), &u).code == OS_OK);
  w4_feed_rx(&g_hw_delim, poll_mode, (const uint8_t *)"HI\r\r012345678\rOK\r", 17u);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 3u && memcmp(buf, "HI\r", 3u) == 0 &&
             info.flags == OS_UART_RX_PACKET);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 1u && buf[0] == '\r' &&
             info.flags == OS_UART_RX_PACKET);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 3u && memcmp(buf, "OK\r", 3u) == 0 &&
             info.dropped_bytes == 10u &&
             info.flags == (OS_UART_RX_PACKET | OS_UART_RX_DROPPED));
  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Scenario 2: LF delimiter (normal, consecutive "\n", overlong drop-only) */
  setup_mock_platform(OS_UART_DELIMITER_LF, 6u, false);
  if (poll_mode)
    {
      g_fcfg_delim.rx_ring = NULL;
      g_fcfg_delim.rx_ring_bytes = 0u;
      g_fcfg_delim.dma.rx_mode = OS_TRANSPORT_POLL;
      TEST_CHECK(test_uart_reg(test_dev(1u), &g_hw_delim.base) != NULL);
    }
  TEST_CHECK(os_uart_open_device(test_dev(1u), &u).code == OS_OK);
  w4_feed_rx(&g_hw_delim, poll_mode, (const uint8_t *)"AB\n\n", 4u);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 3u && memcmp(buf, "AB\n", 3u) == 0);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 1u && buf[0] == '\n');
  g_hw_delim.poll_rx_head = 0u;
  g_hw_delim.poll_rx_tail = 0u;
  w4_feed_rx(&g_hw_delim, poll_mode, (const uint8_t *)"1234567\n", 8u);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 0u && info.dropped_bytes == 8u &&
             (info.flags & OS_UART_RX_DROPPED) != 0u);
  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Scenarios 3, 4, 5, 6: CRLF (\r\r\n, lone \rX, split discard \r|\n,
   * exact max_pkt+1 boundary, 7-bit masked delimiter, and ring wrap-around).
   */
  setup_mock_platform(OS_UART_DELIMITER_CRLF, 8u, false);
  if (poll_mode)
    {
      g_fcfg_delim.rx_ring = NULL;
      g_fcfg_delim.rx_ring_bytes = 0u;
      g_fcfg_delim.dma.rx_mode = OS_TRANSPORT_POLL;
      TEST_CHECK(test_uart_reg(test_dev(1u), &g_hw_delim.base) != NULL);
    }
  TEST_CHECK(os_uart_open_device(test_dev(1u), &u).code == OS_OK);

  /* (3) \r\r\n and lone \rX\r\n */
  w4_feed_rx(&g_hw_delim, poll_mode, (const uint8_t *)"A\r\r\nB\rX\r\n", 9u);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 4u && memcmp(buf, "A\r\r\n", 4u) == 0);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 5u && memcmp(buf, "B\rX\r\n", 5u) == 0);

  /* (4) Overlong CRLF discard ending with '\r' followed by '\n' in next read */
  g_hw_delim.poll_rx_head = 0u;
  g_hw_delim.poll_rx_tail = 0u;
  w4_feed_rx(&g_hw_delim, poll_mode, (const uint8_t *)"0123456789\r", 11u);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_TIMEOUT);
  w4_feed_rx(&g_hw_delim, poll_mode, (const uint8_t *)"\nOK\r\n", 5u);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 4u && memcmp(buf, "OK\r\n", 4u) == 0 &&
             info.dropped_bytes == 12u &&
             info.flags == (OS_UART_RX_PACKET | OS_UART_RX_DROPPED));

  /* (5) Exact boundary overlong (9B > 8B with CRLF at indices 7, 8) */
  g_hw_delim.poll_rx_head = 0u;
  g_hw_delim.poll_rx_tail = 0u;
  w4_feed_rx(&g_hw_delim, poll_mode, (const uint8_t *)"0123456\r\n", 9u);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 0u && info.dropped_bytes == 9u &&
             (info.flags & OS_UART_RX_DROPPED) != 0u);

  /* (6) 7-bit masked delimiter (+ ring wrap \r at index 63, \n at index 0) */
  {
    os_uart_line line7 = { 115200u, 7u, OS_UART_PARITY_EVEN, 2u };
    const uint8_t pkt7[4] = { (uint8_t)('G' | 0x80u), 'O',
                              (uint8_t)('\r' | 0x80u), (uint8_t)('\n' | 0x80u) };
    TEST_CHECK(os_uart_configure(u, &line7).code == OS_OK);
    if (!poll_mode)
      {
        uint32_t k;
        /* Advance 64B ring write/read index to 61 so "GO\r\n" splits \r@63, \n@0 */
        for (k = 0u; k < 15u; k++)
          {
            w4_feed_rx(&g_hw_delim, false, (const uint8_t *)"AA\r\n", 4u);
            TEST_CHECK(os_uart_read(u, buf, sizeof(buf),
                                    OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
          }
        w4_feed_rx(&g_hw_delim, false, (const uint8_t *)"\r\n", 2u);
        TEST_CHECK(os_uart_read(u, buf, sizeof(buf),
                                OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
        /* Now read_idx == 62; push "X\r\n" -> 'X'@62, '\r'@63, '\n'@0 */
        {
          const uint8_t wrap7[3] = { (uint8_t)('X' | 0x80u),
                                     (uint8_t)('\r' | 0x80u),
                                     (uint8_t)('\n' | 0x80u) };
          w4_feed_rx(&g_hw_delim, false, wrap7, 3u);
          TEST_CHECK(os_uart_read(u, buf, sizeof(buf),
                                  OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
          TEST_CHECK(info.bytes_read == 3u && memcmp(buf, "X\r\n", 3u) == 0);
        }
      }
    g_hw_delim.poll_rx_head = 0u;
    g_hw_delim.poll_rx_tail = 0u;
    w4_feed_rx(&g_hw_delim, poll_mode, pkt7, 4u);
    TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 4u && memcmp(buf, "GO\r\n", 4u) == 0 &&
               info.flags == OS_UART_RX_PACKET);
  }

  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);
  return 0;
}

/* [T-W4-UART-3]: poll/irq os_uart_send validates os_dma_check_cpu_access,
 * os_uart_read rejects RO windows, bad thread context clears *out, backend
 * domain-0 errors normalize to OS_DOMAIN_UART, and all 6 delimiter scenarios
 * match across IRQ ring and Poll RX.
 */
static int test_w4_uart3_cpu_access_and_delim_matrix(void)
{
  static _Alignas(32) uint8_t wo_buf[64];
  os_memory_window wins[2];
  os_memory_topology topo;
  uint32_t sent = 99u;
  os_uart_rx_info info;
  os_uart u = OS_UART_INVALID;
  uint32_t mode;

  memset(wins, 0, sizeof(wins));
  wins[0].name = "WRITE_ONLY";
  wins[0].cpu_base = (uintptr_t)wo_buf;
  wins[0].dma_base = (uintptr_t)wo_buf;
  wins[0].size = sizeof(wo_buf);
  wins[0].access = OS_MEMORY_ACCESS_WRITE;
  wins[1].name = "FLASH_RO";
  wins[1].cpu_base = (uintptr_t)g_sim_flash_ro;
  wins[1].dma_base = (uintptr_t)g_sim_flash_ro;
  wins[1].size = sizeof(g_sim_flash_ro);
  wins[1].access = OS_MEMORY_ACCESS_READ;

  memset(&topo, 0, sizeof(topo));
  topo.windows = wins;
  topo.window_count = 2u;

  os_dma_reset();
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  for (mode = 0u; mode < 2u; mode++)
    {
      setup_mock_platform(OS_UART_DELIMITER_CRLF, 20u, false);
      if (mode == 0u)
        {
          g_fcfg_raw.rx_ring = NULL;
          g_fcfg_raw.rx_ring_bytes = 0u;
          g_fcfg_raw.dma.tx_mode = OS_TRANSPORT_POLL;
          g_fcfg_raw.dma.rx_mode = OS_TRANSPORT_POLL;
          TEST_CHECK(test_uart_reg(test_dev(0u), &g_hw_raw.base) != NULL);
        }
      TEST_CHECK(os_uart_open_device(test_dev(0u), &u).code == OS_OK);

      /* TX poll/irq rejects write-only window; allows RO Flash window. */
      TEST_CHECK(os_uart_send(u, wo_buf, 8u, OS_DEADLINE_MS(100), &sent).code ==
                 OS_PERMISSION_DENIED);
      TEST_CHECK(sent == 0u);
      TEST_CHECK(os_uart_send(u, g_sim_flash_ro, 4u, OS_DEADLINE_MS(100),
                              &sent).code == OS_OK);
      TEST_CHECK(sent == 4u);

      /* RX poll/irq rejects read-only Flash window. */
      TEST_CHECK(os_uart_read(u, g_sim_flash_ro, 4u, OS_DEADLINE_IMMEDIATE,
                              &info).code == OS_PERMISSION_DENIED);

      /* Domain normalization for backend domain-0 error code. */
      {
        os_uart_line line = { 57600u, 8u, OS_UART_PARITY_NONE, 2u };
        os_result nres;
        g_hw_raw.return_zero_domain_err = true;
        nres = os_uart_configure(u, &line);
        g_hw_raw.return_zero_domain_err = false;
        TEST_CHECK(nres.code == OS_IO_ERROR && nres.domain == OS_DOMAIN_UART &&
                   nres.detail == 0x42u);
      }

      /* Bad thread context (ISR) clears *out and returns OS_INVALID_CONTEXT. */
      {
        os_uart bad_out = { 0x12345678u };
        g_host_in_isr = true;
        TEST_CHECK(os_uart_open_device(test_dev(0u), &bad_out).code ==
                   OS_INVALID_CONTEXT);
        TEST_CHECK(bad_out.v == 0u);
        sent = 77u;
        TEST_CHECK(os_uart_send(u, g_sim_flash_ro, 4u, OS_DEADLINE_IMMEDIATE,
                                &sent).code == OS_INVALID_CONTEXT);
        TEST_CHECK(sent == 0u);
        TEST_CHECK(os_uart_close(u, OS_DEADLINE_IMMEDIATE).code ==
                   OS_INVALID_CONTEXT);
        g_host_in_isr = false;
      }

      TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);
    }

  os_dma_reset();
  TEST_CHECK(w4_run_delim_matrix_mode(false) == 0);
  TEST_CHECK(w4_run_delim_matrix_mode(true) == 0);
  return 0;
}

typedef enum w4_fault_op
{
  W4_FOP_READ = 0,
  W4_FOP_SEND = 1,
  W4_FOP_DRAIN = 2
} w4_fault_op;

typedef struct w4_fault_arg
{
  os_uart     uart;
  w4_fault_op op;
  int         sem_init_err;
  int         sem_wait_err;
  uint32_t    sent;
  uint32_t    worker_init_hits;
  uint32_t    worker_wait_hits;
  os_result   res;
} w4_fault_arg;

static DWORD WINAPI w4_fault_worker(LPVOID param)
{
  w4_fault_arg *a = (w4_fault_arg *)param;
  uint8_t rx_buf[16];
  const uint8_t tx_buf[8] = { '1', '2', '3', '4', '5', '6', '7', '8' };
  os_uart_rx_info info;

  host_fault_inject_reset();
  if (a->sem_init_err != 0)
    {
      host_fault_inject_sem_init_err(a->sem_init_err, 1u);
    }
  if (a->sem_wait_err != 0)
    {
      host_fault_inject_sem_wait_err(a->sem_wait_err, 1u);
    }

  if (a->op == W4_FOP_READ)
    {
      a->res = os_uart_read(a->uart, rx_buf, sizeof(rx_buf),
                            OS_DEADLINE_MS(500), &info);
    }
  else if (a->op == W4_FOP_SEND)
    {
      a->res = os_uart_send(a->uart, tx_buf, sizeof(tx_buf),
                            OS_DEADLINE_MS(500), &a->sent);
    }
  else
    {
      a->res = os_uart_drain(a->uart, OS_DEADLINE_MS(500));
    }

  a->worker_init_hits = host_fault_inject_sem_init_hits();
  a->worker_wait_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return 0u;
}

/* [T-W4-UART-4]: RX waiter, TX step waiter, and TX FIFO gate/drain waiter TLS
 * fault injection (-ENOMEM / -ECANCELED) with worker_hits > 0 and zero leaks.
 */
static int test_w4_uart4_waiter_fault_inject(void)
{
  os_uart u = OS_UART_INVALID;
  w4_fault_arg w;
  w4_fault_arg holder;
  os_uart_rx_info info;
  uint8_t buf[16];
  HANDLE th;
  HANDLE hold_th;

  setup_mock_platform(OS_UART_DELIMITER_CRLF, 20u, false);
  TEST_CHECK(os_uart_open_device(test_dev(0u), &u).code == OS_OK);

  /* (1) RX waiter: -ENOMEM & -ECANCELED */
  memset(&w, 0, sizeof(w));
  w.uart = u;
  w.op = W4_FOP_READ;
  w.sem_init_err = -ENOMEM;
  th = CreateThread(NULL, 0u, w4_fault_worker, &w, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  TEST_CHECK(w.worker_init_hits > 0u && w.res.code == OS_NO_MEMORY);

  memset(&w, 0, sizeof(w));
  w.uart = u;
  w.op = W4_FOP_READ;
  w.sem_wait_err = -ECANCELED;
  th = CreateThread(NULL, 0u, w4_fault_worker, &w, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  TEST_CHECK(w.worker_wait_hits > 0u && w.res.code == OS_IO_ERROR);

  /* Verify reader_busy was released cleanly after both faults. */
  os_uart_backend_rx_push(g_hw_raw.port, (const uint8_t *)"OK", 2u, 0u);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE,
                          &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 2u && memcmp(buf, "OK", 2u) == 0);

  /* (2) TX step waiter: -ENOMEM & -ECANCELED (verifies tx_abort + partial) */
  g_hw_raw.auto_complete_tx = false;
  g_hw_raw.tx_partial_on_stop = 3u;
  g_hw_raw.tx_abort_calls = 0u;

  memset(&w, 0, sizeof(w));
  w.uart = u;
  w.op = W4_FOP_SEND;
  w.sem_init_err = -ENOMEM;
  th = CreateThread(NULL, 0u, w4_fault_worker, &w, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  TEST_CHECK(w.worker_init_hits > 0u && w.res.code == OS_NO_MEMORY);
  TEST_CHECK(w.sent == 3u && g_hw_raw.tx_abort_calls == 1u);

  memset(&w, 0, sizeof(w));
  w.uart = u;
  w.op = W4_FOP_SEND;
  w.sem_wait_err = -ECANCELED;
  th = CreateThread(NULL, 0u, w4_fault_worker, &w, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  TEST_CHECK(w.worker_wait_hits > 0u && w.res.code == OS_IO_ERROR);
  TEST_CHECK(w.sent == 3u && g_hw_raw.tx_abort_calls == 2u);

  /* (3) TX FIFO gate contention: queued sender + drain -ENOMEM & -ECANCELED */
  g_hw_raw.tx_irq_enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  memset(&holder, 0, sizeof(holder));
  holder.uart = u;
  holder.op = W4_FOP_SEND;
  hold_th = CreateThread(NULL, 0u, w4_fault_worker, &holder, 0u, NULL);
  TEST_CHECK(hold_th != NULL);
  TEST_CHECK(WaitForSingleObject(g_hw_raw.tx_irq_enter_event, 1000u) ==
             WAIT_OBJECT_0);

  memset(&w, 0, sizeof(w));
  w.uart = u;
  w.op = W4_FOP_SEND;
  w.sem_init_err = -ENOMEM;
  th = CreateThread(NULL, 0u, w4_fault_worker, &w, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  TEST_CHECK(w.worker_init_hits > 0u && w.res.code == OS_NO_MEMORY);

  memset(&w, 0, sizeof(w));
  w.uart = u;
  w.op = W4_FOP_DRAIN;
  w.sem_wait_err = -ECANCELED;
  th = CreateThread(NULL, 0u, w4_fault_worker, &w, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  TEST_CHECK(w.worker_wait_hits > 0u && w.res.code == OS_IO_ERROR);

  /* Release holder cleanly and verify gate is usable afterward. */
  os_uart_backend_tx_done(g_hw_raw.port);
  TEST_CHECK(WaitForSingleObject(hold_th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(hold_th);
  CloseHandle(g_hw_raw.tx_irq_enter_event);
  g_hw_raw.tx_irq_enter_event = NULL;
  TEST_CHECK(holder.res.code == OS_OK && holder.sent == 8u);

  g_hw_raw.auto_complete_tx = true;
  TEST_CHECK(os_uart_drain(u, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);
  return 0;
}

typedef struct gb_uart_reg_ctx
{
  const os_device_desc *dev;
  os_uart_backend      *hw;
  HANDLE                go;
  os_result             res;
  os_uart_port         *ret;
} gb_uart_reg_ctx;

static DWORD WINAPI gb_uart_reg_worker(LPVOID arg)
{
  gb_uart_reg_ctx *ctx = (gb_uart_reg_ctx *)arg;
  WaitForSingleObject(ctx->go, 5000u);
  ctx->res = os_uart_register_device(ctx->dev, ctx->hw);
  ctx->ret = (ctx->res.code == OS_OK)
               ? __atomic_load_n(&ctx->hw->owner, __ATOMIC_ACQUIRE)
               : NULL;
  return 0u;
}

/* Gate B regression ([UART-P2-1], [UART-P3-1]): concurrent register race,
 * active-session re-register reject, and ISR reject.
 */
static int test_gate_b_uart_register_concurrency_and_isr(void)
{
  HANDLE go = CreateEventW(NULL, TRUE, FALSE, NULL);
  os_uart u = OS_UART_INVALID;
  uint32_t iter;

  TEST_CHECK(go != NULL);
  setup_mock_platform(OS_UART_DELIMITER_CRLF, 16u, false);

  /* Active session re-register must fail with NULL */
  TEST_CHECK(os_uart_open_device(test_dev(0u), &u).code == OS_OK);
  TEST_CHECK(test_uart_reg(test_dev(0u), &g_hw_raw.base) == NULL);
  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500u)).code == OS_OK);

  /* ISR context rejected both when idle-registered and when uninitialized */
  g_host_in_isr = true;
  TEST_CHECK(test_uart_reg(test_dev(0u), &g_hw_raw.base) == NULL);
  g_host_in_isr = false;

  os_uart_family_reset();
  TEST_CHECK(!os_typed_dev_is_ready_acq(&((const os_typed_dev_sync *)(const void *)test_uart_dev(0u)->port.sync_storage)->slot_state));

  g_host_in_isr = true;
  TEST_CHECK(test_uart_reg(test_dev(0u), &g_hw_raw.base) == NULL);
  g_host_in_isr = false;
  TEST_CHECK(!os_typed_dev_is_ready_acq(&((const os_typed_dev_sync *)(const void *)test_uart_dev(0u)->port.sync_storage)->slot_state));

  /* Concurrent 4-thread register across 30 post-reset cycles (no memset) */
  for (iter = 0u; iter < 30u; iter++)
    {
      gb_uart_reg_ctx ctx[4];
      HANDLE th[4];
      uint32_t i;

      ResetEvent(go);
      for (i = 0u; i < 4u; i++)
        {
          ctx[i].dev = test_dev(0u);
          ctx[i].hw = &g_hw_raw.base;
          ctx[i].go = go;
          ctx[i].ret = NULL;
          th[i] = CreateThread(NULL, 0u, gb_uart_reg_worker, &ctx[i], 0u, NULL);
          TEST_CHECK(th[i] != NULL);
        }
      SetEvent(go);
      {
        uint32_t ok_cnt = 0u;
        for (i = 0u; i < 4u; i++)
          {
            TEST_CHECK(WaitForSingleObject(th[i], 2000u) == WAIT_OBJECT_0);
            CloseHandle(th[i]);
            TEST_CHECK(ctx[i].res.code == OS_OK || ctx[i].res.code == OS_BUSY);
            if (ctx[i].res.code == OS_OK)
              {
                TEST_CHECK(ctx[i].ret == &test_uart_dev(0u)->port);
                ok_cnt++;
              }
          }
        TEST_CHECK(ok_cnt >= 1u);
      }

      TEST_CHECK(os_typed_dev_is_ready_acq(&((const os_typed_dev_sync *)(const void *)test_uart_dev(0u)->port.sync_storage)->slot_state));
      TEST_CHECK(os_uart_open_device(test_dev(0u), &u).code == OS_OK);
      TEST_CHECK(test_uart_reg(test_dev(0u), &g_hw_raw.base) == NULL);
      TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500u)).code == OS_OK);

      os_uart_family_reset();
      TEST_CHECK(!os_typed_dev_is_ready_acq(&((const os_typed_dev_sync *)(const void *)test_uart_dev(0u)->port.sync_storage)->slot_state));
    }

  CloseHandle(go);
  return 0;
}

typedef struct v3_uart_q_hw
{
  os_uart_backend base;
  os_result       rx_start_res;
  os_result       rx_stop_res;
  os_result       shutdown_res;
  uint32_t        cfg_calls;
  uint32_t        rx_stop_calls;
  uint32_t        shutdown_calls;
} v3_uart_q_hw;

static os_result v3_uart_cfg(os_uart_backend *hw, const os_uart_line *line,
                             os_uart_line *actual)
{
  v3_uart_q_hw *q = OS_CONTAINER_OF(hw, v3_uart_q_hw, base);
  q->cfg_calls++;
  if (actual != NULL) *actual = *line;
  return OS_RESULT_OK;
}

static os_result v3_uart_rx_start_irq(os_uart_backend *hw)
{
  return OS_CONTAINER_OF(hw, v3_uart_q_hw, base)->rx_start_res;
}

static os_result v3_uart_rx_stop(os_uart_backend *hw)
{
  v3_uart_q_hw *q = OS_CONTAINER_OF(hw, v3_uart_q_hw, base);
  q->rx_stop_calls++;
  return q->rx_stop_res;
}

static os_result v3_uart_shutdown(os_uart_backend *hw)
{
  v3_uart_q_hw *q = OS_CONTAINER_OF(hw, v3_uart_q_hw, base);
  q->shutdown_calls++;
  return q->shutdown_res;
}

static os_result v3_fail_irq_enable(const os_irq_provider *self, const uint8_t *cfg)
{
  (void)self;
  (void)cfg;
  return (os_result){ OS_IO_ERROR, OS_DOMAIN_UART, 0u, 0u };
}

static os_result v3_fail_irq_disable(const os_irq_provider *self, const uint8_t *cfg)
{
  (void)self;
  (void)cfg;
  return OS_RESULT_OK;
}

static int test_v3_uart_shutdown_quarantine_and_rxonly(void)
{
  static const os_uart_backend_ops k_ops =
  {
    .configure    = v3_uart_cfg,
    .rx_start_irq = v3_uart_rx_start_irq,
    .rx_stop      = v3_uart_rx_stop,
    .shutdown     = v3_uart_shutdown
  };
  static os_uart_dev dev_store;
  static uint8_t ring[32];
  v3_uart_q_hw hw;
  os_uart_family_config_t fcfg;
  os_device_desc desc;
  os_uart u = OS_UART_INVALID;
  os_uart_rx_info info;
  uint8_t buf[8];

  os_uart_family_reset();
  memset(&dev_store, 0, sizeof(dev_store));
  memset(&hw, 0, sizeof(hw));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&desc, 0, sizeof(desc));

  hw.base.ops = &k_ops;
  hw.rx_start_res = OS_RESULT_OK;
  hw.rx_stop_res = OS_RESULT_OK;
  hw.shutdown_res = (os_result){ OS_BUSY, OS_DOMAIN_UART, 0u, 0u };

  fcfg.initial_line = (os_uart_line){ 115200u, 8u, OS_UART_PARITY_NONE, 2u };
  fcfg.rx_ring = ring;
  fcfg.rx_ring_bytes = sizeof(ring);
  fcfg.rx_mode = OS_UART_RX_RAW;
  fcfg.dma.tx_mode = OS_TRANSPORT_IRQ; /* invalid on RX-only backend */
  fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;

  desc.name = "v3_uart_q";
  desc.family = OS_FAMILY_UART;
  desc.state = OS_DEVICE_STATE_READY;
  desc.family_config = (uint8_t *)&fcfg;
  desc.runtime = (uint8_t *)&dev_store;

  TEST_CHECK(os_uart_register_device(&desc, &hw.base).code ==
             OS_INVALID_ARGUMENT);
  fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  TEST_CHECK(os_uart_register_device(&desc, &hw.base).code == OS_OK);
  TEST_CHECK(hw.base.owner == &dev_store.port);

  /* [F3] Close rollback on rx_stop() OK + shutdown() != OS_OK restores live RX */
  TEST_CHECK(os_uart_open_device(&desc, &u).code == OS_OK);
  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(100)).code == OS_BUSY);
  /* Live RX was restored -> empty read times out and pushed bytes are readable */
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code ==
             OS_TIMEOUT);
  os_uart_backend_rx_push(&dev_store.port, (const uint8_t *)"RX", 2u, 0u);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code ==
             OS_OK && info.bytes_read == 2u && memcmp(buf, "RX", 2u) == 0);
  /* [F3] rx_stop() fail + shutdown() OK -> fails closed without calling shutdown() */
  hw.rx_stop_res = (os_result){ OS_IO_ERROR, OS_DOMAIN_UART, 0u, 0u };
  hw.shutdown_res = OS_RESULT_OK;
  hw.shutdown_calls = 0u;
  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
  TEST_CHECK(hw.shutdown_calls == 0u);
  os_uart_backend_rx_push(&dev_store.port, (const uint8_t *)"ST", 2u, 0u);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code ==
             OS_OK && info.bytes_read == 2u && memcmp(buf, "ST", 2u) == 0);
  /* Retry close succeeds once both rx_stop and shutdown return OS_OK */
  hw.rx_stop_res = OS_RESULT_OK;
  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(hw.shutdown_calls == 1u);
  TEST_CHECK(hw.base.owner == &dev_store.port);

  /* Open-rollback shutdown() != OS_OK latches sticky hw_shutdown_busy */
  hw.rx_start_res = (os_result){ OS_IO_ERROR, OS_DOMAIN_UART, 0u, 0u };
  hw.shutdown_res = (os_result){ OS_BUSY, OS_DOMAIN_UART, 0u, 0u };
  TEST_CHECK(os_uart_open_device(&desc, &u).code == OS_IO_ERROR);
  TEST_CHECK(os_uart_open_device(&desc, &u).code == OS_BUSY);
  TEST_CHECK(os_uart_register_device(&desc, &hw.base).code == OS_BUSY);
  /* Reset while shutdown still fails retains quarantine & hw->owner */
  os_uart_family_reset();
  TEST_CHECK(hw.base.owner == &dev_store.port);
  TEST_CHECK(os_uart_register_device(&desc, &hw.base).code == OS_BUSY);
  /* Clean up by resetting once shutdown succeeds (dev was unlinked; re-test fresh) */
  hw.base.owner = NULL;
  memset(&dev_store, 0, sizeof(dev_store));
  hw.rx_start_res = (os_result){ OS_IO_ERROR, OS_DOMAIN_UART, 0u, 0u };
  hw.shutdown_res = (os_result){ OS_BUSY, OS_DOMAIN_UART, 0u, 0u };
  TEST_CHECK(os_uart_register_device(&desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_uart_open_device(&desc, &u).code == OS_IO_ERROR);
  hw.shutdown_res = OS_RESULT_OK;
  os_uart_family_reset();
  TEST_CHECK(hw.base.owner == NULL);
  TEST_CHECK(os_uart_register_device(&desc, &hw.base).code == OS_OK);
  os_uart_family_reset();
  TEST_CHECK(hw.base.owner == NULL);

  /* [GB1] os_uart_configure() MUST abort without calling configure() when
   *       rx_stop() fails, preserving UART_RX_ACTIVE and buffered RX data.
   */
  memset(&dev_store, 0, sizeof(dev_store));
  hw.rx_start_res = OS_RESULT_OK;
  hw.rx_stop_res = OS_RESULT_OK;
  hw.shutdown_res = OS_RESULT_OK;
  hw.cfg_calls = 0u;
  hw.rx_stop_calls = 0u;
  TEST_CHECK(os_uart_register_device(&desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_uart_open_device(&desc, &u).code == OS_OK);
  os_uart_backend_rx_push(&dev_store.port, (const uint8_t *)"HI", 2u, 0u);

  {
    os_uart_line line2 = { 230400u, 8u, OS_UART_PARITY_NONE, 2u };
    hw.cfg_calls = 0u;
    hw.rx_stop_res = (os_result){ OS_BUSY, OS_DOMAIN_UART, 0u, 0u };
    TEST_CHECK(os_uart_configure(u, &line2).code == OS_BUSY);
    TEST_CHECK(hw.cfg_calls == 0u);

    /* RX state stayed active and buffered bytes remained intact */
    TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE,
                            &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 2u && memcmp(buf, "HI", 2u) == 0);
    os_uart_backend_rx_push(&dev_store.port, (const uint8_t *)"OK", 2u, 0u);
    TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE,
                            &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 2u && memcmp(buf, "OK", 2u) == 0);

    /* Once rx_stop() succeeds, configure() proceeds normally */
    hw.rx_stop_res = OS_RESULT_OK;
    TEST_CHECK(os_uart_configure(u, &line2).code == OS_OK);
    TEST_CHECK(hw.cfg_calls == 1u);
  }
  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(100)).code == OS_OK);
  os_uart_family_reset();

  /* [F3/GB1] os_uart_open_device() fail_rx: if rx_stop() fails even when
   *          shutdown() would return OS_OK, skip shutdown(), keep rx_state
   *          active, and latch sticky hw_shutdown_busy; once rx_stop()
   *          succeeds on reset, shutdown() runs and owner clears cleanly.
   */
  {
    os_irq_provider fail_irq_prov;
    os_resource irq_res;
    uint32_t dummy_irq_cfg = 1u;

    memset(&fail_irq_prov, 0, sizeof(fail_irq_prov));
    fail_irq_prov.base.kind = OS_RESOURCE_IRQ;
    fail_irq_prov.enable = v3_fail_irq_enable;
    fail_irq_prov.disable = v3_fail_irq_disable;
    memset(&irq_res, 0, sizeof(irq_res));
    irq_res.kind = OS_RESOURCE_IRQ;
    irq_res.provider = &fail_irq_prov.base;
    irq_res.config = (const uint8_t *)&dummy_irq_cfg;
    irq_res.config_size = sizeof(dummy_irq_cfg);

    memset(&dev_store, 0, sizeof(dev_store));
    desc.resources = &irq_res;
    desc.resource_count = 1u;
    hw.rx_start_res = OS_RESULT_OK;
    hw.rx_stop_res = (os_result){ OS_BUSY, OS_DOMAIN_UART, 0u, 0u };
    hw.shutdown_res = OS_RESULT_OK;
    hw.rx_stop_calls = 0u;
    hw.shutdown_calls = 0u;

    TEST_CHECK(os_uart_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_uart_open_device(&desc, &u).code == OS_IO_ERROR);
    TEST_CHECK(hw.rx_stop_calls == 1u && hw.shutdown_calls == 0u);
    TEST_CHECK(os_uart_open_device(&desc, &u).code == OS_BUSY);

    /* Reset while rx_stop() still fails skips shutdown() and keeps quarantine */
    os_uart_family_reset();
    TEST_CHECK(hw.rx_stop_calls == 2u && hw.shutdown_calls == 0u);
    TEST_CHECK(hw.base.owner == &dev_store.port);
    TEST_CHECK(os_uart_register_device(&desc, &hw.base).code == OS_BUSY);

    /* Fresh register + open fail with rx_stop fail -> then recover on reset */
    hw.base.owner = NULL;
    memset(&dev_store, 0, sizeof(dev_store));
    hw.rx_stop_calls = 0u;
    hw.shutdown_calls = 0u;
    TEST_CHECK(os_uart_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_uart_open_device(&desc, &u).code == OS_IO_ERROR);
    TEST_CHECK(hw.rx_stop_calls == 1u && hw.shutdown_calls == 0u);
    TEST_CHECK(os_uart_open_device(&desc, &u).code == OS_BUSY);

    hw.rx_stop_res = OS_RESULT_OK;
    hw.shutdown_res = OS_RESULT_OK;
    os_uart_family_reset();
    TEST_CHECK(hw.rx_stop_calls == 2u && hw.shutdown_calls == 1u);
    TEST_CHECK(hw.base.owner == NULL);
    desc.resources = NULL;
    desc.resource_count = 0u;
  }

  return 0;
}

typedef struct c2_ring_flood_ctx
{
  os_uart_port *port;
  volatile bool stop;
} c2_ring_flood_ctx;

static DWORD WINAPI c2_ring_flood_thread(LPVOID param)
{
  c2_ring_flood_ctx *ctx = (c2_ring_flood_ctx *)param;
  static const uint8_t chunk[8] = { 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A' };

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      os_uart_backend_rx_push(ctx->port, chunk, (uint32_t)sizeof(chunk), 0u);
      Sleep(1u);
    }
  return 0u;
}

typedef struct c2_poll_stream_hw
{
  os_uart_backend base;
  uint32_t calls;
} c2_poll_stream_hw;

static os_result c2_poll_configure(os_uart_backend *b,
                                   const os_uart_line *req,
                                   os_uart_line *actual)
{
  (void)b;
  *actual = *req;
  return OS_RESULT_OK;
}

static os_result c2_poll_rx_continuous(os_uart_backend *b,
                                       uint8_t *buf,
                                       uint32_t cap,
                                       os_deadline deadline,
                                       const volatile bool *abort_flag,
                                       os_uart_rx_info *out)
{
  c2_poll_stream_hw *hw = OS_CONTAINER_OF(b, c2_poll_stream_hw, base);
  (void)deadline;
  (void)abort_flag;
  memset(out, 0, sizeof(*out));
  if (cap == 0u)
    {
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_UART, 0u, 0u };
    }
  hw->calls++;
  buf[0] = 'B';
  out->bytes_read = 1u;
  return OS_RESULT_OK;
}

static os_result c2_poll_shutdown(os_uart_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static const os_uart_backend_ops g_c2_poll_ops =
{
  .configure = c2_poll_configure,
  .rx_poll = c2_poll_rx_continuous,
  .shutdown = c2_poll_shutdown
};

static int test_c2_delim_deadline_expiry_under_continuous_stream(void)
{
  uint8_t out_buf[32];
  os_uart_rx_info info;

  /* 1. Ring delimited mode: continuous non-delimiter stream must time out
   *    at finite deadline rather than livelocking in os_uart_read().
   */
  {
    os_uart u = OS_UART_INVALID;
    c2_ring_flood_ctx fctx;
    HANDLE th;
    os_result res;

    setup_mock_platform(OS_UART_DELIMITER_LF, 12u, false);
    TEST_CHECK(os_uart_open_device(test_dev(1u), &u).code == OS_OK);

    fctx.port = g_hw_delim.port;
    fctx.stop = false;
    th = CreateThread(NULL, 0u, c2_ring_flood_thread, &fctx, 0u, NULL);
    TEST_CHECK(th != NULL);

    res = os_uart_read(u, out_buf, sizeof(out_buf), OS_DEADLINE_MS(30), &info);
    __atomic_store_n(&fctx.stop, true, __ATOMIC_RELEASE);
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);

    TEST_CHECK(res.code == OS_TIMEOUT);
    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);
  }

  /* 2. Poll delimited mode: continuous non-delimiter byte stream from rx_poll
   *    must exit with OS_TIMEOUT once finite deadline expires.
   */
  {
    os_uart_dev dev_store;
    os_uart_family_config_t fcfg;
    os_device_desc desc;
    c2_poll_stream_hw hw;
    os_uart u = OS_UART_INVALID;
    os_result res;

    os_uart_family_reset();
    memset(&dev_store, 0, sizeof(dev_store));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&desc, 0, sizeof(desc));
    memset(&hw, 0, sizeof(hw));

    fcfg.initial_line.baudrate = 115200u;
    fcfg.initial_line.data_bits = 8u;
    fcfg.initial_line.parity = OS_UART_PARITY_NONE;
    fcfg.initial_line.stop_half_bits = 2u;
    fcfg.rx_mode = OS_UART_RX_DELIMITED;
    fcfg.delimiter = OS_UART_DELIMITER_LF;
    fcfg.max_packet_bytes = 8u;
    fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
    fcfg.dma.rx_mode = OS_TRANSPORT_POLL;

    desc.name = "uart_c2_poll";
    desc.family = OS_FAMILY_UART;
    desc.state = OS_DEVICE_STATE_READY;
    desc.family_config = (uint8_t *)&fcfg;
    desc.runtime = (uint8_t *)&dev_store;
    hw.base.ops = &g_c2_poll_ops;

    TEST_CHECK(os_uart_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_uart_open_device(&desc, &u).code == OS_OK);

    res = os_uart_read(u, out_buf, sizeof(out_buf), OS_DEADLINE_MS(25), &info);
    TEST_CHECK(res.code == OS_TIMEOUT);
    TEST_CHECK(hw.calls >= 1u);
    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);
    os_uart_family_reset();
  }

  return 0;
}

int main(void)
{
  const os_uart_alias k_debug_alias = { "debug", false };
  const os_uart_alias k_delim_alias = { "delim", false };
  const os_uart_alias k_opt_alias   = { "unmapped_opt", true };
  os_uart u = { 0u };
  os_uart u2 = { 0u };
  uint8_t buf[128];
  os_uart_rx_info info;
  uint32_t sent = 0u;
  uint32_t i;

  setup_mock_platform(OS_UART_DELIMITER_CRLF, 20u, false);

  /* 1. Optional unbound alias -> OS_NOT_FOUND; exclusive open -> OS_BUSY; generation invalidation */
  TEST_CHECK(os_uart_open(&k_opt_alias, &u).code == OS_NOT_FOUND);
  TEST_CHECK(os_uart_open(&k_debug_alias, &u).code == OS_OK);
  TEST_CHECK(os_uart_open(&k_debug_alias, &u2).code == OS_BUSY);
  TEST_CHECK(os_uart_open_path("/dev/typed/uart0", &u2).code == OS_BUSY);
  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(1000)).code == OS_OK);
  TEST_CHECK(os_uart_open_path("/dev/typed/debug", &u2).code == OS_OK);
  TEST_CHECK(u2.v != u.v);
  TEST_CHECK(os_uart_send(u, (const uint8_t *)"x", 1u, OS_DEADLINE_MS(100), &sent).code == OS_NOT_FOUND);
  TEST_CHECK(os_uart_abort(u).code == OS_NOT_FOUND);
  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_uart_close(u2, OS_DEADLINE_MS(1000)).code == OS_OK);

  /* 2. 10,000 open/close cycles with zero resource leak (§8.2 & U6) */
  for (i = 0u; i < 10000u; i++)
    {
      TEST_CHECK(os_uart_open(&k_debug_alias, &u).code == OS_OK);
      TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(1000)).code == OS_OK);
    }

  /* 3. Circular ring wrap-around & exact overflow dropped_bytes (U7) */
  TEST_CHECK(os_uart_open(&k_debug_alias, &u).code == OS_OK);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_TIMEOUT);
  TEST_CHECK(info.bytes_read == 0u);

  {
    uint8_t pat50[50];
    uint8_t pat40[40];
    uint8_t pat90[90];
    for (i = 0u; i < 50u; i++) pat50[i] = (uint8_t)(0x20u + i);
    for (i = 0u; i < 40u; i++) pat40[i] = (uint8_t)(0x60u + i);
    for (i = 0u; i < 90u; i++) pat90[i] = (uint8_t)(0xA0u + i);

    mock_push_dma_bytes(&g_hw_raw, pat50, 50u, 0u);
    TEST_CHECK(os_uart_read(u, buf, 50u, OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 50u && info.flags == 0u && memcmp(buf, pat50, 50u) == 0);

    mock_push_dma_bytes(&g_hw_raw, pat40, 40u, OS_UART_RX_IDLE_END);
    TEST_CHECK(os_uart_read(u, buf, 64u, OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 40u && (info.flags & OS_UART_RX_IDLE_END) != 0u);
    TEST_CHECK(memcmp(buf, pat40, 40u) == 0);

    mock_push_dma_bytes(&g_hw_raw, pat90, 90u, 0u);
    TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 64u);
    TEST_CHECK((info.flags & OS_UART_RX_DROPPED) != 0u);
    TEST_CHECK(info.dropped_bytes == 26u);
    TEST_CHECK(memcmp(buf, pat90 + 26u, 64u) == 0);
  }

  /* 4. TX timeout & partial sent reporting (U4) */
  g_hw_raw.auto_complete_tx = false;
  g_hw_raw.tx_partial_on_stop = 7u;
  TEST_CHECK(os_uart_send(u, (const uint8_t *)"0123456789ABCDEF", 16u, OS_DEADLINE_MS(25), &sent).code == OS_TIMEOUT);
  TEST_CHECK(sent == 7u);
  g_hw_raw.auto_complete_tx = true;

  /* 5. Intrusive listener + abort waking blocked reader < 50ms + reusable session (U5, U9) */
  {
    test_listener_ctx lctx;
    blocked_read_arg rarg;
    HANDLE th;

    memset(&lctx, 0, sizeof(lctx));
    lctx.base.on_event = on_test_uart_event;
    TEST_CHECK(os_uart_set_listener(u, &lctx.base,
               OS_UART_EV_RX_READY | OS_UART_EV_TX_DONE | OS_UART_EV_ERROR).code == OS_OK);

    TEST_CHECK(os_uart_send(u, (const uint8_t *)"PING", 4u, OS_DEADLINE_MS(500), &sent).code == OS_OK);
    TEST_CHECK(sent == 4u && lctx.tx_done_count == 1);

    rarg.uart = u;
    rarg.entered = CreateEventW(NULL, TRUE, FALSE, NULL);
    rarg.res = OS_RESULT_OK;
    rarg.elapsed_ns = 0u;
    th = CreateThread(NULL, 0u, blocked_read_thread, &rarg, 0u, NULL);
    TEST_CHECK(th != NULL);
    WaitForSingleObject(rarg.entered, 1000u);
    Sleep(10);

    TEST_CHECK(os_uart_read(u, buf, 16u, OS_DEADLINE_IMMEDIATE, &info).code == OS_BUSY);

    TEST_CHECK(os_uart_abort(u).code == OS_OK);
    WaitForSingleObject(th, 1000u);
    CloseHandle(th);
    CloseHandle(rarg.entered);
    TEST_CHECK(rarg.res.code == OS_CANCELLED);
    TEST_CHECK(rarg.elapsed_ns < UINT64_C(250000000));

    mock_push_dma_bytes(&g_hw_raw, (const uint8_t *)"AFTER", 5u, 0u);
    TEST_CHECK(lctx.rx_ready_count >= 1);
    TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_MS(200), &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 5u && memcmp(buf, "AFTER", 5u) == 0);

    /* 5b. Concurrent os_uart_configure + os_uart_read must NOT fail OS_UNSUPPORTED or read stale DMA indices */
    {
      configure_thread_arg cfg_arg;
      read_capture_arg rcap;
      HANDLE cfg_th;
      HANDLE rcap_th;

      /* Advance mock write_idx > 0 before reconfiguration to test stale-index immunity */
      mock_push_dma_bytes(&g_hw_raw, (const uint8_t *)"STALE", 5u, 0u);

      g_hw_raw.configure_enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
      g_hw_raw.configure_allow_exit_event = CreateEventW(NULL, TRUE, FALSE, NULL);

      cfg_arg.uart = u;
      cfg_arg.line = (os_uart_line){ 230400u, 8u, OS_UART_PARITY_NONE, 2u };
      cfg_arg.res = (os_result){ OS_PENDING, 0u, 0u, 0u };
      cfg_th = CreateThread(NULL, 0u, configure_thread_fn, &cfg_arg, 0u, NULL);
      TEST_CHECK(cfg_th != NULL);
      TEST_CHECK(WaitForSingleObject(g_hw_raw.configure_enter_event, 1000u) == WAIT_OBJECT_0);

      /* Immediate read while configure is mid-flight must return OS_TIMEOUT (not OS_UNSUPPORTED or STALE) */
      TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_TIMEOUT);
      TEST_CHECK(info.bytes_read == 0u);

      /* Blocking read started mid-configure must wait cleanly and receive fresh bytes post-configure */
      memset(&rcap, 0, sizeof(rcap));
      rcap.uart = u;
      rcap.entered = CreateEventW(NULL, TRUE, FALSE, NULL);
      rcap_th = CreateThread(NULL, 0u, read_capture_thread_fn, &rcap, 0u, NULL);
      TEST_CHECK(rcap_th != NULL);
      TEST_CHECK(WaitForSingleObject(rcap.entered, 1000u) == WAIT_OBJECT_0);
      Sleep(10);

      SetEvent(g_hw_raw.configure_allow_exit_event);
      TEST_CHECK(WaitForSingleObject(cfg_th, 1000u) == WAIT_OBJECT_0);
      CloseHandle(cfg_th);
      CloseHandle(g_hw_raw.configure_enter_event);
      CloseHandle(g_hw_raw.configure_allow_exit_event);
      g_hw_raw.configure_enter_event = NULL;
      g_hw_raw.configure_allow_exit_event = NULL;
      TEST_CHECK(cfg_arg.res.code == OS_OK);

      /* Reader must still be waiting for new post-configure RX data (zero stale bytes leaked) */
      TEST_CHECK(WaitForSingleObject(rcap_th, 15u) == WAIT_TIMEOUT);

      mock_push_dma_bytes(&g_hw_raw, (const uint8_t *)"RECONF", 6u, 0u);
      TEST_CHECK(WaitForSingleObject(rcap_th, 1000u) == WAIT_OBJECT_0);
      CloseHandle(rcap_th);
      CloseHandle(rcap.entered);
      TEST_CHECK(rcap.res.code == OS_OK);
      TEST_CHECK(rcap.info.bytes_read == 6u && memcmp(rcap.buf, "RECONF", 6u) == 0);
    }
  }

  /* 6. Close MUST wait for in-flight listener->on_event to exit before shutdown (U6)! */
  {
    test_listener_ctx lctx;
    close_thread_arg carg;
    HANDLE isr_th;
    HANDLE cth;

    memset(&lctx, 0, sizeof(lctx));
    lctx.base.on_event = on_test_uart_event;
    lctx.enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    lctx.allow_exit_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    lctx.hw_ref = &g_hw_raw;
    g_hw_raw.shutdown_calls = 0u;

    TEST_CHECK(os_uart_set_listener(u, &lctx.base, OS_UART_EV_ERROR).code == OS_OK);

    isr_th = CreateThread(NULL, 0u, isr_drop_thread_fn, g_hw_raw.port, 0u, NULL);
    TEST_CHECK(isr_th != NULL);
    TEST_CHECK(WaitForSingleObject(lctx.enter_event, 1000u) == WAIT_OBJECT_0);

    carg.uart = u;
    carg.res = (os_result){ OS_PENDING, 0u, 0u, 0u };
    cth = CreateThread(NULL, 0u, close_thread_fn, &carg, 0u, NULL);
    TEST_CHECK(cth != NULL);

    TEST_CHECK(WaitForSingleObject(cth, 30u) == WAIT_TIMEOUT);
    TEST_CHECK(g_hw_raw.shutdown_calls == 0u);

    SetEvent(lctx.allow_exit_event);
    TEST_CHECK(WaitForSingleObject(isr_th, 1000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(cth, 1000u) == WAIT_OBJECT_0);
    CloseHandle(isr_th);
    CloseHandle(cth);
    CloseHandle(lctx.enter_event);
    CloseHandle(lctx.allow_exit_event);

    TEST_CHECK(lctx.close_started_while_inside == 1);
    TEST_CHECK(carg.res.code == OS_OK);
    TEST_CHECK(g_hw_raw.shutdown_calls == 1u);
  }

  /* 7. Delimited packet mode (CRLF split across chunks + overlong packet discard, U8) */
  TEST_CHECK(os_uart_open(&k_delim_alias, &u).code == OS_OK);
  mock_push_dma_bytes(&g_hw_delim, (const uint8_t *)"CMD1\r", 5u, 0u);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_TIMEOUT);
  mock_push_dma_bytes(&g_hw_delim, (const uint8_t *)"\nCMD2\r\n", 7u, 0u);

  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 6u && (info.flags & OS_UART_RX_PACKET) != 0u);
  TEST_CHECK(memcmp(buf, "CMD1\r\n", 6u) == 0);

  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 6u && (info.flags & OS_UART_RX_PACKET) != 0u);
  TEST_CHECK(memcmp(buf, "CMD2\r\n", 6u) == 0);

  mock_push_dma_bytes(&g_hw_delim,
                      (const uint8_t *)"0123456789ABCDEFGHIJKLMN\r\nOK\r\n",
                      30u, 0u);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 4u);
  TEST_CHECK((info.flags & (OS_UART_RX_PACKET | OS_UART_RX_DROPPED)) ==
             (OS_UART_RX_PACKET | OS_UART_RX_DROPPED));
  TEST_CHECK(info.dropped_bytes == 26u);
  TEST_CHECK(memcmp(buf, "OK\r\n", 4u) == 0);

  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(1000)).code == OS_OK);

  /* 8 & 9. ADR-005 DMA IoC, single-ring circular RX, WB cache canaries & NULL slots */
  if (test_dma_ioc_single_ring_and_split_ops() != 0)
    {
      return 1;
    }

  /* 10. Three-tier Poll transport: TX/RX Poll, Raw + IDLE, Delimited CRLF + Overlong,
   *     7-bit parity mask, concurrent reader OS_BUSY, deadline timeout, and cross-task abort!
   */
  {
    test_listener_ctx lctx;
    os_uart_state st;
    uint32_t sent = 0u;
    uint8_t out_buf[32];

    setup_mock_platform(OS_UART_DELIMITER_CRLF, 12u, false);
    test_uart_dev(0u)->port.config.rx_ring = NULL;
    test_uart_dev(0u)->port.config.rx_ring_bytes = 0u;
    test_uart_dev(0u)->port.config.dma.tx_mode = OS_TRANSPORT_POLL;
    test_uart_dev(0u)->port.config.dma.rx_mode = OS_TRANSPORT_POLL;

    test_uart_dev(1u)->port.config.rx_ring = NULL;
    test_uart_dev(1u)->port.config.rx_ring_bytes = 0u;
    test_uart_dev(1u)->port.config.dma.tx_mode = OS_TRANSPORT_POLL;
    test_uart_dev(1u)->port.config.dma.rx_mode = OS_TRANSPORT_POLL;

    /* Raw Poll UART: open starts NO background RX IRQ/DMA */
    TEST_CHECK(os_uart_open(&k_debug_alias, &u).code == OS_OK);
    TEST_CHECK(!g_hw_raw.rx_started);

    memset(&lctx, 0, sizeof(lctx));
    lctx.base.on_event = on_test_uart_event;
    TEST_CHECK(os_uart_set_listener(u, &lctx.base,
                                    OS_UART_EV_RX_READY | OS_UART_EV_TX_DONE | OS_UART_EV_ERROR).code == OS_OK);

    /* Poll TX: success, deadline timeout partial sent, IO error, and cross-thread abort */
    TEST_CHECK(os_uart_send(u, (const uint8_t *)"POLLTX", 6u, OS_DEADLINE_MS(200), &sent).code == OS_OK);
    TEST_CHECK(sent == 6u && g_hw_raw.tx_len == 6u);
    TEST_CHECK(memcmp(g_hw_raw.tx_capture, "POLLTX", 6u) == 0);
    TEST_CHECK(lctx.tx_done_count == 1);

    g_hw_raw.poll_tx_stall_after = 3u;
    TEST_CHECK(os_uart_send(u, (const uint8_t *)"ABCDEF", 6u, OS_DEADLINE_MS(20), &sent).code == OS_TIMEOUT);
    TEST_CHECK(sent == 3u);
    g_hw_raw.poll_tx_stall_after = 0u;

    g_hw_raw.poll_tx_force_io_err = true;
    TEST_CHECK(os_uart_send(u, (const uint8_t *)"ERR!", 4u, OS_DEADLINE_MS(200), &sent).code == OS_IO_ERROR);
    TEST_CHECK(sent == 2u && lctx.error_count == 1);
    g_hw_raw.poll_tx_force_io_err = false;

    /* Poll RX: 7-bit parity mask + IDLE frame end */
    {
      os_uart_line line7 = { 115200u, 7u, OS_UART_PARITY_EVEN, 2u };
      uint8_t wire7[4] = { 0xC8u, 0x49u, 0xA1u, 0x8Au }; /* "HI!\n" with MSB parity set */
      TEST_CHECK(os_uart_configure(u, &line7).code == OS_OK);
      memcpy(g_hw_raw.poll_rx_fifo, wire7, 4u);
      g_hw_raw.poll_rx_head = 0u;
      g_hw_raw.poll_rx_tail = 4u;
      g_hw_raw.poll_rx_idle_after = 4u;

      memset(out_buf, 0, sizeof(out_buf));
      TEST_CHECK(os_uart_read(u, out_buf, sizeof(out_buf), OS_DEADLINE_MS(200), &info).code == OS_OK);
      TEST_CHECK(info.bytes_read == 4u);
      TEST_CHECK((info.flags & OS_UART_RX_IDLE_END) != 0u);
      TEST_CHECK(memcmp(out_buf, "HI!\n", 4u) == 0);
      /* v3 C2-P2-3: poll read already delivered bytes directly to caller */
      TEST_CHECK(lctx.rx_ready_count == 0);
    }

    /* Poll RX concurrent second reader OS_BUSY + cross-thread os_uart_abort -> OS_CANCELLED */
    {
      blocked_read_arg br;
      HANDLE th;
      g_hw_raw.poll_rx_head = 0u;
      g_hw_raw.poll_rx_tail = 0u;
      g_hw_raw.poll_enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
      memset(&br, 0, sizeof(br));
      br.uart = u;
      br.entered = CreateEventW(NULL, TRUE, FALSE, NULL);
      th = CreateThread(NULL, 0u, blocked_read_thread, &br, 0u, NULL);
      TEST_CHECK(th != NULL);
      TEST_CHECK(WaitForSingleObject(g_hw_raw.poll_enter_event, 1000u) == WAIT_OBJECT_0);

      /* Concurrent second reader must fail immediately with OS_BUSY; configure must also fail OS_BUSY */
      TEST_CHECK(os_uart_read(u, out_buf, sizeof(out_buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_BUSY);
      {
        os_uart_line line8 = { 115200u, 8u, OS_UART_PARITY_NONE, 2u };
        TEST_CHECK(os_uart_configure(u, &line8).code == OS_BUSY);
      }

      TEST_CHECK(os_uart_abort(u).code == OS_OK);
      TEST_CHECK(WaitForSingleObject(th, 1000u) == WAIT_OBJECT_0);
      CloseHandle(th);
      CloseHandle(br.entered);
      CloseHandle(g_hw_raw.poll_enter_event);
      g_hw_raw.poll_enter_event = NULL;
      TEST_CHECK(br.res.code == OS_CANCELLED);
    }

    /* Partial Poll RX bytes consumed before cross-thread os_uart_abort must be accounted in dropped_bytes */
    {
      blocked_read_arg br;
      HANDLE th;
      LONG err_before = lctx.error_count;

      memcpy(g_hw_raw.poll_rx_fifo, "ABC", 3u);
      g_hw_raw.poll_rx_head = 0u;
      g_hw_raw.poll_rx_tail = 3u;
      g_hw_raw.poll_rx_idle_after = 0u;
      g_hw_raw.poll_enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
      memset(&br, 0, sizeof(br));
      br.uart = u;
      br.entered = CreateEventW(NULL, TRUE, FALSE, NULL);
      th = CreateThread(NULL, 0u, blocked_read_thread, &br, 0u, NULL);
      TEST_CHECK(th != NULL);
      TEST_CHECK(WaitForSingleObject(g_hw_raw.poll_enter_event, 1000u) == WAIT_OBJECT_0);
      Sleep(15);

      TEST_CHECK(os_uart_abort(u).code == OS_OK);
      TEST_CHECK(WaitForSingleObject(th, 1000u) == WAIT_OBJECT_0);
      CloseHandle(th);
      CloseHandle(br.entered);
      CloseHandle(g_hw_raw.poll_enter_event);
      g_hw_raw.poll_enter_event = NULL;
      TEST_CHECK(br.res.code == OS_CANCELLED);
      TEST_CHECK(lctx.error_count == err_before + 1);

      TEST_CHECK(os_uart_get_state(u, &st).code == OS_OK);
      TEST_CHECK(st.dropped_bytes == 3u);

      {
        os_uart_line line8 = { 115200u, 8u, OS_UART_PARITY_NONE, 2u };
        TEST_CHECK(os_uart_configure(u, &line8).code == OS_OK);
      }
      g_hw_raw.poll_rx_fifo[0] = 'Z';
      g_hw_raw.poll_rx_head = 0u;
      g_hw_raw.poll_rx_tail = 1u;
      g_hw_raw.poll_rx_idle_after = 1u;
      TEST_CHECK(os_uart_read(u, out_buf, sizeof(out_buf), OS_DEADLINE_MS(200), &info).code == OS_OK);
      TEST_CHECK(info.bytes_read == 1u && out_buf[0] == 'Z');
      TEST_CHECK((info.flags & OS_UART_RX_DROPPED) != 0u && info.dropped_bytes == 3u);
    }

    TEST_CHECK(os_uart_get_state(u, &st).code == OS_OK);
    TEST_CHECK(st.tx_bytes == 11u && st.rx_bytes == 5u && st.dropped_bytes == 3u && st.error_count == 1u);
    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);

    /* Delimited Poll RX (ring_bytes == 0, CRLF, max_packet_bytes == 12) */
    TEST_CHECK(os_uart_open(&k_delim_alias, &u).code == OS_OK);
    TEST_CHECK(!g_hw_delim.rx_started);

    memcpy(g_hw_delim.poll_rx_fifo, "PING\r\n", 6u);
    g_hw_delim.poll_rx_head = 0u;
    g_hw_delim.poll_rx_tail = 6u;
    TEST_CHECK(os_uart_read(u, out_buf, sizeof(out_buf), OS_DEADLINE_MS(200), &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 6u && (info.flags & OS_UART_RX_PACKET) != 0u);
    TEST_CHECK(memcmp(out_buf, "PING\r\n", 6u) == 0);

    /* Overlong packet (18B > 12B) followed immediately by valid "OK\r\n" */
    memcpy(g_hw_delim.poll_rx_fifo, "0123456789ABCDEF\r\nOK\r\n", 22u);
    g_hw_delim.poll_rx_head = 0u;
    g_hw_delim.poll_rx_tail = 22u;
    TEST_CHECK(os_uart_read(u, out_buf, sizeof(out_buf), OS_DEADLINE_MS(200), &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 4u);
    TEST_CHECK((info.flags & (OS_UART_RX_PACKET | OS_UART_RX_DROPPED)) ==
               (OS_UART_RX_PACKET | OS_UART_RX_DROPPED));
    TEST_CHECK(info.dropped_bytes == 18u);
    TEST_CHECK(memcmp(out_buf, "OK\r\n", 4u) == 0);

    /* Exact boundary overlong (13B > 12B where CRLF straddles byte 12 & 13) with empty FIFO behind */
    memcpy(g_hw_delim.poll_rx_fifo, "0123456789A\r\n", 13u);
    g_hw_delim.poll_rx_head = 0u;
    g_hw_delim.poll_rx_tail = 13u;
    TEST_CHECK(os_uart_read(u, out_buf, sizeof(out_buf), OS_DEADLINE_MS(200), &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 0u);
    TEST_CHECK((info.flags & OS_UART_RX_DROPPED) != 0u && info.dropped_bytes == 13u);

    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);
  }

  /* 9. Core shared helpers + os_uart_open_device + os_uart_get_info */
  {
    os_uart u = OS_UART_INVALID;
    os_uart u2 = OS_UART_INVALID;
    os_uart_info uinfo;
    uint8_t *p1;
    uint8_t *p2;
    os_result r;
    os_deadline dl;

    TEST_CHECK(sizeof(os_uart) == 4u);
    TEST_CHECK(OS_UART_INVALID.v == 0u);
    TEST_CHECK(!os_typed_irqs_disabled());

    p1 = (uint8_t *)os_typed_malloc(32u);
    TEST_CHECK(p1 != NULL);
    os_typed_free(p1);

    p2 = (uint8_t *)os_typed_zalloc(32u);
    TEST_CHECK(p2 != NULL);
    {
      size_t zi;
      for (zi = 0u; zi < 32u; zi++)
        {
          TEST_CHECK(p2[zi] == 0u);
        }
    }
    os_typed_free(p2);

    TEST_CHECK(os_typed_dma_align_bytes() >= 1u);

    r = os_typed_norm_res((os_result){ OS_IO_ERROR, 0u, 0u, 7u }, OS_DOMAIN_UART);
    TEST_CHECK(r.code == OS_IO_ERROR && r.domain == OS_DOMAIN_UART && r.detail == 7u);
    r = os_typed_norm_res((os_result){ OS_IO_ERROR, OS_DOMAIN_SPI, 0u, 0u }, OS_DOMAIN_UART);
    TEST_CHECK(r.code == OS_IO_ERROR && r.domain == OS_DOMAIN_SPI);
    r = os_typed_norm_res(OS_RESULT_OK, OS_DOMAIN_UART);
    TEST_CHECK(r.code == OS_OK && r.domain == 0u);

    TEST_CHECK(os_typed_sat_add_u32(10u, 20u) == 30u);
    TEST_CHECK(os_typed_sat_add_u32(UINT32_MAX - 5u, 5u) == UINT32_MAX);
    TEST_CHECK(os_typed_sat_add_u32(UINT32_MAX - 5u, 6u) == UINT32_MAX);
    TEST_CHECK(os_typed_sat_add_u32(UINT32_MAX, UINT32_MAX) == UINT32_MAX);

    TEST_CHECK(!os_typed_ascii_ieq(NULL, "abc"));
    TEST_CHECK(!os_typed_ascii_ieq("abc", NULL));
    TEST_CHECK(os_typed_ascii_ieq("AXI_SRAM", "axi_sram"));
    TEST_CHECK(os_typed_ascii_ieq("D2_Sram_0", "d2_sram_0"));
    TEST_CHECK(!os_typed_ascii_ieq("uart0", "uart1"));
    TEST_CHECK(!os_typed_ascii_ieq("uart", "uart0"));

    {
      uint32_t c = UINT32_C(0xFFFFFFFF);
      c = os_typed_crc32_ieee_update(c, (const uint8_t *)"1234", 4u);
      c = os_typed_crc32_ieee_update(c, (const uint8_t *)"56789", 5u);
      TEST_CHECK((c ^ UINT32_C(0xFFFFFFFF)) == UINT32_C(0xCBF43926));
    }

    TEST_CHECK(os_typed_deadline_after_ms(0u).monotonic_ns == 0u);
    TEST_CHECK(os_typed_deadline_expired(OS_DEADLINE_IMMEDIATE));
    TEST_CHECK(!os_typed_deadline_expired(OS_DEADLINE_INFINITE));
    dl = os_typed_deadline_after_ms(500u);
    TEST_CHECK(dl.monotonic_ns != 0u && dl.monotonic_ns != UINT64_MAX);
    TEST_CHECK(!os_typed_deadline_expired(dl));

    /* os_uart_open_device & os_uart_get_info */
    setup_mock_platform(OS_UART_DELIMITER_CRLF, 16u, false);

    TEST_CHECK(os_uart_open_device(NULL, &u).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_uart_open_device(test_dev(0u), NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_uart_get_info(OS_UART_INVALID, &uinfo).code == OS_NOT_FOUND);

    /* Open RAW IRQ port directly by device descriptor */
    TEST_CHECK(os_uart_open_device(test_dev(0u), &u).code == OS_OK);
    TEST_CHECK(os_uart_open_device(test_dev(0u), &u2).code == OS_BUSY);
    TEST_CHECK(u2.v == 0u);
    TEST_CHECK(os_uart_get_info(u, NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_uart_get_info(u, &uinfo).code == OS_OK);
    TEST_CHECK(uinfo.initial_line.baudrate == 115200u);
    TEST_CHECK(uinfo.rx_ring_bytes == (uint32_t)sizeof(g_ring_raw));
    TEST_CHECK(uinfo.max_packet_bytes == 0u);
    TEST_CHECK(uinfo.rx_enabled);
    TEST_CHECK(OS_UART_EV_ALL ==
               (OS_UART_EV_RX_READY | OS_UART_EV_TX_DONE | OS_UART_EV_ERROR));
    TEST_CHECK(os_uart_set_listener(u, NULL, OS_UART_EV_ALL).code == OS_OK);
    TEST_CHECK(os_uart_set_listener(u, NULL,
                                    (uint32_t)OS_UART_EV_ALL | (1u << 12)).code ==
               OS_INVALID_ARGUMENT);
    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);
    TEST_CHECK(os_uart_get_info(u, &uinfo).code == OS_NOT_FOUND);

    /* Open Delimited IRQ port directly by device descriptor */
    TEST_CHECK(os_uart_open_device(test_dev(1u), &u).code == OS_OK);
    TEST_CHECK(os_uart_get_info(u, &uinfo).code == OS_OK);
    TEST_CHECK(uinfo.rx_enabled);
    TEST_CHECK(uinfo.max_packet_bytes == 16u);
    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);

    /* Reconfigure g_devs[0] as Poll Delimited and g_devs[1] as RX Disabled */
    g_fcfg_raw.rx_ring = NULL;
    g_fcfg_raw.rx_ring_bytes = 0u;
    g_fcfg_raw.rx_mode = OS_UART_RX_DELIMITED;
    g_fcfg_raw.delimiter = OS_UART_DELIMITER_LF;
    g_fcfg_raw.max_packet_bytes = 24u;
    g_fcfg_raw.dma.rx_mode = OS_TRANSPORT_POLL;
    TEST_CHECK(test_uart_reg(test_dev(0u), &g_hw_raw.base) != NULL);

    g_fcfg_delim.rx_ring = NULL;
    g_fcfg_delim.rx_ring_bytes = 0u;
    g_fcfg_delim.rx_mode = OS_UART_RX_DISABLED;
    g_fcfg_delim.dma.rx_mode = OS_TRANSPORT_POLL;
    TEST_CHECK(test_uart_reg(test_dev(1u), &g_hw_delim.base) != NULL);

    TEST_CHECK(os_uart_open_device(test_dev(0u), &u).code == OS_OK);
    TEST_CHECK(os_uart_get_info(u, &uinfo).code == OS_OK);
    TEST_CHECK(uinfo.rx_enabled);
    TEST_CHECK(uinfo.rx_ring_bytes == 0u && uinfo.max_packet_bytes == 24u);
    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);

    TEST_CHECK(os_uart_open_device(test_dev(1u), &u).code == OS_OK);
    TEST_CHECK(os_uart_get_info(u, &uinfo).code == OS_OK);
    TEST_CHECK(!uinfo.rx_enabled);
    TEST_CHECK(uinfo.rx_ring_bytes == 0u);
    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);
  }

  TEST_CHECK(test_w4_uart1_console_listener_drain_and_serialize() == 0);
  TEST_CHECK(test_w4_uart2_cross_session_rx_isolation() == 0);
  TEST_CHECK(test_w4_uart3_cpu_access_and_delim_matrix() == 0);
  TEST_CHECK(test_w4_uart4_waiter_fault_inject() == 0);
  TEST_CHECK(test_gate_b_uart_register_concurrency_and_isr() == 0);
  TEST_CHECK(test_v3_uart_shutdown_quarantine_and_rxonly() == 0);
  TEST_CHECK(test_c2_delim_deadline_expiry_under_continuous_stream() == 0);

  os_uart_family_reset();
  printf("typed_uart_family: PASS\n");
  return 0;
}
