#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <drivers/typed/core/internal.h>
#include <nuttx/irq.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>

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

static void sim_uart_invalidate(uintptr_t addr, size_t len)
{
  uintptr_t base = (uintptr_t)g_sim_wb_cpu;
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
  HANDLE poll_enter_event;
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
static os_uart_dev g_uart_devs[2];
static os_uart_family_config_t g_fcfg_raw;
static os_uart_family_config_t g_fcfg_delim;
static os_device_desc g_devs[2];
static os_alias_entry g_aliases[3];

static os_result dummy_probe(const os_device_desc *d, const uint8_t *c)
{
  (void)c;
  if (strcmp(d->name, "uart0") == 0)
    {
      g_hw_raw.port = os_uart_backend_register(d, &g_hw_raw.base);
      return g_hw_raw.port != NULL ? OS_RESULT_OK :
             (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_UART, 0u, 0u };
    }
  g_hw_delim.port = os_uart_backend_register(d, &g_hw_delim.base);
  return g_hw_delim.port != NULL ? OS_RESULT_OK :
         (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_UART, 0u, 0u };
}

static const os_driver g_dummy_drv = { "dummy_uart", dummy_probe, 0u, 1u, 0u, 0u };
static const os_driver_entry g_drv_entries[1] = { { "test,uart", &g_dummy_drv, NULL, 0u, NULL, 0u, 0u } };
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
    .dev_pool = (uint8_t *)g_uart_devs,
    .dev_stride = sizeof(os_uart_dev),
    .dev_capacity = 2u,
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
        .rx_max_step_bytes = 65535u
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
    static _Alignas(8) uint8_t arena[1024];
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

    g_aliases[0] = (os_alias_entry){ "debug", OS_FAMILY_UART, false, NULL };
    g_aliases[1] = (os_alias_entry){ "delim", OS_FAMILY_UART, false, NULL };
    g_aliases[2] = (os_alias_entry){ "unmapped_opt", OS_FAMILY_UART, true, NULL };

    memset(&bd, 0, sizeof(bd));
    bd.drivers = g_drv_entries;
    bd.driver_count = 1u;
    bd.families = g_fam_entries;
    bd.family_count = 1u;
    bd.devices = g_devs;
    bd.device_capacity = 2u;
    bd.config_arena = arena;
    bd.config_arena_bytes = sizeof(arena);
    bd.aliases = g_aliases;
    bd.alias_count = 3u;
    bd.system_clock_hz = UINT64_C(550000000);

    (void)os_platform_boot(blob, tot, &bd);
    g_devs[0].family_config = (uint8_t *)&g_fcfg_raw;
    g_devs[1].family_config = (uint8_t *)&g_fcfg_delim;
    g_hw_raw.port = os_uart_backend_register(&g_devs[0], &g_hw_raw.base);
    g_hw_delim.port = os_uart_backend_register(&g_devs[1], &g_hw_delim.base);
    g_devs[0].state = OS_DEVICE_STATE_READY;
    g_devs[1].state = OS_DEVICE_STATE_READY;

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

    tmp_hw.ops = &irq_only_ops;
    TEST_CHECK(os_uart_backend_register(&tmp_desc, &tmp_hw) == NULL);

    tmp_hw.ops = &poll_only_ops;
    TEST_CHECK(os_uart_backend_register(&tmp_desc, &tmp_hw) == NULL);

    tmp_hw.ops = &dma_only_ops;
    TEST_CHECK(os_uart_backend_register(&tmp_desc, &tmp_hw) != NULL);
    os_uart_family_reset();

    /* Poll RX must reject non-zero rx_ring and accept ringless rx_ring == NULL */
    memset(&tmp_dev, 0, sizeof(tmp_dev));
    tmp_cfg.dma.tx_mode = OS_TRANSPORT_POLL;
    tmp_cfg.dma.rx_mode = OS_TRANSPORT_POLL;
    tmp_hw.ops = &poll_only_ops;
    TEST_CHECK(os_uart_backend_register(&tmp_desc, &tmp_hw) == NULL);

    tmp_cfg.rx_ring = NULL;
    tmp_cfg.rx_ring_bytes = 0u;
    TEST_CHECK(os_uart_backend_register(&tmp_desc, &tmp_hw) != NULL);
    os_uart_family_reset();
  }

  setup_mock_platform(OS_UART_DELIMITER_CRLF, 20u, true);

  /* 1. TX-only UART (rx_mode == OS_UART_RX_DISABLED, rx_ring_bytes == 0):
   *    rx_started is false, read -> OS_UNSUPPORTED, multi-chunk DMA TX from DTCM works!
   */
  g_uart_devs[0].port.config.rx_mode = OS_UART_RX_DISABLED;
  g_uart_devs[0].port.config.rx_ring = NULL;
  g_uart_devs[0].port.config.rx_ring_bytes = 0u;
  g_uart_devs[0].port.config.dma.rx_mode = OS_TRANSPORT_POLL;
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

    g_uart_devs[0].port.config.dma.tx_align_bytes = 4u;
    g_hw_raw.tx_len = 0u;
    g_hw_raw.tx_dma_chunks = 0u;
    TEST_CHECK(os_uart_send(u, tx7, 7u, OS_DEADLINE_MS(500), &sent).code == OS_OK);
    TEST_CHECK(sent == 7u && g_hw_raw.tx_len == 7u);
    TEST_CHECK(memcmp(g_hw_raw.tx_capture, tx7, 7u) == 0);
    g_uart_devs[0].port.config.dma.tx_align_bytes = 1u;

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
    g_uart_devs[0].port.config.rx_ring = NULL;
    g_uart_devs[0].port.config.rx_ring_bytes = 0u;
    g_uart_devs[0].port.config.dma.tx_mode = OS_TRANSPORT_POLL;
    g_uart_devs[0].port.config.dma.rx_mode = OS_TRANSPORT_POLL;

    g_uart_devs[1].port.config.rx_ring = NULL;
    g_uart_devs[1].port.config.rx_ring_bytes = 0u;
    g_uart_devs[1].port.config.dma.tx_mode = OS_TRANSPORT_POLL;
    g_uart_devs[1].port.config.dma.rx_mode = OS_TRANSPORT_POLL;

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
      TEST_CHECK(lctx.rx_ready_count == 1);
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
    sem_t sem;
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

    TEST_CHECK(nxsem_init(&sem, 0, 0) == 0);
    os_typed_sem_post_n(NULL, 3u);
    os_typed_sem_post_n(&sem, 0u);
    TEST_CHECK(nxsem_trywait(&sem) != 0);
    os_typed_sem_post_n(&sem, 3u);
    TEST_CHECK(nxsem_trywait(&sem) == 0);
    TEST_CHECK(nxsem_trywait(&sem) == 0);
    TEST_CHECK(nxsem_trywait(&sem) == 0);
    TEST_CHECK(nxsem_trywait(&sem) != 0);
    (void)nxsem_destroy(&sem);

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

    TEST_CHECK(os_typed_crc32_ieee((const uint8_t *)"", 0u) == 0u);
    TEST_CHECK(os_typed_crc32_ieee((const uint8_t *)"123456789", 9u) ==
               UINT32_C(0xCBF43926));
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
    TEST_CHECK(os_uart_open_device(&g_devs[0], NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_uart_get_info(OS_UART_INVALID, &uinfo).code == OS_NOT_FOUND);

    /* Open RAW IRQ port directly by device descriptor */
    TEST_CHECK(os_uart_open_device(&g_devs[0], &u).code == OS_OK);
    TEST_CHECK(os_uart_open_device(&g_devs[0], &u2).code == OS_BUSY);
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
    TEST_CHECK(os_uart_open_device(&g_devs[1], &u).code == OS_OK);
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
    TEST_CHECK(os_uart_backend_register(&g_devs[0], &g_hw_raw.base) != NULL);

    g_fcfg_delim.rx_ring = NULL;
    g_fcfg_delim.rx_ring_bytes = 0u;
    g_fcfg_delim.rx_mode = OS_UART_RX_DISABLED;
    g_fcfg_delim.dma.rx_mode = OS_TRANSPORT_POLL;
    TEST_CHECK(os_uart_backend_register(&g_devs[1], &g_hw_delim.base) != NULL);

    TEST_CHECK(os_uart_open_device(&g_devs[0], &u).code == OS_OK);
    TEST_CHECK(os_uart_get_info(u, &uinfo).code == OS_OK);
    TEST_CHECK(uinfo.rx_enabled);
    TEST_CHECK(uinfo.rx_ring_bytes == 0u && uinfo.max_packet_bytes == 24u);
    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);

    TEST_CHECK(os_uart_open_device(&g_devs[1], &u).code == OS_OK);
    TEST_CHECK(os_uart_get_info(u, &uinfo).code == OS_OK);
    TEST_CHECK(!uinfo.rx_enabled);
    TEST_CHECK(uinfo.rx_ring_bytes == 0u);
    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(500)).code == OS_OK);
  }

  os_uart_family_reset();
  printf("typed_uart_family: PASS\n");
  return 0;
}
