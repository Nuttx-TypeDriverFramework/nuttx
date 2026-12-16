#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <drivers/typed/core/internal.h>
#include <drivers/typed/usb/usb_internal.h>
#include <nuttx/irq.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_dev_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/usb_dev.h>
#include <nuttx/typed/usb_spec.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(sizeof(os_usb_dev) == 4u, "os_usb_dev must be 4 bytes");
_Static_assert(sizeof(os_usb_setup_packet) == 8u, "setup packet must be 8 bytes");
_Static_assert(OS_FAMILY_USB_DEV == 6u, "OS_FAMILY_USB_DEV must equal 6u");
_Static_assert(OS_DISCONNECTED == 22u, "OS_DISCONNECTED must equal 22u");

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

/* =========================================================================
 * Simulated Write-Back Cacheable AXI-SRAM + Bounce Pool for DMA Tests
 * ========================================================================= */

#define USB_DMA_MASTER_ID   9u
#define CACHE_LINE_BYTES    32u
#define AXI_SIM_BYTES       8192u
#define AXI_BOUNCE_OFFSET   6144u
#define AXI_DMA_OFFSET      ((uintptr_t)0x10000000u)

/* Layout inside g_axi_cpu_cache (all 32B aligned):
 * [0..32)      : setup_dma_buf (32B)
 * [64..320)    : ep0_buf (256B)
 * [512..1024)  : fn_tx_buf (512B)
 * [1024..1536) : fn_rx_buf (512B)
 * [2048..4096) : descriptors (device, qual, fs_cfg, hs_cfg > 600B, bos, msos20, strings)
 * [6144..8192) : 8x256B cacheable bounce pool
 */
static _Alignas(64) uint8_t g_axi_cpu_cache[AXI_SIM_BYTES];
static _Alignas(64) uint8_t g_axi_bus_ram[AXI_SIM_BYTES];
static uint32_t g_cache_clean_calls;
static uint32_t g_cache_invalidate_calls;
static uint32_t g_ep0_inv_calls;
static uint32_t g_ep0_last_inv_off;
static uint32_t g_ep0_last_inv_len;
static uint32_t g_cache_op_log_len;
static uint8_t  g_cache_op_log[32]; /* 1 = clean(ep0), 2 = inv(setup), 3 = inv(ep0) */

static void sim_cache_clean(uintptr_t addr, size_t len)
{
  uintptr_t base = (uintptr_t)g_axi_cpu_cache;
  g_cache_clean_calls++;

  if (addr >= base && addr + len <= base + AXI_SIM_BYTES)
    {
      uintptr_t start = (addr - base) & ~(uintptr_t)(CACHE_LINE_BYTES - 1u);
      uintptr_t end = ((addr - base) + len + (CACHE_LINE_BYTES - 1u)) &
                      ~(uintptr_t)(CACHE_LINE_BYTES - 1u);
      if (start >= 64u && start < 320u && g_cache_op_log_len < 32u)
        {
          g_cache_op_log[g_cache_op_log_len++] = 1u;
        }
      memcpy(g_axi_bus_ram + start, g_axi_cpu_cache + start,
             (size_t)(end - start));
    }
}

static void sim_cache_invalidate(uintptr_t addr, size_t len)
{
  uintptr_t base = (uintptr_t)g_axi_cpu_cache;
  g_cache_invalidate_calls++;

  if (addr >= base && addr + len <= base + AXI_SIM_BYTES)
    {
      uintptr_t start = (addr - base) & ~(uintptr_t)(CACHE_LINE_BYTES - 1u);
      uintptr_t end = ((addr - base) + len + (CACHE_LINE_BYTES - 1u)) &
                      ~(uintptr_t)(CACHE_LINE_BYTES - 1u);
      if (start < 32u && g_cache_op_log_len < 32u)
        {
          g_cache_op_log[g_cache_op_log_len++] = 2u;
        }
      else if (start >= 64u && start < 320u)
        {
          g_ep0_inv_calls++;
          g_ep0_last_inv_off = (uint32_t)(start - 64u);
          g_ep0_last_inv_len = (uint32_t)(end - start);
          if (g_cache_op_log_len < 32u)
            {
              g_cache_op_log[g_cache_op_log_len++] = 3u;
            }
        }
      memcpy(g_axi_cpu_cache + start, g_axi_bus_ram + start,
             (size_t)(end - start));
    }
}

static void sim_cache_clean_invalidate(uintptr_t addr, size_t len)
{
  sim_cache_clean(addr, len);
  sim_cache_invalidate(addr, len);
}

static uint8_t *resolve_bus_ptr(uintptr_t bus_addr)
{
  uintptr_t axi_dma = (uintptr_t)g_axi_cpu_cache + AXI_DMA_OFFSET;
  if (bus_addr >= axi_dma && bus_addr < axi_dma + AXI_SIM_BYTES)
    {
      return g_axi_bus_ram + (bus_addr - axi_dma);
    }

  return (uint8_t *)bus_addr;
}

static const os_cache_ops g_sim_cache_ops =
{
  .clean = sim_cache_clean,
  .invalidate = sim_cache_invalidate,
  .clean_invalidate = sim_cache_clean_invalidate
};

static os_memory_window g_sim_windows[2];
static os_dma_heap_desc g_sim_dma_heap;
static os_memory_topology g_sim_topo;

static void init_sim_dma_topology(void)
{
  os_dma_reset();
  memset(g_axi_cpu_cache, 0, sizeof(g_axi_cpu_cache));
  memset(g_axi_bus_ram, 0, sizeof(g_axi_bus_ram));
  g_cache_clean_calls = 0u;
  g_cache_invalidate_calls = 0u;
  g_ep0_inv_calls = 0u;
  g_ep0_last_inv_off = 0u;
  g_ep0_last_inv_len = 0u;
  g_cache_op_log_len = 0u;

  memset(g_sim_windows, 0, sizeof(g_sim_windows));
  /* 0: AXI_SRAM (WB cached, 32B cache line, bus offset +0x10000000) */
  g_sim_windows[0].name = "AXI_SRAM";
  g_sim_windows[0].cpu_base = (uintptr_t)g_axi_cpu_cache;
  g_sim_windows[0].dma_base = (uintptr_t)g_axi_cpu_cache + AXI_DMA_OFFSET;
  g_sim_windows[0].size = AXI_SIM_BYTES;
  g_sim_windows[0].master_mask = (UINT64_C(1) << USB_DMA_MASTER_ID);
  g_sim_windows[0].access = OS_MEMORY_ACCESS_RW;
  g_sim_windows[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  g_sim_windows[0].cache_line_bytes = CACHE_LINE_BYTES;

  /* 1: Dynamic DMA heap carved inside WB Cacheable AXI_SRAM */
  memset(&g_sim_dma_heap, 0, sizeof(g_sim_dma_heap));
  g_sim_dma_heap.name = "axi_usb_heap";
  g_sim_dma_heap.cpu_base = (uintptr_t)(g_axi_cpu_cache + AXI_BOUNCE_OFFSET);
  g_sim_dma_heap.size = 8u * 256u;
  g_sim_dma_heap.master_mask = (UINT64_C(1) << USB_DMA_MASTER_ID);
  g_sim_dma_heap.preference = 0u;
  g_sim_dma_heap.use_krn_heap = false;

  memset(&g_sim_topo, 0, sizeof(g_sim_topo));
  g_sim_topo.windows = g_sim_windows;
  g_sim_topo.window_count = 1u;
  g_sim_topo.cache_ops = &g_sim_cache_ops;
  g_sim_topo.heaps = &g_sim_dma_heap;
  g_sim_topo.heap_count = 1u;
}

/* =========================================================================
 * Mock Clock & IRQ Providers (to verify parked-state & connect/disconnect)
 * ========================================================================= */

struct mock_clk_cfg
{
  uint32_t id;
};

struct mock_irq_cfg
{
  uint32_t irqn;
};

static int32_t g_clk_active;
static uint32_t g_clk_en_calls;
static uint32_t g_clk_dis_calls;

static int32_t g_irq_active;
static uint32_t g_irq_en_calls;
static uint32_t g_irq_dis_calls;

static os_result mock_clk_enable(const struct mock_clk_cfg *cfg)
{
  (void)cfg;
  g_clk_en_calls++;
  g_clk_active++;
  return OS_RESULT_OK;
}

static os_result mock_clk_disable(const struct mock_clk_cfg *cfg)
{
  (void)cfg;
  g_clk_dis_calls++;
  g_clk_active--;
  return OS_RESULT_OK;
}

static os_result mock_clk_rate(const struct mock_clk_cfg *cfg, uint64_t *out)
{
  (void)cfg;
  *out = UINT64_C(48000000);
  return OS_RESULT_OK;
}

OS_CLOCK_PROVIDER(g_mock_clk_prov,
                  struct mock_clk_cfg,
                  mock_clk_enable,
                  mock_clk_disable,
                  mock_clk_rate);

static os_result mock_irq_attach(const struct mock_irq_cfg *cfg,
                                 os_irq_listener *listener)
{
  (void)cfg;
  (void)listener;
  return OS_RESULT_OK;
}

static os_result mock_irq_enable(const struct mock_irq_cfg *cfg)
{
  (void)cfg;
  g_irq_en_calls++;
  g_irq_active++;
  return OS_RESULT_OK;
}

static os_result mock_irq_disable(const struct mock_irq_cfg *cfg)
{
  (void)cfg;
  g_irq_dis_calls++;
  g_irq_active--;
  return OS_RESULT_OK;
}

OS_IRQ_PROVIDER(g_mock_irq_prov,
                struct mock_irq_cfg,
                mock_irq_enable,
                mock_irq_disable,
                mock_irq_attach);

/* =========================================================================
 * Mock UDC Hardware Backend (Supports both IRQ/Slave and DMA modes)
 * ========================================================================= */

typedef struct mock_udc
{
  os_usb_udc_backend base;
  os_usb_dev_port *port;
  bool use_dma;
  bool started;
  uint32_t start_calls;
  uint32_t stop_calls;
  uint32_t arm_setup_calls;
  uintptr_t last_setup_dma_addr;

  /* Ordering sequence log for SET_ADDRESS-before-ZLP assertion */
  uint32_t op_seq;
  uint32_t last_set_addr_seq;
  uint32_t last_ep0_zlp_tx_seq;
  uint8_t hw_address;
  bool set_addr_saw_lock_held;

  /* Endpoint state */
  bool ep_in_open[16];
  bool ep_out_open[16];
  uint16_t ep_in_mps[16];
  uint16_t ep_out_mps[16];
  bool ep_in_stalled[16];
  bool ep_out_stalled[16];

  /* Last armed EP0 IN / OUT transfer */
  bool ep0_in_armed;
  uint32_t ep0_in_len;
  uint8_t ep0_in_pkt[64];
  bool ep0_out_armed;
  uint32_t ep0_out_max;
  uint8_t *ep0_out_irq_buf;
  uintptr_t ep0_out_dma_addr;

  /* Captured full EP0 IN stream across packets */
  uint8_t ep0_capture[1024];
  uint32_t ep0_capture_len;
  uint32_t ep0_in_zlp_count;
  uint32_t ep0_stall_events;

  /* Last armed Bulk/Data endpoint transfer */
  bool data_in_armed;
  uint8_t data_in_ep;
  uint32_t data_in_len;
  uintptr_t data_in_dma_addr;
  uint8_t data_in_capture[512];

  bool data_out_armed;
  uint8_t data_out_ep;
  uint32_t data_out_max;
  uint8_t *data_out_irq_buf;
  uintptr_t data_out_dma_addr;
} mock_udc;

static mock_udc g_udc;

static os_result mock_udc_start(os_usb_udc_backend *hw,
                                uintptr_t setup_dma_addr)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  u->started = true;
  u->start_calls++;
  u->last_setup_dma_addr = setup_dma_addr;
  return OS_RESULT_OK;
}

static void mock_udc_stop(os_usb_udc_backend *hw)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  u->started = false;
  u->stop_calls++;
  u->ep0_in_armed = false;
  u->ep0_out_armed = false;
  u->data_in_armed = false;
  u->data_out_armed = false;
}

static os_result mock_udc_set_address(os_usb_udc_backend *hw, uint8_t addr)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  if (u->port != NULL)
    {
      usb_dev_sync_priv *priv = usb_dev_priv(u->port);
      SRWLOCK *srw = (SRWLOCK *)(uintptr_t)&priv->lock;
      if (TryAcquireSRWLockExclusive(srw) != 0)
        {
          ReleaseSRWLockExclusive(srw);
          u->set_addr_saw_lock_held = false;
        }
      else
        {
          u->set_addr_saw_lock_held = true;
        }
    }
  u->hw_address = addr;
  u->last_set_addr_seq = ++u->op_seq;
  return OS_RESULT_OK;
}

static os_result mock_udc_ep0_arm_setup(os_usb_udc_backend *hw,
                                        uintptr_t setup_dma_addr)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  u->arm_setup_calls++;
  u->last_setup_dma_addr = setup_dma_addr;
  return OS_RESULT_OK;
}

static os_result mock_udc_ep_open(os_usb_udc_backend *hw,
                                  uint8_t ep_addr,
                                  os_usb_ep_type type,
                                  uint16_t mps)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  (void)type;
  if (os_usb_ep_is_in(ep_addr))
    {
      u->ep_in_open[n] = true;
      u->ep_in_mps[n] = mps;
      u->ep_in_stalled[n] = false;
    }
  else
    {
      u->ep_out_open[n] = true;
      u->ep_out_mps[n] = mps;
      u->ep_out_stalled[n] = false;
    }
  return OS_RESULT_OK;
}

static void mock_udc_ep_close(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  if (os_usb_ep_is_in(ep_addr))
    {
      u->ep_in_open[n] = false;
      u->ep_in_mps[n] = 0u;
      u->ep_in_stalled[n] = false;
    }
  else
    {
      u->ep_out_open[n] = false;
      u->ep_out_mps[n] = 0u;
      u->ep_out_stalled[n] = false;
    }
}

static os_result mock_udc_ep_stall(os_usb_udc_backend *hw,
                                   uint8_t ep_addr,
                                   bool stall)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  if (os_usb_ep_is_in(ep_addr))
    {
      u->ep_in_stalled[n] = stall;
      if (n == 0u && stall)
        {
          u->ep0_stall_events++;
        }
    }
  else
    {
      u->ep_out_stalled[n] = stall;
    }
  return OS_RESULT_OK;
}

static bool mock_udc_ep_is_stalled(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  return os_usb_ep_is_in(ep_addr) ? u->ep_in_stalled[n] : u->ep_out_stalled[n];
}

static os_result mock_udc_ep_tx_common(mock_udc *u,
                                       uint8_t ep_in,
                                       const uint8_t *src,
                                       uintptr_t dma_addr,
                                       uint32_t len)
{
  uint8_t n = os_usb_ep_num(ep_in);
  if (n == 0u)
    {
      u->ep0_in_armed = true;
      u->ep0_in_len = len;
      if (len == 0u)
        {
          u->last_ep0_zlp_tx_seq = ++u->op_seq;
          u->ep0_in_zlp_count++;
        }
      else if (src != NULL && len <= sizeof(u->ep0_in_pkt))
        {
          memcpy(u->ep0_in_pkt, src, len);
        }
      return OS_RESULT_OK;
    }

  u->data_in_armed = true;
  u->data_in_ep = ep_in;
  u->data_in_len = len;
  u->data_in_dma_addr = dma_addr;
  if (len > 0u && src != NULL && len <= sizeof(u->data_in_capture))
    {
      memcpy(u->data_in_capture, src, len);
    }
  return OS_RESULT_OK;
}

static os_result mock_udc_ep_tx_irq(os_usb_udc_backend *hw,
                                    uint8_t ep_in,
                                    const uint8_t *buf,
                                    uint32_t len)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  return mock_udc_ep_tx_common(u, ep_in, buf, 0u, len);
}

static os_result mock_udc_ep_tx_dma(os_usb_udc_backend *hw,
                                    uint8_t ep_in,
                                    uintptr_t safe_dma_addr,
                                    uint32_t len)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  const uint8_t *bus_src = (len > 0u) ? resolve_bus_ptr(safe_dma_addr) : NULL;
  return mock_udc_ep_tx_common(u, ep_in, bus_src, safe_dma_addr, len);
}

static os_result mock_udc_ep_rx_irq(os_usb_udc_backend *hw,
                                    uint8_t ep_out,
                                    uint8_t *buf,
                                    uint32_t max_len)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_out);
  if (n == 0u)
    {
      u->ep0_out_armed = true;
      u->ep0_out_max = max_len;
      u->ep0_out_irq_buf = buf;
      u->ep0_out_dma_addr = 0u;
      return OS_RESULT_OK;
    }

  u->data_out_armed = true;
  u->data_out_ep = ep_out;
  u->data_out_max = max_len;
  u->data_out_irq_buf = buf;
  u->data_out_dma_addr = 0u;
  return OS_RESULT_OK;
}

static os_result mock_udc_ep_rx_dma(os_usb_udc_backend *hw,
                                    uint8_t ep_out,
                                    uintptr_t safe_dma_addr,
                                    uint32_t max_len)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_out);
  if (n == 0u)
    {
      u->ep0_out_armed = true;
      u->ep0_out_max = max_len;
      u->ep0_out_irq_buf = NULL;
      u->ep0_out_dma_addr = safe_dma_addr;
      return OS_RESULT_OK;
    }

  u->data_out_armed = true;
  u->data_out_ep = ep_out;
  u->data_out_max = max_len;
  u->data_out_irq_buf = NULL;
  u->data_out_dma_addr = safe_dma_addr;
  return OS_RESULT_OK;
}

static void mock_udc_ep_abort(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  if (n == 0u)
    {
      if (os_usb_ep_is_in(ep_addr))
        {
          u->ep0_in_armed = false;
        }
      else
        {
          u->ep0_out_armed = false;
        }
      return;
    }

  if (os_usb_ep_is_in(ep_addr))
    {
      u->data_in_armed = false;
    }
  else
    {
      u->data_out_armed = false;
    }
}

static const os_usb_udc_backend_ops g_mock_udc_ops =
{
  .start = mock_udc_start,
  .stop = mock_udc_stop,
  .set_address = mock_udc_set_address,
  .ep0_arm_setup = mock_udc_ep0_arm_setup,
  .ep_open = mock_udc_ep_open,
  .ep_close = mock_udc_ep_close,
  .ep_stall = mock_udc_ep_stall,
  .ep_is_stalled = mock_udc_ep_is_stalled,
  .ep_tx_irq = mock_udc_ep_tx_irq,
  .ep_rx_irq = mock_udc_ep_rx_irq,
  .ep_tx_dma = mock_udc_ep_tx_dma,
  .ep_rx_dma = mock_udc_ep_rx_dma,
  .ep_abort = mock_udc_ep_abort
};

/* =========================================================================
 * Mock Host EP0 Control Transfer Helpers
 * ========================================================================= */

static void host_send_setup(mock_udc *u,
                            uint8_t bm_req_type,
                            uint8_t b_req,
                            uint16_t w_val,
                            uint16_t w_idx,
                            uint16_t w_len)
{
  uint8_t pkt[8];
  pkt[0] = bm_req_type;
  pkt[1] = b_req;
  os_usb_put_le16(&pkt[2], w_val);
  os_usb_put_le16(&pkt[4], w_idx);
  os_usb_put_le16(&pkt[6], w_len);

  u->ep0_capture_len = 0u;
  u->ep0_in_zlp_count = 0u;
  u->ep0_stall_events = 0u;

  if (u->use_dma)
    {
      /* Hardware DMA writes 8B setup into bus backing RAM at setup_dma_addr */
      uint8_t *dst = resolve_bus_ptr(u->last_setup_dma_addr);
      memcpy(dst, pkt, 8u);
      os_usb_udc_on_setup_dma(u->port, u->last_setup_dma_addr);
    }
  else
    {
      os_usb_udc_on_setup(u->port, pkt);
    }
}

/* Drain a full Control-IN transfer (DATA_IN packets + optional ZLP + STATUS_OUT) */
static bool host_drain_control_in(mock_udc *u,
                                  uint8_t bm_req_type,
                                  uint8_t b_req,
                                  uint16_t w_val,
                                  uint16_t w_idx,
                                  uint16_t w_len)
{
  uint32_t guard = 0u;

  host_send_setup(u, bm_req_type, b_req, w_val, w_idx, w_len);
  if (u->ep0_stall_events > 0u)
    {
      return false;
    }

  while (u->ep0_in_armed && guard++ < 64u)
    {
      uint32_t n = u->ep0_in_len;
      if (n > 0u)
        {
          if (u->ep0_capture_len + n > sizeof(u->ep0_capture))
            {
              return false;
            }
          memcpy(u->ep0_capture + u->ep0_capture_len, u->ep0_in_pkt, n);
          u->ep0_capture_len += n;
        }
      u->ep0_in_armed = false;
      os_usb_udc_on_ep_in_done(u->port, os_usb_ep_addr_in(0u), n);
    }

  if (u->ep0_out_armed &&
      (u->use_dma ? (u->ep0_out_max == OS_USB_EP0_MPS)
                  : (u->ep0_out_max == 0u)))
    {
      u->ep0_out_armed = false;
      os_usb_udc_on_ep_out_done(u->port, os_usb_ep_addr_out(0u), 0u);
    }

  return u->ep0_stall_events == 0u;
}

/* Complete a Control-No-Data transfer (SETUP + STATUS_IN ZLP) */
static bool host_control_nodata(mock_udc *u,
                                uint8_t bm_req_type,
                                uint8_t b_req,
                                uint16_t w_val,
                                uint16_t w_idx)
{
  host_send_setup(u, bm_req_type, b_req, w_val, w_idx, 0u);
  if (u->ep0_stall_events > 0u || !u->ep0_in_armed || u->ep0_in_len != 0u)
    {
      return false;
    }

  u->ep0_in_armed = false;
  os_usb_udc_on_ep_in_done(u->port, os_usb_ep_addr_in(0u), 0u);
  return u->ep0_stall_events == 0u;
}

/* Complete a Control-OUT transfer (SETUP + DATA_OUT + STATUS_IN ZLP) */
static bool host_control_out(mock_udc *u,
                             uint8_t bm_req_type,
                             uint8_t b_req,
                             uint16_t w_val,
                             uint16_t w_idx,
                             const uint8_t *payload,
                             uint16_t len)
{
  uint32_t sent = 0u;

  host_send_setup(u, bm_req_type, b_req, w_val, w_idx, len);
  if (u->ep0_stall_events > 0u)
    {
      return false;
    }

  while (sent < len && u->ep0_out_armed)
    {
      uint32_t rem = (uint32_t)len - sent;
      uint32_t pkt = rem > OS_USB_EP0_MPS ? OS_USB_EP0_MPS : rem;
      if (u->use_dma)
        {
          uint8_t *dst;
          if (u->ep0_out_max != OS_USB_EP0_MPS)
            {
              return false;
            }
          dst = resolve_bus_ptr(u->ep0_out_dma_addr);
          memcpy(dst, payload + sent, pkt);
        }
      else
        {
          memcpy(u->ep0_out_irq_buf, payload + sent, pkt);
        }
      u->ep0_out_armed = false;
      sent += pkt;
      os_usb_udc_on_ep_out_done(u->port, os_usb_ep_addr_out(0u), pkt);
    }

  if (u->ep0_stall_events > 0u || !u->ep0_in_armed || u->ep0_in_len != 0u)
    {
      return false;
    }

  u->ep0_in_armed = false;
  os_usb_udc_on_ep_in_done(u->port, os_usb_ep_addr_in(0u), 0u);
  return u->ep0_stall_events == 0u;
}

/* =========================================================================
 * Mock Composite Function
 * ========================================================================= */

typedef struct mock_fn
{
  os_usb_function base;
  bool bound;
  bool active;
  os_usb_speed active_speed;
  uint16_t active_mps;
  uint8_t current_alt;
  uint32_t reset_calls;
  uint32_t clear_halt_calls;
  uint8_t last_clear_halt_ep;
  uint32_t ep_in_done_calls;
  uint32_t ep_in_gen;
  uint32_t ep_out_gen;
  uint32_t ep_in_last_xferred;
  uint32_t ep_out_done_calls;
  uint32_t ep_out_last_xferred;
  os_result ep_in_last_status;
  os_result ep_out_last_status;
  uint8_t class_out_buf[16];
  uint32_t class_out_len;
  uint8_t last_class_req;
} mock_fn;

static mock_fn g_fn;

static os_result mock_fn_bind(os_usb_function *fn, os_usb_dev_port *parent)
{
  mock_fn *m = OS_CONTAINER_OF(fn, mock_fn, base);
  (void)parent;
  m->bound = true;
  return OS_RESULT_OK;
}

static os_result mock_fn_set_config(os_usb_function *fn,
                                    bool active,
                                    os_usb_speed speed)
{
  mock_fn *m = OS_CONTAINER_OF(fn, mock_fn, base);
  m->active = active;
  m->active_speed = speed;
  if (active)
    {
      m->active_mps = (speed == OS_USB_SPEED_HIGH) ? 512u : 64u;
      OS_TRY(os_usb_dev_ep_open(fn->parent, fn, os_usb_ep_addr_in(2u),
                                OS_USB_EP_TYPE_BULK, m->active_mps,
                                &m->ep_in_gen));
      OS_TRY(os_usb_dev_ep_open(fn->parent, fn, os_usb_ep_addr_out(2u),
                                OS_USB_EP_TYPE_BULK, m->active_mps,
                                &m->ep_out_gen));
    }
  else
    {
      m->active_mps = 0u;
    }
  return OS_RESULT_OK;
}

static os_result mock_fn_set_interface(os_usb_function *fn,
                                       uint8_t iface,
                                       uint8_t alt)
{
  mock_fn *m = OS_CONTAINER_OF(fn, mock_fn, base);
  if (iface != 0u || alt > 1u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_USB, 0u, 0u);
    }
  m->current_alt = alt;
  return OS_RESULT_OK;
}

static os_result mock_fn_get_interface(os_usb_function *fn,
                                       uint8_t iface,
                                       uint8_t *out_alt)
{
  mock_fn *m = OS_CONTAINER_OF(fn, mock_fn, base);
  if (iface != 0u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_USB, 0u, 0u);
    }
  *out_alt = m->current_alt;
  return OS_RESULT_OK;
}

static os_result mock_fn_class_setup(os_usb_function *fn,
                                     const os_usb_setup_packet *setup,
                                     uint8_t *data,
                                     uint32_t data_len,
                                     uint32_t *out_len)
{
  mock_fn *m = OS_CONTAINER_OF(fn, mock_fn, base);
  m->last_class_req = setup->b_request;

  /* Class IN: 0x21 (GET_LINE_CODING) returns 7 bytes */
  if ((setup->bm_request_type & OS_USB_REQ_DIR_MASK) == OS_USB_REQ_DIR_IN &&
      setup->b_request == 0x21u)
    {
      static const uint8_t k_lc[7] = { 0x00, 0xC2, 0x01, 0x00, 0x00, 0x00, 0x08 };
      uint32_t n = data_len < 7u ? data_len : 7u;
      memcpy(data, k_lc, n);
      *out_len = n;
      return OS_RESULT_OK;
    }

  /* Class Data-OUT: 0x20 (SET_LINE_CODING) receives 7 bytes */
  if ((setup->bm_request_type & OS_USB_REQ_DIR_MASK) == OS_USB_REQ_DIR_OUT &&
      setup->b_request == 0x20u && data_len == 7u && data != NULL)
    {
      memcpy(m->class_out_buf, data, 7u);
      m->class_out_len = 7u;
      *out_len = 0u;
      return OS_RESULT_OK;
    }

  /* Class IN: 0x29 returns up to 256B pattern (for dirty-line eviction test) */
  if ((setup->bm_request_type & OS_USB_REQ_DIR_MASK) == OS_USB_REQ_DIR_IN &&
      setup->b_request == 0x29u && data != NULL)
    {
      memset(data, 0xA5, data_len);
      *out_len = data_len;
      return OS_RESULT_OK;
    }

  /* Class No-Data OUT: 0x22 (SET_CONTROL_LINE_STATE) */
  if ((setup->bm_request_type & OS_USB_REQ_DIR_MASK) == OS_USB_REQ_DIR_OUT &&
      setup->b_request == 0x22u && data_len == 0u)
    {
      *out_len = 0u;
      return OS_RESULT_OK;
    }

  return os_typed_res(OS_UNSUPPORTED, OS_DOMAIN_USB, 0u, 0u);
}

static void mock_fn_on_ep_in_done(os_usb_function *fn,
                                  uint8_t ep_in,
                                  uint32_t ep_gen,
                                  uint32_t xferred,
                                  os_result status)
{
  mock_fn *m = OS_CONTAINER_OF(fn, mock_fn, base);
  (void)ep_in;
  (void)ep_gen;
  m->ep_in_done_calls++;
  m->ep_in_last_xferred = xferred;
  m->ep_in_last_status = status;
}

static void mock_fn_on_ep_out_done(os_usb_function *fn,
                                   uint8_t ep_out,
                                   uint32_t ep_gen,
                                   uint32_t xferred,
                                   os_result status)
{
  mock_fn *m = OS_CONTAINER_OF(fn, mock_fn, base);
  (void)ep_out;
  (void)ep_gen;
  m->ep_out_done_calls++;
  m->ep_out_last_xferred = xferred;
  m->ep_out_last_status = status;
}

static void mock_fn_on_ep_clear_halt(os_usb_function *fn, uint8_t ep_addr)
{
  mock_fn *m = OS_CONTAINER_OF(fn, mock_fn, base);
  m->clear_halt_calls++;
  m->last_clear_halt_ep = ep_addr;
}

static void mock_fn_on_reset(os_usb_function *fn)
{
  mock_fn *m = OS_CONTAINER_OF(fn, mock_fn, base);
  m->active = false;
  m->active_mps = 0u;
  m->reset_calls++;
}

static const os_usb_function_ops g_mock_fn_ops =
{
  .bind = mock_fn_bind,
  .set_config = mock_fn_set_config,
  .set_interface = mock_fn_set_interface,
  .get_interface = mock_fn_get_interface,
  .class_setup = mock_fn_class_setup,
  .on_ep_in_done = mock_fn_on_ep_in_done,
  .on_ep_out_done = mock_fn_on_ep_out_done,
  .on_ep_clear_halt = mock_fn_on_ep_clear_halt,
  .on_reset = mock_fn_on_reset
};

/* =========================================================================
 * Static Boot & Descriptor Fixtures (in g_axi_cpu_cache for DMA reachability)
 * ========================================================================= */

#define DESC_OFF_DEV      2048u
#define DESC_OFF_QUAL     2080u
#define DESC_OFF_FS_CFG   2112u
#define DESC_OFF_HS_CFG   2240u  /* > 600B config descriptor (640 bytes!) */
#define DESC_OFF_BOS      2944u
#define DESC_OFF_MSOS20   3008u
#define DESC_OFF_STRINGS  3136u

#define HS_CFG_BIG_LEN    640u   /* Exact multiple of 64 AND > 512B! */

static os_usb_dev_family_config_t g_fcfg;
static os_usb_dev_instance g_usb_instances[1];
static os_device_desc g_devs[1];
static os_resource g_res_pool[4];
static os_alias_entry g_aliases[2];
static uint8_t g_fdt_blob[2048];
static _Alignas(8) uint8_t g_cfg_arena[1024];

static void build_valid_descriptors(bool hs_capable, bool use_dma)
{
  uint8_t *dev = g_axi_cpu_cache + DESC_OFF_DEV;
  uint8_t *qual = g_axi_cpu_cache + DESC_OFF_QUAL;
  uint8_t *fs = g_axi_cpu_cache + DESC_OFF_FS_CFG;
  uint8_t *hs = g_axi_cpu_cache + DESC_OFF_HS_CFG;
  uint8_t *bos = g_axi_cpu_cache + DESC_OFF_BOS;
  uint8_t *ms = g_axi_cpu_cache + DESC_OFF_MSOS20;
  uint8_t *str = g_axi_cpu_cache + DESC_OFF_STRINGS;
  uint32_t s_off = 0u;
  uint32_t i;

  /* 18B Device Descriptor (bcdUSB=0x0201, iManuf=1, iProd=2, iSerial=3) */
  static const uint8_t k_dev[18] =
  {
    18, 0x01, 0x01, 0x02, 0xEF, 0x02, 0x01, 64,
    0x09, 0x12, 0x30, 0x72, 0x00, 0x01, 1, 2, 3, 1
  };
  memcpy(dev, k_dev, 18u);

  /* 10B Device Qualifier */
  static const uint8_t k_qual[10] =
  {
    10, 0x06, 0x01, 0x02, 0xEF, 0x02, 0x01, 64, 1, 0
  };
  memcpy(qual, k_qual, 10u);

  /* 32B FS Config Descriptor (self-powered=0xC0, Bulk MPS=64) */
  static const uint8_t k_fs[32] =
  {
    9, 0x02, 32, 0, 1, 1, 0, 0xC0, 125,
    9, 0x04, 0, 0, 2, 0xFF, 0, 0, 0,
    7, 0x05, 0x82, 0x02, 64, 0, 0,
    7, 0x05, 0x02, 0x02, 64, 0, 0
  };
  memcpy(fs, k_fs, 32u);

  /* 640B HS Config Descriptor (> 512B to prove OTHER_SPEED zero-truncation!) */
  memset(hs, 0, HS_CFG_BIG_LEN);
  hs[0] = 9u;
  hs[1] = 0x02u;
  os_usb_put_le16(&hs[2], HS_CFG_BIG_LEN);
  hs[4] = 1u;
  hs[5] = 1u;
  hs[6] = 0u;
  hs[7] = 0xC0u;
  hs[8] = 125u;
  for (i = 9u; i < HS_CFG_BIG_LEN; i++)
    {
      hs[i] = (uint8_t)((i * 7u + 3u) & 0xFFu);
    }

  /* 40B BOS Descriptor */
  memset(bos, 0, 40u);
  bos[0] = 5u;
  bos[1] = OS_USB_DESC_BOS;
  os_usb_put_le16(&bos[2], 40u);
  bos[4] = 2u;
  bos[5] = 7u;
  bos[6] = OS_USB_DESC_DEVICE_CAPABILITY;
  bos[7] = 0x02u;
  bos[8] = 0x02u;

  /* 30B MS OS 2.0 Descriptor Set */
  memset(ms, 0, 30u);
  os_usb_put_le16(&ms[0], 10u);
  os_usb_put_le16(&ms[2], OS_USB_MSOS20_SET_HEADER_DESC);
  os_usb_put_le32(&ms[4], OS_USB_MSOS20_WIN_VER_BLUE);
  os_usb_put_le16(&ms[8], 30u);
  os_usb_put_le16(&ms[10], 20u);
  os_usb_put_le16(&ms[12], OS_USB_MSOS20_FEATURE_COMPATIBLE_ID);
  memcpy(&ms[14], "WINUSB", 6u);

  /* Packed String Table:
   * idx 0: LangID (4B, offset 0)
   * idx 1: "ICS"  (8B, offset 4 -> 4B aligned)
   * idx 2: "AB"   (6B, offset 12 -> 4B aligned, next offset 18 -> 2B aligned!)
   * idx 3: "DEF-001" (16B, offset 18 -> intentionally 2B-aligned for DMA test!)
   */
  str[s_off++] = 4u;
  str[s_off++] = 0x03u;
  str[s_off++] = 0x09u;
  str[s_off++] = 0x04u;

  {
    const char *s1 = "ICS";
    str[s_off++] = 8u;
    str[s_off++] = 0x03u;
    for (i = 0u; i < 3u; i++)
      {
        str[s_off++] = (uint8_t)s1[i];
        str[s_off++] = 0u;
      }
  }
  {
    const char *s2 = "AB";
    str[s_off++] = 6u;
    str[s_off++] = 0x03u;
    for (i = 0u; i < 2u; i++)
      {
        str[s_off++] = (uint8_t)s2[i];
        str[s_off++] = 0u;
      }
  }
  {
    const char *s3 = "DEF-001";
    str[s_off++] = 16u;
    str[s_off++] = 0x03u;
    for (i = 0u; i < 7u; i++)
      {
        str[s_off++] = (uint8_t)s3[i];
        str[s_off++] = 0u;
      }
  }

  /* Flush initial descriptors into bus RAM view for WB simulation */
  memcpy(g_axi_bus_ram + DESC_OFF_DEV, g_axi_cpu_cache + DESC_OFF_DEV, 1536u);

  memset(&g_fcfg, 0, sizeof(g_fcfg));
  g_fcfg.device_desc = (os_dtb_bytes){ dev, 18u };
  g_fcfg.fs_config_desc = (os_dtb_bytes){ fs, 32u };
  if (hs_capable)
    {
      g_fcfg.hs_config_desc = (os_dtb_bytes){ hs, HS_CFG_BIG_LEN };
      g_fcfg.device_qualifier_desc = (os_dtb_bytes){ qual, 10u };
    }
  g_fcfg.bos_desc = (os_dtb_bytes){ bos, 40u };
  g_fcfg.msos20_desc = (os_dtb_bytes){ ms, 30u };
  g_fcfg.string_table = (os_dtb_bytes){ str, s_off };
  g_fcfg.setup_dma_buf = g_axi_cpu_cache + 0u;
  g_fcfg.setup_dma_buf_bytes = 32u;
  g_fcfg.ep0_buf = g_axi_cpu_cache + 64u;
  g_fcfg.ep0_buf_bytes = 256u;
  g_fcfg.dma.tx_mode = use_dma ? OS_TRANSPORT_DMA : OS_TRANSPORT_IRQ;
  g_fcfg.dma.rx_mode = use_dma ? OS_TRANSPORT_DMA : OS_TRANSPORT_IRQ;
  g_fcfg.dma.tx_master_id = USB_DMA_MASTER_ID;
  g_fcfg.dma.rx_master_id = USB_DMA_MASTER_ID;
  g_fcfg.dma.tx_align_bytes = 4u;
  g_fcfg.dma.rx_align_bytes = 4u;
  g_fcfg.msos20_vendor_code = 0x20u;
  g_fcfg.max_endpoints = 9u;
  g_fcfg.hs_capable = hs_capable;
}

struct mock_usb_drv_cfg
{
  uint8_t reserved;
};

static os_result mock_usb_probe(const os_device_desc *dev,
                                const struct mock_usb_drv_cfg *hw_cfg)
{
  (void)hw_cfg;

  ((os_device_desc *)dev)->family_config = (uint8_t *)&g_fcfg;
  g_udc.base.min_setup_slots = 3u;
  g_udc.base.set_address_pre_status = true;

  if (os_usb_dev_register_device(dev, &g_udc.base).code != OS_OK)
    {
      g_udc.port = NULL;
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_USB, 0u, 0u);
    }
  g_udc.port = __atomic_load_n(&g_udc.base.owner, __ATOMIC_ACQUIRE);
  if (g_udc.port == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_USB, 0u, 0u);
    }

  return OS_RESULT_OK;
}

OS_DRIVER_DECLARE(g_mock_usb_drv, struct mock_usb_drv_cfg);
OS_DRIVER_NO_MMIO_EX(g_mock_usb_drv, struct mock_usb_drv_cfg, mock_usb_probe, 0u, 1u);

static const os_driver_entry g_drv_entries[1] =
{
  { .compatible = "test,usb-udc", .driver = &g_mock_usb_drv, .family = OS_FAMILY_USB_DEV }
};

static const os_provider_entry g_prov_entries[2] =
{
  { "g_mock_clk_prov", &g_mock_clk_prov.base, NULL, 0u },
  { "g_mock_irq_prov", &g_mock_irq_prov.base, NULL, 0u }
};

static const os_family_entry g_fam_entries[1] =
{
  {
    .name = "usb_dev",
    .family = OS_FAMILY_USB_DEV,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .family_fields = NULL,
    .family_field_count = 0u,
    .flags = OS_FAMILY_FLAG_SESSION_PARKED,
    .dev_pool = (uint8_t *)g_usb_instances,
    .dev_stride = (uint32_t)sizeof(os_usb_dev_instance),
    .dev_align = (uint32_t)_Alignof(os_usb_dev_instance),
    .dev_capacity = 1u,
    .reset = os_usb_dev_family_reset
  }
};

static os_result boot_mock_usb_platform(bool hs_capable, bool use_dma)
{
  static uint8_t sblk[1024];
  size_t slen = 0u;
  uint32_t crc_sblk_off = 0u;
  static const char strs[] =
    "board\0"                /* 0 */
    "count\0"                /* 6 */
    "usb_main\0"             /* 12 */
    "phandle\0"              /* 21 */
    "compatible\0"           /* 29 */
    "family\0"               /* 40 */
    "init-level\0"           /* 47 */
    "format-version\0"       /* 58 */
    "crc32\0"                /* 73 */
    "firmware-fingerprint\0" /* 79 */
    "symbol\0"               /* 100 */
    "kind\0"                 /* 107 */
    "provider\0";            /* 112 */
  size_t str_len = sizeof(strs) - 1u;
  static os_platform_boot_desc bd;
  uint32_t tot;
  uint32_t crc_off;
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  uint32_t i;

  init_sim_dma_topology();
  if (os_dma_set_memory_topology(&g_sim_topo).code != OS_OK)
    {
      return os_typed_res(OS_CONFIG_CONFLICT, OS_DOMAIN_USB, 0u, 0u);
    }

  build_valid_descriptors(hs_capable, use_dma);

  g_clk_active = 0;
  g_clk_en_calls = 0u;
  g_clk_dis_calls = 0u;
  g_irq_active = 0;
  g_irq_en_calls = 0u;
  g_irq_dis_calls = 0u;

  memset(&g_udc, 0, sizeof(g_udc));
  g_udc.base.ops = &g_mock_udc_ops;
  g_udc.use_dma = use_dma;

  memset(&g_fn, 0, sizeof(g_fn));
  g_fn.base.ops = &g_mock_fn_ops;
  g_fn.base.first_interface = 0u;
  g_fn.base.interface_count = 1u;

  memset(g_res_pool, 0, sizeof(g_res_pool));

  #define W32(v) do { sblk[slen]=(uint8_t)((v)>>24); sblk[slen+1]=(uint8_t)((v)>>16); sblk[slen+2]=(uint8_t)((v)>>8); sblk[slen+3]=(uint8_t)(v); slen+=4u; } while(0)
  #define NODE(nm) do { size_t l=strlen(nm)+1u; W32(1u); memcpy(sblk+slen,nm,l); slen=(slen+l+3u)&~3u; } while(0)
  #define ENDN() W32(2u)
  #define PU32(off,val) do { W32(3u); W32(4u); W32(off); W32(val); } while(0)
  #define PSTR(off,s) do { size_t l=strlen(s)+1u; W32(3u); W32((uint32_t)l); W32(off); memcpy(sblk+slen,s,l); slen=(slen+l+3u)&~3u; } while(0)
  #define PZERO(off,n) do { W32(3u); W32((uint32_t)(n)); W32(off); slen+=(((size_t)(n))+3u)&~3u; } while(0)

  memset(sblk, 0, sizeof(sblk));
  NODE("");
  PU32(58u, OS_DTB_FORMAT_VERSION);
  crc_sblk_off = (uint32_t)(slen + 12u);
  PU32(73u, 0u);
  PZERO(79u, OS_DTB_FINGERPRINT_BYTES);
  PSTR(0u, "mock-usb");
  NODE("chosen"); ENDN();
  NODE("aliases"); PSTR(12u, "usb0"); ENDN();
  NODE("providers"); PU32(6u, 2u);
    NODE("g_mock_clk_prov"); PU32(21u, 10u); PSTR(100u, "g_mock_clk_prov"); PU32(107u, OS_RESOURCE_CLOCK); ENDN();
    NODE("g_mock_irq_prov"); PU32(21u, 11u); PSTR(100u, "g_mock_irq_prov"); PU32(107u, OS_RESOURCE_IRQ); ENDN();
  ENDN();
  NODE("devices"); PU32(6u, 1u);
    NODE("usb0"); PU32(21u, 1u); PSTR(29u, "test,usb-udc"); PSTR(40u, "usb_dev"); PU32(47u, 30u);
      NODE("hw-config"); ENDN();
      NODE("resources"); PU32(6u, 2u);
        NODE("item-0"); PU32(112u, 10u); PU32(107u, OS_RESOURCE_CLOCK); NODE("config"); ENDN(); ENDN();
        NODE("item-1"); PU32(112u, 11u); PU32(107u, OS_RESOURCE_IRQ); NODE("config"); ENDN(); ENDN();
      ENDN();
    ENDN();
  ENDN();
  ENDN();
  W32(9u);

  #undef W32
  #undef NODE
  #undef ENDN
  #undef PU32
  #undef PSTR
  #undef PZERO

  tot = 56u + (uint32_t)slen + (uint32_t)str_len;
  crc_off = 56u + crc_sblk_off;
  memset(g_fdt_blob, 0, tot);
  #define WB32(p,v) do { (p)[0]=(uint8_t)((v)>>24); (p)[1]=(uint8_t)((v)>>16); (p)[2]=(uint8_t)((v)>>8); (p)[3]=(uint8_t)(v); } while(0)
  WB32(g_fdt_blob + 0u, 0xd00dfeedu);
  WB32(g_fdt_blob + 4u, tot);
  WB32(g_fdt_blob + 8u, 56u);
  WB32(g_fdt_blob + 12u, 56u + (uint32_t)slen);
  WB32(g_fdt_blob + 16u, 40u);
  WB32(g_fdt_blob + 20u, 17u);
  WB32(g_fdt_blob + 24u, 16u);
  WB32(g_fdt_blob + 32u, (uint32_t)str_len);
  WB32(g_fdt_blob + 36u, (uint32_t)slen);
  memcpy(g_fdt_blob + 56u, sblk, slen);
  memcpy(g_fdt_blob + 56u + slen, strs, str_len);
  for (i = 0u; i < tot; i++)
    {
      uint8_t b = (i >= crc_off && i < crc_off + 4u) ? 0u : g_fdt_blob[i];
      int bit;
      crc ^= b;
      for (bit = 0; bit < 8; bit++)
        {
          crc = (crc & 1u) ? ((crc >> 1) ^ UINT32_C(0xEDB88320)) : (crc >> 1);
        }
    }
  crc ^= UINT32_C(0xFFFFFFFF);
  WB32(g_fdt_blob + crc_off, crc);
  #undef WB32

  g_aliases[0] = (os_alias_entry){ .alias = "usb_main", .family = OS_FAMILY_USB_DEV, .optional = false, .target = NULL, .compatible = NULL };
  g_aliases[1] = (os_alias_entry){ .alias = "usb_opt",  .family = OS_FAMILY_USB_DEV, .optional = true,  .target = NULL, .compatible = NULL };

  memset(&bd, 0, sizeof(bd));
  bd.drivers = g_drv_entries;
  bd.driver_count = 1u;
  bd.providers = g_prov_entries;
  bd.provider_count = 2u;
  bd.families = g_fam_entries;
  bd.family_count = 1u;
  bd.devices = g_devs;
  bd.device_capacity = 1u;
  bd.resource_pool = g_res_pool;
  bd.resource_capacity = 4u;
  bd.config_arena = g_cfg_arena;
  bd.config_arena_bytes = (uint32_t)sizeof(g_cfg_arena);
  bd.aliases = g_aliases;
  bd.alias_count = 2u;
  bd.system_clock_hz = UINT64_C(550000000);

  {
    os_result bres = os_platform_boot(g_fdt_blob, tot, &bd);
    if (bres.code != OS_OK)
      {
        fprintf(stderr, "boot_mock_usb_platform failed: code=%u err='%s'\n",
                (unsigned int)bres.code, os_platform_last_boot_error());
      }
    return bres;
  }
}

/* =========================================================================
 * Test 1: Gate 6 Malformed Descriptor & String Table Rejection
 * ========================================================================= */

static int test_gate6_validation(void)
{
  os_device_desc fake_dev;
  os_usb_dev_family_config_t bad;
  mock_udc fake_hw;
  uint8_t bad_str[8];

  init_sim_dma_topology();
  TEST_CHECK(os_dma_set_memory_topology(&g_sim_topo).code == OS_OK);
  build_valid_descriptors(true, true);

  memset(&fake_hw, 0, sizeof(fake_hw));
  fake_hw.base.ops = &g_mock_udc_ops;

  memset(&fake_dev, 0, sizeof(fake_dev));
  fake_dev.name = "bad_usb";
  fake_dev.family = OS_FAMILY_USB_DEV;
  fake_dev.family_config = (uint8_t *)&bad;
  fake_dev.runtime = (uint8_t *)&g_usb_instances[0];

  /* 1a. Device descriptor wrong length (17 != 18) */
  bad = g_fcfg;
  bad.device_desc.len = 17u;
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code != OS_OK);

  /* 1b. FS config wTotalLength mismatch */
  bad = g_fcfg;
  bad.fs_config_desc.len = 31u;
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code != OS_OK);

  /* 1c. HS capable missing device qualifier */
  bad = g_fcfg;
  bad.device_qualifier_desc = (os_dtb_bytes){ NULL, 0u };
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code != OS_OK);

  /* 1d. Malformed string_table: odd bLength */
  bad = g_fcfg;
  bad_str[0] = 5u;
  bad_str[1] = 0x03u;
  bad_str[2] = 0x09u;
  bad_str[3] = 0x04u;
  bad_str[4] = 0x00u;
  bad.string_table = (os_dtb_bytes){ bad_str, 5u };
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code != OS_OK);

  /* 1e. Malformed string_table: wrong bDescriptorType */
  bad = g_fcfg;
  bad_str[0] = 4u;
  bad_str[1] = 0x02u;
  bad_str[2] = 0x09u;
  bad_str[3] = 0x04u;
  bad.string_table = (os_dtb_bytes){ bad_str, 4u };
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code != OS_OK);

  /* 1f. Malformed string_table: frame length overflows table */
  bad = g_fcfg;
  bad_str[0] = 8u;
  bad_str[1] = 0x03u;
  bad_str[2] = 0x09u;
  bad_str[3] = 0x04u;
  bad.string_table = (os_dtb_bytes){ bad_str, 4u };
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code != OS_OK);

  /* 1g. iSerialNumber (3) out of bounds for 1-string table */
  bad = g_fcfg;
  bad_str[0] = 4u;
  bad_str[1] = 0x03u;
  bad_str[2] = 0x09u;
  bad_str[3] = 0x04u;
  bad.string_table = (os_dtb_bytes){ bad_str, 4u };
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code != OS_OK);

  /* 1h. MS OS 2.0 present with vendor_code == 0 */
  bad = g_fcfg;
  bad.msos20_vendor_code = 0u;
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code != OS_OK);

  /* 1i. DMA mode with misaligned setup_dma_buf */
  bad = g_fcfg;
  bad.setup_dma_buf = g_axi_cpu_cache + 4u;
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code != OS_OK);

  return 0;
}

/* =========================================================================
 * Test 2: Probe Parked State, Idempotent Connect/Disconnect & Close Semantics
 * ========================================================================= */

static int test_lifecycle_and_refcounts(void)
{
  const os_usb_dev_alias k_alias = { "usb_main", false };
  const os_usb_dev_alias k_opt = { "usb_opt", true };
  os_usb_dev dev = OS_USB_DEV_INVALID;
  os_usb_dev dev2 = OS_USB_DEV_INVALID;
  os_usb_dev_state_info st;

  TEST_CHECK(boot_mock_usb_platform(false, false).code == OS_OK);

  /* Probe must leave USB parked (clocks off, IRQ disabled, soft_connected=false) */
  TEST_CHECK(!g_udc.started);
  TEST_CHECK(g_clk_active == 0);
  TEST_CHECK(g_irq_active == 0);
  TEST_CHECK(os_usb_dev_get_state(&k_alias, &st).code == OS_OK);
  TEST_CHECK(!st.soft_connected && st.state == OS_USB_STATE_DETACHED);
  TEST_CHECK(os_usb_dev_open(&k_opt, &dev).code == OS_NOT_FOUND);

  /* Exclusive open */
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev2).code == OS_BUSY);
  TEST_CHECK(os_usb_dev_open_path("/dev/typed/usb0", &dev2).code == OS_BUSY);

  /* Connect enables clock + IRQ once; repeat connect is strictly idempotent */
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  TEST_CHECK(g_udc.started && g_udc.start_calls == 1u);
  TEST_CHECK(g_clk_active == 1 && g_irq_active == 1);
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  TEST_CHECK(g_udc.start_calls == 1u && g_clk_active == 1 && g_irq_active == 1);

  /* close() releases handle while PRESERVING online soft_connected state! */
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(g_udc.started && g_clk_active == 1 && g_irq_active == 1);
  TEST_CHECK(os_usb_dev_get_state_path("/dev/typed/usb0", &st).code == OS_OK);
  TEST_CHECK(st.soft_connected);
  TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_NOT_FOUND); /* stale handle */

  /* Re-open by path and disconnect -> idempotent refcount balance back to 0 */
  TEST_CHECK(os_usb_dev_open_path("/dev/typed/usb_main", &dev2).code == OS_OK);
  TEST_CHECK(dev2.v != dev.v);
  TEST_CHECK(os_usb_dev_disconnect(dev2).code == OS_OK);
  TEST_CHECK(!g_udc.started && g_udc.stop_calls == 1u);
  TEST_CHECK(g_clk_active == 0 && g_irq_active == 0);
  TEST_CHECK(os_usb_dev_disconnect(dev2).code == OS_OK);
  TEST_CHECK(g_udc.stop_calls == 1u && g_clk_active == 0 && g_irq_active == 0);

  TEST_CHECK(os_usb_dev_close(dev2, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 3: FS-only & Dual-Speed HS (512B) Enumeration, OTHER_SPEED > 512B,
 *         MS OS 2.0, Dynamic Serial, Composite Function Callbacks
 * ========================================================================= */

static int test_dual_speed_enumeration_and_ep0(bool use_dma)
{
  const os_usb_dev_alias k_alias = { "usb_main", false };
  os_usb_dev dev = OS_USB_DEV_INVALID;
  os_usb_dev_state_info st;
  uint32_t i;

  /* --- Part A: FS-only controller rejects DEVICE_QUALIFIER & OTHER_SPEED --- */
  TEST_CHECK(boot_mock_usb_platform(false, false).code == OS_OK);
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_FULL);

  TEST_CHECK(!host_drain_control_in(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                                    (uint16_t)(OS_USB_DESC_DEVICE_QUALIFIER << 8),
                                    0u, 10u));
  TEST_CHECK(g_udc.ep0_stall_events == 1u);

  TEST_CHECK(!host_drain_control_in(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                                    (uint16_t)(OS_USB_DESC_OTHER_SPEED_CONFIGURATION << 8),
                                    0u, 64u));
  TEST_CHECK(g_udc.ep0_stall_events == 1u);

  TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();

  /* --- Part B: Dual-speed HS-capable controller (IRQ or DMA mode) --- */
  TEST_CHECK(boot_mock_usb_platform(true, use_dma).code == OS_OK);
  TEST_CHECK(os_usb_dev_register_function(g_udc.port, &g_fn.base).code == OS_OK);
  TEST_CHECK(g_fn.bound);
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);

  /* Serial string validation & dynamic override while disconnected */
  TEST_CHECK(os_usb_dev_set_serial_string(dev, "").code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_dev_set_serial_string(dev, "BAD\x1F").code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_dev_set_serial_string(dev, "BAD\x7F").code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_dev_set_serial_string(
               dev, "012345678901234567890123456789012").code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_dev_set_serial_string(dev, "H723-UID-42").code == OS_OK);

  /* Connect & verify serial override rejected while connected (OS_BUSY) */
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_set_serial_string(dev, "LATER").code == OS_BUSY);

  /* 1. Bus Reset at FULL speed first (test OTHER_SPEED returning >600B HS desc!) */
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_FULL);
  TEST_CHECK(g_fn.reset_calls == 1u);

  /* SET_ADDRESS: DWC2 iron rule -> set_address() STRICTLY before Status IN ZLP! */
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_ADDRESS, 7u, 0u));
  TEST_CHECK(g_udc.hw_address == 7u);
  TEST_CHECK(g_udc.last_set_addr_seq > 0u);
  TEST_CHECK(g_udc.last_ep0_zlp_tx_seq > g_udc.last_set_addr_seq);

  /* GET_DESCRIPTOR(DEVICE) */
  TEST_CHECK(host_drain_control_in(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                                   (uint16_t)(OS_USB_DESC_DEVICE << 8),
                                   0u, 18u));
  TEST_CHECK(g_udc.ep0_capture_len == 18u);
  TEST_CHECK(memcmp(g_udc.ep0_capture, g_fcfg.device_desc.data, 18u) == 0);

  /* GET_DESCRIPTOR(CONFIGURATION) at FS returns 32B FS config */
  TEST_CHECK(host_drain_control_in(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                                   (uint16_t)(OS_USB_DESC_CONFIGURATION << 8),
                                   0u, 255u));
  TEST_CHECK(g_udc.ep0_capture_len == 32u);
  TEST_CHECK(g_udc.ep0_capture[1] == OS_USB_DESC_CONFIGURATION);

  /* GET_DESCRIPTOR(DEVICE_QUALIFIER) returns 10B */
  TEST_CHECK(host_drain_control_in(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                                   (uint16_t)(OS_USB_DESC_DEVICE_QUALIFIER << 8),
                                   0u, 10u));
  TEST_CHECK(g_udc.ep0_capture_len == 10u);
  TEST_CHECK(g_udc.ep0_capture[1] == OS_USB_DESC_DEVICE_QUALIFIER);

  /* GET_DESCRIPTOR(OTHER_SPEED_CONFIGURATION) at FS streams full 640B HS config
   * with byte 1 patched to 0x07, ZERO 512B truncation, AND trailing ZLP (640%64==0 < 1024)!
   */
  TEST_CHECK(host_drain_control_in(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                                   (uint16_t)(OS_USB_DESC_OTHER_SPEED_CONFIGURATION << 8),
                                   0u, 1024u));
  TEST_CHECK(g_udc.ep0_capture_len == HS_CFG_BIG_LEN);
  TEST_CHECK(g_udc.ep0_in_zlp_count == 1u);
  TEST_CHECK(g_udc.ep0_capture[0] == 9u);
  TEST_CHECK(g_udc.ep0_capture[1] == OS_USB_DESC_OTHER_SPEED_CONFIGURATION);
  TEST_CHECK(memcmp(g_udc.ep0_capture + 2u,
                    g_fcfg.hs_config_desc.data + 2u,
                    HS_CFG_BIG_LEN - 2u) == 0);
  /* Verify original hs_config_desc in memory was NOT mutated! */
  TEST_CHECK(g_fcfg.hs_config_desc.data[1] == OS_USB_DESC_CONFIGURATION);

  /* GET_DESCRIPTOR(STRING, iSerial=3) returns overridden "H723-UID-42" (24B UTF-16LE) */
  TEST_CHECK(host_drain_control_in(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                                   (uint16_t)((OS_USB_DESC_STRING << 8) | 3u),
                                   0x0409u, 64u));
  TEST_CHECK(g_udc.ep0_capture_len == 24u);
  TEST_CHECK(g_udc.ep0_capture[0] == 24u && g_udc.ep0_capture[1] == 0x03u);
  TEST_CHECK(g_udc.ep0_capture[2] == 'H' && g_udc.ep0_capture[3] == 0u);
  TEST_CHECK(g_udc.ep0_capture[22] == '2' && g_udc.ep0_capture[23] == 0u);

  /* GET_DESCRIPTOR(BOS) & MS OS 2.0 Vendor Request */
  TEST_CHECK(host_drain_control_in(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                                   (uint16_t)(OS_USB_DESC_BOS << 8),
                                   0u, 255u));
  TEST_CHECK(g_udc.ep0_capture_len == 40u);

  TEST_CHECK(host_drain_control_in(&g_udc, 0xC0u, 0x20u, 0u,
                                   OS_USB_MSOS20_INDEX_GET_DESC_SET, 255u));
  TEST_CHECK(g_udc.ep0_capture_len == 30u);
  TEST_CHECK(memcmp(g_udc.ep0_capture, g_fcfg.msos20_desc.data, 30u) == 0);

  /* Invalid vendor code -> STALL */
  TEST_CHECK(!host_drain_control_in(&g_udc, 0xC0u, 0x21u, 0u,
                                    OS_USB_MSOS20_INDEX_GET_DESC_SET, 255u));
  TEST_CHECK(g_udc.ep0_stall_events == 1u);

  /* SET_CONFIGURATION(1) at FS -> active_mps == 64 */
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u));
  TEST_CHECK(g_fn.active && g_fn.active_speed == OS_USB_SPEED_FULL &&
             g_fn.active_mps == 64u);
  TEST_CHECK(g_udc.ep_in_open[2] && g_udc.ep_in_mps[2] == 64u);

  /* 2. Bus Reset at HIGH speed (512B)! */
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
  TEST_CHECK(!g_fn.active && !g_udc.ep_in_open[2]);

  /* GET_DESCRIPTOR(CONFIGURATION) at HS returns 640B HS config */
  TEST_CHECK(host_drain_control_in(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                                   (uint16_t)(OS_USB_DESC_CONFIGURATION << 8),
                                   0u, 1024u));
  TEST_CHECK(g_udc.ep0_capture_len == HS_CFG_BIG_LEN);
  TEST_CHECK(g_udc.ep0_capture[1] == OS_USB_DESC_CONFIGURATION);

  /* GET_DESCRIPTOR(OTHER_SPEED_CONFIGURATION) at HS returns 32B FS config patched to 0x07 */
  TEST_CHECK(host_drain_control_in(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                                   (uint16_t)(OS_USB_DESC_OTHER_SPEED_CONFIGURATION << 8),
                                   0u, 64u));
  TEST_CHECK(g_udc.ep0_capture_len == 32u);
  TEST_CHECK(g_udc.ep0_capture[1] == OS_USB_DESC_OTHER_SPEED_CONFIGURATION);

  /* SET_CONFIGURATION(1) at HS -> active_mps == 512! */
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_ADDRESS, 1u, 0u));
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u));
  TEST_CHECK(g_fn.active && g_fn.active_speed == OS_USB_SPEED_HIGH &&
             g_fn.active_mps == 512u);
  TEST_CHECK(g_udc.ep_in_open[2] && g_udc.ep_in_mps[2] == 512u);
  TEST_CHECK(os_usb_dev_get_state(&k_alias, &st).code == OS_OK);
  TEST_CHECK(st.state == OS_USB_STATE_CONFIGURED && st.speed == OS_USB_SPEED_HIGH &&
             st.configuration == 1u);

  /* SET_INTERFACE / GET_INTERFACE */
  TEST_CHECK(host_control_nodata(&g_udc, 0x01u, OS_USB_REQ_SET_INTERFACE, 1u, 0u));
  TEST_CHECK(g_fn.current_alt == 1u);
  TEST_CHECK(host_drain_control_in(&g_udc, 0x81u, OS_USB_REQ_GET_INTERFACE, 0u, 0u, 1u));
  TEST_CHECK(g_udc.ep0_capture_len == 1u && g_udc.ep0_capture[0] == 1u);

  /* SET_FEATURE(ENDPOINT_HALT) -> GET_STATUS -> CLEAR_FEATURE(ENDPOINT_HALT) */
  TEST_CHECK(host_control_nodata(&g_udc, 0x02u, OS_USB_REQ_SET_FEATURE,
                                 OS_USB_FEAT_ENDPOINT_HALT, 0x82u));
  TEST_CHECK(host_drain_control_in(&g_udc, 0x82u, OS_USB_REQ_GET_STATUS, 0u, 0x82u, 2u));
  TEST_CHECK(g_udc.ep0_capture_len == 2u && os_usb_get_le16(g_udc.ep0_capture) == 1u);
  TEST_CHECK(host_control_nodata(&g_udc, 0x02u, OS_USB_REQ_CLEAR_FEATURE,
                                 OS_USB_FEAT_ENDPOINT_HALT, 0x82u));
  TEST_CHECK(g_fn.clear_halt_calls == 1u && g_fn.last_clear_halt_ep == 0x82u);
  TEST_CHECK(host_drain_control_in(&g_udc, 0x82u, OS_USB_REQ_GET_STATUS, 0u, 0x82u, 2u));
  TEST_CHECK(os_usb_get_le16(g_udc.ep0_capture) == 0u);

  /* Class Control-IN, Control-OUT (7B), and No-Data OUT */
  TEST_CHECK(host_drain_control_in(&g_udc, 0xA1u, 0x21u, 0u, 0u, 7u));
  TEST_CHECK(g_udc.ep0_capture_len == 7u && g_udc.ep0_capture[6] == 0x08u);
  {
    const uint8_t lc_in[7] = { 0x80, 0x25, 0x00, 0x00, 0x00, 0x00, 0x08 };
    /* Verify [P1 #5-nuttx]: DMA mode arms full 64B (OS_USB_EP0_MPS) on EP0 OUT */
    TEST_CHECK(host_control_out(&g_udc, 0x21u, 0x20u, 0u, 0u, lc_in, 7u));
    TEST_CHECK(g_fn.class_out_len == 7u &&
               memcmp(g_fn.class_out_buf, lc_in, 7u) == 0);
  }
  TEST_CHECK(host_control_nodata(&g_udc, 0x21u, 0x22u, 0x0003u, 0u));
  TEST_CHECK(g_fn.last_class_req == 0x22u);

  /* [D3-P3-1] Endpoint-recipient class SETUP reserved-bit validation:
   * valid wIndex (0x0002 / 0x0001) routes to class_setup; reserved bits
   * (wIndex = 0x0071 / 0x0072) MUST STALL at EP0 without invoking class_setup.
   */
  {
    uint32_t ep1_gen = 0u;

    TEST_CHECK(os_usb_dev_ep_open(g_udc.port, &g_fn.base,
                                  os_usb_ep_addr_out(1u), OS_USB_EP_TYPE_BULK,
                                  g_fn.active_mps, &ep1_gen).code == OS_OK);

    g_fn.last_class_req = 0u;
    TEST_CHECK(host_control_nodata(&g_udc, 0x22u, 0x22u, 0u, 0x0001u));
    TEST_CHECK(g_fn.last_class_req == 0x22u);

    g_fn.last_class_req = 0u;
    TEST_CHECK(!host_control_nodata(&g_udc, 0x22u, 0x22u, 0u, 0x0071u));
    TEST_CHECK(g_udc.ep0_stall_events == 1u);
    TEST_CHECK(g_fn.last_class_req == 0u);

    g_fn.last_class_req = 0u;
    TEST_CHECK(!host_control_nodata(&g_udc, 0x22u, 0x22u, 0u, 0x0072u));
    TEST_CHECK(g_udc.ep0_stall_events == 1u);
    TEST_CHECK(g_fn.last_class_req == 0u);

    os_usb_dev_ep_close(g_udc.port, os_usb_ep_addr_out(1u), ep1_gen);
  }

  /* Bulk EP2 TX/RX DMA + cache coherence + [P1 #4-nuttx] ZLP BUSY/DISCONNECTED guard */
  {
    uint8_t *tx_buf = g_axi_cpu_cache + 512u;
    uint8_t *rx_buf = g_axi_cpu_cache + 1024u;
    for (i = 0u; i < 128u; i++)
      {
        tx_buf[i] = (uint8_t)(0x50u + i);
      }
    /* Poison bus backing RAM before TX to prove cache clean flushed tx_buf! */
    memset(g_axi_bus_ram + 512u, 0xEE, 128u);

    TEST_CHECK(os_usb_dev_ep_tx(g_udc.port, 0x82u, g_fn.ep_in_gen, tx_buf, 128u).code == OS_OK);
    TEST_CHECK(g_udc.data_in_armed && g_udc.data_in_len == 128u);
    TEST_CHECK(memcmp(g_udc.data_in_capture, tx_buf, 128u) == 0);
    if (use_dma)
      {
        /* ZLP while DMA TX is active must return OS_BUSY; closed EP -> OS_DISCONNECTED */
        TEST_CHECK(os_usb_dev_ep_tx(g_udc.port, 0x82u, g_fn.ep_in_gen, NULL, 0u).code == OS_BUSY);
        TEST_CHECK(os_usb_dev_ep_tx(g_udc.port, 0x83u, 1u, NULL, 0u).code == OS_DISCONNECTED);
      }
    g_udc.data_in_armed = false;
    os_usb_udc_on_ep_in_done(g_udc.port, 0x82u, 128u);
    TEST_CHECK(g_fn.ep_in_done_calls == 1u && g_fn.ep_in_last_xferred == 128u);

    /* Bulk RX: poison CPU cache, write fresh pattern to bus RAM, complete RX */
    memset(rx_buf, 0xAA, 512u);
    TEST_CHECK(os_usb_dev_ep_rx(g_udc.port, 0x02u, g_fn.ep_out_gen, rx_buf, 512u).code == OS_OK);
    TEST_CHECK(g_udc.data_out_armed && g_udc.data_out_max == 512u);
    if (use_dma)
      {
        TEST_CHECK(os_usb_dev_ep_rx(g_udc.port, 0x02u, g_fn.ep_out_gen, NULL, 0u).code == OS_BUSY);
        TEST_CHECK(os_usb_dev_ep_rx(g_udc.port, 0x03u, 1u, NULL, 0u).code == OS_DISCONNECTED);
      }
    {
      uint8_t *dst = use_dma ? resolve_bus_ptr(g_udc.data_out_dma_addr)
                             : g_udc.data_out_irq_buf;
      for (i = 0u; i < 96u; i++)
        {
          dst[i] = (uint8_t)(0xA0u ^ i);
        }
    }
    g_udc.data_out_armed = false;
    os_usb_udc_on_ep_out_done(g_udc.port, 0x02u, 96u);
    TEST_CHECK(g_fn.ep_out_done_calls == 1u && g_fn.ep_out_last_xferred == 96u);
    for (i = 0u; i < 96u; i++)
      {
        TEST_CHECK(rx_buf[i] == (uint8_t)(0xA0u ^ i));
      }
  }

  /* Mid-transfer Reset releases active EP DMA mappings with zero leaks */
  {
    uint8_t *rx_buf = g_axi_cpu_cache + 1024u;
    TEST_CHECK(os_usb_dev_ep_rx(g_udc.port, 0x02u, g_fn.ep_out_gen, rx_buf, 512u).code == OS_OK);
    os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
    TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep_out[2].dma));
    TEST_CHECK(!g_udc.ep_out_open[2]);
  }

  /* Disconnect -> restore DefaultSerial via NULL -> reconnect -> verify 2B-aligned
   * DTB DefaultSerial "DEF-001" streams cleanly even in DMA mode!
   */
  TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_set_serial_string(dev, NULL).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
  TEST_CHECK(host_drain_control_in(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                                   (uint16_t)((OS_USB_DESC_STRING << 8) | 3u),
                                   0x0409u, 64u));
  TEST_CHECK(g_udc.ep0_capture_len == 16u);
  TEST_CHECK(g_udc.ep0_capture[2] == 'D' && g_udc.ep0_capture[14] == '1');

  /* SET_CONFIGURATION(0) deconfigures cleanly */
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_ADDRESS, 1u, 0u));
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u));
  TEST_CHECK(g_fn.active);
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 0u, 0u));
  TEST_CHECK(!g_fn.active && !g_udc.ep_in_open[2]);

  TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->setup_dma_map));
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));
  TEST_CHECK(!g_udc.port->ep0_setup_armed);
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);

  if (use_dma)
    {
      /* Re-applying topology proves zero leaked bounce blocks */
      TEST_CHECK(os_dma_set_memory_topology(&g_sim_topo).code == OS_OK);
      TEST_CHECK(g_cache_clean_calls > 0u && g_cache_invalidate_calls > 0u);
    }

  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 4: Multi-Observer Snapshot, Concurrent Unwatch Anti-UAF,
 *         Cursor-Safe wait_event Anti-TOCTOU, and family_reset Wakeup
 * ========================================================================= */

typedef struct blocking_watcher_ctx
{
  os_usb_dev_listener base;
  HANDLE entered_ev;
  HANDLE release_ev;
  volatile uint32_t seen_events;
  volatile uint32_t call_count;
} blocking_watcher_ctx;

static void blocking_watcher_cb(os_usb_dev_listener *self, uint32_t events)
{
  blocking_watcher_ctx *ctx =
    OS_CONTAINER_OF(self, blocking_watcher_ctx, base);
  ctx->seen_events |= events;
  ctx->call_count++;
  SetEvent(ctx->entered_ev);
  WaitForSingleObject(ctx->release_ev, 5000u);
}

static DWORD WINAPI unwatch_thread_fn(LPVOID param)
{
  blocking_watcher_ctx *ctx = (blocking_watcher_ctx *)param;
  const os_usb_dev_alias k_alias = { "usb_main", false };
  os_result res = os_usb_dev_unwatch(&k_alias, &ctx->base);
  return (DWORD)res.code;
}

typedef struct reset_wait_ctx
{
  HANDLE started_ev;
  uint32_t seq;
  os_result res;
  uint32_t out_events;
} reset_wait_ctx;

static DWORD WINAPI wait_for_reset_thread_fn(LPVOID param)
{
  reset_wait_ctx *ctx = (reset_wait_ctx *)param;
  const os_usb_dev_alias k_alias = { "usb_main", false };
  SetEvent(ctx->started_ev);
  ctx->res = os_usb_dev_wait_event(&k_alias, OS_USB_DEV_EV_SUSPENDED,
                                   &ctx->seq, OS_DEADLINE_MS(5000),
                                   &ctx->out_events);
  return 0u;
}

static int test_watchers_and_wait_event(void)
{
  const os_usb_dev_alias k_alias = { "usb_main", false };
  os_usb_dev dev = OS_USB_DEV_INVALID;
  os_usb_dev_state_info st;
  uint32_t seq;
  uint32_t ev = 0u;

  TEST_CHECK(boot_mock_usb_platform(false, false).code == OS_OK);
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);

  /* 4a. Cursor anti-TOCTOU: capture seq BEFORE connect() & CONFIGURED, then wait */
  TEST_CHECK(os_usb_dev_get_state(&k_alias, &st).code == OS_OK);
  seq = st.event_seq;
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_FULL);
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_ADDRESS, 1u, 0u));
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u));

  /* Now call wait_event AFTER CONFIGURED already happened -> MUST NOT miss edge! */
  TEST_CHECK(os_usb_dev_wait_event(&k_alias, OS_USB_DEV_EV_CONFIGURED,
                                   &seq, OS_DEADLINE_MS(50), &ev).code == OS_OK);
  TEST_CHECK((ev & OS_USB_DEV_EV_CONFIGURED) != 0u);
  TEST_CHECK(seq != st.event_seq);

  /* Waiting again with updated seq must NOT spuriously trigger -> OS_TIMEOUT */
  TEST_CHECK(os_usb_dev_wait_event_path("/dev/typed/usb0",
                                        OS_USB_DEV_EV_CONFIGURED,
                                        &seq, OS_DEADLINE_MS(20),
                                        &ev).code == OS_TIMEOUT);

  /* 4b. Multi-watcher snapshot & duplicate rejection */
  {
    blocking_watcher_ctx w1;
    blocking_watcher_ctx w2;

    memset(&w1, 0, sizeof(w1));
    memset(&w2, 0, sizeof(w2));
    w1.base.on_event = blocking_watcher_cb;
    w1.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    w1.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    w2.base.on_event = blocking_watcher_cb;
    w2.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    w2.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    SetEvent(w1.release_ev);
    SetEvent(w2.release_ev);

    TEST_CHECK(os_usb_dev_watch(&k_alias, &w1.base, OS_USB_DEV_EV_SUSPENDED,
                                &st).code == OS_OK);
    TEST_CHECK(os_usb_dev_watch(&k_alias, &w1.base, OS_USB_DEV_EV_SUSPENDED,
                                NULL).code == OS_ALREADY_EXISTS);
    TEST_CHECK(os_usb_dev_watch_path("/dev/typed/usb0", &w2.base,
                                     OS_USB_DEV_EV_SUSPENDED | OS_USB_DEV_EV_RESUMED,
                                     NULL).code == OS_OK);

    os_usb_udc_on_suspend(g_udc.port);
    TEST_CHECK(w1.call_count == 1u && (w1.seen_events & OS_USB_DEV_EV_SUSPENDED) != 0u);
    TEST_CHECK(w2.call_count == 1u && (w2.seen_events & OS_USB_DEV_EV_SUSPENDED) != 0u);

    os_usb_udc_on_resume(g_udc.port);
    TEST_CHECK(w1.call_count == 1u);
    TEST_CHECK(w2.call_count == 2u && (w2.seen_events & OS_USB_DEV_EV_RESUMED) != 0u);

    TEST_CHECK(os_usb_dev_unwatch(&k_alias, &w1.base).code == OS_OK);
    TEST_CHECK(os_usb_dev_unwatch(&k_alias, &w1.base).code == OS_NOT_FOUND);
    TEST_CHECK(os_usb_dev_unwatch_path("/dev/typed/usb0", &w2.base).code == OS_OK);

    CloseHandle(w1.entered_ev);
    CloseHandle(w1.release_ev);
    CloseHandle(w2.entered_ev);
    CloseHandle(w2.release_ev);
  }

  /* 4b2. Chunked dispatch supports >8 concurrent watchers with zero cap */
  {
    blocking_watcher_ctx many[12];
    uint32_t k;

    memset(many, 0, sizeof(many));
    for (k = 0u; k < 12u; k++)
      {
        many[k].base.on_event = blocking_watcher_cb;
        many[k].entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
        many[k].release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
        SetEvent(many[k].release_ev);
        TEST_CHECK(os_usb_dev_watch(&k_alias, &many[k].base,
                                    OS_USB_DEV_EV_SUSPENDED,
                                    NULL).code == OS_OK);
      }

    os_usb_udc_on_suspend(g_udc.port);
    for (k = 0u; k < 12u; k++)
      {
        TEST_CHECK(many[k].call_count == 1u &&
                   (many[k].seen_events & OS_USB_DEV_EV_SUSPENDED) != 0u);
      }
    os_usb_udc_on_resume(g_udc.port);

    for (k = 0u; k < 12u; k++)
      {
        TEST_CHECK(os_usb_dev_unwatch(&k_alias, &many[k].base).code == OS_OK);
        CloseHandle(many[k].entered_ev);
        CloseHandle(many[k].release_ev);
      }
  }

  /* 4c. os_usb_dev_family_reset() wakes blocked wait_event with OS_UNAVAILABLE */
  {
    reset_wait_ctx rctx;
    HANDLE wth;

    memset(&rctx, 0, sizeof(rctx));
    rctx.started_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    TEST_CHECK(os_usb_dev_get_state(&k_alias, &st).code == OS_OK);
    rctx.seq = st.event_seq;

    wth = CreateThread(NULL, 0, wait_for_reset_thread_fn, &rctx, 0, NULL);
    TEST_CHECK(wth != NULL);
    WaitForSingleObject(rctx.started_ev, 2000u);
    Sleep(30u);

    os_usb_dev_family_reset();

    TEST_CHECK(WaitForSingleObject(wth, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(rctx.res.code == OS_UNAVAILABLE);
    CloseHandle(wth);
    CloseHandle(rctx.started_ev);
  }

  os_platform_reset();
  return 0;
}

/* Helper thread for true concurrent callback vs unwatch barrier test */
static DWORD WINAPI fire_suspend_thread_fn(LPVOID param)
{
  os_usb_dev_port *port = (os_usb_dev_port *)param;
  os_usb_udc_on_suspend(port);
  return 0u;
}

static int test_concurrent_unwatch_quiesce(void)
{
  const os_usb_dev_alias k_alias = { "usb_main", false };
  os_usb_dev dev = OS_USB_DEV_INVALID;
  blocking_watcher_ctx w1;
  HANDLE cb_th;
  HANDLE unwatch_th;
  DWORD exit_code = 0u;

  TEST_CHECK(boot_mock_usb_platform(false, false).code == OS_OK);
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_FULL);

  memset(&w1, 0, sizeof(w1));
  w1.base.on_event = blocking_watcher_cb;
  w1.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  w1.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);

  TEST_CHECK(os_usb_dev_watch(&k_alias, &w1.base, OS_USB_DEV_EV_SUSPENDED,
                              NULL).code == OS_OK);

  /* Thread A enters on_event callback and pauses on release_ev */
  cb_th = CreateThread(NULL, 0, fire_suspend_thread_fn, g_udc.port, 0, NULL);
  TEST_CHECK(cb_th != NULL);
  TEST_CHECK(WaitForSingleObject(w1.entered_ev, 2000u) == WAIT_OBJECT_0);

  /* Thread B calls unwatch while callback is active -> MUST block on quiesce! */
  unwatch_th = CreateThread(NULL, 0, unwatch_thread_fn, &w1, 0, NULL);
  TEST_CHECK(unwatch_th != NULL);
  TEST_CHECK(WaitForSingleObject(unwatch_th, 40u) == WAIT_TIMEOUT);

  /* Release callback -> both Thread A and Thread B finish cleanly with zero UAF */
  SetEvent(w1.release_ev);
  TEST_CHECK(WaitForSingleObject(cb_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(unwatch_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(GetExitCodeThread(unwatch_th, &exit_code) && exit_code == OS_OK);

  CloseHandle(cb_th);
  CloseHandle(unwatch_th);
  CloseHandle(w1.entered_ev);
  CloseHandle(w1.release_ev);

  TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 5: DMA Back-to-Back SETUP (setup_dma_buf + 8/16) & DATA_OUT Preempted
 *         SETUP (ep0_buf) Cache Invalidation and Slot Selection
 * ========================================================================= */

static int test_dma_b2b_and_preempted_setup(void)
{
  const os_usb_dev_alias k_alias = { "usb_main", false };
  os_usb_dev dev = OS_USB_DEV_INVALID;
  uint8_t stale_pkt[8] = { 0x00u, OS_USB_REQ_SET_ADDRESS, 3u, 0u, 0u, 0u, 0u, 0u };
  uint8_t b2b2_pkt[8]  = { 0x00u, OS_USB_REQ_SET_ADDRESS, 11u, 0u, 0u, 0u, 0u, 0u };
  uint8_t b2b3_pkt[8]  = { 0x00u, OS_USB_REQ_SET_ADDRESS, 15u, 0u, 0u, 0u, 0u, 0u };
  uint8_t preempt_pkt[8] = { 0x00u, OS_USB_REQ_SET_CONFIGURATION, 0u, 0u, 0u, 0u, 0u, 0u };
  uint8_t *setup_bus;
  uint8_t *ep0_bus;

  TEST_CHECK(boot_mock_usb_platform(true, true).code == OS_OK);
  TEST_CHECK(os_usb_dev_register_function(g_udc.port, &g_fn.base).code == OS_OK);
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);

  /* 5a. Back-to-Back SETUP #2 at setup_dma_buf + 8:
   * Poison CPU cache for all 32B of setup_dma_buf, write stale SETUP #1 at
   * offset 0 and active SETUP #2 (SET_ADDRESS=11) at offset 8 in bus RAM.
   */
  TEST_CHECK(g_udc.port->ep0_setup_armed);
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->setup_dma_map));
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));
  setup_bus = resolve_bus_ptr(g_udc.last_setup_dma_addr);
  memset(g_fcfg.setup_dma_buf, 0xCC, 32u);
  memcpy(setup_bus + 0u, stale_pkt, 8u);
  memcpy(setup_bus + 8u, b2b2_pkt, 8u);
  g_udc.ep0_stall_events = 0u;

  os_usb_udc_on_setup_dma(g_udc.port, g_udc.last_setup_dma_addr + 8u);
  TEST_CHECK(g_udc.ep0_stall_events == 0u);
  TEST_CHECK(g_udc.hw_address == 11u);
  TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 0u);
  g_udc.ep0_in_armed = false;
  os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 0u);

  /* 5b. Back-to-Back SETUP #3 at setup_dma_buf + 16 (SET_ADDRESS=15) */
  TEST_CHECK(g_udc.port->ep0_setup_armed);
  setup_bus = resolve_bus_ptr(g_udc.last_setup_dma_addr);
  memset(g_fcfg.setup_dma_buf, 0xBB, 32u);
  memcpy(setup_bus + 0u, stale_pkt, 8u);
  memcpy(setup_bus + 16u, b2b3_pkt, 8u);
  g_udc.ep0_stall_events = 0u;

  os_usb_udc_on_setup_dma(g_udc.port, g_udc.last_setup_dma_addr + 16u);
  TEST_CHECK(g_udc.ep0_stall_events == 0u);
  TEST_CHECK(g_udc.hw_address == 15u);
  TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 0u);
  g_udc.ep0_in_armed = false;
  os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 0u);

  /* 5c. Misaligned DMA cursor (setup_dma_addr + 4) and sentinel 0u stall fail-closed */
  {
    uint32_t err_before = g_udc.port->ep_error_count;
    TEST_CHECK(g_udc.port->ep0_setup_armed);
    setup_bus = resolve_bus_ptr(g_udc.last_setup_dma_addr);
    memset(g_fcfg.setup_dma_buf, 0xAA, 32u);
    memcpy(setup_bus + 0u, stale_pkt, 8u);
    g_udc.ep0_stall_events = 0u;
    os_usb_udc_on_setup_dma(g_udc.port, g_udc.last_setup_dma_addr + 4u);
    TEST_CHECK(g_udc.ep0_stall_events == 1u);
    TEST_CHECK(g_udc.port->ep_error_count == err_before + 1u);
    os_usb_udc_on_setup_dma(g_udc.port, 0u);
    TEST_CHECK(g_udc.ep0_stall_events == 2u);
    TEST_CHECK(g_udc.port->ep_error_count == err_before + 2u);
  }

  /* 5d. Host preempts active EP0 DATA_OUT with a new SETUP placed in ep0_buf:
   * First configure the device and start a Class Control-OUT (SET_LINE_CODING, 7B)
   * so ep0_stage == DATA_OUT, ep0_setup_armed == false, and persistent ep0_dma_map
   * stays active.
   */
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u));
  host_send_setup(&g_udc, 0x21u, 0x20u, 0u, 0u, 7u);
  TEST_CHECK(g_udc.ep0_stall_events == 0u);
  TEST_CHECK(g_udc.ep0_out_armed && !g_udc.port->ep0_setup_armed);
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->setup_dma_map));

  /* Hardware DMA writes preempting SETUP (SET_ADDRESS=19) into bus RAM backing
   * ep0_buf while CPU cache still holds poisoned 0xDD bytes.
   */
  ep0_bus = resolve_bus_ptr(g_udc.ep0_out_dma_addr);
  memset(g_fcfg.ep0_buf, 0xDD, 64u);
  memcpy(ep0_bus, preempt_pkt, 8u);

  os_usb_udc_on_setup_dma(g_udc.port, g_udc.ep0_out_dma_addr);
  TEST_CHECK(g_udc.ep0_stall_events == 0u);
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));
  TEST_CHECK(g_udc.port->ep0_setup_armed);
  TEST_CHECK(g_udc.port->configuration == 0u);
  TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 0u);
  g_udc.ep0_in_armed = false;
  os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 0u);

  TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->setup_dma_map));
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));
  TEST_CHECK(!g_udc.port->ep0_setup_armed);
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  /* Re-applying topology proves zero leaked DMA mappings or bounce blocks */
  TEST_CHECK(os_dma_set_memory_topology(&g_sim_topo).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 6: DMA STATUS_OUT (64B ep0_buf) Normal ZLP & Preemptive SETUP
 * ========================================================================= */

static int test_dma_status_out_zlp_and_preempted_setup(void)
{
  const os_usb_dev_alias k_alias = { "usb_main", false };
  os_usb_dev dev = OS_USB_DEV_INVALID;
  uint8_t stale_setup[8]   = { 0x00u, OS_USB_REQ_SET_ADDRESS, 5u, 0u, 0u, 0u, 0u, 0u };
  uint8_t preempt_setup[8] = { 0x00u, OS_USB_REQ_SET_ADDRESS, 27u, 0u, 0u, 0u, 0u, 0u };
  uint32_t arm_before;
  uint8_t *setup_bus;
  uint8_t *ep0_bus;

  TEST_CHECK(boot_mock_usb_platform(true, true).code == OS_OK);
  TEST_CHECK(os_usb_dev_register_function(g_udc.port, &g_fn.base).code == OS_OK);
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);

  /* 6a. Normal STATUS_OUT ZLP in DMA mode:
   * Control-IN (GET_DESCRIPTOR DEVICE, 18B) completes DATA_IN -> enters
   * OS_USB_EP0_STATUS_OUT with setup_dma released and ep_out_dma[0] armed on
   * 64B ep0_buf. Receiving ZLP (xferred == 0) returns to IDLE and rearms SETUP.
   */
  host_send_setup(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                  (uint16_t)(OS_USB_DESC_DEVICE << 8), 0u, 18u);
  TEST_CHECK(g_udc.ep0_stall_events == 0u);
  TEST_CHECK(g_udc.port->ep0_stage == OS_USB_EP0_DATA_IN);
  TEST_CHECK(g_udc.port->ep0_setup_armed);
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->setup_dma_map));
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));
  TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 18u);

  g_udc.ep0_in_armed = false;
  os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 18u);

  TEST_CHECK(g_udc.ep0_stall_events == 0u);
  TEST_CHECK(g_udc.port->ep0_stage == OS_USB_EP0_STATUS_OUT);
  TEST_CHECK(!g_udc.port->ep0_setup_armed);
  /* Persistent v3 DMA mappings stay pinned across the entire connection */
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->setup_dma_map));
  TEST_CHECK(g_udc.ep0_out_armed && g_udc.ep0_out_max == OS_USB_EP0_MPS);
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));
  TEST_CHECK(g_udc.ep0_out_dma_addr ==
             (uintptr_t)g_fcfg.ep0_buf + AXI_DMA_OFFSET);

  arm_before = g_udc.arm_setup_calls;
  g_udc.ep0_out_armed = false;
  {
    uint32_t inv_zlp_before = g_ep0_inv_calls;
    os_usb_udc_on_ep_out_done(g_udc.port, os_usb_ep_addr_out(0u), 0u);
    TEST_CHECK(g_ep0_inv_calls == inv_zlp_before);
  }

  TEST_CHECK(g_udc.ep0_stall_events == 0u);
  TEST_CHECK(g_udc.port->ep0_stage == OS_USB_EP0_IDLE);
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));
  TEST_CHECK(g_udc.port->ep0_setup_armed);
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->setup_dma_map));
  TEST_CHECK(g_udc.arm_setup_calls == arm_before + 1u);

  /* 6b. Host preempts OS_USB_EP0_STATUS_OUT with a new SETUP written into
   * ep0_buf by DMA. Plant a recognizable stale SETUP (SET_ADDRESS=5) in
   * setup_dma_buf (both CPU and bus RAM) to prove it is NEVER replayed!
   */
  host_send_setup(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                  (uint16_t)(OS_USB_DESC_DEVICE << 8), 0u, 18u);
  TEST_CHECK(g_udc.ep0_stall_events == 0u);
  TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 18u);
  g_udc.ep0_in_armed = false;
  os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 18u);

  TEST_CHECK(g_udc.port->ep0_stage == OS_USB_EP0_STATUS_OUT);
  TEST_CHECK(!g_udc.port->ep0_setup_armed);
  TEST_CHECK(g_udc.ep0_out_armed && g_udc.ep0_out_max == OS_USB_EP0_MPS);
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));

  /* Plant stale SETUP in setup_dma_buf; poison ep0_buf CPU cache with 0xEE;
   * write new SETUP (SET_ADDRESS=27) into bus RAM backing ep0_buf.
   */
  setup_bus = resolve_bus_ptr((uintptr_t)g_fcfg.setup_dma_buf + AXI_DMA_OFFSET);
  memcpy(g_fcfg.setup_dma_buf, stale_setup, 8u);
  memcpy(setup_bus, stale_setup, 8u);

  ep0_bus = resolve_bus_ptr(g_udc.ep0_out_dma_addr);
  memset(g_fcfg.ep0_buf, 0xEE, OS_USB_EP0_MPS);
  memcpy(ep0_bus, preempt_setup, 8u);
  g_udc.ep0_stall_events = 0u;

  os_usb_udc_on_setup_dma(g_udc.port, g_udc.ep0_out_dma_addr);

  TEST_CHECK(g_udc.ep0_stall_events == 0u);
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));
  TEST_CHECK(g_udc.hw_address == 27u);
  TEST_CHECK(g_udc.port->ep0_stage == OS_USB_EP0_STATUS_IN);
  TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 0u);
  TEST_CHECK(g_udc.port->ep0_setup_armed);

  g_udc.ep0_in_armed = false;
  os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 0u);
  TEST_CHECK(g_udc.port->ep0_stage == OS_USB_EP0_IDLE);

  TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->setup_dma_map));
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));
  TEST_CHECK(!g_udc.port->ep0_setup_armed);
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  /* Re-applying topology proves zero leaked DMA mappings or bounce blocks */
  TEST_CHECK(os_dma_set_memory_topology(&g_sim_topo).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 7: DMA STATUS_IN Completion Must Not Double-Call ep0_arm_setup()
 * ========================================================================= */

static int test_dma_status_in_no_double_arm_setup(void)
{
  const os_usb_dev_alias k_alias = { "usb_main", false };
  os_usb_dev dev = OS_USB_DEV_INVALID;
  uint32_t arm_before;
  os_dma_mapping map_before;

  TEST_CHECK(boot_mock_usb_platform(true, true).code == OS_OK);
  TEST_CHECK(os_usb_dev_register_function(g_udc.port, &g_fn.base).code == OS_OK);
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);

  /* 7a. Control-No-Data (SET_ADDRESS=33) enters STATUS_IN and rearms SETUP once;
   * completing STATUS_IN XFRC must NOT invoke ep0_arm_setup() a second time.
   */
  host_send_setup(&g_udc, 0x00u, OS_USB_REQ_SET_ADDRESS, 33u, 0u, 0u);
  TEST_CHECK(g_udc.ep0_stall_events == 0u);
  TEST_CHECK(g_udc.hw_address == 33u);
  TEST_CHECK(g_udc.port->ep0_stage == OS_USB_EP0_STATUS_IN);
  TEST_CHECK(g_udc.port->ep0_setup_armed);
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->setup_dma_map));
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));
  TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 0u);

  arm_before = g_udc.arm_setup_calls;
  map_before = g_udc.port->setup_dma_map;

  g_udc.ep0_in_armed = false;
  os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 0u);

  TEST_CHECK(g_udc.port->ep0_stage == OS_USB_EP0_IDLE);
  TEST_CHECK(g_udc.arm_setup_calls == arm_before);
  TEST_CHECK(g_udc.port->ep0_setup_armed);
  TEST_CHECK(memcmp(&g_udc.port->setup_dma_map, &map_before, sizeof(map_before)) == 0);

  /* 7b. Control-OUT (SET_LINE_CODING, 7B) enters STATUS_IN after DATA_OUT and
   * rearms SETUP once; completing STATUS_IN XFRC must NOT double-call arm_setup.
   */
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u));
  host_send_setup(&g_udc, 0x21u, 0x20u, 0u, 0u, 7u);
  TEST_CHECK(g_udc.ep0_out_armed && g_udc.ep0_out_max == OS_USB_EP0_MPS);
  {
    const uint8_t lc_in[7] = { 0x00, 0xC2, 0x01, 0x00, 0x00, 0x00, 0x08 };
    uint8_t *dst = resolve_bus_ptr(g_udc.ep0_out_dma_addr);
    memcpy(dst, lc_in, 7u);
  }
  g_udc.ep0_out_armed = false;
  os_usb_udc_on_ep_out_done(g_udc.port, os_usb_ep_addr_out(0u), 7u);

  TEST_CHECK(g_udc.port->ep0_stage == OS_USB_EP0_STATUS_IN);
  TEST_CHECK(g_udc.port->ep0_setup_armed);
  TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 0u);

  arm_before = g_udc.arm_setup_calls;
  map_before = g_udc.port->setup_dma_map;

  g_udc.ep0_in_armed = false;
  os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 0u);

  TEST_CHECK(g_udc.port->ep0_stage == OS_USB_EP0_IDLE);
  TEST_CHECK(g_udc.arm_setup_calls == arm_before);
  TEST_CHECK(g_udc.port->ep0_setup_armed);
  TEST_CHECK(memcmp(&g_udc.port->setup_dma_map, &map_before, sizeof(map_before)) == 0);

  TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->setup_dma_map));
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));
  TEST_CHECK(!g_udc.port->ep0_setup_armed);
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_dma_set_memory_topology(&g_sim_topo).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 8: USB DMA Mode Fail-Fast Rejects Non-Zero-Copy Buffers (allow_bounce=false)
 * ========================================================================= */

static int test_dma_failfast_rejects_non_zerocopy_buffers(void)
{
  const os_usb_dev_alias k_alias = { "usb_main", false };
  os_usb_dev dev = OS_USB_DEV_INVALID;
  static _Alignas(32) uint8_t s_unreachable_dtcm[64];

  TEST_CHECK(boot_mock_usb_platform(true, true).code == OS_OK);
  TEST_CHECK(os_usb_dev_register_function(g_udc.port, &g_fn.base).code == OS_OK);
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_ADDRESS, 1u, 0u));
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u));

  /* Unreachable buffer MUST fail-fast with OS_DMA_UNREACHABLE (never bounce!) */
  TEST_CHECK(os_usb_dev_ep_tx(g_udc.port, 0x82u, g_fn.ep_in_gen, s_unreachable_dtcm, 64u).code ==
             OS_DMA_UNREACHABLE);
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep_in[2].dma));

  TEST_CHECK(os_usb_dev_ep_rx(g_udc.port, 0x02u, g_fn.ep_out_gen, s_unreachable_dtcm, 64u).code ==
             OS_DMA_UNREACHABLE);
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep_out[2].dma));

  /* Unaligned WB RX buffer MUST fail-fast with OS_ALIGNMENT_ERROR (never bounce!) */
  TEST_CHECK(os_usb_dev_ep_rx(g_udc.port, 0x02u, g_fn.ep_out_gen, g_axi_cpu_cache + 1024u + 5u, 64u).code ==
             OS_ALIGNMENT_ERROR);
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep_out[2].dma));

  TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_dma_set_memory_topology(&g_sim_topo).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 9: os_usb_dev_open_device & os_usb_dev_close(deadline) Quiesce/Rollback
 * ========================================================================= */

typedef struct dev_connect_worker_ctx
{
  os_usb_dev dev;
  os_result  res;
} dev_connect_worker_ctx;

static DWORD WINAPI dev_connect_worker_fn(LPVOID param)
{
  dev_connect_worker_ctx *ctx = (dev_connect_worker_ctx *)param;
  ctx->res = os_usb_dev_connect(ctx->dev);
  return 0u;
}

typedef struct delayed_release_ctx
{
  HANDLE ev;
  DWORD  delay_ms;
} delayed_release_ctx;

static DWORD WINAPI delayed_release_fn(LPVOID param)
{
  delayed_release_ctx *ctx = (delayed_release_ctx *)param;
  Sleep(ctx->delay_ms);
  SetEvent(ctx->ev);
  return 0u;
}

static int test_open_device_and_close_deadline(void)
{
  const os_usb_dev_alias k_alias = { "usb_main", false };
  os_device_desc bad_dev;
  os_usb_dev dev = OS_USB_DEV_INVALID;
  os_usb_dev dev2 = OS_USB_DEV_INVALID;
  os_usb_dev dev3 = OS_USB_DEV_INVALID;
  blocking_watcher_ctx w;
  dev_connect_worker_ctx cctx;
  delayed_release_ctx rctx;
  HANDLE connect_th;
  HANDLE release_th;

  TEST_CHECK(boot_mock_usb_platform(false, false).code == OS_OK);

  /* Negative contract checks for os_usb_dev_open_device */
  TEST_CHECK(os_usb_dev_open_device(NULL, &dev).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_dev_open_device(&g_devs[0], NULL).code ==
             OS_INVALID_ARGUMENT);

  memset(&bad_dev, 0, sizeof(bad_dev));
  bad_dev.family = OS_FAMILY_USB_SERIAL;
  bad_dev.state = OS_DEVICE_STATE_READY;
  TEST_CHECK(os_usb_dev_open_device(&bad_dev, &dev).code == OS_TYPE_MISMATCH);

  bad_dev.family = OS_FAMILY_USB_DEV;
  bad_dev.state = OS_DEVICE_STATE_FAILED;
  TEST_CHECK(os_usb_dev_open_device(&bad_dev, &dev).code == OS_UNAVAILABLE);

  g_host_in_isr = true;
  TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &dev).code ==
             OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  /* Valid open_device, double-open OS_BUSY, close & generation bump */
  TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &dev2).code == OS_BUSY);
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &dev2).code == OS_OK);
  TEST_CHECK(dev2.v != dev.v);

  /* Timed close quiesce: block connect() inside EV_CONNECTED watcher callback */
  memset(&w, 0, sizeof(w));
  w.base.on_event = blocking_watcher_cb;
  w.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  w.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(w.entered_ev != NULL && w.release_ev != NULL);
  TEST_CHECK(os_usb_dev_watch(&k_alias, &w.base, OS_USB_DEV_EV_CONNECTED,
                              NULL).code == OS_OK);

  memset(&cctx, 0, sizeof(cctx));
  cctx.dev = dev2;
  connect_th = CreateThread(NULL, 0, dev_connect_worker_fn, &cctx, 0, NULL);
  TEST_CHECK(connect_th != NULL);
  TEST_CHECK(WaitForSingleObject(w.entered_ev, 2000u) == WAIT_OBJECT_0);

  /* Immediate & short deadlines MUST return OS_TIMEOUT and roll back closing */
  TEST_CHECK(os_usb_dev_close(dev2, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);
  TEST_CHECK(os_usb_dev_close(dev2, OS_DEADLINE_MS(25u)).code == OS_TIMEOUT);

  /* Release watcher callback mid-wait -> close() succeeds cleanly */
  rctx.ev = w.release_ev;
  rctx.delay_ms = 25u;
  release_th = CreateThread(NULL, 0, delayed_release_fn, &rctx, 0, NULL);
  TEST_CHECK(release_th != NULL);

  TEST_CHECK(os_usb_dev_close(dev2, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(connect_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(release_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(cctx.res.code == OS_OK);
  CloseHandle(connect_th);
  CloseHandle(release_th);

  /* Stale handle rejected; re-open succeeds and cleans up */
  TEST_CHECK(os_usb_dev_disconnect(dev2).code == OS_NOT_FOUND);
  TEST_CHECK(os_usb_dev_unwatch(&k_alias, &w.base).code == OS_OK);
  CloseHandle(w.entered_ev);
  CloseHandle(w.release_ev);

  TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &dev3).code == OS_OK);
  TEST_CHECK(dev3.v != dev2.v);
  TEST_CHECK(os_usb_dev_disconnect(dev3).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(dev3, OS_DEADLINE_MS(500u)).code == OS_OK);

  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 10: os_usb_dev_get_info, _device Observation APIs & Detach->Drain
 * ========================================================================= */

typedef struct simple_counter_watcher
{
  os_usb_dev_listener base;
  volatile LONG       calls;
  volatile uint32_t   last_ev;
} simple_counter_watcher;

static void simple_counter_cb(os_usb_dev_listener *self, uint32_t events)
{
  simple_counter_watcher *w =
    OS_CONTAINER_OF(self, simple_counter_watcher, base);
  InterlockedIncrement(&w->calls);
  w->last_ev |= events;
}

static DWORD WINAPI fire_reset_thread_fn(LPVOID param)
{
  os_usb_dev_port *port = (os_usb_dev_port *)param;
  os_usb_udc_on_reset(port, OS_USB_SPEED_FULL);
  return 0u;
}

static DWORD WINAPI fire_resume_thread_fn(LPVOID param)
{
  os_usb_dev_port *port = (os_usb_dev_port *)param;
  os_usb_udc_on_resume(port);
  return 0u;
}

static DWORD WINAPI unwatch_device_thread_fn(LPVOID param)
{
  os_usb_dev_listener *listener = (os_usb_dev_listener *)param;
  os_result r = os_usb_dev_unwatch_device(&g_devs[0], listener);
  return (DWORD)r.code;
}

static int test_get_info_device_obs_and_detach_drain(void)
{
  os_usb_dev dev = OS_USB_DEV_INVALID;
  os_usb_dev_info info;
  os_usb_dev_state_info st;
  os_device_desc bad_dev;
  uint32_t seq = 0u;
  uint32_t ev = 0u;

  /* Part A: os_usb_dev_get_info on FS/IRQ vs HS/DMA + negative & ISR checks */
  TEST_CHECK(boot_mock_usb_platform(false, false).code == OS_OK);
  TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &dev).code == OS_OK);

  TEST_CHECK(os_usb_dev_get_info(dev, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_dev_get_info(OS_USB_DEV_INVALID, &info).code ==
             OS_NOT_FOUND);

  memset(&info, 0, sizeof(info));
  TEST_CHECK(os_usb_dev_get_info(dev, &info).code == OS_OK);
  TEST_CHECK(info.vid == 0x1209u && info.pid == 0x7230u &&
             info.bcd_device == 0x0100u && info.ep0_mps == 64u);
  TEST_CHECK(info.max_speed == OS_USB_SPEED_FULL && info.max_endpoints == 9u &&
             info.num_functions == 0u && info.self_powered &&
             !info.remote_wakeup_capable && !info.dma_enabled);

  /* ISR-safe get_info & get_state_device */
  g_host_in_isr = true;
  TEST_CHECK(os_usb_dev_get_info(dev, &info).code == OS_OK);
  TEST_CHECK(os_usb_dev_get_state_device(&g_devs[0], &st).code == OS_OK);
  g_host_in_isr = false;

  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_get_info(dev, &info).code == OS_NOT_FOUND);
  os_platform_reset();

  /* HS + DMA + 1 registered function */
  TEST_CHECK(boot_mock_usb_platform(true, true).code == OS_OK);
  TEST_CHECK(os_usb_dev_register_function(g_udc.port, &g_fn.base).code ==
             OS_OK);
  TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &dev).code == OS_OK);
  memset(&info, 0, sizeof(info));
  TEST_CHECK(os_usb_dev_get_info(dev, &info).code == OS_OK);
  TEST_CHECK(info.max_speed == OS_USB_SPEED_HIGH &&
             info.num_functions == 1u && info.dma_enabled);

  /* Part B: _device observation APIs negative + positive contracts */
  memset(&bad_dev, 0, sizeof(bad_dev));
  bad_dev.family = OS_FAMILY_USB_SERIAL;
  bad_dev.state = OS_DEVICE_STATE_READY;

  TEST_CHECK(os_usb_dev_get_state_device(NULL, &st).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_dev_get_state_device(&g_devs[0], NULL).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_dev_get_state_device(&bad_dev, &st).code ==
             OS_TYPE_MISMATCH);

  {
    simple_counter_watcher w;
    memset(&w, 0, sizeof(w));
    w.base.on_event = simple_counter_cb;

    TEST_CHECK(os_usb_dev_watch_device(NULL, &w.base, OS_USB_DEV_EV_ALL,
                                       NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_usb_dev_watch_device(&bad_dev, &w.base, OS_USB_DEV_EV_ALL,
                                       NULL).code == OS_TYPE_MISMATCH);
    /* [C-Q13] Unknown bits outside OS_USB_DEV_EV_ALL rejected */
    TEST_CHECK(os_usb_dev_watch_device(&g_devs[0], &w.base,
                                       ~(uint32_t)OS_USB_DEV_EV_ALL,
                                       NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_usb_dev_watch_device(&g_devs[0], &w.base,
                                       OS_USB_DEV_EV_ALL | 0x80000000u,
                                       NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_usb_dev_wait_event_device(&g_devs[0],
                                            OS_USB_DEV_EV_ALL | 0x80000000u,
                                            &seq, OS_DEADLINE_IMMEDIATE,
                                            &ev).code ==
               OS_INVALID_ARGUMENT);
    TEST_CHECK(os_usb_dev_unwatch_device(NULL, &w.base).code ==
               OS_INVALID_ARGUMENT);
    TEST_CHECK(os_usb_dev_unwatch_device(&bad_dev, &w.base).code ==
               OS_TYPE_MISMATCH);
    TEST_CHECK(os_usb_dev_wait_event_device(NULL, OS_USB_DEV_EV_RESET,
                                            NULL, OS_DEADLINE_IMMEDIATE,
                                            &ev).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_usb_dev_wait_event_device(&bad_dev, OS_USB_DEV_EV_RESET,
                                            NULL, OS_DEADLINE_IMMEDIATE,
                                            &ev).code == OS_TYPE_MISMATCH);

    g_host_in_isr = true;
    TEST_CHECK(os_usb_dev_watch_device(&g_devs[0], &w.base, OS_USB_DEV_EV_ALL,
                                       NULL).code == OS_INVALID_CONTEXT);
    TEST_CHECK(os_usb_dev_unwatch_device(&g_devs[0], &w.base).code ==
               OS_INVALID_CONTEXT);
    TEST_CHECK(os_usb_dev_wait_event_device(&g_devs[0], OS_USB_DEV_EV_RESET,
                                            NULL, OS_DEADLINE_IMMEDIATE,
                                            &ev).code == OS_INVALID_CONTEXT);
    g_host_in_isr = false;

    TEST_CHECK(os_usb_dev_watch_device(&g_devs[0], &w.base,
                                       OS_USB_DEV_EV_CONNECTED |
                                       OS_USB_DEV_EV_RESET, &st).code == OS_OK);
    TEST_CHECK(!st.soft_connected);
    seq = st.event_seq;

    TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
    TEST_CHECK(os_usb_dev_get_state_device(&g_devs[0], &st).code == OS_OK);
    TEST_CHECK(st.soft_connected);
    TEST_CHECK(w.calls == 1 && (w.last_ev & OS_USB_DEV_EV_CONNECTED) != 0u);

    /* Cursor check via wait_event_device returns immediately without race */
    TEST_CHECK(os_usb_dev_wait_event_device(&g_devs[0],
                                            OS_USB_DEV_EV_CONNECTED,
                                            &seq, OS_DEADLINE_IMMEDIATE,
                                            &ev).code == OS_OK);
    TEST_CHECK((ev & OS_USB_DEV_EV_CONNECTED) != 0u && seq == st.event_seq);

    TEST_CHECK(os_usb_dev_unwatch_device(&g_devs[0], &w.base).code == OS_OK);
  }

  /* Part C: Strict Detach->Drain (non-starvation while another watcher is
   * permanently blocked in its callback, AND UAF-proof drain for self!)
   */
  {
    blocking_watcher_ctx w_storm;
    blocking_watcher_ctx w_self;
    simple_counter_watcher w_idle;
    HANDLE storm_th;
    HANDLE self_th;
    HANDLE unwatch_self_th;
    DWORD exit_code = 0u;

    os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_FULL);

    memset(&w_storm, 0, sizeof(w_storm));
    w_storm.base.on_event = blocking_watcher_cb;
    w_storm.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    w_storm.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);

    memset(&w_self, 0, sizeof(w_self));
    w_self.base.on_event = blocking_watcher_cb;
    w_self.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    w_self.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);

    memset(&w_idle, 0, sizeof(w_idle));
    w_idle.base.on_event = simple_counter_cb;

    TEST_CHECK(os_usb_dev_watch_device(&g_devs[0], &w_storm.base,
                                       OS_USB_DEV_EV_SUSPENDED, NULL).code ==
               OS_OK);
    TEST_CHECK(os_usb_dev_watch_device(&g_devs[0], &w_self.base,
                                       OS_USB_DEV_EV_RESUMED, NULL).code ==
               OS_OK);
    TEST_CHECK(os_usb_dev_watch_device(&g_devs[0], &w_idle.base,
                                       OS_USB_DEV_EV_RESET, NULL).code ==
               OS_OK);

    /* Hold w_storm permanently inside callback (priv->callback_running > 0) */
    storm_th = CreateThread(NULL, 0, fire_suspend_thread_fn,
                            g_udc.port, 0, NULL);
    TEST_CHECK(storm_th != NULL);
    TEST_CHECK(WaitForSingleObject(w_storm.entered_ev, 2000u) ==
               WAIT_OBJECT_0);

    /* Unwatching unrelated w_idle MUST succeed immediately (zero starvation!) */
    TEST_CHECK(os_usb_dev_unwatch_device(&g_devs[0], &w_idle.base).code ==
               OS_OK);

    /* Now block w_self inside its own callback and start unwatch(w_self) */
    self_th = CreateThread(NULL, 0, fire_resume_thread_fn,
                           g_udc.port, 0, NULL);
    TEST_CHECK(self_th != NULL);
    TEST_CHECK(WaitForSingleObject(w_self.entered_ev, 2000u) == WAIT_OBJECT_0);

    unwatch_self_th = CreateThread(NULL, 0, unwatch_device_thread_fn,
                                   &w_self.base, 0, NULL);
    TEST_CHECK(unwatch_self_th != NULL);
    /* Must still block until w_self's own callback finishes (UAF-proof!) */
    TEST_CHECK(WaitForSingleObject(unwatch_self_th, 30u) == WAIT_TIMEOUT);

    /* Release ONLY w_self (leaving w_storm STILL BLOCKED!):
     * unwatch(w_self) MUST finish immediately without waiting on w_storm!
     */
    SetEvent(w_self.release_ev);
    TEST_CHECK(WaitForSingleObject(self_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(unwatch_self_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(GetExitCodeThread(unwatch_self_th, &exit_code) &&
               exit_code == OS_OK);

    /* Finally release w_storm and clean up */
    SetEvent(w_storm.release_ev);
    TEST_CHECK(WaitForSingleObject(storm_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(os_usb_dev_unwatch_device(&g_devs[0], &w_storm.base).code ==
               OS_OK);

    CloseHandle(storm_th);
    CloseHandle(self_th);
    CloseHandle(unwatch_self_th);
    CloseHandle(w_storm.entered_ev);
    CloseHandle(w_storm.release_ev);
    CloseHandle(w_self.entered_ev);
    CloseHandle(w_self.release_ev);
  }

  /* Part D: >8 watchers (12 watchers) cursor-sentinel unwatch mid-batch!
   * Unwatch & poison the exact batch-2 head watchers while batch 1 is paused.
   */
  {
    simple_counter_watcher many[11];
    blocking_watcher_ctx gate;
    HANDLE rst_th;
    uint32_t i;

    /* LIFO insertion order: register many[0..10], then gate last so gate is
     * dispatched in batch 1 (first 8) while many[0..3] sit in batch 2!
     */
    for (i = 0u; i < 11u; i++)
      {
        memset(&many[i], 0, sizeof(many[i]));
        many[i].base.on_event = simple_counter_cb;
        TEST_CHECK(os_usb_dev_watch_device(&g_devs[0], &many[i].base,
                                           OS_USB_DEV_EV_RESET, NULL).code ==
                   OS_OK);
      }

    memset(&gate, 0, sizeof(gate));
    gate.base.on_event = blocking_watcher_cb;
    gate.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    gate.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    TEST_CHECK(os_usb_dev_watch_device(&g_devs[0], &gate.base,
                                       OS_USB_DEV_EV_RESET, NULL).code ==
               OS_OK);

    rst_th = CreateThread(NULL, 0, fire_reset_thread_fn, g_udc.port, 0, NULL);
    TEST_CHECK(rst_th != NULL);
    TEST_CHECK(WaitForSingleObject(gate.entered_ev, 2000u) == WAIT_OBJECT_0);

    /* Unwatch & poison many[3] and many[2] right at cursor.next! */
    TEST_CHECK(os_usb_dev_unwatch_device(&g_devs[0], &many[3].base).code ==
               OS_OK);
    TEST_CHECK(os_usb_dev_unwatch_device(&g_devs[0], &many[2].base).code ==
               OS_OK);
    memset(&many[3], 0xDD, sizeof(many[3]));
    memset(&many[2], 0xDD, sizeof(many[2]));

    SetEvent(gate.release_ev);
    TEST_CHECK(WaitForSingleObject(rst_th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(rst_th);

    /* All remaining 9 simple watchers + gate fired exactly once */
    TEST_CHECK(gate.call_count == 1u);
    for (i = 0u; i < 11u; i++)
      {
        if (i == 2u || i == 3u)
          {
            continue;
          }
        TEST_CHECK(many[i].calls == 1);
        TEST_CHECK(os_usb_dev_unwatch_device(&g_devs[0], &many[i].base).code ==
                   OS_OK);
      }
    TEST_CHECK(os_usb_dev_unwatch_device(&g_devs[0], &gate.base).code == OS_OK);
    CloseHandle(gate.entered_ev);
    CloseHandle(gate.release_ev);
  }

  TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * v3 Regressions: DMA Probe / Bus Aliasing / Dirty Eviction / Cond Inv /
 *                 Sync Error Propagation / Locking / Disconnect-First
 * ========================================================================= */

static int test_v3_dma_probe_validation_and_odd_tx(void)
{
  const os_usb_dev_alias k_alias = { "usb_main", false };
  os_usb_dev dev = OS_USB_DEV_INVALID;
  os_device_desc fake_dev;
  os_usb_dev_family_config_t bad;
  mock_udc fake_hw;
  os_memory_window nc_win;
  os_memory_topology nc_topo;

  init_sim_dma_topology();
  TEST_CHECK(os_dma_set_memory_topology(&g_sim_topo).code == OS_OK);
  build_valid_descriptors(true, true);
  memset(&fake_hw, 0, sizeof(fake_hw));
  fake_hw.base.ops = &g_mock_udc_ops;
  memset(&fake_dev, 0, sizeof(fake_dev));
  fake_dev.name = "bad_v3";
  fake_dev.family = OS_FAMILY_USB_DEV;
  fake_dev.family_config = (uint8_t *)&bad;
  fake_dev.runtime = (uint8_t *)&g_usb_instances[0];

  /* Non-power-of-2 tx_align / rx_align rejected */
  bad = g_fcfg;
  bad.dma.tx_align_bytes = 6u;
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code != OS_OK);
  bad = g_fcfg;
  bad.dma.rx_align_bytes = 3u;
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code != OS_OK);

  /* ep0_buf_bytes must be a multiple of max(OS_USB_EP0_MPS=64, dma_align=32): 96B rejected */
  bad = g_fcfg;
  bad.ep0_buf_bytes = 96u;
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code ==
             OS_INVALID_ARGUMENT);
  bad.dma.tx_mode = OS_TRANSPORT_IRQ;
  bad.dma.rx_mode = OS_TRANSPORT_IRQ;
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code ==
             OS_INVALID_ARGUMENT);

  /* Overlapping CPU ranges (setup_dma_buf vs ep0_buf) rejected */
  bad = g_fcfg;
  bad.setup_dma_buf = bad.ep0_buf;
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code != OS_OK);

  /* Non-cached topology (dma_align == 4): setup_dma_buf_bytes < 24 rejected, 24 accepted */
  memset(&nc_win, 0, sizeof(nc_win));
  nc_win.name = "NC_SRAM";
  nc_win.cpu_base = (uintptr_t)g_axi_cpu_cache;
  nc_win.dma_base = (uintptr_t)g_axi_cpu_cache;
  nc_win.size = AXI_SIM_BYTES;
  nc_win.master_mask = (UINT64_C(1) << USB_DMA_MASTER_ID);
  nc_win.access = OS_MEMORY_ACCESS_RW;
  nc_win.cache_policy = OS_CACHE_POLICY_NONE;
  nc_win.cache_line_bytes = 0u;
  memset(&nc_topo, 0, sizeof(nc_topo));
  nc_topo.windows = &nc_win;
  nc_topo.window_count = 1u;
  TEST_CHECK(os_dma_set_memory_topology(&nc_topo).code == OS_OK);

  bad = g_fcfg;
  fake_hw.base.min_setup_slots = 3u;
  bad.setup_dma_buf_bytes = 20u;
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code != OS_OK);
  bad.setup_dma_buf_bytes = 24u;
  TEST_CHECK(os_usb_dev_register_device(&fake_dev, &fake_hw.base).code == OS_OK);
  os_usb_dev_family_reset();

  /* tx_master_id == 0 lacking bit 0 in master_mask rejected on connect() */
  TEST_CHECK(boot_mock_usb_platform(true, true).code == OS_OK);
  g_udc.port->config.dma.tx_master_id = 0u;
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_DMA_UNREACHABLE);
  TEST_CHECK(usb_dev_phase_load_acq(g_udc.port) == OS_USB_DEV_PHASE_STOPPED);
  TEST_CHECK(g_clk_active == 0);
  TEST_CHECK(os_dma_set_memory_topology(&g_sim_topo).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();

  /* Different CPU windows mapped to overlapping dma_base (bus aliasing) rejected */
  {
    static _Alignas(64) uint8_t s_win_a[512];
    static _Alignas(64) uint8_t s_win_b[512];
    os_memory_window alias_wins[2];
    os_memory_topology alias_topo;

    TEST_CHECK(boot_mock_usb_platform(true, true).code == OS_OK);
    memset(alias_wins, 0, sizeof(alias_wins));
    alias_wins[0].name = "ALIAS_A";
    alias_wins[0].cpu_base = (uintptr_t)s_win_a;
    alias_wins[0].dma_base = (uintptr_t)0x24000000u;
    alias_wins[0].size = sizeof(s_win_a);
    alias_wins[0].master_mask = (UINT64_C(1) << USB_DMA_MASTER_ID);
    alias_wins[0].access = OS_MEMORY_ACCESS_RW;
    alias_wins[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
    alias_wins[0].cache_line_bytes = CACHE_LINE_BYTES;
    alias_wins[1] = alias_wins[0];
    alias_wins[1].name = "ALIAS_B";
    alias_wins[1].cpu_base = (uintptr_t)s_win_b;
    alias_wins[1].dma_base = (uintptr_t)0x24000000u;
    memset(&alias_topo, 0, sizeof(alias_topo));
    alias_topo.windows = alias_wins;
    alias_topo.window_count = 2u;
    alias_topo.cache_ops = &g_sim_cache_ops;
    TEST_CHECK(os_dma_set_memory_topology(&alias_topo).code == OS_OK);

    g_udc.port->config.setup_dma_buf = s_win_a;
    g_udc.port->config.setup_dma_buf_bytes = 32u;
    g_udc.port->config.ep0_buf = s_win_b;
    g_udc.port->config.ep0_buf_bytes = 256u;
    TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(dev).code == OS_CONFIG_CONFLICT);
    TEST_CHECK(usb_dev_phase_load_acq(g_udc.port) == OS_USB_DEV_PHASE_STOPPED);
    TEST_CHECK(g_clk_active == 0);
    TEST_CHECK(os_dma_set_memory_topology(&g_sim_topo).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
    os_platform_reset();
  }

  /* Verify exact CLEAN -> INVALIDATE ordering in connect() + 7B/13B odd TX eff_align
   * + misaligned dma_base (+2) rejection on non-EP0 TX.
   */
  TEST_CHECK(boot_mock_usb_platform(true, true).code == OS_OK);
  TEST_CHECK(os_usb_dev_register_function(g_udc.port, &g_fn.base).code == OS_OK);
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
  g_cache_op_log_len = 0u;
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  TEST_CHECK(g_cache_op_log_len >= 3u);
  TEST_CHECK(g_cache_op_log[0] == 1u && g_cache_op_log[1] == 2u &&
             g_cache_op_log[2] == 3u);

  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_ADDRESS, 1u, 0u));
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u));

  TEST_CHECK(os_usb_dev_ep_tx(g_udc.port, 0x82u, g_fn.ep_in_gen, g_axi_cpu_cache + 512u, 7u).code ==
             OS_OK);
  os_usb_udc_on_ep_in_done(g_udc.port, 0x82u, 7u);
  TEST_CHECK(os_usb_dev_ep_tx(g_udc.port, 0x82u, g_fn.ep_in_gen, g_axi_cpu_cache + 512u, 13u).code ==
             OS_OK);
  os_usb_udc_on_ep_in_done(g_udc.port, 0x82u, 13u);
  TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);

  {
    static _Alignas(64) uint8_t s_unaligned_bus[512];
    os_memory_window wins[2];
    os_memory_topology topo;
    wins[0] = g_sim_windows[0];
    memset(&wins[1], 0, sizeof(wins[1]));
    wins[1].name = "MISALIGNED_BUS";
    wins[1].cpu_base = (uintptr_t)s_unaligned_bus;
    wins[1].dma_base = (uintptr_t)s_unaligned_bus + AXI_DMA_OFFSET + 2u;
    wins[1].size = sizeof(s_unaligned_bus);
    wins[1].master_mask = (UINT64_C(1) << USB_DMA_MASTER_ID);
    wins[1].access = OS_MEMORY_ACCESS_RW;
    wins[1].cache_policy = OS_CACHE_POLICY_NONE;
    wins[1].cache_line_bytes = 0u;
    memset(&topo, 0, sizeof(topo));
    topo.windows = wins;
    topo.window_count = 2u;
    topo.cache_ops = &g_sim_cache_ops;
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

    TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
    os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
    TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_ADDRESS, 1u, 0u));
    TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u));
    g_udc.port->config.dma.tx_align_bytes = 4u;
    TEST_CHECK(os_usb_dev_ep_tx(g_udc.port, 0x82u, g_fn.ep_in_gen, s_unaligned_bus, 7u).code ==
               OS_ALIGNMENT_ERROR);
    TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep_in[2].dma));
    TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);
  }

  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_dma_set_memory_topology(&g_sim_topo).code == OS_OK);
  os_platform_reset();
  return 0;
}

static int test_v3_ep0_cache_dirty_eviction_cond_inv_and_sync_err(void)
{
  const os_usb_dev_alias k_alias = { "usb_main", false };
  os_usb_dev dev = OS_USB_DEV_INVALID;
  os_cache_ops mut_ops = g_sim_cache_ops;
  os_memory_topology mut_topo;
  uint32_t inv_before;
  uint32_t arm_before;
  uint32_t stall_before;
  uint32_t i;

  TEST_CHECK(boot_mock_usb_platform(true, true).code == OS_OK);
  mut_topo = g_sim_topo;
  mut_topo.cache_ops = &mut_ops;
  TEST_CHECK(os_dma_set_memory_topology(&mut_topo).code == OS_OK);
  TEST_CHECK(os_usb_dev_register_function(g_udc.port, &g_fn.base).code == OS_OK);
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_ADDRESS, 1u, 0u));
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u));

  /* R2-P1-1: Start 256B class_setup IN (0x29 fills ep0_buf with 0xA5).
   * Only chunk 0 [0..64) is cleaned; [64..255] stays dirty in CPU cache while
   * bus RAM holds 0x5A.
   */
  memset(g_axi_bus_ram + 64u, 0x5A, 256u);
  host_send_setup(&g_udc, 0xA1u, 0x29u, 0u, 0u, 256u);
  TEST_CHECK(g_udc.port->ep0_stage == OS_USB_EP0_DATA_IN);
  TEST_CHECK(g_axi_cpu_cache[64u + 128u] == 0xA5u);
  TEST_CHECK(g_axi_bus_ram[64u + 128u] == 0x5Au);

  /* R2-P1-2: Spurious non-zero EP0 OUT during DATA_IN must NOT invalidate
   * ep0_buf (dirty [64..255] preserved!) and must clear ep0_setup_armed.
   */
  inv_before = g_ep0_inv_calls;
  TEST_CHECK(g_udc.port->ep0_setup_armed);
  os_usb_udc_on_ep_out_done(g_udc.port, 0x00u, 16u);
  TEST_CHECK(g_ep0_inv_calls == inv_before);
  TEST_CHECK(!g_udc.port->ep0_setup_armed);
  TEST_CHECK(g_axi_cpu_cache[64u + 128u] == 0xA5u);

  /* R2-P2-4: Premature STATUS_OUT ZLP during DATA_IN skips ep0_buf invalidate,
   * clears ep0_setup_armed, aborts EP0 IN, returns to IDLE, and re-arms SETUP.
   */
  inv_before = g_ep0_inv_calls;
  arm_before = g_udc.arm_setup_calls;
  os_usb_udc_on_ep_out_done(g_udc.port, 0x00u, 0u);
  TEST_CHECK(g_ep0_inv_calls == inv_before);
  TEST_CHECK(g_udc.port->ep0_stage == OS_USB_EP0_IDLE);
  TEST_CHECK(g_udc.port->ep0_setup_armed);
  TEST_CHECK(g_udc.arm_setup_calls == arm_before + 1u);

  /* Preempt 256B dirty class IN with DATA_OUT SETUP (0x20, 7B): off == 0 MUST
   * invalidate the ENTIRE ep0_buf [0..256), reloading 0x5A from bus RAM.
   */
  memset(g_axi_bus_ram + 64u, 0x5A, 256u);
  host_send_setup(&g_udc, 0xA1u, 0x29u, 0u, 0u, 256u);
  TEST_CHECK(g_axi_cpu_cache[64u + 200u] == 0xA5u);
  g_ep0_inv_calls = 0u;
  host_send_setup(&g_udc, 0x21u, 0x20u, 0u, 0u, 7u);
  TEST_CHECK(g_udc.port->ep0_stage == OS_USB_EP0_DATA_OUT);
  TEST_CHECK(g_ep0_inv_calls == 1u);
  TEST_CHECK(g_ep0_last_inv_off == 0u && g_ep0_last_inv_len == 256u);
  for (i = 64u; i < 256u; i++)
    {
      TEST_CHECK(g_axi_cpu_cache[64u + i] == 0x5Au);
    }

  /* os_dma_sync_range error propagation (0 swallowed errors): */
  g_fn.class_out_len = 0u;
  stall_before = g_udc.ep0_stall_events;
  mut_ops.invalidate = NULL;
  os_usb_udc_on_ep_out_done(g_udc.port, 0x00u, 7u);
  TEST_CHECK(g_udc.ep0_stall_events > stall_before);
  TEST_CHECK(g_fn.class_out_len == 0u);
  TEST_CHECK(!g_udc.port->ep0_setup_armed);

  stall_before = g_udc.ep0_stall_events;
  os_usb_udc_on_setup_dma(g_udc.port, g_udc.port->setup_dma_addr);
  TEST_CHECK(g_udc.ep0_stall_events > stall_before);

  TEST_CHECK(usb_dev_ep0_rx(g_udc.port, 0u, OS_USB_EP0_MPS).code ==
             OS_CONFIG_CONFLICT);
  TEST_CHECK(usb_dev_ep0_rx(g_udc.port, 257u, 0u).code == OS_INVALID_ARGUMENT);
  mut_ops.invalidate = sim_cache_invalidate;

  mut_ops.clean = NULL;
  mut_ops.clean_invalidate = NULL;
  TEST_CHECK(usb_dev_ep0_tx(g_udc.port, g_fcfg.ep0_buf, 8u).code ==
             OS_CONFIG_CONFLICT);
  host_send_setup(&g_udc, 0x80u, OS_USB_REQ_GET_DESCRIPTOR,
                  (uint16_t)(OS_USB_DESC_DEVICE << 8), 0u, 18u);
  TEST_CHECK(g_udc.ep0_stall_events > 0u);
  mut_ops = g_sim_cache_ops;

  TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_dma_set_memory_topology(&g_sim_topo).code == OS_OK);
  os_platform_reset();
  return 0;
}

static int test_v3_ep0_lock_features_isr_info_and_disconnect_first(void)
{
  const os_usb_dev_alias k_alias = { "usb_main", false };
  os_usb_dev dev = OS_USB_DEV_INVALID;
  os_usb_dev_info info;
  os_usb_function unknown_fn;
  uint32_t stops_before;

  TEST_CHECK(boot_mock_usb_platform(true, true).code == OS_OK);
  TEST_CHECK(os_usb_dev_register_function(g_udc.port, &g_fn.base).code == OS_OK);
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);

  /* set_address() runs UNDER priv->lock strictly before Status IN ZLP */
  g_udc.set_addr_saw_lock_held = false;
  TEST_CHECK(host_control_nodata(&g_udc, 0x00u, OS_USB_REQ_SET_ADDRESS, 42u, 0u));
  TEST_CHECK(g_udc.set_addr_saw_lock_held);
  TEST_CHECK(g_udc.last_set_addr_seq < g_udc.last_ep0_zlp_tx_seq);

  /* GET_STATUS(EP0) & CLEAR_FEATURE(ENDPOINT_HALT, EP0) stay supported */
  g_udc.ep_in_stalled[0] = true;
  TEST_CHECK(host_drain_control_in(&g_udc, 0x82u, OS_USB_REQ_GET_STATUS,
                                   0u, 0x80u, 2u));
  TEST_CHECK(g_udc.ep0_capture_len == 2u && g_udc.ep0_capture[0] == 1u);
  TEST_CHECK(host_control_nodata(&g_udc, 0x02u, OS_USB_REQ_CLEAR_FEATURE,
                                 OS_USB_FEAT_ENDPOINT_HALT, 0x80u));
  TEST_CHECK(!g_udc.ep_in_stalled[0]);

  /* Public os_usb_dev_ep_* strictly reject ep_num == 0 */
  {
    uint32_t dummy_gen = 0u;
    TEST_CHECK(os_usb_dev_ep_open(g_udc.port, &g_fn.base, 0x00u,
                                  OS_USB_EP_TYPE_CONTROL, 64u, &dummy_gen).code ==
               OS_INVALID_ARGUMENT);
  }
  TEST_CHECK(os_usb_dev_ep_tx(g_udc.port, 0x80u, 1u, NULL, 0u).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_dev_ep_rx(g_udc.port, 0x00u, 1u, NULL, 0u).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_dev_ep_stall(g_udc.port, 0x80u, 1u, true).code ==
             OS_INVALID_ARGUMENT);

  /* set_serial_string rejects CONNECTED with OS_BUSY */
  TEST_CHECK(os_usb_dev_set_serial_string(dev, "NOPE").code == OS_BUSY);

  /* ISR-context os_usb_dev_get_info() safely enters/leaves port_ref */
  g_host_in_isr = true;
  TEST_CHECK(os_usb_dev_get_info(dev, &info).code == OS_OK);
  TEST_CHECK(os_usb_dev_register_function(g_udc.port, &g_fn.base).code ==
             OS_INVALID_CONTEXT);
  TEST_CHECK(os_usb_dev_unregister_function(g_udc.port, &g_fn.base).code ==
             OS_INVALID_CONTEXT);
  g_host_in_isr = false;
  TEST_CHECK(info.dma_enabled && info.num_functions == 1u);

  /* os_usb_dev_close() MUST preserve CONNECTED live-bus semantics */
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(usb_dev_phase_load_acq(g_udc.port) == OS_USB_DEV_PHASE_CONNECTED);

  /* Disconnect-First: unknown fn does NOT disturb live connection */
  memset(&unknown_fn, 0, sizeof(unknown_fn));
  unknown_fn.ops = &g_mock_fn_ops;
  stops_before = g_udc.stop_calls;
  TEST_CHECK(os_usb_dev_unregister_function(g_udc.port, &unknown_fn).code ==
             OS_NOT_FOUND);
  TEST_CHECK(usb_dev_phase_load_acq(g_udc.port) == OS_USB_DEV_PHASE_CONNECTED);
  TEST_CHECK(g_udc.stop_calls == stops_before);

  /* Disconnect-First: registered fn automatically disconnects & cleans DMA */
  TEST_CHECK(os_usb_dev_unregister_function(g_udc.port, &g_fn.base).code ==
             OS_OK);
  TEST_CHECK(usb_dev_phase_load_acq(g_udc.port) == OS_USB_DEV_PHASE_STOPPED);
  TEST_CHECK(g_udc.stop_calls == stops_before + 1u);
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->setup_dma_map));
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep0_dma_map));
  TEST_CHECK(g_fn.base.parent == NULL);

  TEST_CHECK(os_dma_set_memory_topology(&g_sim_topo).code == OS_OK);
  os_platform_reset();
  return 0;
}

typedef struct gb_usb_stop_gate
{
  HANDLE entered;
  HANDLE release;
  bool   hold;
  uint32_t stop_count;
} gb_usb_stop_gate;

static gb_usb_stop_gate g_gb_usb_gate;

static void gb_usb_gated_stop(os_usb_udc_backend *hw)
{
  mock_udc_stop(hw);
  __atomic_fetch_add(&g_gb_usb_gate.stop_count, 1u, __ATOMIC_RELEASE);
  if (__atomic_load_n(&g_gb_usb_gate.hold, __ATOMIC_ACQUIRE))
    {
      SetEvent(g_gb_usb_gate.entered);
      WaitForSingleObject(g_gb_usb_gate.release, 5000u);
    }
}

typedef struct gb_usb_disc_race_ctx
{
  os_usb_dev         dev;
  volatile uint32_t *ready;
  volatile uint32_t *go;
  uint32_t           spin_delay;
  os_result          res;
  uint32_t           stops_at_return;
} gb_usb_disc_race_ctx;

typedef struct gb_usb_reset_race_ctx
{
  volatile uint32_t *ready;
  volatile uint32_t *go;
  uint32_t           spin_delay;
} gb_usb_reset_race_ctx;

static void gb_usb_spin_delay(uint32_t loops)
{
  uint32_t i;

  for (i = 0u; i < loops; i++)
    {
      YieldProcessor();
    }
}

static DWORD WINAPI gb_usb_disc_race_worker(LPVOID arg)
{
  gb_usb_disc_race_ctx *ctx = (gb_usb_disc_race_ctx *)arg;

  if (ctx->ready != NULL && ctx->go != NULL)
    {
      __atomic_fetch_add(ctx->ready, 1u, __ATOMIC_ACQ_REL);
      while (__atomic_load_n(ctx->go, __ATOMIC_ACQUIRE) == 0u)
        {
          YieldProcessor();
        }
    }
  gb_usb_spin_delay(ctx->spin_delay);
  ctx->res = os_usb_dev_disconnect(ctx->dev);
  ctx->stops_at_return =
    __atomic_load_n(&g_gb_usb_gate.stop_count, __ATOMIC_ACQUIRE);
  return 0u;
}

static DWORD WINAPI gb_usb_reset_race_worker(LPVOID arg)
{
  gb_usb_reset_race_ctx *ctx = (gb_usb_reset_race_ctx *)arg;

  if (ctx->ready != NULL && ctx->go != NULL)
    {
      __atomic_fetch_add(ctx->ready, 1u, __ATOMIC_ACQ_REL);
      while (__atomic_load_n(ctx->go, __ATOMIC_ACQUIRE) == 0u)
        {
          YieldProcessor();
        }
    }
  gb_usb_spin_delay(ctx->spin_delay);
  os_usb_dev_family_reset();
  return 0u;
}

/* [USB-R2-P3-1] Real concurrent disconnect() vs family_reset() race
 * (zero direct writes to port->phase). Exercises [USB-P3-2] RESETTING path
 * across 64 atomic-barrier race rounds plus deterministic gated rounds.
 */
static int test_gate_b_usb_disconnect_vs_reset_race(void)
{
  static os_usb_dev_instance s_inst_race;
  static mock_udc s_hw_race;
  os_usb_udc_backend_ops gated_ops;
  os_device_desc dev_desc;
  os_usb_dev_info info;
  HANDLE entered;
  HANDLE release;
  uint32_t ok_cnt = 0u;
  uint32_t not_found_cnt = 0u;
  uint32_t round;

  os_platform_reset();
  memset(&s_inst_race, 0, sizeof(s_inst_race));
  build_valid_descriptors(true, false);
  gated_ops = g_mock_udc_ops;
  gated_ops.stop = gb_usb_gated_stop;

  memset(&dev_desc, 0, sizeof(dev_desc));
  dev_desc.name = "usb_disc_race";
  dev_desc.family = OS_FAMILY_USB_DEV;
  dev_desc.state = OS_DEVICE_STATE_READY;
  dev_desc.family_config = (uint8_t *)&g_fcfg;
  dev_desc.runtime = (uint8_t *)&s_inst_race;

  entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  release = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(entered != NULL && release != NULL);

  memset(&g_gb_usb_gate, 0, sizeof(g_gb_usb_gate));
  g_gb_usb_gate.entered = entered;
  g_gb_usb_gate.release = release;
  __atomic_store_n(&g_gb_usb_gate.hold, false, __ATOMIC_RELEASE);

  /* (a) 64 free-running concurrent rounds with atomic start barrier */
  for (round = 0u; round < 64u; round++)
    {
      os_usb_dev dev = OS_USB_DEV_INVALID;
      volatile uint32_t ready = 0u;
      volatile uint32_t go = 0u;
      gb_usb_disc_race_ctx dctx;
      gb_usb_reset_race_ctx rctx;
      HANDLE th_disc;
      HANDLE th_rst;
      uint32_t jitter = (round & 15u) * 4u;

      memset(&s_hw_race, 0, sizeof(s_hw_race));
      s_hw_race.base.ops = &gated_ops;
      __atomic_store_n(&g_gb_usb_gate.stop_count, 0u, __ATOMIC_RELEASE);

      TEST_CHECK(os_usb_dev_register_device(&dev_desc, &s_hw_race.base).code == OS_OK);
    s_hw_race.port = __atomic_load_n(&s_hw_race.base.owner, __ATOMIC_ACQUIRE);
      TEST_CHECK(s_hw_race.port == &s_inst_race.port);
      TEST_CHECK(os_usb_dev_open_device(&dev_desc, &dev).code == OS_OK);
      TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);

      memset(&dctx, 0, sizeof(dctx));
      memset(&rctx, 0, sizeof(rctx));
      dctx.dev = dev;
      dctx.ready = &ready;
      dctx.go = &go;
      rctx.ready = &ready;
      rctx.go = &go;
      if ((round & 1u) == 0u)
        {
          dctx.spin_delay = jitter;
          rctx.spin_delay = 0u;
        }
      else
        {
          dctx.spin_delay = 0u;
          rctx.spin_delay = jitter;
        }

      th_disc = CreateThread(NULL, 0u, gb_usb_disc_race_worker, &dctx, 0u, NULL);
      TEST_CHECK(th_disc != NULL);
      th_rst = CreateThread(NULL, 0u, gb_usb_reset_race_worker, &rctx, 0u, NULL);
      if (th_rst == NULL)
        {
          __atomic_store_n(&go, 1u, __ATOMIC_RELEASE);
          WaitForSingleObject(th_disc, 5000u);
          CloseHandle(th_disc);
          CloseHandle(entered);
          CloseHandle(release);
          return 1;
        }

      while (__atomic_load_n(&ready, __ATOMIC_ACQUIRE) < 2u)
        {
          YieldProcessor();
        }
      __atomic_store_n(&go, 1u, __ATOMIC_RELEASE);

      TEST_CHECK(WaitForSingleObject(th_disc, 5000u) == WAIT_OBJECT_0);
      TEST_CHECK(WaitForSingleObject(th_rst, 5000u) == WAIT_OBJECT_0);
      CloseHandle(th_disc);
      CloseHandle(th_rst);

      TEST_CHECK(dctx.res.code == OS_OK || dctx.res.code == OS_NOT_FOUND);
      if (dctx.res.code == OS_OK)
        {
          TEST_CHECK(dctx.stops_at_return == 1u);
          ok_cnt++;
        }
      else
        {
          not_found_cnt++;
        }

      TEST_CHECK(__atomic_load_n(&g_gb_usb_gate.stop_count, __ATOMIC_ACQUIRE) ==
                 1u);
      TEST_CHECK(s_hw_race.stop_calls == 1u);
      TEST_CHECK(usb_dev_phase_load_acq(&s_inst_race.port) ==
                 OS_USB_DEV_PHASE_UNINIT);
      TEST_CHECK(os_usb_dev_get_info(dev, &info).code == OS_NOT_FOUND);
      TEST_CHECK(usb_dev_priv(&s_inst_race.port)->port_lock_ready);
    }

  /* (b) Deterministic gated round: family_reset owns RESETTING inside hw.stop */
  {
    os_usb_dev dev = OS_USB_DEV_INVALID;
    gb_usb_reset_race_ctx rctx;
    os_result dres;
    HANDLE th_rst;

    ResetEvent(entered);
    ResetEvent(release);
    memset(&s_hw_race, 0, sizeof(s_hw_race));
    s_hw_race.base.ops = &gated_ops;
    __atomic_store_n(&g_gb_usb_gate.stop_count, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&g_gb_usb_gate.hold, true, __ATOMIC_RELEASE);

    TEST_CHECK(os_usb_dev_register_device(&dev_desc, &s_hw_race.base).code == OS_OK);
    s_hw_race.port = __atomic_load_n(&s_hw_race.base.owner, __ATOMIC_ACQUIRE);
    TEST_CHECK(s_hw_race.port == &s_inst_race.port);
    TEST_CHECK(os_usb_dev_open_device(&dev_desc, &dev).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);

    memset(&rctx, 0, sizeof(rctx));
    th_rst = CreateThread(NULL, 0u, gb_usb_reset_race_worker, &rctx, 0u, NULL);
    TEST_CHECK(th_rst != NULL);
    TEST_CHECK(WaitForSingleObject(entered, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(usb_dev_phase_load_acq(&s_inst_race.port) ==
               OS_USB_DEV_PHASE_RESETTING);

    dres = os_usb_dev_disconnect(dev);
    SetEvent(release);
    TEST_CHECK(WaitForSingleObject(th_rst, 5000u) == WAIT_OBJECT_0);
    CloseHandle(th_rst);

    TEST_CHECK(dres.code == OS_NOT_FOUND);
    not_found_cnt++;
    TEST_CHECK(__atomic_load_n(&g_gb_usb_gate.stop_count, __ATOMIC_ACQUIRE) ==
               1u);
    TEST_CHECK(s_hw_race.stop_calls == 1u);
    TEST_CHECK(usb_dev_phase_load_acq(&s_inst_race.port) ==
               OS_USB_DEV_PHASE_UNINIT);
    TEST_CHECK(os_usb_dev_get_info(dev, &info).code == OS_NOT_FOUND);
  }

  /* (c) Deterministic gated round: disconnect enters hw.stop before reset */
  {
    os_usb_dev dev = OS_USB_DEV_INVALID;
    gb_usb_disc_race_ctx dctx;
    gb_usb_reset_race_ctx rctx;
    HANDLE th_disc;
    HANDLE th_rst;

    ResetEvent(entered);
    ResetEvent(release);
    memset(&s_hw_race, 0, sizeof(s_hw_race));
    s_hw_race.base.ops = &gated_ops;
    __atomic_store_n(&g_gb_usb_gate.stop_count, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&g_gb_usb_gate.hold, true, __ATOMIC_RELEASE);

    TEST_CHECK(os_usb_dev_register_device(&dev_desc, &s_hw_race.base).code == OS_OK);
    s_hw_race.port = __atomic_load_n(&s_hw_race.base.owner, __ATOMIC_ACQUIRE);
    TEST_CHECK(s_hw_race.port == &s_inst_race.port);
    TEST_CHECK(os_usb_dev_open_device(&dev_desc, &dev).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);

    memset(&dctx, 0, sizeof(dctx));
    memset(&rctx, 0, sizeof(rctx));
    dctx.dev = dev;
    th_disc = CreateThread(NULL, 0u, gb_usb_disc_race_worker, &dctx, 0u, NULL);
    TEST_CHECK(th_disc != NULL);
    TEST_CHECK(WaitForSingleObject(entered, 2000u) == WAIT_OBJECT_0);

    th_rst = CreateThread(NULL, 0u, gb_usb_reset_race_worker, &rctx, 0u, NULL);
    TEST_CHECK(th_rst != NULL);
    /* family_reset waits on port_ref without double-stopping hw */
    TEST_CHECK(WaitForSingleObject(th_rst, 15u) == WAIT_TIMEOUT);

    SetEvent(release);
    TEST_CHECK(WaitForSingleObject(th_disc, 5000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(th_rst, 5000u) == WAIT_OBJECT_0);
    CloseHandle(th_disc);
    CloseHandle(th_rst);

    TEST_CHECK(dctx.res.code == OS_OK);
    TEST_CHECK(dctx.stops_at_return == 1u);
    ok_cnt++;
    TEST_CHECK(__atomic_load_n(&g_gb_usb_gate.stop_count, __ATOMIC_ACQUIRE) ==
               1u);
    TEST_CHECK(s_hw_race.stop_calls == 1u);
    TEST_CHECK(usb_dev_phase_load_acq(&s_inst_race.port) ==
               OS_USB_DEV_PHASE_UNINIT);
    TEST_CHECK(os_usb_dev_get_info(dev, &info).code == OS_NOT_FOUND);
  }

  __atomic_store_n(&g_gb_usb_gate.hold, false, __ATOMIC_RELEASE);
  CloseHandle(entered);
  CloseHandle(release);
  memset(&g_gb_usb_gate, 0, sizeof(g_gb_usb_gate));

  TEST_CHECK(ok_cnt > 0u);
  TEST_CHECK(not_found_cnt > 0u);
  TEST_CHECK(ok_cnt + not_found_cnt == 66u);
  return 0;
}

static DWORD WINAPI gb_usb_reset_worker(LPVOID arg)
{
  volatile bool *done = (volatile bool *)arg;
  os_usb_dev_family_reset();
  if (done != NULL)
    {
      __atomic_store_n(done, true, __ATOMIC_RELEASE);
    }
  return 0u;
}

typedef struct gb_usb_reg_worker_ctx
{
  const os_device_desc *dev;
  os_usb_udc_backend   *hw;
  HANDLE                go;
  os_usb_dev_port      *ret;
} gb_usb_reg_worker_ctx;

static DWORD WINAPI gb_usb_reg_worker(LPVOID arg)
{
  gb_usb_reg_worker_ctx *ctx = (gb_usb_reg_worker_ctx *)arg;
  WaitForSingleObject(ctx->go, 5000u);
  ctx->ret = (os_usb_dev_register_device(ctx->dev, ctx->hw).code == OS_OK)
               ? __atomic_load_n(&ctx->hw->owner, __ATOMIC_ACQUIRE)
               : NULL;
  return 0u;
}

typedef struct gb_usb_aba_fn
{
  os_usb_function  base;
  os_usb_dev_port *port;
  uint32_t         calls;
} gb_usb_aba_fn;

static os_result gb_usb_aba_class_setup(os_usb_function *fn,
                                        const os_usb_setup_packet *setup,
                                        uint8_t *data,
                                        uint32_t len,
                                        uint32_t *out_len)
{
  gb_usb_aba_fn *af = OS_CONTAINER_OF(fn, gb_usb_aba_fn, base);
  usb_dev_sync_priv *priv = usb_dev_priv(af->port);
  irqstate_t flags;

  (void)setup;
  (void)data;
  (void)len;
  *out_len = 0u;
  af->calls++;

  /* Simulate interleaved bus-reset + new SETUP + new DATA_OUT targeting the
   * exact same os_usb_function pointer (ep0_gen ABA).
   */
  flags = spin_lock_irqsave(&priv->lock);
  af->port->ep0_gen++;
  af->port->ep0_stage = OS_USB_EP0_DATA_OUT;
  af->port->ep0_out_fn = fn;
  af->port->ep0_out_expected = 16u;
  af->port->ep0_out_received = 4u;
  spin_unlock_irqrestore(&priv->lock, flags);
  return OS_RESULT_OK;
}

static const os_usb_function_ops g_gb_usb_aba_fn_ops =
{
  .class_setup = gb_usb_aba_class_setup
};

/* Gate B regressions: [USB-P1-1], [USB-P2-1], [USB-P2-2], [USB-P3-2], [USB-P3-4] */
static int test_gate_b_usb_lifecycle_and_ep0_aba(void)
{
  const os_usb_dev_alias k_alias = { "usb_main", false };
  static os_usb_dev_instance s_inst_a;
  static os_usb_dev_instance s_inst_b;
  os_usb_udc_backend_ops gated_ops;
  os_device_desc dev_a;
  os_device_desc dev_b;
  mock_udc hw_a;
  mock_udc hw_b;
  os_usb_dev dev = OS_USB_DEV_INVALID;
  os_usb_dev_info info;
  os_usb_dev_port *orig_port;
  uint16_t orig_slot;
  HANDLE entered;
  HANDLE release;
  HANDLE go;
  uint32_t iter;

  /* 1) Duplicate registration rejected while connected; preserves sync/list */
  TEST_CHECK(boot_mock_usb_platform(true, false).code == OS_OK);
  orig_port = g_udc.port;
  TEST_CHECK(orig_port != NULL);
  orig_slot = usb_dev_priv(orig_port)->sync.reg_node.slot;
  TEST_CHECK(orig_slot != 0u);
  TEST_CHECK(usb_dev_priv(orig_port)->port_lock_ready);
  TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);

  TEST_CHECK(os_usb_dev_register_device(orig_port->dev, &g_udc.base).code != OS_OK);
  TEST_CHECK(usb_dev_phase_load_acq(orig_port) == OS_USB_DEV_PHASE_CONNECTED);
  TEST_CHECK(usb_dev_priv(orig_port)->sync.reg_node.slot == orig_slot);
  TEST_CHECK(usb_dev_priv(orig_port)->port_lock_ready);
  TEST_CHECK(os_usb_dev_get_info(dev, &info).code == OS_OK);
  TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);

  /* 2) [USB-P3-2] / [USB-R2-P3-1] Real concurrent disconnect vs family_reset */
  TEST_CHECK(test_gate_b_usb_disconnect_vs_reset_race() == 0);
  TEST_CHECK(boot_mock_usb_platform(true, false).code == OS_OK);
  orig_port = g_udc.port;
  TEST_CHECK(orig_port != NULL);

  /* 3) [USB-P3-4] usb_ep0_on_out_done same-fn ep0_gen ABA block */
  {
    gb_usb_aba_fn aba_fn;
    usb_dev_sync_priv *priv = usb_dev_priv(orig_port);
    irqstate_t flags;

    memset(&aba_fn, 0, sizeof(aba_fn));
    aba_fn.base.ops = &g_gb_usb_aba_fn_ops;
    aba_fn.base.first_interface = 0u;
    aba_fn.base.interface_count = 1u;
    aba_fn.port = orig_port;

    TEST_CHECK(os_usb_dev_register_function(orig_port, &aba_fn.base).code ==
               OS_OK);
    TEST_CHECK(os_usb_dev_open(&k_alias, &dev).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);

    flags = spin_lock_irqsave(&priv->lock);
    orig_port->ep0_stage = OS_USB_EP0_DATA_OUT;
    orig_port->ep0_out_fn = &aba_fn.base;
    orig_port->ep0_out_expected = 4u;
    orig_port->ep0_out_received = 0u;
    orig_port->ep0_gen = 42u;
    spin_unlock_irqrestore(&priv->lock, flags);
    g_udc.ep0_in_armed = false;
    g_udc.ep_in_stalled[0] = false;

    usb_ep0_on_out_done(orig_port, 4u);
    TEST_CHECK(aba_fn.calls == 1u);
    TEST_CHECK(orig_port->ep0_gen == 43u);
    TEST_CHECK(orig_port->ep0_stage == OS_USB_EP0_DATA_OUT);
    TEST_CHECK(orig_port->ep0_out_fn == &aba_fn.base);
    TEST_CHECK(orig_port->ep0_out_expected == 16u);
    TEST_CHECK(orig_port->ep0_out_received == 4u);
    TEST_CHECK(!g_udc.ep0_in_armed && !g_udc.ep_in_stalled[0]);

    TEST_CHECK(os_usb_dev_disconnect(dev).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(dev, OS_DEADLINE_MS(500u)).code == OS_OK);
    TEST_CHECK(os_usb_dev_unregister_function(orig_port, &aba_fn.base).code ==
               OS_OK);
  }

  /* 4) ISR context rejection for register & family_reset */
  g_host_in_isr = true;
  os_usb_dev_family_reset();
  TEST_CHECK(usb_dev_phase_load_acq(orig_port) == OS_USB_DEV_PHASE_STOPPED);
  g_host_in_isr = false;
  os_platform_reset();
  TEST_CHECK(usb_dev_phase_load_acq(orig_port) == OS_USB_DEV_PHASE_UNINIT);

  /* 5) register vs family_reset concurrency + dual concurrent family_reset */
  entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  release = CreateEventW(NULL, TRUE, FALSE, NULL);
  go = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(entered != NULL && release != NULL && go != NULL);

  memset(&s_inst_a, 0, sizeof(s_inst_a));
  memset(&s_inst_b, 0, sizeof(s_inst_b));
  build_valid_descriptors(true, false);
  gated_ops = g_mock_udc_ops;
  gated_ops.stop = gb_usb_gated_stop;

  memset(&hw_a, 0, sizeof(hw_a));
  memset(&hw_b, 0, sizeof(hw_b));
  hw_a.base.ops = &gated_ops;
  hw_b.base.ops = &g_mock_udc_ops;

  memset(&dev_a, 0, sizeof(dev_a));
  dev_a.name = "usb_a";
  dev_a.family = OS_FAMILY_USB_DEV;
  dev_a.state = OS_DEVICE_STATE_READY;
  dev_a.family_config = (uint8_t *)&g_fcfg;
  dev_a.runtime = (uint8_t *)&s_inst_a;

  dev_b = dev_a;
  dev_b.name = "usb_b";
  dev_b.runtime = (uint8_t *)&s_inst_b;

  g_host_in_isr = true;
  TEST_CHECK(os_usb_dev_register_device(&dev_a, &hw_a.base).code != OS_OK);
  g_host_in_isr = false;

  TEST_CHECK(os_usb_dev_register_device(&dev_a, &hw_a.base).code == OS_OK);
  hw_a.port = __atomic_load_n(&hw_a.base.owner, __ATOMIC_ACQUIRE);
  TEST_CHECK(hw_a.port != NULL);
  TEST_CHECK(os_usb_dev_open_device(&dev_a, &dev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev).code == OS_OK);

  memset(&g_gb_usb_gate, 0, sizeof(g_gb_usb_gate));
  g_gb_usb_gate.entered = entered;
  g_gb_usb_gate.release = release;
  __atomic_store_n(&g_gb_usb_gate.hold, true, __ATOMIC_RELEASE);

  {
    volatile bool r1_done = false;
    volatile bool r2_done = false;
    HANDLE r1 = CreateThread(NULL, 0u, gb_usb_reset_worker,
                             (LPVOID)&r1_done, 0u, NULL);
    HANDLE r2;

    TEST_CHECK(r1 != NULL);
    TEST_CHECK(WaitForSingleObject(entered, 2000u) == WAIT_OBJECT_0);

    /* Concurrent register during active reset MUST fail (zero orphan) */
    TEST_CHECK(os_usb_dev_register_device(&dev_b, &hw_b.base).code != OS_OK);
    TEST_CHECK(usb_dev_phase_load_acq(&s_inst_b.port) ==
               OS_USB_DEV_PHASE_UNINIT);
    TEST_CHECK(usb_dev_priv(&s_inst_b.port)->sync.reg_node.slot == 0u);

    /* Second concurrent family_reset MUST serialize and wait for first */
    r2 = CreateThread(NULL, 0u, gb_usb_reset_worker, (LPVOID)&r2_done, 0u, NULL);
    TEST_CHECK(r2 != NULL);
    TEST_CHECK(WaitForSingleObject(r2, 30u) == WAIT_TIMEOUT);
    TEST_CHECK(!__atomic_load_n(&r2_done, __ATOMIC_ACQUIRE));

    SetEvent(release);
    TEST_CHECK(WaitForSingleObject(r1, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(r2, 2000u) == WAIT_OBJECT_0);
    CloseHandle(r1);
    CloseHandle(r2);
    TEST_CHECK(__atomic_load_n(&r1_done, __ATOMIC_ACQUIRE) &&
               __atomic_load_n(&r2_done, __ATOMIC_ACQUIRE));
    TEST_CHECK(g_gb_usb_gate.stop_count == 1u);
    TEST_CHECK(usb_dev_phase_load_acq(&s_inst_a.port) ==
               OS_USB_DEV_PHASE_UNINIT);
  }

  /* Post-reset re-registration WITHOUT memset reuses lock_inited magic */
  __atomic_store_n(&g_gb_usb_gate.hold, false, __ATOMIC_RELEASE);
  hw_a.base.ops = &g_mock_udc_ops;
  for (iter = 0u; iter < 30u; iter++)
    {
      gb_usb_reg_worker_ctx c1;
      gb_usb_reg_worker_ctx c2;
      HANDLE t1;
      HANDLE t2;
      uint32_t wins = 0u;

      ResetEvent(go);
      memset(&c1, 0, sizeof(c1));
      memset(&c2, 0, sizeof(c2));
      c1.dev = &dev_a;
      c1.hw = &hw_a.base;
      c1.go = go;
      c2.dev = &dev_a;
      c2.hw = &hw_b.base;
      c2.go = go;
      t1 = CreateThread(NULL, 0u, gb_usb_reg_worker, &c1, 0u, NULL);
      t2 = CreateThread(NULL, 0u, gb_usb_reg_worker, &c2, 0u, NULL);
      TEST_CHECK(t1 != NULL && t2 != NULL);
      SetEvent(go);
      TEST_CHECK(WaitForSingleObject(t1, 2000u) == WAIT_OBJECT_0);
      TEST_CHECK(WaitForSingleObject(t2, 2000u) == WAIT_OBJECT_0);
      CloseHandle(t1);
      CloseHandle(t2);
      wins = (c1.ret != NULL ? 1u : 0u) + (c2.ret != NULL ? 1u : 0u);
      TEST_CHECK(wins >= 1u && wins <= 2u);
      TEST_CHECK(
        ((__atomic_load_n(&hw_a.base.owner, __ATOMIC_ACQUIRE) ==
          &s_inst_a.port) ? 1u : 0u) +
        ((__atomic_load_n(&hw_b.base.owner, __ATOMIC_ACQUIRE) ==
          &s_inst_a.port) ? 1u : 0u) == 1u);
      TEST_CHECK(usb_dev_priv(&s_inst_a.port)->port_lock_ready);
      os_usb_dev_family_reset();
      TEST_CHECK(usb_dev_phase_load_acq(&s_inst_a.port) ==
                 OS_USB_DEV_PHASE_UNINIT);
      TEST_CHECK(usb_dev_priv(&s_inst_a.port)->sync.reg_node.slot == 0u);
    }

  CloseHandle(entered);
  CloseHandle(release);
  CloseHandle(go);
  os_usb_dev_family_reset();
  return 0;
}

int main(void)
{
  if (test_gate6_validation() != 0)
    {
      return 1;
    }

  if (test_lifecycle_and_refcounts() != 0)
    {
      return 1;
    }

  if (test_dual_speed_enumeration_and_ep0(false) != 0)
    {
      return 1;
    }

  if (test_dual_speed_enumeration_and_ep0(true) != 0)
    {
      return 1;
    }

  if (test_watchers_and_wait_event() != 0)
    {
      return 1;
    }

  if (test_concurrent_unwatch_quiesce() != 0)
    {
      return 1;
    }

  if (test_dma_b2b_and_preempted_setup() != 0)
    {
      return 1;
    }

  if (test_dma_status_out_zlp_and_preempted_setup() != 0)
    {
      return 1;
    }

  if (test_dma_status_in_no_double_arm_setup() != 0)
    {
      return 1;
    }

  if (test_dma_failfast_rejects_non_zerocopy_buffers() != 0)
    {
      return 1;
    }

  if (test_open_device_and_close_deadline() != 0)
    {
      return 1;
    }

  if (test_get_info_device_obs_and_detach_drain() != 0)
    {
      return 1;
    }

  if (test_v3_dma_probe_validation_and_odd_tx() != 0)
    {
      return 1;
    }

  if (test_v3_ep0_cache_dirty_eviction_cond_inv_and_sync_err() != 0)
    {
      return 1;
    }

  if (test_v3_ep0_lock_features_isr_info_and_disconnect_first() != 0)
    {
      return 1;
    }

  if (test_gate_b_usb_lifecycle_and_ep0_aba() != 0)
    {
      return 1;
    }

  printf("All test_usb_dev_core tests passed.\n");
  return 0;
}
