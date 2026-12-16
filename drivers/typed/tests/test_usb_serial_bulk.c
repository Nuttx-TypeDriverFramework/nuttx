#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <drivers/typed/core/internal.h>
#include <drivers/typed/usb/usb_class_common.h>
#include <errno.h>
#include <host_fault_inject.h>
#include <nuttx/irq.h>
#include <nuttx/typed/backend/usb_bulk_storage.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_dev_storage.h>
#include <nuttx/typed/backend/usb_serial_storage.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/usb_bulk.h>
#include <nuttx/typed/usb_dev.h>
#include <nuttx/typed/usb_serial.h>
#include <nuttx/typed/usb_spec.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(os_usb_serial) == 4u, "os_usb_serial must be 4 bytes");
_Static_assert(sizeof(os_usb_bulk) == 4u, "os_usb_bulk must be 4 bytes");
_Static_assert(OS_FAMILY_USB_SERIAL == 7u, "OS_FAMILY_USB_SERIAL must be 7u");
_Static_assert(OS_FAMILY_USB_BULK == 8u, "OS_FAMILY_USB_BULK must be 8u");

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
 * Mock Clock / IRQ Providers
 * ========================================================================= */

static os_result mock_clk_en(const os_clock_provider *self, const uint8_t *c)
{
  (void)self;
  (void)c;
  return OS_RESULT_OK;
}

static os_result mock_clk_dis(const os_clock_provider *self, const uint8_t *c)
{
  (void)self;
  (void)c;
  return OS_RESULT_OK;
}

static os_result mock_irq_en(const os_irq_provider *self, const uint8_t *c)
{
  (void)self;
  (void)c;
  return OS_RESULT_OK;
}

static os_result mock_irq_dis(const os_irq_provider *self, const uint8_t *c)
{
  (void)self;
  (void)c;
  return OS_RESULT_OK;
}

static const os_clock_provider g_mock_clk_prov =
{
  .base = { .kind = OS_RESOURCE_CLOCK },
  .enable = mock_clk_en,
  .disable = mock_clk_dis,
  .get_rate_hz = NULL
};

static const os_irq_provider g_mock_irq_prov =
{
  .base = { .kind = OS_RESOURCE_IRQ },
  .attach = NULL,
  .enable = mock_irq_en,
  .disable = mock_irq_dis
};

/* =========================================================================
 * Per-Endpoint Mock UDC (Supports FS 64B & HS 512B + Auto-TX completion)
 * ========================================================================= */

#define MAX_EPS         16u
#define TX_CAPTURE_MAX  4096u
#define TX_QUEUE_CAP    64u

typedef struct pending_tx_item
{
  uint8_t  ep_in;
  uint32_t len;
} pending_tx_item;

typedef struct ep_tx_slot
{
  bool     open;
  bool     stalled;
  bool     armed;
  uint16_t mps;
  uint32_t tx_submit_count;
  uint32_t abort_count;
  uint32_t zlp_count;
  uint32_t total_bytes;
  uint8_t  capture[TX_CAPTURE_MAX];
  uint32_t capture_len;
} ep_tx_slot;

typedef struct ep_rx_slot
{
  bool     open;
  bool     stalled;
  bool     armed;
  uint16_t mps;
  uint8_t *buf;
  uint32_t max_len;
  uint32_t arm_count;
  uint32_t fail_rx_count;
} ep_rx_slot;

typedef struct mock_udc
{
  os_usb_udc_backend base;
  os_usb_dev_port   *port;
  bool               started;
  bool               auto_complete_data_in;
  uint32_t           ep0_stall_events;

  /* EP0 capture */
  bool               ep0_in_armed;
  uint32_t           ep0_in_len;
  uint8_t            ep0_in_pkt[64];
  bool               ep0_out_armed;
  uint8_t           *ep0_out_buf;
  uint32_t           ep0_out_max;

  ep_tx_slot         in[MAX_EPS];
  ep_rx_slot         out[MAX_EPS];
  spinlock_t         lock;

  /* Asynchronous TX completion worker (avoids re-entering usb_dev spinlock) */
  HANDLE             tx_ev;
  HANDLE             tx_thread;
  bool               tx_stop;
  pending_tx_item    tx_q[TX_QUEUE_CAP];
  uint32_t           tx_q_head;
  uint32_t           tx_q_tail;
  uint32_t           tx_q_count;
} mock_udc;

static mock_udc g_udc;

static DWORD WINAPI mock_tx_complete_worker(LPVOID arg)
{
  mock_udc *u = (mock_udc *)arg;

  for (;;)
    {
      pending_tx_item item;
      bool have_item = false;
      bool should_stop = false;
      HANDLE ev = NULL;
      irqstate_t flags;

      flags = spin_lock_irqsave(&u->lock);
      if (u->tx_q_count > 0u)
        {
          item = u->tx_q[u->tx_q_head];
          u->tx_q_head = (u->tx_q_head + 1u) % TX_QUEUE_CAP;
          u->tx_q_count--;
          if (u->started && u->in[os_usb_ep_num(item.ep_in)].open)
            {
              u->in[os_usb_ep_num(item.ep_in)].armed = false;
              have_item = true;
            }
        }
      else
        {
          should_stop = u->tx_stop;
          ev = u->tx_ev;
        }
      spin_unlock_irqrestore(&u->lock, flags);

      if (have_item)
        {
          os_usb_udc_on_ep_in_done(u->port, item.ep_in, item.len);
          continue;
        }

      if (should_stop)
        {
          break;
        }

      if (ev != NULL)
        {
          (void)WaitForSingleObject(ev, 50u);
        }
    }

  return 0u;
}

static os_result mock_start(os_usb_udc_backend *hw, uintptr_t setup_dma_addr)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  HANDLE ev;
  HANDLE th;
  irqstate_t flags;
  (void)setup_dma_addr;

  ev = CreateEventW(NULL, FALSE, FALSE, NULL);
  flags = spin_lock_irqsave(&u->lock);
  u->started = true;
  u->tx_stop = false;
  u->tx_q_head = 0u;
  u->tx_q_tail = 0u;
  u->tx_q_count = 0u;
  u->tx_ev = ev;
  spin_unlock_irqrestore(&u->lock, flags);

  th = CreateThread(NULL, 0, mock_tx_complete_worker, u, 0, NULL);
  flags = spin_lock_irqsave(&u->lock);
  u->tx_thread = th;
  spin_unlock_irqrestore(&u->lock, flags);
  return OS_RESULT_OK;
}

static void mock_stop(os_usb_udc_backend *hw)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  HANDLE th;
  HANDLE ev;
  irqstate_t flags;

  flags = spin_lock_irqsave(&u->lock);
  u->started = false;
  u->tx_stop = true;
  u->tx_q_head = 0u;
  u->tx_q_tail = 0u;
  u->tx_q_count = 0u;
  th = u->tx_thread;
  ev = u->tx_ev;
  u->tx_thread = NULL;
  u->tx_ev = NULL;
  spin_unlock_irqrestore(&u->lock, flags);

  if (ev != NULL)
    {
      SetEvent(ev);
    }
  if (th != NULL)
    {
      (void)WaitForSingleObject(th, 2000u);
      CloseHandle(th);
    }
  if (ev != NULL)
    {
      CloseHandle(ev);
    }
}

static os_result mock_set_address(os_usb_udc_backend *hw, uint8_t addr)
{
  (void)hw;
  (void)addr;
  return OS_RESULT_OK;
}

static os_result mock_arm_setup(os_usb_udc_backend *hw, uintptr_t addr)
{
  (void)hw;
  (void)addr;
  return OS_RESULT_OK;
}

static os_result mock_ep_open(os_usb_udc_backend *hw,
                              uint8_t ep_addr,
                              os_usb_ep_type type,
                              uint16_t mps)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  (void)type;
  if (os_usb_ep_is_in(ep_addr))
    {
      u->in[n].open = true;
      u->in[n].mps = mps;
      u->in[n].stalled = false;
      u->in[n].armed = false;
    }
  else
    {
      u->out[n].open = true;
      u->out[n].mps = mps;
      u->out[n].stalled = false;
      u->out[n].armed = false;
    }
  spin_unlock_irqrestore(&u->lock, flags);
  return OS_RESULT_OK;
}

static void mock_ep_close(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  if (os_usb_ep_is_in(ep_addr))
    {
      u->in[n].open = false;
      u->in[n].armed = false;
      u->in[n].mps = 0u;
    }
  else
    {
      u->out[n].open = false;
      u->out[n].armed = false;
      u->out[n].mps = 0u;
    }
  spin_unlock_irqrestore(&u->lock, flags);
}

static os_result mock_ep_stall(os_usb_udc_backend *hw,
                               uint8_t ep_addr,
                               bool stall)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  if (os_usb_ep_is_in(ep_addr))
    {
      u->in[n].stalled = stall;
      if (n == 0u && stall)
        {
          u->ep0_stall_events++;
        }
    }
  else
    {
      u->out[n].stalled = stall;
    }
  return OS_RESULT_OK;
}

static bool mock_ep_is_stalled(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  return os_usb_ep_is_in(ep_addr) ? u->in[n].stalled : u->out[n].stalled;
}

static os_result mock_ep_tx_irq(os_usb_udc_backend *hw,
                                uint8_t ep_in,
                                const uint8_t *buf,
                                uint32_t len)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_in);
  bool complete_now = false;
  HANDLE ev = NULL;
  irqstate_t flags;

  if (n == 0u)
    {
      u->ep0_in_armed = true;
      u->ep0_in_len = len;
      if (len > 0u && buf != NULL && len <= sizeof(u->ep0_in_pkt))
        {
          memcpy(u->ep0_in_pkt, buf, len);
        }
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&u->lock);
  u->in[n].armed = true;
  u->in[n].tx_submit_count++;
  if (len == 0u)
    {
      u->in[n].zlp_count++;
    }
  else if (buf != NULL)
    {
      uint32_t room = TX_CAPTURE_MAX - u->in[n].capture_len;
      uint32_t copy = len < room ? len : room;
      if (copy > 0u)
        {
          memcpy(u->in[n].capture + u->in[n].capture_len, buf, copy);
          u->in[n].capture_len += copy;
        }
      u->in[n].total_bytes += len;
    }
  complete_now = u->auto_complete_data_in;
  if (complete_now && u->tx_q_count < TX_QUEUE_CAP)
    {
      u->tx_q[u->tx_q_tail].ep_in = ep_in;
      u->tx_q[u->tx_q_tail].len = len;
      u->tx_q_tail = (u->tx_q_tail + 1u) % TX_QUEUE_CAP;
      u->tx_q_count++;
    }
  if (complete_now)
    {
      ev = u->tx_ev;
    }
  spin_unlock_irqrestore(&u->lock, flags);

  if (ev != NULL)
    {
      SetEvent(ev);
    }
  return OS_RESULT_OK;
}

static os_result mock_ep_rx_irq(os_usb_udc_backend *hw,
                                uint8_t ep_out,
                                uint8_t *buf,
                                uint32_t max_len)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_out);
  irqstate_t flags;

  if (n == 0u)
    {
      u->ep0_out_armed = true;
      u->ep0_out_buf = buf;
      u->ep0_out_max = max_len;
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&u->lock);
  if (u->out[n].stalled)
    {
      spin_unlock_irqrestore(&u->lock, flags);
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_USB, 0u, 0u);
    }
  if (u->out[n].fail_rx_count > 0u)
    {
      u->out[n].fail_rx_count--;
      spin_unlock_irqrestore(&u->lock, flags);
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_USB, 0u, 0u);
    }
  u->out[n].armed = true;
  u->out[n].buf = buf;
  u->out[n].max_len = max_len;
  u->out[n].arm_count++;
  spin_unlock_irqrestore(&u->lock, flags);
  return OS_RESULT_OK;
}

static void mock_ep_abort(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  if (n == 0u)
    {
      u->ep0_in_armed = false;
      u->ep0_out_armed = false;
    }
  else if (os_usb_ep_is_in(ep_addr))
    {
      u->in[n].armed = false;
      u->in[n].abort_count++;
    }
  else
    {
      u->out[n].armed = false;
    }
  spin_unlock_irqrestore(&u->lock, flags);
}

static const os_usb_udc_backend_ops g_mock_udc_ops =
{
  .start = mock_start,
  .stop = mock_stop,
  .set_address = mock_set_address,
  .ep0_arm_setup = mock_arm_setup,
  .ep_open = mock_ep_open,
  .ep_close = mock_ep_close,
  .ep_stall = mock_ep_stall,
  .ep_is_stalled = mock_ep_is_stalled,
  .ep_tx_irq = mock_ep_tx_irq,
  .ep_rx_irq = mock_ep_rx_irq,
  .ep_tx_dma = NULL,
  .ep_rx_dma = NULL,
  .ep_abort = mock_ep_abort
};

static bool host_ep0_out_request(mock_udc *u,
                                 const uint8_t setup[8],
                                 const uint8_t *payload,
                                 uint32_t payload_len)
{
  u->ep0_stall_events = 0u;
  u->ep0_in_armed = false;
  u->ep0_out_armed = false;

  os_usb_udc_on_setup(u->port, setup);
  if (u->ep0_stall_events != 0u)
    {
      return false;
    }

  if (payload_len > 0u)
    {
      if (!u->ep0_out_armed || u->ep0_out_buf == NULL ||
          payload_len > u->ep0_out_max)
        {
          return false;
        }
      memcpy(u->ep0_out_buf, payload, payload_len);
      u->ep0_out_armed = false;
      os_usb_udc_on_ep_out_done(u->port, os_usb_ep_addr_out(0u), payload_len);
    }

  if (u->ep0_stall_events != 0u || !u->ep0_in_armed || u->ep0_in_len != 0u)
    {
      return false;
    }
  u->ep0_in_armed = false;
  os_usb_udc_on_ep_in_done(u->port, os_usb_ep_addr_in(0u), 0u);
  return u->ep0_stall_events == 0u;
}

static bool host_ep0_in_request(mock_udc *u,
                                const uint8_t setup[8],
                                uint8_t *out_buf,
                                uint32_t out_cap,
                                uint32_t *out_len)
{
  u->ep0_stall_events = 0u;
  u->ep0_in_armed = false;
  u->ep0_out_armed = false;
  *out_len = 0u;

  os_usb_udc_on_setup(u->port, setup);
  if (u->ep0_stall_events != 0u || !u->ep0_in_armed)
    {
      return false;
    }

  if (u->ep0_in_len > out_cap)
    {
      return false;
    }
  memcpy(out_buf, u->ep0_in_pkt, u->ep0_in_len);
  *out_len = u->ep0_in_len;
  u->ep0_in_armed = false;
  os_usb_udc_on_ep_in_done(u->port, os_usb_ep_addr_in(0u), *out_len);

  if (u->ep0_out_armed)
    {
      u->ep0_out_armed = false;
      os_usb_udc_on_ep_out_done(u->port, os_usb_ep_addr_out(0u), 0u);
    }
  return u->ep0_stall_events == 0u;
}

static bool host_inject_out_packet(mock_udc *u,
                                   uint8_t ep_num,
                                   const uint8_t *data,
                                   uint32_t len)
{
  uint8_t *dst;
  uint32_t max_len;
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  if (!u->out[ep_num].open || !u->out[ep_num].armed)
    {
      spin_unlock_irqrestore(&u->lock, flags);
      return false;
    }
  dst = u->out[ep_num].buf;
  max_len = u->out[ep_num].max_len;
  if (len > max_len)
    {
      spin_unlock_irqrestore(&u->lock, flags);
      return false;
    }
  if (len > 0u && data != NULL)
    {
      memcpy(dst, data, len);
    }
  u->out[ep_num].armed = false;
  spin_unlock_irqrestore(&u->lock, flags);

  os_usb_udc_on_ep_out_done(u->port, os_usb_ep_addr_out(ep_num), len);
  return true;
}

static bool host_wait_out_armed(mock_udc *u, uint8_t ep_num, uint32_t timeout_ms)
{
  uint32_t elapsed = 0u;
  while (elapsed < timeout_ms)
    {
      irqstate_t flags = spin_lock_irqsave(&u->lock);
      bool armed = u->out[ep_num].armed;
      spin_unlock_irqrestore(&u->lock, flags);
      if (armed)
        {
          return true;
        }
      Sleep(1);
      elapsed++;
    }
  return false;
}

static void reset_tx_capture(mock_udc *u, uint8_t ep_num)
{
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  u->in[ep_num].tx_submit_count = 0u;
  u->in[ep_num].zlp_count = 0u;
  u->in[ep_num].total_bytes = 0u;
  u->in[ep_num].capture_len = 0u;
  spin_unlock_irqrestore(&u->lock, flags);
}

/* =========================================================================
 * Static Storage Pools & Platform Fixtures
 * ========================================================================= */

static _Alignas(32) uint8_t g_ep0_buf[256];
static _Alignas(32) uint8_t g_setup_buf[32];

static _Alignas(32) uint8_t g_ser_rx_ring[2048];
static _Alignas(32) uint8_t g_ser_rx_pkt[512];
static _Alignas(32) uint8_t g_ser_tx_buf[1024];

static _Alignas(32) uint8_t g_bulk_rx_buf[2048];
static _Alignas(32) uint8_t g_bulk_tx_buf[2048];

static os_usb_dev_family_config_t    g_usb_fcfg;
static os_usb_serial_family_config_t g_ser_fcfg;
static os_usb_bulk_family_config_t   g_bulk_fcfg;
static bool                          g_swap_ser_bulk_ifaces;

static os_usb_dev_instance    g_usb_inst[1];
static os_usb_serial_instance g_ser_inst[1];
static os_usb_bulk_instance   g_bulk_inst[1];

static os_device_desc g_devs[3];
static os_resource    g_res_pool[4];
static os_alias_entry g_aliases[3];
static uint8_t        g_fdt_blob[2048];
static _Alignas(8) uint8_t g_cfg_arena[1024];

static const uint8_t k_dev_desc[18] =
{
  18, 0x01, 0x01, 0x02, 0xEF, 0x02, 0x01, 64,
  0x09, 0x12, 0x30, 0x72, 0x00, 0x01, 1, 2, 3, 1
};

static const uint8_t k_qual_desc[10] =
{
  10, 0x06, 0x01, 0x02, 0xEF, 0x02, 0x01, 64, 1, 0
};

static const uint8_t k_fs_cfg_desc[32] =
{
  9, 0x02, 32, 0, 3, 1, 0, 0xC0, 125,
  9, 0x04, 0, 0, 2, 0x02, 0x02, 0x01, 0,
  7, 0x05, 0x82, 0x02, 64, 0, 0,
  7, 0x05, 0x02, 0x02, 64, 0, 0
};

static const uint8_t k_hs_cfg_desc[32] =
{
  9, 0x02, 32, 0, 3, 1, 0, 0xC0, 125,
  9, 0x04, 0, 0, 2, 0x02, 0x02, 0x01, 0,
  7, 0x05, 0x82, 0x02, 0x00, 0x02, 0,
  7, 0x05, 0x02, 0x02, 0x00, 0x02, 0
};

static const uint8_t k_str_table[] =
{
  4, 0x03, 0x09, 0x04,
  8, 0x03, 'I', 0, 'C', 0, 'S', 0,
  8, 0x03, 'U', 0, 'S', 0, 'B', 0,
  10, 0x03, '0', 0, '0', 0, '0', 0, '1', 0
};

struct dummy_hw_cfg
{
  uint8_t reserved;
};

static os_result mock_udc_probe(const os_device_desc *dev,
                                const struct dummy_hw_cfg *cfg)
{
  os_device_desc *mdev = (os_device_desc *)(uintptr_t)dev;
  os_result res;
  (void)cfg;
  mdev->family_config = (uint8_t *)&g_usb_fcfg;
  res = os_usb_dev_register_device(dev, &g_udc.base);
  g_udc.port = (res.code == OS_OK)
                 ? __atomic_load_n(&g_udc.base.owner, __ATOMIC_ACQUIRE)
                 : NULL;
  return res.code == OS_OK && g_udc.port != NULL
           ? OS_RESULT_OK
           : os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_USB, 0u, 0u);
}

static os_result wrap_serial_probe(const os_device_desc *dev)
{
  os_device_desc *mdev = (os_device_desc *)(uintptr_t)dev;
  mdev->family_config = (uint8_t *)&g_ser_fcfg;
  return os_usb_serial_driver.probe(dev, NULL);
}

static os_result wrap_bulk_probe(const os_device_desc *dev)
{
  os_device_desc *mdev = (os_device_desc *)(uintptr_t)dev;
  mdev->family_config = (uint8_t *)&g_bulk_fcfg;
  return os_usb_bulk_driver.probe(dev, NULL);
}

OS_DRIVER_NO_MMIO_EX(test_udc_driver, struct dummy_hw_cfg, mock_udc_probe, 0u, 1u);
OS_DRIVER_NO_CONFIG(test_wrap_serial_driver, wrap_serial_probe);
OS_DRIVER_NO_CONFIG(test_wrap_bulk_driver, wrap_bulk_probe);

static const os_driver_entry g_drv_entries[3] =
{
  { .compatible = "test,usb-udc",          .driver = &test_udc_driver,         .family = OS_FAMILY_USB_DEV },
  { .compatible = "typed,usb-cdc-acm",     .driver = &test_wrap_serial_driver, .family = OS_FAMILY_USB_SERIAL },
  { .compatible = "typed,usb-vendor-bulk", .driver = &test_wrap_bulk_driver,   .family = OS_FAMILY_USB_BULK }
};

static const os_provider_entry g_prov_entries[2] =
{
  { "g_mock_clk_prov", &g_mock_clk_prov.base, NULL, 0u },
  { "g_mock_irq_prov", &g_mock_irq_prov.base, NULL, 0u }
};

static const os_family_entry g_fam_entries[3] =
{
  {
    .name = "usb_dev",
    .family = OS_FAMILY_USB_DEV,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .family_fields = NULL,
    .family_field_count = 0u,
    .flags = OS_FAMILY_FLAG_SESSION_PARKED,
    .dev_pool = (uint8_t *)g_usb_inst,
    .dev_stride = (uint32_t)sizeof(os_usb_dev_instance),
    .dev_align = (uint32_t)_Alignof(os_usb_dev_instance),
    .dev_capacity = 1u,
    .reset = os_usb_dev_family_reset
  },
  {
    .name = "usb_serial",
    .family = OS_FAMILY_USB_SERIAL,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .family_fields = NULL,
    .family_field_count = 0u,
    .flags = OS_FAMILY_FLAG_CONSOLE_CAPABLE,
    .dev_pool = (uint8_t *)g_ser_inst,
    .dev_stride = (uint32_t)sizeof(os_usb_serial_instance),
    .dev_align = (uint32_t)_Alignof(os_usb_serial_instance),
    .dev_capacity = 1u,
    .reset = os_usb_serial_family_reset,
    .console_ops = &g_os_usb_serial_console_ops
  },
  {
    .name = "usb_bulk",
    .family = OS_FAMILY_USB_BULK,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .family_fields = NULL,
    .family_field_count = 0u,
    .flags = 0u,
    .dev_pool = (uint8_t *)g_bulk_inst,
    .dev_stride = (uint32_t)sizeof(os_usb_bulk_instance),
    .dev_align = (uint32_t)_Alignof(os_usb_bulk_instance),
    .dev_capacity = 1u,
    .reset = os_usb_bulk_family_reset
  }
};

static os_result boot_usb_composite(bool hs_capable,
                                    uint32_t ser_rx_ring_bytes,
                                    bool ser_require_dtr)
{
  static uint8_t sblk[1536];
  size_t slen = 0u;
  uint32_t crc_sblk_off = 0u;
  static const char strs[] =
    "board\0"                /* 0 */
    "count\0"                /* 6 */
    "usb_main\0"             /* 12 */
    "usb_cdc\0"              /* 21 */
    "usb_bulk\0"             /* 29 */
    "phandle\0"              /* 38 */
    "compatible\0"           /* 46 */
    "family\0"               /* 57 */
    "init-level\0"           /* 64 */
    "parent\0"               /* 75 */
    "format-version\0"       /* 82 */
    "crc32\0"                /* 97 */
    "firmware-fingerprint\0" /* 103 */
    "symbol\0"               /* 124 */
    "kind\0"                 /* 131 */
    "provider\0";            /* 136 */
  size_t str_len = sizeof(strs) - 1u;
  static os_platform_boot_desc bd;
  uint32_t tot;
  uint32_t crc_off;
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  uint32_t i;

  memset(&g_udc, 0, sizeof(g_udc));
  spin_lock_init(&g_udc.lock);
  g_udc.base.ops = &g_mock_udc_ops;
  g_udc.auto_complete_data_in = true;

  memset(&g_usb_fcfg, 0, sizeof(g_usb_fcfg));
  g_usb_fcfg.device_desc.data = k_dev_desc;
  g_usb_fcfg.device_desc.len = sizeof(k_dev_desc);
  g_usb_fcfg.fs_config_desc.data = k_fs_cfg_desc;
  g_usb_fcfg.fs_config_desc.len = sizeof(k_fs_cfg_desc);
  if (hs_capable)
    {
      g_usb_fcfg.device_qualifier_desc.data = k_qual_desc;
      g_usb_fcfg.device_qualifier_desc.len = sizeof(k_qual_desc);
      g_usb_fcfg.hs_config_desc.data = k_hs_cfg_desc;
      g_usb_fcfg.hs_config_desc.len = sizeof(k_hs_cfg_desc);
    }
  g_usb_fcfg.string_table.data = k_str_table;
  g_usb_fcfg.string_table.len = sizeof(k_str_table);
  g_usb_fcfg.ep0_buf = g_ep0_buf;
  g_usb_fcfg.ep0_buf_bytes = sizeof(g_ep0_buf);
  g_usb_fcfg.setup_dma_buf = g_setup_buf;
  g_usb_fcfg.setup_dma_buf_bytes = sizeof(g_setup_buf);
  g_usb_fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  g_usb_fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  g_usb_fcfg.max_endpoints = 9u;
  g_usb_fcfg.hs_capable = hs_capable;

  memset(&g_ser_fcfg, 0, sizeof(g_ser_fcfg));
  g_ser_fcfg.rx_ring_buf = g_ser_rx_ring;
  g_ser_fcfg.rx_ring_bytes = ser_rx_ring_bytes;
  g_ser_fcfg.rx_pkt_buf = g_ser_rx_pkt;
  g_ser_fcfg.rx_pkt_bytes = hs_capable ? 512u : 64u;
  g_ser_fcfg.tx_buf = g_ser_tx_buf;
  g_ser_fcfg.tx_buf_bytes = sizeof(g_ser_tx_buf);
  g_ser_fcfg.fs_mps = 64u;
  g_ser_fcfg.hs_mps = hs_capable ? 512u : 64u;
  g_ser_fcfg.first_interface = g_swap_ser_bulk_ifaces ? 2u : 0u;
  g_ser_fcfg.interface_count = 2u;
  g_ser_fcfg.ep_int_in = 1u;
  g_ser_fcfg.ep_bulk_in = 2u;
  g_ser_fcfg.ep_bulk_out = 2u;
  g_ser_fcfg.require_dtr = ser_require_dtr;

  memset(&g_bulk_fcfg, 0, sizeof(g_bulk_fcfg));
  g_bulk_fcfg.rx_buf = g_bulk_rx_buf;
  g_bulk_fcfg.rx_buf_bytes = sizeof(g_bulk_rx_buf);
  g_bulk_fcfg.tx_buf = g_bulk_tx_buf;
  g_bulk_fcfg.tx_buf_bytes = sizeof(g_bulk_tx_buf);
  g_bulk_fcfg.fs_mps = 64u;
  g_bulk_fcfg.hs_mps = hs_capable ? 512u : 64u;
  g_bulk_fcfg.first_interface = g_swap_ser_bulk_ifaces ? 0u : 2u;
  g_bulk_fcfg.ep_bulk_in = 3u;
  g_bulk_fcfg.ep_bulk_out = 3u;

  #define W32(v) do { sblk[slen]=(uint8_t)((v)>>24); sblk[slen+1]=(uint8_t)((v)>>16); sblk[slen+2]=(uint8_t)((v)>>8); sblk[slen+3]=(uint8_t)(v); slen+=4u; } while(0)
  #define NODE(nm) do { size_t l=strlen(nm)+1u; W32(1u); memcpy(sblk+slen,nm,l); slen=(slen+l+3u)&~3u; } while(0)
  #define ENDN() W32(2u)
  #define PU32(off,val) do { W32(3u); W32(4u); W32(off); W32(val); } while(0)
  #define PSTR(off,s) do { size_t l=strlen(s)+1u; W32(3u); W32((uint32_t)l); W32(off); memcpy(sblk+slen,s,l); slen=(slen+l+3u)&~3u; } while(0)
  #define PZERO(off,n) do { W32(3u); W32((uint32_t)(n)); W32(off); slen+=(((size_t)(n))+3u)&~3u; } while(0)

  memset(sblk, 0, sizeof(sblk));
  NODE("");
  PU32(82u, OS_DTB_FORMAT_VERSION);
  crc_sblk_off = (uint32_t)(slen + 12u);
  PU32(97u, 0u);
  PZERO(103u, OS_DTB_FINGERPRINT_BYTES);
  PSTR(0u, "mock-usb-composite");
  NODE("chosen"); ENDN();
  NODE("aliases");
    PSTR(12u, "usb0");
    PSTR(21u, "usb_cdc0");
    PSTR(29u, "usb_bulk0");
  ENDN();
  NODE("providers"); PU32(6u, 2u);
    NODE("g_mock_clk_prov"); PU32(38u, 10u); PSTR(124u, "g_mock_clk_prov"); PU32(131u, OS_RESOURCE_CLOCK); ENDN();
    NODE("g_mock_irq_prov"); PU32(38u, 11u); PSTR(124u, "g_mock_irq_prov"); PU32(131u, OS_RESOURCE_IRQ); ENDN();
  ENDN();
  NODE("devices"); PU32(6u, 3u);
    NODE("usb0"); PU32(38u, 1u); PSTR(46u, "test,usb-udc"); PSTR(57u, "usb_dev"); PU32(64u, 30u);
      NODE("hw-config"); ENDN();
      NODE("resources"); PU32(6u, 2u);
        NODE("item-0"); PU32(136u, 10u); PU32(131u, OS_RESOURCE_CLOCK); NODE("config"); ENDN(); ENDN();
        NODE("item-1"); PU32(136u, 11u); PU32(131u, OS_RESOURCE_IRQ); NODE("config"); ENDN(); ENDN();
      ENDN();
    ENDN();
    NODE("usb_cdc0"); PU32(38u, 2u); PU32(75u, 1u); PSTR(46u, "typed,usb-cdc-acm"); PSTR(57u, "usb_serial"); PU32(64u, 40u);
      NODE("hw-config"); ENDN();
      NODE("resources"); PU32(6u, 0u); ENDN();
    ENDN();
    NODE("usb_bulk0"); PU32(38u, 3u); PU32(75u, 1u); PSTR(46u, "typed,usb-vendor-bulk"); PSTR(57u, "usb_bulk"); PU32(64u, 40u);
      NODE("hw-config"); ENDN();
      NODE("resources"); PU32(6u, 0u); ENDN();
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

  tot = 40u + 16u + (uint32_t)slen + (uint32_t)str_len;
  memset(g_fdt_blob, 0, sizeof(g_fdt_blob));
  os_usb_put_be32(g_fdt_blob + 0u, UINT32_C(0xd00dfeed));
  os_usb_put_be32(g_fdt_blob + 4u, tot);
  os_usb_put_be32(g_fdt_blob + 8u, 56u);
  os_usb_put_be32(g_fdt_blob + 12u, 56u + (uint32_t)slen);
  os_usb_put_be32(g_fdt_blob + 16u, 40u);
  os_usb_put_be32(g_fdt_blob + 20u, 17u);
  os_usb_put_be32(g_fdt_blob + 24u, 16u);
  os_usb_put_be32(g_fdt_blob + 28u, 0u);
  os_usb_put_be32(g_fdt_blob + 32u, (uint32_t)str_len);
  os_usb_put_be32(g_fdt_blob + 36u, (uint32_t)slen);
  memcpy(g_fdt_blob + 56u, sblk, slen);
  memcpy(g_fdt_blob + 56u + slen, strs, str_len);

  crc_off = 56u + crc_sblk_off;
  for (i = 0u; i < tot; i++)
    {
      uint32_t b = (i >= crc_off && i < crc_off + 4u) ? 0u : g_fdt_blob[i];
      int bit;
      crc ^= b;
      for (bit = 0; bit < 8; bit++)
        {
          crc = (crc & 1u) != 0u ? ((crc >> 1) ^ UINT32_C(0xEDB88320))
                                 : (crc >> 1);
        }
    }
  os_usb_put_be32(g_fdt_blob + crc_off, crc ^ UINT32_C(0xFFFFFFFF));

  memset(g_devs, 0, sizeof(g_devs));
  memset(g_res_pool, 0, sizeof(g_res_pool));
  memset(g_aliases, 0, sizeof(g_aliases));
  g_aliases[0].alias = "usb_main";
  g_aliases[0].family = OS_FAMILY_USB_DEV;
  g_aliases[1].alias = "usb_cdc";
  g_aliases[1].family = OS_FAMILY_USB_SERIAL;
  g_aliases[2].alias = "usb_bulk";
  g_aliases[2].family = OS_FAMILY_USB_BULK;

  memset(&bd, 0, sizeof(bd));
  bd.devices = g_devs;
  bd.device_capacity = 3u;
  bd.resource_pool = g_res_pool;
  bd.resource_capacity = 4u;
  bd.config_arena = g_cfg_arena;
  bd.config_arena_bytes = sizeof(g_cfg_arena);
  bd.families = g_fam_entries;
  bd.family_count = 3u;
  bd.drivers = g_drv_entries;
  bd.driver_count = 3u;
  bd.providers = g_prov_entries;
  bd.provider_count = 2u;
  bd.aliases = g_aliases;
  bd.alias_count = 3u;

  return os_platform_boot(g_fdt_blob, tot, &bd);
}

static const os_usb_dev_alias    k_alias_usb  = { "usb_main", false };
static const os_usb_serial_alias k_alias_cdc  = { "usb_cdc", false };
static const os_usb_bulk_alias   k_alias_bulk = { "usb_bulk", false };

static bool connect_and_configure(os_usb_speed speed)
{
  static const uint8_t k_set_addr1[8] = { 0x00, 0x05, 1, 0, 0, 0, 0, 0 };
  static const uint8_t k_set_cfg1[8] = { 0x00, 0x09, 1, 0, 0, 0, 0, 0 };
  os_usb_dev udev = OS_USB_DEV_INVALID;

  if (os_usb_dev_open(&k_alias_usb, &udev).code != OS_OK)
    {
      return false;
    }
  if (os_usb_dev_connect(udev).code != OS_OK)
    {
      (void)os_usb_dev_close(udev, OS_DEADLINE_MS(500u));
      return false;
    }
  (void)os_usb_dev_close(udev, OS_DEADLINE_MS(500u));

  os_usb_udc_on_reset(g_udc.port, speed);
  if (!host_ep0_out_request(&g_udc, k_set_addr1, NULL, 0u))
    {
      return false;
    }
  return host_ep0_out_request(&g_udc, k_set_cfg1, NULL, 0u);
}

/* =========================================================================
 * Thread Contexts for Concurrent Abort / Reset / Multi-Packet Bulk Tests
 * ========================================================================= */

typedef struct ser_read_thread_ctx
{
  os_usb_serial ser;
  uint8_t       buf[64];
  uint32_t      out_read;
  os_result     res;
  volatile LONG entered;
} ser_read_thread_ctx;

static DWORD WINAPI ser_blocked_read_thread(LPVOID arg)
{
  ser_read_thread_ctx *ctx = (ser_read_thread_ctx *)arg;
  InterlockedExchange(&ctx->entered, 1);
  ctx->res = os_usb_serial_read(ctx->ser, ctx->buf, sizeof(ctx->buf),
                                OS_DEADLINE_MS(5000u), &ctx->out_read);
  return 0;
}

typedef struct bulk_recv_thread_ctx
{
  os_usb_bulk bulk;
  uint8_t    *buf;
  uint32_t    cap;
  uint32_t    out_len;
  os_result   res;
  volatile LONG entered;
} bulk_recv_thread_ctx;

static DWORD WINAPI bulk_recv_thread(LPVOID arg)
{
  bulk_recv_thread_ctx *ctx = (bulk_recv_thread_ctx *)arg;
  InterlockedExchange(&ctx->entered, 1);
  ctx->res = os_usb_bulk_recv_packet(ctx->bulk, ctx->buf, ctx->cap,
                                     OS_DEADLINE_MS(5000u), &ctx->out_len);
  return 0;
}

/* =========================================================================
 * Listener Fixtures
 * ========================================================================= */

typedef struct ser_ev_capture
{
  os_usb_serial_listener base;
  volatile uint32_t      events;
  volatile uint32_t      calls;
} ser_ev_capture;

static void on_ser_event(os_usb_serial_listener *self, uint32_t events)
{
  ser_ev_capture *c = OS_CONTAINER_OF(self, ser_ev_capture, base);
  c->events |= events;
  c->calls++;
}

typedef struct bulk_ev_capture
{
  os_usb_bulk_listener base;
  volatile uint32_t    events;
  volatile uint32_t    calls;
} bulk_ev_capture;

static void on_bulk_event(os_usb_bulk_listener *self, uint32_t events)
{
  bulk_ev_capture *c = OS_CONTAINER_OF(self, bulk_ev_capture, base);
  c->events |= events;
  c->calls++;
}

/* =========================================================================
 * CDC-ACM Suite (Executed at BOTH FS 64B and HS 512B!)
 * ========================================================================= */

static int run_serial_suite(bool hs)
{
  const os_usb_speed speed = hs ? OS_USB_SPEED_HIGH : OS_USB_SPEED_FULL;
  const uint32_t mps = hs ? 512u : 64u;
  const uint32_t ring_bytes = 2u * mps;
  os_usb_serial ser = OS_USB_SERIAL_INVALID;
  os_usb_serial ser2 = OS_USB_SERIAL_INVALID;
  os_usb_serial_state st;
  ser_ev_capture ev;
  uint8_t lc_payload[7];
  uint8_t lc_readback[7];
  uint32_t lc_len = 0u;
  uint8_t pkt[512];
  uint8_t rx_out[1536];
  uint8_t tx_data[1024];
  uint32_t nread = 0u;
  uint32_t nwritten = 0u;
  uint32_t i;

  printf("[test] CDC-ACM suite (%s, active_mps=%u)...\n",
         hs ? "HS" : "FS", (unsigned int)mps);

  TEST_CHECK(boot_usb_composite(hs, ring_bytes, true).code == OS_OK);
  TEST_CHECK(connect_and_configure(speed));

  /* Verify hardware EPs opened with exact dynamic active_mps */
  TEST_CHECK(g_udc.in[1].open && g_udc.in[1].mps == OS_USB_INT_DEFAULT_MPS);
  TEST_CHECK(g_udc.in[2].open && g_udc.in[2].mps == mps);
  TEST_CHECK(g_udc.out[2].open && g_udc.out[2].mps == mps);
  TEST_CHECK(g_udc.out[2].armed);

  /* Open exclusive session + reject duplicate open */
  TEST_CHECK(os_usb_serial_open(&k_alias_cdc, &ser).code == OS_OK);
  TEST_CHECK(os_usb_serial_open(&k_alias_cdc, &ser2).code == OS_BUSY);

  memset(&ev, 0, sizeof(ev));
  ev.base.on_event = on_ser_event;
  TEST_CHECK(os_usb_serial_set_listener(ser, &ev.base,
                                        OS_USB_SERIAL_EV_ALL).code == OS_OK);

  /* 1. SET_LINE_CODING / GET_LINE_CODING / SET_CONTROL_LINE_STATE / SEND_BREAK */
  {
    const uint8_t set_lc[8] = { 0x21, 0x20, 0, 0, 0, 0, 7, 0 };
    const uint8_t get_lc[8] = { 0xA1, 0x21, 0, 0, 0, 0, 7, 0 };
    const uint8_t set_cls_on[8] = { 0x21, 0x22, 0x03, 0, 0, 0, 0, 0 };
    const uint8_t set_cls_off[8] = { 0x21, 0x22, 0x02, 0, 0, 0, 0, 0 };
    const uint8_t send_brk[8] = { 0x21, 0x23, 0xFF, 0xFF, 0, 0, 0, 0 };

    os_usb_put_le32(&lc_payload[0], UINT32_C(921600));
    lc_payload[4] = 2u; /* 2 stop bits */
    lc_payload[5] = (uint8_t)OS_USB_SERIAL_PARITY_EVEN;
    lc_payload[6] = 8u;

    TEST_CHECK(host_ep0_out_request(&g_udc, set_lc, lc_payload, 7u));
    TEST_CHECK((ev.events & OS_USB_SERIAL_EV_LINE_CODING) != 0u);

    TEST_CHECK(host_ep0_in_request(&g_udc, get_lc, lc_readback,
                                   sizeof(lc_readback), &lc_len));
    TEST_CHECK(lc_len == 7u && memcmp(lc_payload, lc_readback, 7u) == 0);

    /* require_dtr=true: write before DTR=1 must return OS_UNAVAILABLE */
    tx_data[0] = 'A';
    TEST_CHECK(os_usb_serial_write(ser, tx_data, 1u, OS_DEADLINE_MS(200u),
                                   &nwritten).code == OS_UNAVAILABLE);

    /* Set DTR=1, RTS=1 */
    TEST_CHECK(host_ep0_out_request(&g_udc, set_cls_on, NULL, 0u));
    TEST_CHECK((ev.events & OS_USB_SERIAL_EV_LINE_STATE) != 0u);
    TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_OK);
    TEST_CHECK(st.configured && st.dtr && st.rts);
    TEST_CHECK(st.line.baudrate == UINT32_C(921600) &&
               st.line.stop_bits == 2u &&
               st.line.parity == OS_USB_SERIAL_PARITY_EVEN &&
               st.line.data_bits == 8u);

    /* SEND_BREAK silent ACK */
    TEST_CHECK(host_ep0_out_request(&g_udc, send_brk, NULL, 0u));

    /* Drop DTR=0, RTS=1 -> write blocked again */
    TEST_CHECK(host_ep0_out_request(&g_udc, set_cls_off, NULL, 0u));
    TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_OK);
    TEST_CHECK(!st.dtr && st.rts);
    TEST_CHECK(os_usb_serial_write(ser, tx_data, 1u, OS_DEADLINE_MS(200u),
                                   &nwritten).code == OS_UNAVAILABLE);

    /* Re-enable DTR=1 for subsequent TX tests */
    TEST_CHECK(host_ep0_out_request(&g_udc, set_cls_on, NULL, 0u));
  }

  /* 2. RX Ring Full Hardware NAK Backpressure (0 drops + auto re-arm!) */
  {
    /* Packet 1: fills half of 2*mps ring -> stays armed */
    for (i = 0u; i < mps; i++)
      {
        pkt[i] = (uint8_t)(0x10u + (i & 0x3Fu));
      }
    TEST_CHECK(host_inject_out_packet(&g_udc, 2u, pkt, mps));
    TEST_CHECK(g_udc.out[2].armed);
    TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_OK);
    TEST_CHECK(st.rx_buffered == mps && st.rx_backpressure_count == 0u);

    /* Packet 2: fills ring to 2*mps -> free=0 < mps -> MUST PAUSE ARM (NAK)! */
    for (i = 0u; i < mps; i++)
      {
        pkt[i] = (uint8_t)(0x50u + (i & 0x3Fu));
      }
    TEST_CHECK(host_inject_out_packet(&g_udc, 2u, pkt, mps));
    TEST_CHECK(!g_udc.out[2].armed);
    TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_OK);
    TEST_CHECK(st.rx_buffered == 2u * mps && st.rx_backpressure_count == 1u);

    /* Read mps/2 bytes -> free = mps/2 < mps -> still paused! */
    TEST_CHECK(os_usb_serial_read(ser, rx_out, mps / 2u,
                                  OS_DEADLINE_MS(200u), &nread).code == OS_OK);
    TEST_CHECK(nread == mps / 2u);
    TEST_CHECK(!g_udc.out[2].armed);

    /* Read another mps/2 bytes -> free == mps -> MUST AUTO RE-ARM! */
    TEST_CHECK(os_usb_serial_read(ser, rx_out + mps / 2u, mps / 2u,
                                  OS_DEADLINE_MS(200u), &nread).code == OS_OK);
    TEST_CHECK(nread == mps / 2u);
    TEST_CHECK(g_udc.out[2].armed);

    /* Inject Packet 3 now that arm resumed -> zero bytes dropped! */
    for (i = 0u; i < mps; i++)
      {
        pkt[i] = (uint8_t)(0x90u + (i & 0x3Fu));
      }
    TEST_CHECK(host_inject_out_packet(&g_udc, 2u, pkt, mps));
    TEST_CHECK(!g_udc.out[2].armed);

    /* Drain remaining 2*mps bytes and verify all 3*mps bytes */
    TEST_CHECK(os_usb_serial_read(ser, rx_out + mps, mps,
                                  OS_DEADLINE_MS(200u), &nread).code == OS_OK);
    TEST_CHECK(nread == mps && g_udc.out[2].armed);
    TEST_CHECK(os_usb_serial_read(ser, rx_out + 2u * mps, mps,
                                  OS_DEADLINE_MS(200u), &nread).code == OS_OK);
    TEST_CHECK(nread == mps);

    for (i = 0u; i < mps; i++)
      {
        TEST_CHECK(rx_out[i] == (uint8_t)(0x10u + (i & 0x3Fu)));
        TEST_CHECK(rx_out[mps + i] == (uint8_t)(0x50u + (i & 0x3Fu)));
        TEST_CHECK(rx_out[2u * mps + i] == (uint8_t)(0x90u + (i & 0x3Fu)));
      }
  }

  /* 3. Auto-ZLP at exact active_mps (64B FS / 512B HS) and 2*active_mps */
  {
    for (i = 0u; i < 2u * mps; i++)
      {
        tx_data[i] = (uint8_t)(i ^ 0xA5u);
      }

    /* Exact 1*mps -> MUST emit 1 ZLP */
    reset_tx_capture(&g_udc, 2u);
    TEST_CHECK(os_usb_serial_write(ser, tx_data, mps,
                                   OS_DEADLINE_MS(500u), &nwritten).code == OS_OK);
    TEST_CHECK(nwritten == mps);
    TEST_CHECK(g_udc.in[2].total_bytes == mps);
    TEST_CHECK(g_udc.in[2].zlp_count == 1u);
    TEST_CHECK(memcmp(g_udc.in[2].capture, tx_data, mps) == 0);

    /* Exact 2*mps -> MUST emit 1 ZLP */
    reset_tx_capture(&g_udc, 2u);
    TEST_CHECK(os_usb_serial_write(ser, tx_data, 2u * mps,
                                   OS_DEADLINE_MS(500u), &nwritten).code == OS_OK);
    TEST_CHECK(nwritten == 2u * mps);
    TEST_CHECK(g_udc.in[2].total_bytes == 2u * mps);
    TEST_CHECK(g_udc.in[2].zlp_count == 1u);

    /* Non-multiple (mps - 5) -> MUST emit 0 ZLP */
    reset_tx_capture(&g_udc, 2u);
    TEST_CHECK(os_usb_serial_write(ser, tx_data, mps - 5u,
                                   OS_DEADLINE_MS(500u), &nwritten).code == OS_OK);
    TEST_CHECK(nwritten == mps - 5u);
    TEST_CHECK(g_udc.in[2].zlp_count == 0u);
    TEST_CHECK(os_usb_serial_drain(ser, OS_DEADLINE_MS(200u)).code == OS_OK);
  }

  /* 4. Cross-thread abort() -> OS_CANCELLED (handle stays valid!) */
  {
    ser_read_thread_ctx rctx;
    HANDLE th;

    memset(&rctx, 0, sizeof(rctx));
    rctx.ser = ser;
    th = CreateThread(NULL, 0, ser_blocked_read_thread, &rctx, 0, NULL);
    TEST_CHECK(th != NULL);
    while (InterlockedCompareExchange(&rctx.entered, 0, 0) == 0)
      {
        Sleep(1);
      }
    Sleep(15);
    TEST_CHECK(os_usb_serial_abort(ser).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th, 3000) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(rctx.res.code == OS_CANCELLED);
    TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_OK);
  }

  /* 5. Bus Reset wakes blocked read -> OS_DISCONNECTED & clears DTR/RTS */
  {
    ser_read_thread_ctx rctx;
    HANDLE th;

    memset(&rctx, 0, sizeof(rctx));
    rctx.ser = ser;
    th = CreateThread(NULL, 0, ser_blocked_read_thread, &rctx, 0, NULL);
    TEST_CHECK(th != NULL);
    while (InterlockedCompareExchange(&rctx.entered, 0, 0) == 0)
      {
        Sleep(1);
      }
    Sleep(15);
    os_usb_udc_on_reset(g_udc.port, speed);
    TEST_CHECK(WaitForSingleObject(th, 3000) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(rctx.res.code == OS_DISCONNECTED);

    TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_OK);
    TEST_CHECK(!st.configured && !st.dtr && !st.rts);
  }

  TEST_CHECK(os_usb_serial_set_listener(ser, NULL, 0u).code == OS_OK);
  TEST_CHECK(os_usb_serial_close(ser, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_NOT_FOUND);

  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Vendor Bulk Suite (Executed at BOTH FS 64B and HS 512B!)
 * ========================================================================= */

static int run_bulk_suite(bool hs)
{
  const os_usb_speed speed = hs ? OS_USB_SPEED_HIGH : OS_USB_SPEED_FULL;
  const uint32_t mps = hs ? 512u : 64u;
  os_usb_bulk bulk = OS_USB_BULK_INVALID;
  os_usb_bulk bulk2 = OS_USB_BULK_INVALID;
  bulk_ev_capture ev;
  os_usb_bulk_state bst;
  uint8_t pkt[512];
  uint8_t rx_buf[2048];
  uint8_t tx_buf[1024];
  uint32_t out_len = 0u;
  uint32_t out_sent = 0u;
  uint32_t i;

  printf("[test] Vendor Bulk suite (%s, active_mps=%u)...\n",
         hs ? "HS" : "FS", (unsigned int)mps);

  TEST_CHECK(boot_usb_composite(hs, 2u * mps, false).code == OS_OK);
  TEST_CHECK(connect_and_configure(speed));

  TEST_CHECK(g_udc.in[3].open && g_udc.in[3].mps == mps);
  TEST_CHECK(g_udc.out[3].open && g_udc.out[3].mps == mps);
  TEST_CHECK(g_udc.out[3].armed);

  TEST_CHECK(os_usb_bulk_open(&k_alias_bulk, &bulk).code == OS_OK);
  TEST_CHECK(os_usb_bulk_open(&k_alias_bulk, &bulk2).code == OS_BUSY);
  TEST_CHECK(os_usb_bulk_get_state(bulk, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_bulk_get_state(bulk, &bst).code == OS_OK &&
             bst.configured && !bst.rx_packet_ready &&
             bst.active_mps == mps && bst.rx_packet_len == 0u &&
             bst.rx_bytes == 0u && bst.tx_bytes == 0u);

  memset(&ev, 0, sizeof(ev));
  ev.base.on_event = on_bulk_event;
  TEST_CHECK(os_usb_bulk_set_listener(bulk, &ev.base,
                                      OS_USB_BULK_EV_ALL).code == OS_OK);

  /* 1. Pre-received packet BEFORE recv_packet() triggers EV_RX_READY */
  {
    uint32_t short_len = mps - 7u;
    for (i = 0u; i < short_len; i++)
      {
        pkt[i] = (uint8_t)(0x33u + i);
      }
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, short_len));
    TEST_CHECK((ev.events & OS_USB_BULK_EV_RX_READY) != 0u);
    TEST_CHECK(os_usb_bulk_get_state(bulk, &bst).code == OS_OK &&
               bst.configured && bst.rx_packet_ready &&
               bst.rx_packet_len == short_len && bst.active_mps == mps);

    TEST_CHECK(os_usb_bulk_recv_packet(bulk, rx_buf, sizeof(rx_buf),
                                       OS_DEADLINE_MS(500u), &out_len).code == OS_OK);
    TEST_CHECK(out_len == short_len);
    TEST_CHECK(memcmp(rx_buf, pkt, short_len) == 0);
    TEST_CHECK(g_udc.out[3].armed);
  }

  /* 2. Multi-packet transfer terminated by short packet (2*mps + 13) */
  {
    bulk_recv_thread_ctx rctx;
    HANDLE th;

    memset(&rctx, 0, sizeof(rctx));
    rctx.bulk = bulk;
    rctx.buf = rx_buf;
    rctx.cap = sizeof(rx_buf);
    th = CreateThread(NULL, 0, bulk_recv_thread, &rctx, 0, NULL);
    TEST_CHECK(th != NULL);
    while (InterlockedCompareExchange(&rctx.entered, 0, 0) == 0)
      {
        Sleep(1);
      }

    memset(pkt, 0xA1, mps);
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, mps));

    memset(pkt, 0xB2, mps);
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, mps));

    memset(pkt, 0xC3, 13u);
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, 13u));

    TEST_CHECK(WaitForSingleObject(th, 3000) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(rctx.res.code == OS_OK && rctx.out_len == 2u * mps + 13u);
    TEST_CHECK(rx_buf[0] == 0xA1u && rx_buf[mps - 1u] == 0xA1u);
    TEST_CHECK(rx_buf[mps] == 0xB2u && rx_buf[2u * mps - 1u] == 0xB2u);
    TEST_CHECK(rx_buf[2u * mps] == 0xC3u && rx_buf[2u * mps + 12u] == 0xC3u);
  }

  /* 3. Exact active_mps transfer terminated by ZLP */
  {
    bulk_recv_thread_ctx rctx;
    HANDLE th;

    memset(&rctx, 0, sizeof(rctx));
    rctx.bulk = bulk;
    rctx.buf = rx_buf;
    rctx.cap = sizeof(rx_buf);
    th = CreateThread(NULL, 0, bulk_recv_thread, &rctx, 0, NULL);
    TEST_CHECK(th != NULL);
    while (InterlockedCompareExchange(&rctx.entered, 0, 0) == 0)
      {
        Sleep(1);
      }

    memset(pkt, 0x5Au, mps);
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, mps));

    /* Terminating ZLP */
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, NULL, 0u));

    TEST_CHECK(WaitForSingleObject(th, 3000) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(rctx.res.code == OS_OK && rctx.out_len == mps);
    TEST_CHECK(rx_buf[0] == 0x5Au && rx_buf[mps - 1u] == 0x5Au);
  }

  /* 4. Overflow > cap -> OS_NO_MEMORY + tail drain + next packet frame sync! */
  {
    bulk_recv_thread_ctx rctx;
    HANDLE th;

    memset(&rctx, 0, sizeof(rctx));
    rctx.bulk = bulk;
    rctx.buf = rx_buf;
    rctx.cap = mps + 10u; /* smaller than 2*mps + 20 */
    th = CreateThread(NULL, 0, bulk_recv_thread, &rctx, 0, NULL);
    TEST_CHECK(th != NULL);
    while (InterlockedCompareExchange(&rctx.entered, 0, 0) == 0)
      {
        Sleep(1);
      }

    memset(pkt, 0xE1, mps);
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, mps));

    memset(pkt, 0xE2, mps);
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, mps));

    /* Short tail packet terminating the oversized message */
    memset(pkt, 0xE3, 20u);
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, 20u));

    TEST_CHECK(WaitForSingleObject(th, 3000) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(rctx.res.code == OS_NO_MEMORY);

    /* Next fresh message must arrive in exact frame sync! */
    for (i = 0u; i < 17u; i++)
      {
        pkt[i] = (uint8_t)(0x70u + i);
      }
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, 17u));
    TEST_CHECK(os_usb_bulk_recv_packet(bulk, rx_buf, sizeof(rx_buf),
                                       OS_DEADLINE_MS(500u), &out_len).code == OS_OK);
    TEST_CHECK(out_len == 17u && memcmp(rx_buf, pkt, 17u) == 0);
  }

  /* 5. TX AUTO_ZLP at 64B (FS) and 512B (HS) */
  {
    for (i = 0u; i < mps + 11u; i++)
      {
        tx_buf[i] = (uint8_t)(i * 3u + 1u);
      }

    /* Exact active_mps + AUTO_ZLP -> 1 ZLP */
    reset_tx_capture(&g_udc, 3u);
    TEST_CHECK(os_usb_bulk_send_packet(bulk, tx_buf, mps,
                                       OS_USB_BULK_TX_AUTO_ZLP,
                                       OS_DEADLINE_MS(500u), &out_sent).code == OS_OK);
    TEST_CHECK(out_sent == mps && g_udc.in[3].zlp_count == 1u);
    TEST_CHECK(memcmp(g_udc.in[3].capture, tx_buf, mps) == 0);

    /* Exact active_mps + TX_NONE -> 0 ZLP */
    reset_tx_capture(&g_udc, 3u);
    TEST_CHECK(os_usb_bulk_send_packet(bulk, tx_buf, mps,
                                       OS_USB_BULK_TX_NONE,
                                       OS_DEADLINE_MS(500u), &out_sent).code == OS_OK);
    TEST_CHECK(out_sent == mps && g_udc.in[3].zlp_count == 0u);

    /* Non-multiple (mps + 11) + AUTO_ZLP -> 0 ZLP */
    reset_tx_capture(&g_udc, 3u);
    TEST_CHECK(os_usb_bulk_send_packet(bulk, tx_buf, mps + 11u,
                                       OS_USB_BULK_TX_AUTO_ZLP,
                                       OS_DEADLINE_MS(500u), &out_sent).code == OS_OK);
    TEST_CHECK(out_sent == mps + 11u && g_udc.in[3].zlp_count == 0u);

    TEST_CHECK(os_usb_bulk_get_state(bulk, &bst).code == OS_OK &&
               bst.configured && bst.active_mps == mps &&
               bst.rx_bytes > 0u && bst.tx_bytes == (3u * mps + 11u));
  }

  /* 6. Concurrent recv_packet + abort() -> OS_CANCELLED & Bus Reset -> OS_DISCONNECTED */
  {
    bulk_recv_thread_ctx rctx;
    HANDLE th;

    memset(&rctx, 0, sizeof(rctx));
    rctx.bulk = bulk;
    rctx.buf = rx_buf;
    rctx.cap = sizeof(rx_buf);
    th = CreateThread(NULL, 0, bulk_recv_thread, &rctx, 0, NULL);
    TEST_CHECK(th != NULL);
    while (InterlockedCompareExchange(&rctx.entered, 0, 0) == 0)
      {
        Sleep(1);
      }
    Sleep(15);
    TEST_CHECK(os_usb_bulk_abort(bulk).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th, 3000) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(rctx.res.code == OS_CANCELLED);

    /* Now test Bus Reset waking blocked recv_packet with OS_DISCONNECTED */
    memset(&rctx, 0, sizeof(rctx));
    rctx.bulk = bulk;
    rctx.buf = rx_buf;
    rctx.cap = sizeof(rx_buf);
    th = CreateThread(NULL, 0, bulk_recv_thread, &rctx, 0, NULL);
    TEST_CHECK(th != NULL);
    while (InterlockedCompareExchange(&rctx.entered, 0, 0) == 0)
      {
        Sleep(1);
      }
    Sleep(15);
    os_usb_udc_on_reset(g_udc.port, speed);
    TEST_CHECK(WaitForSingleObject(th, 3000) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(rctx.res.code == OS_DISCONNECTED);

    TEST_CHECK(os_usb_bulk_get_state(bulk, &bst).code == OS_OK && !bst.configured);
  }

  TEST_CHECK(os_usb_bulk_set_listener(bulk, NULL, 0u).code == OS_OK);
  TEST_CHECK(os_usb_bulk_close(bulk, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_bulk_get_state(bulk, &bst).code == OS_NOT_FOUND);

  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Reverse-Order Family Reset Test (bulk -> serial -> dev, zero leaks)
 * ========================================================================= */

static int run_reverse_reset_stress(void)
{
  uint32_t iter;

  printf("[test] Reverse-order family_reset (bulk -> serial -> dev)...\n");
  for (iter = 0u; iter < 3u; iter++)
    {
      os_usb_serial ser = OS_USB_SERIAL_INVALID;
      os_usb_bulk bulk = OS_USB_BULK_INVALID;

      TEST_CHECK(boot_usb_composite((iter & 1u) != 0u, 1024u, false).code == OS_OK);
      TEST_CHECK(connect_and_configure((iter & 1u) != 0u
                                         ? OS_USB_SPEED_HIGH
                                         : OS_USB_SPEED_FULL));
      TEST_CHECK(os_usb_serial_open(&k_alias_cdc, &ser).code == OS_OK);
      TEST_CHECK(os_usb_bulk_open(&k_alias_bulk, &bulk).code == OS_OK);

      /* Reset while sessions are still open: boot.c tears down bulk -> serial -> dev */
      os_platform_reset();

      /* Stale handles must be rejected after reset */
      {
        os_usb_serial_state st;
        os_usb_bulk_state bst;
        TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_NOT_FOUND);
        TEST_CHECK(os_usb_bulk_get_state(bulk, &bst).code == OS_NOT_FOUND);
      }
    }

  return 0;
}

/* =========================================================================
 * open_device() Contract Tests for usb_serial & usb_bulk
 * ========================================================================= */

static int run_open_device_tests(void)
{
  const os_device_desc *ser_dev = NULL;
  const os_device_desc *bulk_dev = NULL;
  os_device_desc bad_dev;
  os_usb_serial ser = OS_USB_SERIAL_INVALID;
  os_usb_serial ser2 = OS_USB_SERIAL_INVALID;
  os_usb_bulk bulk = OS_USB_BULK_INVALID;
  os_usb_bulk bulk2 = OS_USB_BULK_INVALID;
  uint32_t i;

  printf("[test] usb_serial / usb_bulk open_device() contracts...\n");
  TEST_CHECK(boot_usb_composite(false, 128u, false).code == OS_OK);

  for (i = 0u; i < 3u; i++)
    {
      if (g_devs[i].family == OS_FAMILY_USB_SERIAL)
        {
          ser_dev = &g_devs[i];
        }
      else if (g_devs[i].family == OS_FAMILY_USB_BULK)
        {
          bulk_dev = &g_devs[i];
        }
    }
  TEST_CHECK(ser_dev != NULL && bulk_dev != NULL);

  /* usb_serial open_device negatives */
  TEST_CHECK(os_usb_serial_open_device(NULL, &ser).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_serial_open_device(ser_dev, NULL).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_serial_open_device(bulk_dev, &ser).code ==
             OS_TYPE_MISMATCH);
  memset(&bad_dev, 0, sizeof(bad_dev));
  bad_dev.family = OS_FAMILY_USB_SERIAL;
  bad_dev.state = OS_DEVICE_STATE_FAILED;
  TEST_CHECK(os_usb_serial_open_device(&bad_dev, &ser).code == OS_UNAVAILABLE);
  g_host_in_isr = true;
  TEST_CHECK(os_usb_serial_open_device(ser_dev, &ser).code ==
             OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  TEST_CHECK(os_usb_serial_open_device(ser_dev, &ser).code == OS_OK);
  TEST_CHECK(os_usb_serial_open_device(ser_dev, &ser2).code == OS_BUSY);
  TEST_CHECK(os_usb_serial_close(ser, OS_DEADLINE_MS(500u)).code == OS_OK);

  /* usb_bulk open_device negatives */
  TEST_CHECK(os_usb_bulk_open_device(NULL, &bulk).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_bulk_open_device(bulk_dev, NULL).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_bulk_open_device(ser_dev, &bulk).code == OS_TYPE_MISMATCH);
  bad_dev.family = OS_FAMILY_USB_BULK;
  bad_dev.state = OS_DEVICE_STATE_FAILED;
  TEST_CHECK(os_usb_bulk_open_device(&bad_dev, &bulk).code == OS_UNAVAILABLE);
  g_host_in_isr = true;
  TEST_CHECK(os_usb_bulk_open_device(bulk_dev, &bulk).code ==
             OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  TEST_CHECK(os_usb_bulk_open_device(bulk_dev, &bulk).code == OS_OK);
  TEST_CHECK(os_usb_bulk_open_device(bulk_dev, &bulk2).code == OS_BUSY);
  TEST_CHECK(os_usb_bulk_close(bulk, OS_DEADLINE_MS(500u)).code == OS_OK);

  os_platform_reset();
  return 0;
}

/* =========================================================================
 * get_info() & Pattern A os_typed_session Timed Close Rollback/Quiesce Tests
 * ========================================================================= */

typedef struct ser_block_cb_ctx
{
  os_usb_serial_listener base;
  HANDLE                 entered_ev;
  HANDLE                 release_ev;
  volatile LONG          calls;
} ser_block_cb_ctx;

static void ser_blocking_cb(os_usb_serial_listener *self, uint32_t events)
{
  ser_block_cb_ctx *ctx = OS_CONTAINER_OF(self, ser_block_cb_ctx, base);
  (void)events;
  InterlockedIncrement(&ctx->calls);
  SetEvent(ctx->entered_ev);
  (void)WaitForSingleObject(ctx->release_ev, 5000u);
}

static DWORD WINAPI fire_ser_dtr_thread(LPVOID arg)
{
  const uint8_t set_cls_on[8] = { 0x21u, 0x22u, 0x03u, 0u, 0u, 0u, 0u, 0u };
  (void)arg;
  (void)host_ep0_out_request(&g_udc, set_cls_on, NULL, 0u);
  return 0u;
}

typedef struct bulk_block_cb_ctx
{
  os_usb_bulk_listener base;
  HANDLE               entered_ev;
  HANDLE               release_ev;
  volatile LONG        calls;
} bulk_block_cb_ctx;

static void bulk_blocking_cb(os_usb_bulk_listener *self, uint32_t events)
{
  bulk_block_cb_ctx *ctx = OS_CONTAINER_OF(self, bulk_block_cb_ctx, base);
  (void)events;
  InterlockedIncrement(&ctx->calls);
  SetEvent(ctx->entered_ev);
  (void)WaitForSingleObject(ctx->release_ev, 5000u);
}

static DWORD WINAPI fire_bulk_rx_thread(LPVOID arg)
{
  static const uint8_t k_msg[4] = { 0xDEu, 0xADu, 0xBEu, 0xEFu };
  (void)arg;
  (void)host_inject_out_packet(&g_udc, 3u, k_msg, sizeof(k_msg));
  return 0u;
}

static DWORD WINAPI sb_delayed_set_ev_thread(LPVOID arg)
{
  HANDLE ev = (HANDLE)arg;
  Sleep(25u);
  SetEvent(ev);
  return 0u;
}

static int run_get_info_and_session_close_tests(void)
{
  os_usb_serial ser = OS_USB_SERIAL_INVALID;
  os_usb_serial ser2 = OS_USB_SERIAL_INVALID;
  os_usb_bulk bulk = OS_USB_BULK_INVALID;
  os_usb_bulk bulk2 = OS_USB_BULK_INVALID;
  os_usb_serial_info sinfo;
  os_usb_serial_state sst;
  os_usb_bulk_info binfo;
  os_usb_bulk_state bst;
  ser_block_cb_ctx sctx;
  bulk_block_cb_ctx bctx;
  HANDLE ev_th;
  HANDLE rel_th;

  printf("[test] usb_serial / usb_bulk get_info() & session close quiesce...\n");
  TEST_CHECK(boot_usb_composite(true, 1024u, true).code == OS_OK);
  TEST_CHECK(connect_and_configure(OS_USB_SPEED_HIGH));

  TEST_CHECK(os_usb_serial_open(&k_alias_cdc, &ser).code == OS_OK);
  TEST_CHECK(os_usb_bulk_open(&k_alias_bulk, &bulk).code == OS_OK);

  /* 1. usb_serial get_info valid + negative + ISR-safe checks */
  TEST_CHECK(os_usb_serial_get_info(ser, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_serial_get_info(OS_USB_SERIAL_INVALID, &sinfo).code ==
             OS_NOT_FOUND);
  memset(&sinfo, 0, sizeof(sinfo));
  TEST_CHECK(os_usb_serial_get_info(ser, &sinfo).code == OS_OK);
  TEST_CHECK(sinfo.rx_ring_bytes == 1024u &&
             sinfo.tx_buf_bytes == sizeof(g_ser_tx_buf) &&
             sinfo.max_packet_size == 512u &&
             sinfo.interface_number == 0u &&
             sinfo.in_ep == 0x82u && sinfo.out_ep == 0x02u &&
             sinfo.int_ep == 0x81u && sinfo.require_dtr);
  g_host_in_isr = true;
  TEST_CHECK(os_usb_serial_get_info(ser, &sinfo).code == OS_OK);
  g_host_in_isr = false;

  /* 2. usb_bulk get_info valid + negative + ISR-safe checks */
  TEST_CHECK(os_usb_bulk_get_info(bulk, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_bulk_get_info(OS_USB_BULK_INVALID, &binfo).code ==
             OS_NOT_FOUND);
  memset(&binfo, 0, sizeof(binfo));
  TEST_CHECK(os_usb_bulk_get_info(bulk, &binfo).code == OS_OK);
  TEST_CHECK(binfo.rx_buf_bytes == sizeof(g_bulk_rx_buf) &&
             binfo.tx_buf_bytes == sizeof(g_bulk_tx_buf) &&
             binfo.max_packet_size == 512u &&
             binfo.interface_number == 2u &&
             binfo.in_ep == 0x83u && binfo.out_ep == 0x03u);
  g_host_in_isr = true;
  TEST_CHECK(os_usb_bulk_get_info(bulk, &binfo).code == OS_OK);
  g_host_in_isr = false;

  /* 3. usb_serial Pattern A timed close timeout/rollback & callback quiesce */
  memset(&sctx, 0, sizeof(sctx));
  sctx.base.on_event = ser_blocking_cb;
  sctx.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  sctx.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(sctx.entered_ev != NULL && sctx.release_ev != NULL);
  TEST_CHECK(os_usb_serial_set_listener(ser, &sctx.base,
                                        OS_USB_SERIAL_EV_LINE_STATE).code ==
             OS_OK);

  ev_th = CreateThread(NULL, 0, fire_ser_dtr_thread, NULL, 0, NULL);
  TEST_CHECK(ev_th != NULL);
  TEST_CHECK(WaitForSingleObject(sctx.entered_ev, 2000u) == WAIT_OBJECT_0);

  TEST_CHECK(os_usb_serial_close(ser, OS_DEADLINE_IMMEDIATE).code ==
             OS_TIMEOUT);
  TEST_CHECK(os_usb_serial_close(ser, OS_DEADLINE_MS(25u)).code == OS_TIMEOUT);
  /* Closing rolled back -> handle remains usable */
  TEST_CHECK(os_usb_serial_get_state(ser, &sst).code == OS_OK);

  rel_th = CreateThread(NULL, 0, sb_delayed_set_ev_thread,
                        sctx.release_ev, 0, NULL);
  TEST_CHECK(rel_th != NULL);
  TEST_CHECK(os_usb_serial_close(ser, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(ev_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(rel_th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(ev_th);
  CloseHandle(rel_th);
  CloseHandle(sctx.entered_ev);
  CloseHandle(sctx.release_ev);

  TEST_CHECK(os_usb_serial_get_info(ser, &sinfo).code == OS_NOT_FOUND);
  TEST_CHECK(os_usb_serial_open(&k_alias_cdc, &ser2).code == OS_OK);
  TEST_CHECK(ser2.v != ser.v);
  TEST_CHECK(os_usb_serial_close(ser2, OS_DEADLINE_MS(500u)).code == OS_OK);

  /* 4. usb_bulk Pattern A timed close timeout/rollback & callback quiesce */
  memset(&bctx, 0, sizeof(bctx));
  bctx.base.on_event = bulk_blocking_cb;
  bctx.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  bctx.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(bctx.entered_ev != NULL && bctx.release_ev != NULL);
  TEST_CHECK(os_usb_bulk_set_listener(bulk, &bctx.base,
                                      OS_USB_BULK_EV_RX_READY).code == OS_OK);
  TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));

  ev_th = CreateThread(NULL, 0, fire_bulk_rx_thread, NULL, 0, NULL);
  TEST_CHECK(ev_th != NULL);
  TEST_CHECK(WaitForSingleObject(bctx.entered_ev, 2000u) == WAIT_OBJECT_0);

  TEST_CHECK(os_usb_bulk_close(bulk, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);
  TEST_CHECK(os_usb_bulk_close(bulk, OS_DEADLINE_MS(25u)).code == OS_TIMEOUT);
  TEST_CHECK(os_usb_bulk_get_state(bulk, &bst).code == OS_OK);

  rel_th = CreateThread(NULL, 0, sb_delayed_set_ev_thread,
                        bctx.release_ev, 0, NULL);
  TEST_CHECK(rel_th != NULL);
  TEST_CHECK(os_usb_bulk_close(bulk, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(ev_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(rel_th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(ev_th);
  CloseHandle(rel_th);
  CloseHandle(bctx.entered_ev);
  CloseHandle(bctx.release_ev);

  TEST_CHECK(os_usb_bulk_get_info(bulk, &binfo).code == OS_NOT_FOUND);
  TEST_CHECK(os_usb_bulk_open(&k_alias_bulk, &bulk2).code == OS_OK);
  TEST_CHECK(bulk2.v != bulk.v);
  TEST_CHECK(os_usb_bulk_close(bulk2, OS_DEADLINE_MS(500u)).code == OS_OK);

  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Wave 5B Regression Tests: [T-W5-USBS-1/2], [T-W5-USBB-1/2]
 * Disconnect-First reset ordering, shared usb_stream_tx_wait concurrency,
 * zero token leak, overflow-drain edges, and worker TLS fault injection.
 * ========================================================================= */

typedef struct w5_ser_cb_ctx
{
  os_usb_serial_listener base;
  HANDLE                 entered_ev;
  HANDLE                 release_ev;
  volatile LONG          cb_done;
  uint32_t               events;
} w5_ser_cb_ctx;

static void w5_ser_blocking_cb(os_usb_serial_listener *self, uint32_t events)
{
  w5_ser_cb_ctx *ctx = OS_CONTAINER_OF(self, w5_ser_cb_ctx, base);
  ctx->events |= events;
  SetEvent(ctx->entered_ev);
  (void)WaitForSingleObject(ctx->release_ev, 5000u);
  InterlockedExchange(&ctx->cb_done, 1);
}

typedef struct w5_bulk_cb_ctx
{
  os_usb_bulk_listener base;
  HANDLE               entered_ev;
  HANDLE               release_ev;
  volatile LONG        cb_done;
  uint32_t             events;
} w5_bulk_cb_ctx;

static void w5_bulk_blocking_cb(os_usb_bulk_listener *self, uint32_t events)
{
  w5_bulk_cb_ctx *ctx = OS_CONTAINER_OF(self, w5_bulk_cb_ctx, base);
  ctx->events |= events;
  SetEvent(ctx->entered_ev);
  (void)WaitForSingleObject(ctx->release_ev, 5000u);
  InterlockedExchange(&ctx->cb_done, 1);
}

typedef struct w5_reset_fault_ctx
{
  bool     is_bulk;
  bool     inject_ecanceled;
  uint32_t worker_hits;
} w5_reset_fault_ctx;

static DWORD WINAPI w5_reset_worker(LPVOID arg)
{
  w5_reset_fault_ctx *ctx = (w5_reset_fault_ctx *)arg;

  host_fault_inject_reset();
  if (ctx->inject_ecanceled)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, 4u);
    }

  if (ctx->is_bulk)
    {
      os_usb_bulk_family_reset();
    }
  else
    {
      os_usb_serial_family_reset();
    }

  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return 0u;
}

static DWORD WINAPI w5_fire_ser_rx_thread(LPVOID arg)
{
  static const uint8_t k_rx[4] = { 'W', '5', 'S', '1' };
  (void)arg;
  (void)host_inject_out_packet(&g_udc, 2u, k_rx, sizeof(k_rx));
  return 0u;
}

static DWORD WINAPI w5_fire_set_cfg1_thread(LPVOID arg)
{
  static const uint8_t k_set_addr1[8] = { 0x00, 0x05, 1, 0, 0, 0, 0, 0 };
  static const uint8_t k_set_cfg1[8] = { 0x00, 0x09, 1, 0, 0, 0, 0, 0 };
  (void)arg;
  (void)host_ep0_out_request(&g_udc, k_set_addr1, NULL, 0u);
  (void)host_ep0_out_request(&g_udc, k_set_cfg1, NULL, 0u);
  return 0u;
}

typedef struct w5_ser_tx_worker_ctx
{
  os_usb_serial ser;
  uint8_t       buf[192];
  uint32_t      len;
  os_deadline   deadline;
  bool          inject_enomem;
  uint32_t      out_written;
  uint32_t      worker_hits;
  os_result     res;
  HANDLE        start_ev;
} w5_ser_tx_worker_ctx;

static DWORD WINAPI w5_ser_tx_worker(LPVOID arg)
{
  w5_ser_tx_worker_ctx *ctx = (w5_ser_tx_worker_ctx *)arg;

  if (ctx->start_ev != NULL)
    {
      (void)WaitForSingleObject(ctx->start_ev, 3000u);
    }

  host_fault_inject_reset();
  if (ctx->inject_enomem)
    {
      host_fault_inject_sem_init_err(-ENOMEM, 1u);
    }

  ctx->res = os_usb_serial_write(ctx->ser, ctx->buf, ctx->len,
                                 ctx->deadline, &ctx->out_written);
  ctx->worker_hits = host_fault_inject_sem_init_hits();
  host_fault_inject_reset();
  return 0u;
}

typedef struct w5_bulk_tx_worker_ctx
{
  os_usb_bulk bulk;
  uint8_t     buf[192];
  uint32_t    len;
  uint32_t    flags;
  os_deadline deadline;
  bool        inject_enomem;
  uint32_t    out_sent;
  uint32_t    worker_hits;
  os_result   res;
  HANDLE      start_ev;
} w5_bulk_tx_worker_ctx;

static DWORD WINAPI w5_bulk_tx_worker(LPVOID arg)
{
  w5_bulk_tx_worker_ctx *ctx = (w5_bulk_tx_worker_ctx *)arg;

  if (ctx->start_ev != NULL)
    {
      (void)WaitForSingleObject(ctx->start_ev, 3000u);
    }

  host_fault_inject_reset();
  if (ctx->inject_enomem)
    {
      host_fault_inject_sem_init_err(-ENOMEM, 1u);
    }

  ctx->res = os_usb_bulk_send_packet(ctx->bulk, ctx->buf, ctx->len,
                                     ctx->flags, ctx->deadline,
                                     &ctx->out_sent);
  ctx->worker_hits = host_fault_inject_sem_init_hits();
  host_fault_inject_reset();
  return 0u;
}

typedef struct w5_bulk_rx_worker_ctx
{
  os_usb_bulk bulk;
  uint8_t     buf[128];
  uint32_t    cap;
  os_deadline deadline;
  bool        inject_enomem;
  uint32_t    out_len;
  uint32_t    worker_hits;
  os_result   res;
  volatile LONG entered;
} w5_bulk_rx_worker_ctx;

static DWORD WINAPI w5_bulk_rx_worker(LPVOID arg)
{
  w5_bulk_rx_worker_ctx *ctx = (w5_bulk_rx_worker_ctx *)arg;

  host_fault_inject_reset();
  if (ctx->inject_enomem)
    {
      host_fault_inject_sem_init_err(-ENOMEM, 1u);
    }

  InterlockedExchange(&ctx->entered, 1);
  ctx->res = os_usb_bulk_recv_packet(ctx->bulk, ctx->buf, ctx->cap,
                                     ctx->deadline, &ctx->out_len);
  ctx->worker_hits = host_fault_inject_sem_init_hits();
  host_fault_inject_reset();
  return 0u;
}

static bool w5_wait_in_armed(uint8_t ep_num, uint32_t timeout_ms)
{
  uint32_t waited = 0u;
  while (waited < timeout_ms)
    {
      bool armed;
      irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
      armed = g_udc.in[ep_num].armed;
      spin_unlock_irqrestore(&g_udc.lock, flags);
      if (armed)
        {
          return true;
        }
      Sleep(1u);
      waited++;
    }
  return false;
}

static void w5_set_auto_tx(bool enable)
{
  irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
  g_udc.auto_complete_data_in = enable;
  spin_unlock_irqrestore(&g_udc.lock, flags);
}

static DWORD WINAPI w5_ser_close_worker(LPVOID arg)
{
  os_usb_serial *ser = (os_usb_serial *)arg;
  (void)os_usb_serial_close(*ser, OS_DEADLINE_MS(2000u));
  return 0u;
}

static DWORD WINAPI w5_bulk_close_worker(LPVOID arg)
{
  os_usb_bulk *bulk = (os_usb_bulk *)arg;
  (void)os_usb_bulk_close(*bulk, OS_DEADLINE_MS(2000u));
  return 0u;
}

/* [T-W5-USBS-1] Disconnect-First family_reset drains active EP OUT, set_config
 * (holding real usb_dev bus_ref), and stalled EP IN under TLS -ECANCELED.
 */
static int run_serial_disconnect_first_reset_test(void)
{
  os_usb_serial ser = OS_USB_SERIAL_INVALID;
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_dev_info uinfo;
  w5_ser_cb_ctx *cb;
  w5_reset_fault_ctx rctx;
  HANDLE ev_th;
  HANDLE rst_th;
  HANDLE rel_th;

  printf("[test] [T-W5-USBS-1] usb_serial v3 disconnect-first family_reset...\n");

  /* 1a. Active EP OUT RX callback holding real usb_dev bus_ref + TLS -ECANCELED */
  TEST_CHECK(boot_usb_composite(false, 256u, false).code == OS_OK);
  TEST_CHECK(connect_and_configure(OS_USB_SPEED_FULL));
  TEST_CHECK(os_usb_serial_open(&k_alias_cdc, &ser).code == OS_OK);

  cb = (w5_ser_cb_ctx *)calloc(1u, sizeof(*cb));
  TEST_CHECK(cb != NULL);
  cb->base.on_event = w5_ser_blocking_cb;
  cb->entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  cb->release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(cb->entered_ev != NULL && cb->release_ev != NULL);
  TEST_CHECK(os_usb_serial_set_listener(ser, &cb->base,
                                        OS_USB_SERIAL_EV_RX_READY).code ==
             OS_OK);
  TEST_CHECK(host_wait_out_armed(&g_udc, 2u, 500u));

  ev_th = CreateThread(NULL, 0, w5_fire_ser_rx_thread, NULL, 0, NULL);
  TEST_CHECK(ev_th != NULL);
  TEST_CHECK(WaitForSingleObject(cb->entered_ev, 2000u) == WAIT_OBJECT_0);

  memset(&rctx, 0, sizeof(rctx));
  rctx.is_bulk = false;
  rctx.inject_ecanceled = true;
  rst_th = CreateThread(NULL, 0, w5_reset_worker, &rctx, 0, NULL);
  TEST_CHECK(rst_th != NULL);

  rel_th = CreateThread(NULL, 0, sb_delayed_set_ev_thread, cb->release_ev, 0,
                        NULL);
  TEST_CHECK(rel_th != NULL);

  TEST_CHECK(WaitForSingleObject(rst_th, 3000u) == WAIT_OBJECT_0);
  TEST_CHECK(InterlockedCompareExchange(&cb->cb_done, 0, 0) == 1);
  TEST_CHECK(rctx.worker_hits > 0u);
  TEST_CHECK(!g_udc.started);
  TEST_CHECK(!g_udc.in[2].open && !g_udc.out[2].open);
  TEST_CHECK(!os_typed_dev_is_ready_acq(
    &((const os_typed_dev_sync *)(uintptr_t)g_ser_inst[0].port.sync_storage)->slot_state));

  CloseHandle(cb->entered_ev);
  CloseHandle(cb->release_ev);
  free(cb);

  TEST_CHECK(WaitForSingleObject(ev_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(rel_th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(rst_th);
  CloseHandle(ev_th);
  CloseHandle(rel_th);

  TEST_CHECK(os_usb_dev_open(&k_alias_usb, &udev).code == OS_OK);
  memset(&uinfo, 0, sizeof(uinfo));
  TEST_CHECK(os_usb_dev_get_info(udev, &uinfo).code == OS_OK);
  TEST_CHECK(uinfo.num_functions == 1u);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();

  /* 1b. Active set_config(1) callback holding real usb_dev bus_ref */
  TEST_CHECK(boot_usb_composite(false, 256u, false).code == OS_OK);
  TEST_CHECK(os_usb_dev_open(&k_alias_usb, &udev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(udev).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_FULL);
  TEST_CHECK(os_usb_serial_open(&k_alias_cdc, &ser).code == OS_OK);

  cb = (w5_ser_cb_ctx *)calloc(1u, sizeof(*cb));
  TEST_CHECK(cb != NULL);
  cb->base.on_event = w5_ser_blocking_cb;
  cb->entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  cb->release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(cb->entered_ev != NULL && cb->release_ev != NULL);
  TEST_CHECK(os_usb_serial_set_listener(ser, &cb->base,
                                        OS_USB_SERIAL_EV_CONNECTED).code ==
             OS_OK);

  ev_th = CreateThread(NULL, 0, w5_fire_set_cfg1_thread, NULL, 0, NULL);
  TEST_CHECK(ev_th != NULL);
  TEST_CHECK(WaitForSingleObject(cb->entered_ev, 2000u) == WAIT_OBJECT_0);

  memset(&rctx, 0, sizeof(rctx));
  rctx.inject_ecanceled = true;
  rst_th = CreateThread(NULL, 0, w5_reset_worker, &rctx, 0, NULL);
  TEST_CHECK(rst_th != NULL);
  rel_th = CreateThread(NULL, 0, sb_delayed_set_ev_thread, cb->release_ev, 0,
                        NULL);
  TEST_CHECK(rel_th != NULL);

  TEST_CHECK(WaitForSingleObject(rst_th, 3000u) == WAIT_OBJECT_0);
  TEST_CHECK(InterlockedCompareExchange(&cb->cb_done, 0, 0) == 1);
  TEST_CHECK(rctx.worker_hits > 0u);
  TEST_CHECK(!g_udc.started && !os_typed_dev_is_ready_acq(
    &((const os_typed_dev_sync *)(uintptr_t)g_ser_inst[0].port.sync_storage)->slot_state));

  CloseHandle(cb->entered_ev);
  CloseHandle(cb->release_ev);
  free(cb);
  TEST_CHECK(WaitForSingleObject(ev_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(rel_th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(rst_th);
  CloseHandle(ev_th);
  CloseHandle(rel_th);
  os_platform_reset();

  /* 1c. Stalled EP IN writer interrupted by Disconnect-First family_reset */
  {
    w5_ser_tx_worker_ctx wctx;
    HANDLE wth;

    TEST_CHECK(boot_usb_composite(false, 256u, false).code == OS_OK);
    TEST_CHECK(connect_and_configure(OS_USB_SPEED_FULL));
    TEST_CHECK(os_usb_serial_open(&k_alias_cdc, &ser).code == OS_OK);
    w5_set_auto_tx(false);

    memset(&wctx, 0, sizeof(wctx));
    wctx.ser = ser;
    wctx.len = 32u;
    memset(wctx.buf, 0x55, wctx.len);
    wctx.deadline = OS_DEADLINE_MS(3000u);
    wth = CreateThread(NULL, 0, w5_ser_tx_worker, &wctx, 0, NULL);
    TEST_CHECK(wth != NULL);
    TEST_CHECK(w5_wait_in_armed(2u, 1000u));

    os_usb_serial_family_reset();
    TEST_CHECK(WaitForSingleObject(wth, 3000u) == WAIT_OBJECT_0);
    CloseHandle(wth);
    TEST_CHECK(wctx.res.code == OS_CANCELLED ||
               wctx.res.code == OS_DISCONNECTED);
    TEST_CHECK(!g_udc.started && !g_udc.in[2].open);
    TEST_CHECK(!os_typed_dev_is_ready_acq(
      &((const os_typed_dev_sync *)(uintptr_t)g_ser_inst[0].port.sync_storage)->slot_state));
    os_platform_reset();
  }

  return 0;
}

/* [T-W5-USBS-2] Concurrent TX gate (zero interleaving, zero token leak),
 * exact timeout/cancel, worker TLS -ENOMEM (worker_hits > 0), re-probe &
 * mask==0 teardown drain.
 */
static int run_serial_tx_gate_and_fault_tests(void)
{
  os_usb_serial ser = OS_USB_SERIAL_INVALID;
  os_usb_serial_state st;
  w5_ser_tx_worker_ctx writers[4];
  HANDLE ths[4];
  HANDLE start_ev;
  uint32_t seen_mask = 0u;
  uint32_t i;
  uint32_t j;
  uint32_t sent = 0u;
  uint8_t probe_msg[16];

  printf("[test] [T-W5-USBS-2] usb_serial concurrent TX gate + TLS faults...\n");
  TEST_CHECK(boot_usb_composite(false, 256u, false).code == OS_OK);
  TEST_CHECK(connect_and_configure(OS_USB_SPEED_FULL));
  TEST_CHECK(os_usb_serial_open(&k_alias_cdc, &ser).code == OS_OK);

  /* 1. 4 concurrent writers x 192B (3 * 64B MPS) -> zero interleaving */
  reset_tx_capture(&g_udc, 2u);
  start_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(start_ev != NULL);

  for (i = 0u; i < 4u; i++)
    {
      memset(&writers[i], 0, sizeof(writers[i]));
      writers[i].ser = ser;
      writers[i].len = 192u;
      memset(writers[i].buf, (int)(0x41u + i), 192u);
      writers[i].deadline = OS_DEADLINE_MS(3000u);
      writers[i].start_ev = start_ev;
      ths[i] = CreateThread(NULL, 0, w5_ser_tx_worker, &writers[i], 0, NULL);
      TEST_CHECK(ths[i] != NULL);
    }

  Sleep(5u);
  SetEvent(start_ev);
  for (i = 0u; i < 4u; i++)
    {
      TEST_CHECK(WaitForSingleObject(ths[i], 4000u) == WAIT_OBJECT_0);
      CloseHandle(ths[i]);
      TEST_CHECK(writers[i].res.code == OS_OK &&
                 writers[i].out_written == 192u);
    }
  CloseHandle(start_ev);

  TEST_CHECK(g_udc.in[2].capture_len == 768u);
  TEST_CHECK(g_udc.in[2].zlp_count == 4u);
  for (i = 0u; i < 4u; i++)
    {
      uint8_t tag = g_udc.in[2].capture[i * 192u];
      TEST_CHECK(tag >= 0x41u && tag <= 0x44u);
      seen_mask |= (1u << (tag - 0x41u));
      for (j = 0u; j < 192u; j++)
        {
          TEST_CHECK(g_udc.in[2].capture[i * 192u + j] == tag);
        }
    }
  TEST_CHECK(seen_mask == 0x0Fu);
  TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_OK &&
             st.tx_bytes == 768u);

  /* 2. Zero token accumulation: stalled write times out cleanly */
  w5_set_auto_tx(false);
  memset(probe_msg, 0x7Eu, sizeof(probe_msg));
  TEST_CHECK(os_usb_serial_write(ser, probe_msg, sizeof(probe_msg),
                                 OS_DEADLINE_MS(30u), &sent).code ==
             OS_TIMEOUT);
  TEST_CHECK(sent == 0u && !g_udc.in[2].armed);

  /* 3. Worker TLS -ENOMEM on tx_gate (Writer 2 queued behind Writer 1) */
  {
    w5_ser_tx_worker_ctx w1;
    w5_ser_tx_worker_ctx w2;
    HANDLE th1;
    HANDLE th2;

    memset(&w1, 0, sizeof(w1));
    w1.ser = ser;
    w1.len = 24u;
    memset(w1.buf, 0x11, w1.len);
    w1.deadline = OS_DEADLINE_MS(3000u);
    th1 = CreateThread(NULL, 0, w5_ser_tx_worker, &w1, 0, NULL);
    TEST_CHECK(th1 != NULL);
    TEST_CHECK(w5_wait_in_armed(2u, 1000u));

    memset(&w2, 0, sizeof(w2));
    w2.ser = ser;
    w2.len = 24u;
    memset(w2.buf, 0x22, w2.len);
    w2.deadline = OS_DEADLINE_MS(500u);
    w2.inject_enomem = true;
    th2 = CreateThread(NULL, 0, w5_ser_tx_worker, &w2, 0, NULL);
    TEST_CHECK(th2 != NULL);
    TEST_CHECK(WaitForSingleObject(th2, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th2);
    TEST_CHECK(w2.res.code == OS_NO_MEMORY && w2.worker_hits > 0u);

    TEST_CHECK(os_usb_serial_abort(ser).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th1, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th1);
    TEST_CHECK(w1.res.code == OS_CANCELLED);
    TEST_CHECK(!g_udc.in[2].armed);
  }

  /* 4. Worker TLS -ENOMEM on usb_stream_tx_wait (tx_ep_wq) aborts EP IN */
  {
    w5_ser_tx_worker_ctx w3;
    HANDLE th3;

    memset(&w3, 0, sizeof(w3));
    w3.ser = ser;
    w3.len = 20u;
    memset(w3.buf, 0x33, w3.len);
    w3.deadline = OS_DEADLINE_MS(500u);
    w3.inject_enomem = true;
    th3 = CreateThread(NULL, 0, w5_ser_tx_worker, &w3, 0, NULL);
    TEST_CHECK(th3 != NULL);
    TEST_CHECK(WaitForSingleObject(th3, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th3);
    TEST_CHECK(w3.res.code == OS_NO_MEMORY && w3.worker_hits > 0u);
    TEST_CHECK(!g_udc.in[2].armed);
  }

  /* 5. Re-probe rejection (OS_BUSY while open) + mask==0 drain during close */
  TEST_CHECK(os_usb_serial_driver.probe(&g_devs[1], NULL).code == OS_BUSY);
  {
    w5_ser_cb_ctx *cb = (w5_ser_cb_ctx *)calloc(1u, sizeof(*cb));
    os_usb_serial_listener dummy_cb;
    HANDLE ev_th;
    HANDLE cl_th;
    HANDLE rel_th;
    os_result lres;

    TEST_CHECK(cb != NULL);
    memset(&dummy_cb, 0, sizeof(dummy_cb));
    dummy_cb.on_event = w5_ser_blocking_cb;
    cb->base.on_event = w5_ser_blocking_cb;
    cb->entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    cb->release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    TEST_CHECK(cb->entered_ev != NULL && cb->release_ev != NULL);
    TEST_CHECK(os_usb_serial_set_listener(ser, &cb->base,
                                          OS_USB_SERIAL_EV_RX_READY).code ==
               OS_OK);
    TEST_CHECK(host_wait_out_armed(&g_udc, 2u, 500u));

    ev_th = CreateThread(NULL, 0, w5_fire_ser_rx_thread, NULL, 0, NULL);
    TEST_CHECK(ev_th != NULL);
    TEST_CHECK(WaitForSingleObject(cb->entered_ev, 2000u) == WAIT_OBJECT_0);

    cl_th = CreateThread(NULL, 0, w5_ser_close_worker, &ser, 0, NULL);
    TEST_CHECK(cl_th != NULL);
    Sleep(5u);

    rel_th = CreateThread(NULL, 0, sb_delayed_set_ev_thread, cb->release_ev, 0,
                          NULL);
    TEST_CHECK(rel_th != NULL);

    lres = os_usb_serial_set_listener(ser, &dummy_cb, 0u);
    TEST_CHECK(lres.code == OS_CANCELLED);
    TEST_CHECK(InterlockedCompareExchange(&cb->cb_done, 0, 0) == 1);

    CloseHandle(cb->entered_ev);
    CloseHandle(cb->release_ev);
    free(cb);
    TEST_CHECK(WaitForSingleObject(cl_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(ev_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(rel_th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(cl_th);
    CloseHandle(ev_th);
    CloseHandle(rel_th);
  }

  /* 6. Idle re-probe rejection (OS_ALREADY_EXISTS after close) */
  TEST_CHECK(os_usb_serial_driver.probe(&g_devs[1], NULL).code ==
             OS_ALREADY_EXISTS);

  os_platform_reset();
  return 0;
}

/* [T-W5-USBB-1] Disconnect-First family_reset drains active EP OUT callback
 * (holding real usb_dev bus_ref) under TLS -ECANCELED, and interrupts EP IN.
 */
static int run_bulk_disconnect_first_reset_test(void)
{
  os_usb_bulk bulk = OS_USB_BULK_INVALID;
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_dev_info uinfo;
  w5_bulk_cb_ctx *cb;
  w5_reset_fault_ctx rctx;
  HANDLE ev_th;
  HANDLE rst_th;
  HANDLE rel_th;

  printf("[test] [T-W5-USBB-1] usb_bulk v3 disconnect-first family_reset...\n");

  TEST_CHECK(boot_usb_composite(false, 256u, false).code == OS_OK);
  TEST_CHECK(connect_and_configure(OS_USB_SPEED_FULL));
  TEST_CHECK(os_usb_bulk_open(&k_alias_bulk, &bulk).code == OS_OK);

  cb = (w5_bulk_cb_ctx *)calloc(1u, sizeof(*cb));
  TEST_CHECK(cb != NULL);
  cb->base.on_event = w5_bulk_blocking_cb;
  cb->entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  cb->release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(cb->entered_ev != NULL && cb->release_ev != NULL);
  TEST_CHECK(os_usb_bulk_set_listener(bulk, &cb->base,
                                      OS_USB_BULK_EV_RX_READY).code == OS_OK);
  TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));

  ev_th = CreateThread(NULL, 0, fire_bulk_rx_thread, NULL, 0, NULL);
  TEST_CHECK(ev_th != NULL);
  TEST_CHECK(WaitForSingleObject(cb->entered_ev, 2000u) == WAIT_OBJECT_0);

  memset(&rctx, 0, sizeof(rctx));
  rctx.is_bulk = true;
  rctx.inject_ecanceled = true;
  rst_th = CreateThread(NULL, 0, w5_reset_worker, &rctx, 0, NULL);
  TEST_CHECK(rst_th != NULL);
  rel_th = CreateThread(NULL, 0, sb_delayed_set_ev_thread, cb->release_ev, 0,
                        NULL);
  TEST_CHECK(rel_th != NULL);

  TEST_CHECK(WaitForSingleObject(rst_th, 3000u) == WAIT_OBJECT_0);
  TEST_CHECK(InterlockedCompareExchange(&cb->cb_done, 0, 0) == 1);
  TEST_CHECK(rctx.worker_hits > 0u);
  TEST_CHECK(!g_udc.started);
  TEST_CHECK(!g_udc.in[3].open && !g_udc.out[3].open);
  TEST_CHECK(!os_typed_dev_is_ready_acq(
    &((const os_typed_dev_sync *)(uintptr_t)g_bulk_inst[0].port.sync_storage)->slot_state));

  CloseHandle(cb->entered_ev);
  CloseHandle(cb->release_ev);
  free(cb);
  TEST_CHECK(WaitForSingleObject(ev_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(rel_th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(rst_th);
  CloseHandle(ev_th);
  CloseHandle(rel_th);

  TEST_CHECK(os_usb_dev_open(&k_alias_usb, &udev).code == OS_OK);
  memset(&uinfo, 0, sizeof(uinfo));
  TEST_CHECK(os_usb_dev_get_info(udev, &uinfo).code == OS_OK);
  TEST_CHECK(uinfo.num_functions == 1u);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();

  /* Stalled EP IN writer interrupted by Disconnect-First family_reset */
  {
    w5_bulk_tx_worker_ctx wctx;
    HANDLE wth;

    TEST_CHECK(boot_usb_composite(false, 256u, false).code == OS_OK);
    TEST_CHECK(connect_and_configure(OS_USB_SPEED_FULL));
    TEST_CHECK(os_usb_bulk_open(&k_alias_bulk, &bulk).code == OS_OK);
    w5_set_auto_tx(false);

    memset(&wctx, 0, sizeof(wctx));
    wctx.bulk = bulk;
    wctx.len = 32u;
    memset(wctx.buf, 0x66, wctx.len);
    wctx.flags = OS_USB_BULK_TX_NONE;
    wctx.deadline = OS_DEADLINE_MS(3000u);
    wth = CreateThread(NULL, 0, w5_bulk_tx_worker, &wctx, 0, NULL);
    TEST_CHECK(wth != NULL);
    TEST_CHECK(w5_wait_in_armed(3u, 1000u));

    os_usb_bulk_family_reset();
    TEST_CHECK(WaitForSingleObject(wth, 3000u) == WAIT_OBJECT_0);
    CloseHandle(wth);
    TEST_CHECK(wctx.res.code == OS_CANCELLED ||
               wctx.res.code == OS_DISCONNECTED);
    TEST_CHECK(!g_udc.started && !g_udc.in[3].open);
    TEST_CHECK(!os_typed_dev_is_ready_acq(
      &((const os_typed_dev_sync *)(uintptr_t)g_bulk_inst[0].port.sync_storage)->slot_state));
    os_platform_reset();
  }

  return 0;
}

/* [T-W5-USBB-2] Multi-thread TX/RX contention without token leak, transfer
 * boundary overflow-drain edges, worker TLS -ENOMEM (worker_hits > 0), and
 * re-probe / mask==0 drain regressions.
 */
static int run_bulk_contention_overflow_and_fault_tests(void)
{
  os_usb_bulk bulk = OS_USB_BULK_INVALID;
  w5_bulk_tx_worker_ctx writers[4];
  HANDLE ths[4];
  HANDLE start_ev;
  uint32_t seen_mask = 0u;
  uint32_t i;
  uint32_t j;
  uint8_t pkt[64];
  uint8_t rx[128];
  uint32_t out_len = 0u;
  uint32_t out_sent = 0u;

  printf("[test] [T-W5-USBB-2] usb_bulk TX/RX contention + overflow + faults...\n");
  TEST_CHECK(boot_usb_composite(false, 256u, false).code == OS_OK);
  TEST_CHECK(connect_and_configure(OS_USB_SPEED_FULL));
  TEST_CHECK(os_usb_bulk_open(&k_alias_bulk, &bulk).code == OS_OK);

  /* 1. 4 concurrent TX writers x 192B (AUTO_ZLP) -> zero interleaving */
  reset_tx_capture(&g_udc, 3u);
  start_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(start_ev != NULL);
  for (i = 0u; i < 4u; i++)
    {
      memset(&writers[i], 0, sizeof(writers[i]));
      writers[i].bulk = bulk;
      writers[i].len = 192u;
      memset(writers[i].buf, (int)(0x51u + i), 192u);
      writers[i].flags = OS_USB_BULK_TX_AUTO_ZLP;
      writers[i].deadline = OS_DEADLINE_MS(3000u);
      writers[i].start_ev = start_ev;
      ths[i] = CreateThread(NULL, 0, w5_bulk_tx_worker, &writers[i], 0, NULL);
      TEST_CHECK(ths[i] != NULL);
    }
  Sleep(5u);
  SetEvent(start_ev);
  for (i = 0u; i < 4u; i++)
    {
      TEST_CHECK(WaitForSingleObject(ths[i], 4000u) == WAIT_OBJECT_0);
      CloseHandle(ths[i]);
      TEST_CHECK(writers[i].res.code == OS_OK && writers[i].out_sent == 192u);
    }
  CloseHandle(start_ev);

  TEST_CHECK(g_udc.in[3].capture_len == 768u);
  TEST_CHECK(g_udc.in[3].zlp_count == 4u);
  for (i = 0u; i < 4u; i++)
    {
      uint8_t tag = g_udc.in[3].capture[i * 192u];
      TEST_CHECK(tag >= 0x51u && tag <= 0x54u);
      seen_mask |= (1u << (tag - 0x51u));
      for (j = 0u; j < 192u; j++)
        {
          TEST_CHECK(g_udc.in[3].capture[i * 192u + j] == tag);
        }
    }
  TEST_CHECK(seen_mask == 0x0Fu);

  /* 2. 2 concurrent RX readers serialized by rx_gate */
  {
    w5_bulk_rx_worker_ctx r1;
    w5_bulk_rx_worker_ctx r2;
    HANDLE rh1;
    HANDLE rh2;
    const uint8_t m1[5] = { 0xA1, 0xA2, 0xA3, 0xA4, 0xA5 };
    const uint8_t m2[7] = { 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7 };

    memset(&r1, 0, sizeof(r1));
    memset(&r2, 0, sizeof(r2));
    r1.bulk = bulk;
    r1.cap = sizeof(r1.buf);
    r1.deadline = OS_DEADLINE_MS(3000u);
    r2.bulk = bulk;
    r2.cap = sizeof(r2.buf);
    r2.deadline = OS_DEADLINE_MS(3000u);

    rh1 = CreateThread(NULL, 0, w5_bulk_rx_worker, &r1, 0, NULL);
    rh2 = CreateThread(NULL, 0, w5_bulk_rx_worker, &r2, 0, NULL);
    TEST_CHECK(rh1 != NULL && rh2 != NULL);
    while (InterlockedCompareExchange(&r1.entered, 0, 0) == 0 ||
           InterlockedCompareExchange(&r2.entered, 0, 0) == 0)
      {
        Sleep(1u);
      }
    Sleep(5u);

    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, m1, sizeof(m1)));
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, m2, sizeof(m2)));

    TEST_CHECK(WaitForSingleObject(rh1, 3000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(rh2, 3000u) == WAIT_OBJECT_0);
    CloseHandle(rh1);
    CloseHandle(rh2);
    TEST_CHECK(r1.res.code == OS_OK && r2.res.code == OS_OK);
    TEST_CHECK((r1.out_len == 5u && memcmp(r1.buf, m1, 5u) == 0 &&
                r2.out_len == 7u && memcmp(r2.buf, m2, 7u) == 0) ||
               (r1.out_len == 7u && memcmp(r1.buf, m2, 7u) == 0 &&
                r2.out_len == 5u && memcmp(r2.buf, m1, 5u) == 0));
  }

  /* 3. Zero wakeup token leak on TX and RX */
  w5_set_auto_tx(false);
  memset(pkt, 0x9Au, 16u);
  TEST_CHECK(os_usb_bulk_send_packet(bulk, pkt, 16u, OS_USB_BULK_TX_NONE,
                                     OS_DEADLINE_MS(30u), &out_sent).code ==
             OS_TIMEOUT);
  TEST_CHECK(out_sent == 0u && !g_udc.in[3].armed);
  TEST_CHECK(os_usb_bulk_recv_packet(bulk, rx, sizeof(rx),
                                     OS_DEADLINE_MS(30u), &out_len).code ==
             OS_TIMEOUT);

  /* 4. Transfer-boundary overflow-drain edge cases (FS 64B MPS) */
  /* 4a. cap == 0 receiving ZLP -> OS_OK, out_len == 0 */
  TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
  TEST_CHECK(host_inject_out_packet(&g_udc, 3u, NULL, 0u));
  TEST_CHECK(os_usb_bulk_recv_packet(bulk, NULL, 0u,
                                     OS_DEADLINE_MS(500u), &out_len).code ==
             OS_OK);
  TEST_CHECK(out_len == 0u);

  /* 4b. cap == 0 receiving short non-ZLP (5B) -> OS_NO_MEMORY */
  TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
  TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, 5u));
  TEST_CHECK(os_usb_bulk_recv_packet(bulk, NULL, 0u,
                                     OS_DEADLINE_MS(500u), &out_len).code ==
             OS_NO_MEMORY);

  /* 4c. cap == 0 receiving full MPS (64B) + short tail (7B) -> drains tail */
  {
    w5_bulk_rx_worker_ctx r0;
    HANDLE rh0;

    memset(&r0, 0, sizeof(r0));
    r0.bulk = bulk;
    r0.cap = 0u;
    r0.deadline = OS_DEADLINE_MS(3000u);
    rh0 = CreateThread(NULL, 0, w5_bulk_rx_worker, &r0, 0, NULL);
    TEST_CHECK(rh0 != NULL);
    while (InterlockedCompareExchange(&r0.entered, 0, 0) == 0)
      {
        Sleep(1u);
      }

    memset(pkt, 0xD1, 64u);
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, 64u));
    memset(pkt, 0xD2, 7u);
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, 7u));

    TEST_CHECK(WaitForSingleObject(rh0, 3000u) == WAIT_OBJECT_0);
    CloseHandle(rh0);
    TEST_CHECK(r0.res.code == OS_NO_MEMORY);

    /* Next message arrives in exact frame sync */
    for (i = 0u; i < 11u; i++)
      {
        pkt[i] = (uint8_t)(0x30u + i);
      }
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, 11u));
    TEST_CHECK(os_usb_bulk_recv_packet(bulk, rx, sizeof(rx),
                                       OS_DEADLINE_MS(500u), &out_len).code ==
               OS_OK);
    TEST_CHECK(out_len == 11u && memcmp(rx, pkt, 11u) == 0);
  }

  /* 4d. cap == mps exact match -> OS_OK, out_len == 64 */
  memset(pkt, 0x6Cu, 64u);
  TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
  TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, 64u));
  TEST_CHECK(os_usb_bulk_recv_packet(bulk, rx, 64u,
                                     OS_DEADLINE_MS(500u), &out_len).code ==
             OS_OK);
  TEST_CHECK(out_len == 64u && memcmp(rx, pkt, 64u) == 0);

  /* 5. Worker TLS -ENOMEM on tx_gate, tx_ep_wq, rx_gate, rx_ep_wq */
  {
    w5_bulk_tx_worker_ctx w1;
    w5_bulk_tx_worker_ctx w2;
    w5_bulk_tx_worker_ctx w3;
    w5_bulk_rx_worker_ctx r1;
    w5_bulk_rx_worker_ctx r2;
    w5_bulk_rx_worker_ctx r3;
    HANDLE t1;
    HANDLE t2;
    HANDLE t3;

    memset(&w1, 0, sizeof(w1));
    w1.bulk = bulk;
    w1.len = 24u;
    w1.flags = OS_USB_BULK_TX_NONE;
    w1.deadline = OS_DEADLINE_MS(3000u);
    t1 = CreateThread(NULL, 0, w5_bulk_tx_worker, &w1, 0, NULL);
    TEST_CHECK(t1 != NULL);
    TEST_CHECK(w5_wait_in_armed(3u, 1000u));

    memset(&w2, 0, sizeof(w2));
    w2.bulk = bulk;
    w2.len = 24u;
    w2.deadline = OS_DEADLINE_MS(500u);
    w2.inject_enomem = true;
    t2 = CreateThread(NULL, 0, w5_bulk_tx_worker, &w2, 0, NULL);
    TEST_CHECK(t2 != NULL);
    TEST_CHECK(WaitForSingleObject(t2, 2000u) == WAIT_OBJECT_0);
    CloseHandle(t2);
    TEST_CHECK(w2.res.code == OS_NO_MEMORY && w2.worker_hits > 0u);

    TEST_CHECK(os_usb_bulk_abort(bulk).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(t1, 2000u) == WAIT_OBJECT_0);
    CloseHandle(t1);
    TEST_CHECK(w1.res.code == OS_CANCELLED);

    memset(&w3, 0, sizeof(w3));
    w3.bulk = bulk;
    w3.len = 20u;
    w3.deadline = OS_DEADLINE_MS(500u);
    w3.inject_enomem = true;
    t3 = CreateThread(NULL, 0, w5_bulk_tx_worker, &w3, 0, NULL);
    TEST_CHECK(t3 != NULL);
    TEST_CHECK(WaitForSingleObject(t3, 2000u) == WAIT_OBJECT_0);
    CloseHandle(t3);
    TEST_CHECK(w3.res.code == OS_NO_MEMORY && w3.worker_hits > 0u);
    TEST_CHECK(!g_udc.in[3].armed);

    memset(&r1, 0, sizeof(r1));
    r1.bulk = bulk;
    r1.cap = sizeof(r1.buf);
    r1.deadline = OS_DEADLINE_MS(3000u);
    t1 = CreateThread(NULL, 0, w5_bulk_rx_worker, &r1, 0, NULL);
    TEST_CHECK(t1 != NULL);
    while (InterlockedCompareExchange(&r1.entered, 0, 0) == 0)
      {
        Sleep(1u);
      }
    Sleep(10u);

    memset(&r2, 0, sizeof(r2));
    r2.bulk = bulk;
    r2.cap = sizeof(r2.buf);
    r2.deadline = OS_DEADLINE_MS(500u);
    r2.inject_enomem = true;
    t2 = CreateThread(NULL, 0, w5_bulk_rx_worker, &r2, 0, NULL);
    TEST_CHECK(t2 != NULL);
    TEST_CHECK(WaitForSingleObject(t2, 2000u) == WAIT_OBJECT_0);
    CloseHandle(t2);
    TEST_CHECK(r2.res.code == OS_NO_MEMORY && r2.worker_hits > 0u);

    TEST_CHECK(os_usb_bulk_abort(bulk).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(t1, 2000u) == WAIT_OBJECT_0);
    CloseHandle(t1);
    TEST_CHECK(r1.res.code == OS_CANCELLED);

    memset(&r3, 0, sizeof(r3));
    r3.bulk = bulk;
    r3.cap = sizeof(r3.buf);
    r3.deadline = OS_DEADLINE_MS(500u);
    r3.inject_enomem = true;
    t3 = CreateThread(NULL, 0, w5_bulk_rx_worker, &r3, 0, NULL);
    TEST_CHECK(t3 != NULL);
    TEST_CHECK(WaitForSingleObject(t3, 2000u) == WAIT_OBJECT_0);
    CloseHandle(t3);
    TEST_CHECK(r3.res.code == OS_NO_MEMORY && r3.worker_hits > 0u);
  }

  /* 6. Re-probe rejection + mask==0 drain during close */
  TEST_CHECK(os_usb_bulk_driver.probe(&g_devs[2], NULL).code == OS_BUSY);
  {
    w5_bulk_cb_ctx *cb = (w5_bulk_cb_ctx *)calloc(1u, sizeof(*cb));
    os_usb_bulk_listener dummy_cb;
    HANDLE ev_th;
    HANDLE cl_th;
    HANDLE rel_th;
    os_result lres;

    TEST_CHECK(cb != NULL);
    memset(&dummy_cb, 0, sizeof(dummy_cb));
    dummy_cb.on_event = w5_bulk_blocking_cb;
    cb->base.on_event = w5_bulk_blocking_cb;
    cb->entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    cb->release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    TEST_CHECK(cb->entered_ev != NULL && cb->release_ev != NULL);
    TEST_CHECK(os_usb_bulk_set_listener(bulk, &cb->base,
                                        OS_USB_BULK_EV_RX_READY).code == OS_OK);
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));

    ev_th = CreateThread(NULL, 0, fire_bulk_rx_thread, NULL, 0, NULL);
    TEST_CHECK(ev_th != NULL);
    TEST_CHECK(WaitForSingleObject(cb->entered_ev, 2000u) == WAIT_OBJECT_0);

    cl_th = CreateThread(NULL, 0, w5_bulk_close_worker, &bulk, 0, NULL);
    TEST_CHECK(cl_th != NULL);
    Sleep(5u);
    rel_th = CreateThread(NULL, 0, sb_delayed_set_ev_thread, cb->release_ev, 0,
                          NULL);
    TEST_CHECK(rel_th != NULL);

    lres = os_usb_bulk_set_listener(bulk, &dummy_cb, 0u);
    TEST_CHECK(lres.code == OS_CANCELLED);
    TEST_CHECK(InterlockedCompareExchange(&cb->cb_done, 0, 0) == 1);

    CloseHandle(cb->entered_ev);
    CloseHandle(cb->release_ev);
    free(cb);
    TEST_CHECK(WaitForSingleObject(cl_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(ev_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(rel_th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(cl_th);
    CloseHandle(ev_th);
    CloseHandle(rel_th);
  }

  TEST_CHECK(os_usb_bulk_driver.probe(&g_devs[2], NULL).code ==
             OS_ALREADY_EXISTS);

  os_platform_reset();
  return 0;
}

static int test_b4_stream_send_buf_rejects_zero_chunk(void)
{
  usb_stream_tx_ctx ctx;
  uint8_t src[64];
  uint8_t tx_buf[16];
  uint32_t sent = 99u;
  os_result res;

  memset(&ctx, 0, sizeof(ctx));
  memset(src, 0xA5, sizeof(src));
  memset(tx_buf, 0x5A, sizeof(tx_buf));

  /* [USBC-P3-1] active_mps == 0 and tx_buf_bytes < active_mps (chunk_max == 0)
   * must return OS_INVALID_ARGUMENT without overflowing tx_buf.
   */
  res = usb_stream_send_buf(&ctx, tx_buf, sizeof(tx_buf), 0u,
                            src, 8u, false, false,
                            OS_DEADLINE_IMMEDIATE, &sent);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT && sent == 0u);
  TEST_CHECK(tx_buf[0] == 0x5Au);

  sent = 99u;
  res = usb_stream_send_buf(&ctx, tx_buf, sizeof(tx_buf), 64u,
                            src, 32u, false, false,
                            OS_DEADLINE_IMMEDIATE, &sent);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT && sent == 0u);
  TEST_CHECK(tx_buf[0] == 0x5Au);
  return 0;
}

typedef struct r2_sb_probe_ctx
{
  const os_driver      *drv;
  const os_device_desc *dev;
  volatile LONG        *ready;
  volatile LONG        *go;
  os_result             res;
} r2_sb_probe_ctx;

static DWORD WINAPI r2_sb_probe_worker(LPVOID arg)
{
  r2_sb_probe_ctx *ctx = (r2_sb_probe_ctx *)arg;

  InterlockedIncrement(ctx->ready);
  while (InterlockedCompareExchange(ctx->go, 0, 0) == 0)
    {
      SwitchToThread();
    }
  ctx->res = ctx->drv->probe(ctx->dev, NULL);
  return 0u;
}

static int run_r2_probe_race_for_class(const os_driver *drv,
                                       const os_device_desc *dev,
                                       bool is_serial)
{
  uint32_t round;

  for (round = 0u; round < 16u; round++)
    {
      r2_sb_probe_ctx w[2];
      HANDLE th[2];
      volatile LONG ready = 0;
      volatile LONG go = 0;
      uint32_t ok_cnt = 0u;
      uint32_t rej_cnt = 0u;
      uint32_t t;

      for (t = 0u; t < 2u; t++)
        {
          memset(&w[t], 0, sizeof(w[t]));
          w[t].drv = drv;
          w[t].dev = dev;
          w[t].ready = &ready;
          w[t].go = &go;
          th[t] = CreateThread(NULL, 0, r2_sb_probe_worker, &w[t], 0, NULL);
          TEST_CHECK(th[t] != NULL);
        }
      while (InterlockedCompareExchange(&ready, 0, 0) < 2)
        {
          SwitchToThread();
        }
      InterlockedExchange(&go, 1);
      for (t = 0u; t < 2u; t++)
        {
          TEST_CHECK(WaitForSingleObject(th[t], 5000u) == WAIT_OBJECT_0);
          CloseHandle(th[t]);
          if (w[t].res.code == OS_OK)
            {
              ok_cnt++;
            }
          else if (w[t].res.code == OS_BUSY ||
                   w[t].res.code == OS_ALREADY_EXISTS)
            {
              rej_cnt++;
            }
        }
      TEST_CHECK(ok_cnt == 1u && rej_cnt == 1u);

      if (is_serial)
        {
          os_usb_serial sh = OS_USB_SERIAL_INVALID;
          TEST_CHECK(os_usb_serial_open_device(dev, &sh).code == OS_OK);
          TEST_CHECK(os_usb_serial_close(sh, OS_DEADLINE_MS(200u)).code ==
                     OS_OK);
          /* Deliberately omit memset(g_ser_inst, ...) to test lock_ready reuse */
          os_usb_serial_family_reset();
        }
      else
        {
          os_usb_bulk bh = OS_USB_BULK_INVALID;
          TEST_CHECK(os_usb_bulk_open_device(dev, &bh).code == OS_OK);
          TEST_CHECK(os_usb_bulk_close(bh, OS_DEADLINE_MS(200u)).code == OS_OK);
          /* Deliberately omit memset(g_bulk_inst, ...) to test lock_ready reuse */
          os_usb_bulk_family_reset();
        }
    }

  return 0;
}

static int test_r2_usb_serial_bulk_probe_race_and_lock_reuse(void)
{
  /* [USBC-R2-P3-1] Cold round 0 + 15 post-reset re-probe rounds WITHOUT memset */
  TEST_CHECK(boot_usb_composite(false, 256u, false).code == OS_OK);
  os_usb_serial_family_reset();
  os_usb_bulk_family_reset();
  memset(g_ser_inst, 0, sizeof(g_ser_inst));
  memset(g_bulk_inst, 0, sizeof(g_bulk_inst));

  if (run_r2_probe_race_for_class(&os_usb_serial_driver, &g_devs[1],
                                  true) != 0)
    {
      return 1;
    }
  if (run_r2_probe_race_for_class(&os_usb_bulk_driver, &g_devs[2],
                                  false) != 0)
    {
      return 1;
    }

  os_platform_reset();
  return 0;
}

typedef struct gb1_ser_tx_arg
{
  os_usb_serial ser;
  uint32_t      written;
  os_result     res;
} gb1_ser_tx_arg;

static DWORD WINAPI gb1_ser_tx_worker(LPVOID arg)
{
  gb1_ser_tx_arg *a = (gb1_ser_tx_arg *)arg;
  static const uint8_t k_msg[16] = "GB1_SERIAL_TX!!";
  a->res = os_usb_serial_write(a->ser, k_msg, sizeof(k_msg),
                               OS_DEADLINE_MS(2000u), &a->written);
  return 0u;
}

typedef struct gb1_bulk_tx_arg
{
  os_usb_bulk bulk;
  uint32_t    sent;
  os_result   res;
} gb1_bulk_tx_arg;

static DWORD WINAPI gb1_bulk_tx_worker(LPVOID arg)
{
  gb1_bulk_tx_arg *a = (gb1_bulk_tx_arg *)arg;
  static const uint8_t k_msg[16] = "GB1_BULK_TX!!!!";
  a->res = os_usb_bulk_send_packet(a->bulk, k_msg, sizeof(k_msg),
                                   OS_USB_BULK_TX_NONE,
                                   OS_DEADLINE_MS(2000u), &a->sent);
  return 0u;
}

static int test_gb1_abort_single_tx_gate_ep_abort(void)
{
  os_usb_serial ser = OS_USB_SERIAL_INVALID;
  os_usb_bulk bulk = OS_USB_BULK_INVALID;
  const uint8_t set_cls_on[8] = { 0x21u, 0x22u, 0x03u, 0u, 0u, 0u, 0u, 0u };
  uint32_t waited;
  uint32_t out_n = 0u;

  printf("[test] GB1 abort single tx_gate-owned ep_abort (serial & bulk)...\n");
  TEST_CHECK(boot_usb_composite(false, 256u, false).code == OS_OK);
  TEST_CHECK(connect_and_configure(OS_USB_SPEED_FULL));
  TEST_CHECK(host_ep0_out_request(&g_udc, set_cls_on, NULL, 0u));

  TEST_CHECK(os_usb_serial_open(&k_alias_cdc, &ser).code == OS_OK);
  TEST_CHECK(os_usb_bulk_open(&k_alias_bulk, &bulk).code == OS_OK);

  /* Idle abort must NOT call ep_abort directly on Bulk IN */
  g_udc.in[2].abort_count = 0u;
  g_udc.in[3].abort_count = 0u;
  TEST_CHECK(os_usb_serial_abort(ser).code == OS_OK);
  TEST_CHECK(os_usb_bulk_abort(bulk).code == OS_OK);
  TEST_CHECK(g_udc.in[2].abort_count == 0u && g_udc.in[3].abort_count == 0u);

  /* Blocked serial TX: abort() wakes waiter -> strictly ONE ep_abort (by tx_gate owner) */
  {
    gb1_ser_tx_arg sarg;
    HANDLE th;

    g_udc.auto_complete_data_in = false;
    memset(&sarg, 0, sizeof(sarg));
    sarg.ser = ser;
    th = CreateThread(NULL, 0, gb1_ser_tx_worker, &sarg, 0, NULL);
    TEST_CHECK(th != NULL);

    for (waited = 0u; waited < 500u; waited++)
      {
        bool armed;
        irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
        armed = g_udc.in[2].armed;
        spin_unlock_irqrestore(&g_udc.lock, flags);
        if (armed)
          {
            break;
          }
        Sleep(1);
      }
    TEST_CHECK(waited < 500u);

    TEST_CHECK(os_usb_serial_abort(ser).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th, 3000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(sarg.res.code == OS_CANCELLED);
    TEST_CHECK(g_udc.in[2].abort_count == 1u);

    g_udc.auto_complete_data_in = true;
    TEST_CHECK(os_usb_serial_write(ser, (const uint8_t *)"OK", 2u,
                                   OS_DEADLINE_MS(500u), &out_n).code == OS_OK);
    TEST_CHECK(out_n == 2u && g_udc.in[2].abort_count == 1u);
  }

  /* Blocked bulk TX: abort() wakes waiter -> strictly ONE ep_abort (by tx_gate owner) */
  {
    gb1_bulk_tx_arg barg;
    HANDLE th;

    g_udc.auto_complete_data_in = false;
    memset(&barg, 0, sizeof(barg));
    barg.bulk = bulk;
    th = CreateThread(NULL, 0, gb1_bulk_tx_worker, &barg, 0, NULL);
    TEST_CHECK(th != NULL);

    for (waited = 0u; waited < 500u; waited++)
      {
        bool armed;
        irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
        armed = g_udc.in[3].armed;
        spin_unlock_irqrestore(&g_udc.lock, flags);
        if (armed)
          {
            break;
          }
        Sleep(1);
      }
    TEST_CHECK(waited < 500u);

    TEST_CHECK(os_usb_bulk_abort(bulk).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th, 3000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(barg.res.code == OS_CANCELLED);
    TEST_CHECK(g_udc.in[3].abort_count == 1u);

    g_udc.auto_complete_data_in = true;
    TEST_CHECK(os_usb_bulk_send_packet(bulk, (const uint8_t *)"OK", 2u,
                                       OS_USB_BULK_TX_NONE,
                                       OS_DEADLINE_MS(500u), &out_n).code == OS_OK);
    TEST_CHECK(out_n == 2u && g_udc.in[3].abort_count == 1u);
  }

  TEST_CHECK(os_usb_serial_close(ser, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_bulk_close(bulk, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

static int test_d3_p2_cdc_recipient_and_wvalue_validation(void)
{
  os_usb_serial ser = OS_USB_SERIAL_INVALID;
  os_usb_serial_state st;
  uint8_t lc_ok[7];
  uint8_t lc_bad[7];
  uint8_t lc_rb[16];
  uint32_t lc_len = 0u;
  /* first_interface == 2u == ep_bulk_out (0x02), so endpoint-recipient class
   * SETUP with wIndex == 0x0002 routes via usb_dev_find_function_by_ep() into
   * serial_fn_class_setup() and MUST be rejected without dropping DTR/RTS.
   */
  const uint8_t set_cls_iface_on[8]  = { 0x21u, 0x22u, 0x03u, 0u, 2u, 0u, 0u, 0u };
  const uint8_t set_cls_ep_drop[8]   = { 0x22u, 0x22u, 0x00u, 0u, 2u, 0u, 0u, 0u };
  const uint8_t set_lc_valid[8]      = { 0x21u, 0x20u, 0x00u, 0u, 2u, 0u, 7u, 0u };
  const uint8_t set_lc_bad_wval[8]   = { 0x21u, 0x20u, 0x01u, 0u, 2u, 0u, 7u, 0u };
  const uint8_t get_lc_valid[8]      = { 0xA1u, 0x21u, 0x00u, 0u, 2u, 0u, 7u, 0u };
  const uint8_t get_lc_bad_wval[8]   = { 0xA1u, 0x21u, 0x01u, 0u, 2u, 0u, 7u, 0u };

  printf("[test] D3-P2 CDC recipient & wValue==0 validation...\n");
  g_swap_ser_bulk_ifaces = true;
  TEST_CHECK(boot_usb_composite(false, 256u, true).code == OS_OK);
  g_swap_ser_bulk_ifaces = false;
  TEST_CHECK(connect_and_configure(OS_USB_SPEED_FULL));
  TEST_CHECK(os_usb_serial_open(&k_alias_cdc, &ser).code == OS_OK);

  /* Enable DTR+RTS via valid interface-recipient SETUP */
  TEST_CHECK(host_ep0_out_request(&g_udc, set_cls_iface_on, NULL, 0u));
  TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_OK);
  TEST_CHECK(st.dtr && st.rts);

  /* Endpoint-recipient class SETUP with wIndex == first_interface MUST STALL
   * and MUST NOT drop DTR or RTS.
   */
  TEST_CHECK(!host_ep0_out_request(&g_udc, set_cls_ep_drop, NULL, 0u));
  TEST_CHECK(g_udc.ep0_stall_events > 0u);
  TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_OK);
  TEST_CHECK(st.dtr && st.rts);

  /* Valid SET_LINE_CODING (wValue == 0) commits 115200 8N1 */
  os_usb_put_le32(&lc_ok[0], UINT32_C(115200));
  lc_ok[4] = 0u;
  lc_ok[5] = (uint8_t)OS_USB_SERIAL_PARITY_NONE;
  lc_ok[6] = 8u;
  TEST_CHECK(host_ep0_out_request(&g_udc, set_lc_valid, lc_ok, 7u));

  /* Non-zero wValue on SET_LINE_CODING MUST STALL without mutating line coding */
  os_usb_put_le32(&lc_bad[0], UINT32_C(9600));
  lc_bad[4] = 2u;
  lc_bad[5] = (uint8_t)OS_USB_SERIAL_PARITY_ODD;
  lc_bad[6] = 7u;
  TEST_CHECK(!host_ep0_out_request(&g_udc, set_lc_bad_wval, lc_bad, 7u));
  TEST_CHECK(g_udc.ep0_stall_events > 0u);
  TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_OK);
  TEST_CHECK(st.line.baudrate == UINT32_C(115200) &&
             st.line.stop_bits == 0u &&
             st.line.parity == OS_USB_SERIAL_PARITY_NONE &&
             st.line.data_bits == 8u);

  /* Non-zero wValue on GET_LINE_CODING MUST STALL */
  TEST_CHECK(!host_ep0_in_request(&g_udc, get_lc_bad_wval, lc_rb,
                                  sizeof(lc_rb), &lc_len));
  TEST_CHECK(g_udc.ep0_stall_events > 0u);

  /* Valid GET_LINE_CODING (wValue == 0) still succeeds */
  TEST_CHECK(host_ep0_in_request(&g_udc, get_lc_valid, lc_rb,
                                 sizeof(lc_rb), &lc_len));
  TEST_CHECK(lc_len == 7u && memcmp(lc_rb, lc_ok, 7u) == 0);

  TEST_CHECK(os_usb_serial_close(ser, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

typedef struct d3_f1_rx_worker_ctx
{
  os_usb_serial ser;
  uint8_t       buf[32];
  uint32_t      nread;
  os_result     res;
} d3_f1_rx_worker_ctx;

static DWORD WINAPI d3_f1_serial_rx_worker(LPVOID arg)
{
  d3_f1_rx_worker_ctx *ctx = (d3_f1_rx_worker_ctx *)arg;
  ctx->res = os_usb_serial_read(ctx->ser, ctx->buf, sizeof(ctx->buf),
                                OS_DEADLINE_MS(1000u), &ctx->nread);
  return 0u;
}

static int test_d3_f1_serial_rx_starvation_recovery(void)
{
  os_usb_serial ser = OS_USB_SERIAL_INVALID;
  os_usb_serial_state st;
  d3_f1_rx_worker_ctx rctx;
  HANDLE rth;
  uint8_t buf[32];
  uint32_t nread = 0u;
  uint32_t err_before;
  const uint8_t msg1[] = "RECOVERED";
  const uint8_t msg2[] = "UNHALTED";
  const uint8_t clear_halt_ep2_out[8] =
  {
    0x02u, 0x01u, 0x00u, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u
  };

  printf("[test] D3-F1 usb_serial Bulk OUT RX starvation recovery & clear-halt...\n");
  TEST_CHECK(boot_usb_composite(false, 256u, false).code == OS_OK);

  /* 1. Inject transient ep_rx() failure on SET_CONFIGURATION -> rx_count==0,
   *    rx_paused==true, rx_armed==false.
   */
  g_udc.out[2].fail_rx_count = 1u;
  TEST_CHECK(connect_and_configure(OS_USB_SPEED_FULL));
  TEST_CHECK(os_usb_serial_open(&k_alias_cdc, &ser).code == OS_OK);
  TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_OK);
  TEST_CHECK(st.configured && st.rx_buffered == 0u && st.rx_error_count == 1u);
  TEST_CHECK(!g_udc.out[2].armed);

  /* Subsequent os_usb_serial_read() MUST re-arm Bulk OUT and receive host data */
  memset(&rctx, 0, sizeof(rctx));
  rctx.ser = ser;
  rth = CreateThread(NULL, 0u, d3_f1_serial_rx_worker, &rctx, 0u, NULL);
  TEST_CHECK(rth != NULL);
  TEST_CHECK(host_wait_out_armed(&g_udc, 2u, 500u));
  TEST_CHECK(host_inject_out_packet(&g_udc, 2u, msg1, (uint32_t)sizeof(msg1) - 1u));
  TEST_CHECK(WaitForSingleObject(rth, 2000u) == WAIT_OBJECT_0);
  CloseHandle(rth);
  TEST_CHECK(rctx.res.code == OS_OK &&
             rctx.nread == (uint32_t)sizeof(msg1) - 1u &&
             memcmp(rctx.buf, msg1, rctx.nread) == 0);

  /* 2. Persistent ep_rx() failure MUST NOT hot-spin os_usb_serial_read() and
   *    MUST return the submit error immediately (no spurious OS_TIMEOUT).
   */
  TEST_CHECK(host_wait_out_armed(&g_udc, 2u, 500u));
  g_udc.out[2].fail_rx_count = 100u;
  TEST_CHECK(host_inject_out_packet(&g_udc, 2u, (const uint8_t *)"X", 1u));
  TEST_CHECK(os_usb_serial_read(ser, buf, sizeof(buf),
                                OS_DEADLINE_MS(200u), &nread).code == OS_OK);
  TEST_CHECK(nread == 1u && !g_udc.out[2].armed);

  TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_OK);
  err_before = st.rx_error_count;
  TEST_CHECK(os_usb_serial_read(ser, buf, sizeof(buf),
                                OS_DEADLINE_MS(30u), &nread).code ==
             OS_IO_ERROR);
  TEST_CHECK(nread == 0u);
  TEST_CHECK(os_usb_serial_get_state(ser, &st).code == OS_OK);
  TEST_CHECK(st.rx_error_count == err_before + 1u);
  g_udc.out[2].fail_rx_count = 0u;

  /* 3. CLEAR_FEATURE(ENDPOINT_HALT) on Bulk OUT immediately re-arms RX via
   *    serial_fn_on_ep_clear_halt() without needing a read() retry first.
   */
  TEST_CHECK(!g_udc.out[2].armed);
  TEST_CHECK(host_ep0_out_request(&g_udc, clear_halt_ep2_out, NULL, 0u));
  TEST_CHECK(host_wait_out_armed(&g_udc, 2u, 500u));
  TEST_CHECK(host_inject_out_packet(&g_udc, 2u, msg2, (uint32_t)sizeof(msg2) - 1u));
  TEST_CHECK(os_usb_serial_read(ser, buf, sizeof(buf),
                                OS_DEADLINE_MS(500u), &nread).code == OS_OK);
  TEST_CHECK(nread == (uint32_t)sizeof(msg2) - 1u &&
             memcmp(buf, msg2, nread) == 0);

  TEST_CHECK(os_usb_serial_close(ser, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

static int test_d3_f1_bulk_clear_halt_and_rx_submit_errors(void)
{
  os_usb_bulk bulk = OS_USB_BULK_INVALID;
  os_usb_bulk_state st;
  bulk_ev_capture ev;
  uint8_t rx[128];
  uint8_t pkt[64];
  uint32_t out_len = 0u;
  os_result res;
  const uint8_t set_halt_ep3_out[8] =
  {
    0x02u, 0x03u, 0x00u, 0x00u, 0x03u, 0x00u, 0x00u, 0x00u
  };
  const uint8_t clear_halt_ep3_out[8] =
  {
    0x02u, 0x01u, 0x00u, 0x00u, 0x03u, 0x00u, 0x00u, 0x00u
  };
  const uint8_t clear_halt_ep3_in[8] =
  {
    0x02u, 0x01u, 0x00u, 0x00u, 0x83u, 0x00u, 0x00u, 0x00u
  };
  const uint8_t msg_pre[] = "PRE_HALT";
  const uint8_t msg_unhalt[] = "UNHALT_BULK";
  const uint8_t msg_woken[] = "WOKEN_UNHALT";
  const uint8_t msg_b1[] = "AFTER_B1";
  const uint8_t msg_b2[] = "AFTER_B2";

  printf("[test] D3-F1 usb_bulk clear-halt recovery & RX submit error handling...\n");

  /* Trigger A1: Bulk OUT re-arm fails while halted -> CLEAR_FEATURE(ENDPOINT_HALT)
   * re-arms Bulk OUT via bulk_fn_on_ep_clear_halt so listener EV_RX_READY and
   * recv_packet() resume immediately.
   */
  TEST_CHECK(boot_usb_composite(false, 256u, false).code == OS_OK);
  TEST_CHECK(connect_and_configure(OS_USB_SPEED_FULL));
  TEST_CHECK(os_usb_bulk_open(&k_alias_bulk, &bulk).code == OS_OK);
  memset(&ev, 0, sizeof(ev));
  ev.base.on_event = on_bulk_event;
  TEST_CHECK(os_usb_bulk_set_listener(bulk, &ev.base,
                                      OS_USB_BULK_EV_ALL).code == OS_OK);
  TEST_CHECK(g_udc.out[3].armed);

  TEST_CHECK(host_ep0_out_request(&g_udc, set_halt_ep3_out, NULL, 0u));
  TEST_CHECK(g_udc.out[3].stalled);

  /* Consume a completed short packet while halted: current packet still
   * succeeds, while speculative next-message re-arm fails cleanly.
   */
  TEST_CHECK(host_inject_out_packet(&g_udc, 3u, msg_pre,
                                    (uint32_t)sizeof(msg_pre) - 1u));
  TEST_CHECK(os_usb_bulk_recv_packet(bulk, rx, sizeof(rx),
                                     OS_DEADLINE_MS(500u), &out_len).code ==
             OS_OK);
  TEST_CHECK(out_len == (uint32_t)sizeof(msg_pre) - 1u &&
             memcmp(rx, msg_pre, out_len) == 0);
  TEST_CHECK(!g_udc.out[3].armed);
  TEST_CHECK((ev.events & OS_USB_BULK_EV_ERROR) != 0u);
  TEST_CHECK(os_usb_bulk_get_state(bulk, &st).code == OS_OK &&
             st.rx_error_count == 1u);

  /* Clearing halt on Bulk IN must not spuriously arm Bulk OUT */
  TEST_CHECK(host_ep0_out_request(&g_udc, clear_halt_ep3_in, NULL, 0u));
  TEST_CHECK(!g_udc.out[3].armed);

  /* CLEAR_FEATURE(ENDPOINT_HALT) on Bulk OUT re-arms RX immediately */
  ev.events = 0u;
  TEST_CHECK(host_ep0_out_request(&g_udc, clear_halt_ep3_out, NULL, 0u));
  TEST_CHECK(!g_udc.out[3].stalled);
  TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));

  TEST_CHECK(host_inject_out_packet(&g_udc, 3u, msg_unhalt,
                                    (uint32_t)sizeof(msg_unhalt) - 1u));
  TEST_CHECK((ev.events & OS_USB_BULK_EV_RX_READY) != 0u);
  TEST_CHECK(os_usb_bulk_recv_packet(bulk, rx, sizeof(rx),
                                     OS_DEADLINE_MS(500u), &out_len).code ==
             OS_OK);
  TEST_CHECK(out_len == (uint32_t)sizeof(msg_unhalt) - 1u &&
             memcmp(rx, msg_unhalt, out_len) == 0);
  TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));

  /* Trigger A2: Blocked recv_packet() waiter wakes immediately with OS_IO_ERROR
   * when an error completion + halted re-arm fails, and CLEAR_FEATURE(HALT)
   * re-arms Bulk OUT so the next recv_packet() receives data cleanly.
   */
  {
    bulk_recv_thread_ctx rctx;
    HANDLE th;
    irqstate_t flags;

    memset(&rctx, 0, sizeof(rctx));
    rctx.bulk = bulk;
    rctx.buf = rx;
    rctx.cap = sizeof(rx);
    th = CreateThread(NULL, 0u, bulk_recv_thread, &rctx, 0u, NULL);
    TEST_CHECK(th != NULL);
    while (InterlockedCompareExchange(&rctx.entered, 0, 0) == 0)
      {
        Sleep(1u);
      }
    Sleep(15u);

    TEST_CHECK(host_ep0_out_request(&g_udc, set_halt_ep3_out, NULL, 0u));
    flags = spin_lock_irqsave(&g_udc.lock);
    g_udc.out[3].armed = false;
    spin_unlock_irqrestore(&g_udc.lock, flags);
    /* Oversized xferred forces OS_IO_ERROR into bulk_fn_on_ep_out_done */
    os_usb_udc_on_ep_out_done(g_udc.port, os_usb_ep_addr_out(3u), 9999u);
    TEST_CHECK(!g_udc.out[3].armed);

    TEST_CHECK(WaitForSingleObject(th, 3000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(rctx.res.code == OS_IO_ERROR && rctx.res.domain == OS_DOMAIN_USB &&
               rctx.out_len == 0u);

    TEST_CHECK(host_ep0_out_request(&g_udc, clear_halt_ep3_out, NULL, 0u));
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, msg_woken,
                                      (uint32_t)sizeof(msg_woken) - 1u));
    TEST_CHECK(os_usb_bulk_recv_packet(bulk, rx, sizeof(rx),
                                       OS_DEADLINE_MS(500u), &out_len).code ==
               OS_OK);
    TEST_CHECK(out_len == (uint32_t)sizeof(msg_woken) - 1u &&
               memcmp(rx, msg_woken, out_len) == 0);
  }

  TEST_CHECK(os_usb_bulk_set_listener(bulk, NULL, 0u).code == OS_OK);
  TEST_CHECK(os_usb_bulk_close(bulk, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();

  /* Trigger B1: Synchronous os_usb_dev_ep_rx() failure on recv_packet() entry
   * MUST return OS_IO_ERROR immediately even with OS_DEADLINE_INFINITE.
   */
  TEST_CHECK(boot_usb_composite(false, 256u, false).code == OS_OK);
  g_udc.out[3].fail_rx_count = 2u;
  TEST_CHECK(connect_and_configure(OS_USB_SPEED_FULL));
  TEST_CHECK(os_usb_bulk_open(&k_alias_bulk, &bulk).code == OS_OK);
  TEST_CHECK(!g_udc.out[3].armed);

  out_len = 99u;
  res = os_usb_bulk_recv_packet(bulk, rx, sizeof(rx), OS_DEADLINE_INFINITE,
                                &out_len);
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_USB &&
             out_len == 0u);
  TEST_CHECK(!g_udc.out[3].armed);
  TEST_CHECK(os_usb_bulk_get_state(bulk, &st).code == OS_OK &&
             st.rx_error_count == 2u);

  /* Verify rx_gate was released cleanly and subsequent recv_packet works */
  {
    bulk_recv_thread_ctx rctx;
    HANDLE th;

    memset(&rctx, 0, sizeof(rctx));
    rctx.bulk = bulk;
    rctx.buf = rx;
    rctx.cap = sizeof(rx);
    th = CreateThread(NULL, 0u, bulk_recv_thread, &rctx, 0u, NULL);
    TEST_CHECK(th != NULL);
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, msg_b1,
                                      (uint32_t)sizeof(msg_b1) - 1u));
    TEST_CHECK(WaitForSingleObject(th, 3000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(rctx.res.code == OS_OK &&
               rctx.out_len == (uint32_t)sizeof(msg_b1) - 1u &&
               memcmp(rx, msg_b1, rctx.out_len) == 0);
  }

  /* Trigger B2: Mid-packet continuation os_usb_dev_ep_rx() failure MUST return
   * OS_IO_ERROR immediately on OS_DEADLINE_INFINITE instead of deadlocking.
   */
  TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
  memset(pkt, 0x5Au, sizeof(pkt));
  g_udc.out[3].fail_rx_count = 1u;
  TEST_CHECK(host_inject_out_packet(&g_udc, 3u, pkt, sizeof(pkt)));

  out_len = 99u;
  res = os_usb_bulk_recv_packet(bulk, rx, sizeof(rx), OS_DEADLINE_INFINITE,
                                &out_len);
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_USB &&
             out_len == 0u);
  TEST_CHECK(!g_udc.out[3].armed);

  /* Subsequent recv_packet still recovers cleanly */
  {
    bulk_recv_thread_ctx rctx;
    HANDLE th;

    memset(&rctx, 0, sizeof(rctx));
    rctx.bulk = bulk;
    rctx.buf = rx;
    rctx.cap = sizeof(rx);
    th = CreateThread(NULL, 0u, bulk_recv_thread, &rctx, 0u, NULL);
    TEST_CHECK(th != NULL);
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, msg_b2,
                                      (uint32_t)sizeof(msg_b2) - 1u));
    TEST_CHECK(WaitForSingleObject(th, 3000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(rctx.res.code == OS_OK &&
               rctx.out_len == (uint32_t)sizeof(msg_b2) - 1u &&
               memcmp(rx, msg_b2, rctx.out_len) == 0);
  }

  TEST_CHECK(os_usb_bulk_close(bulk, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

typedef struct inf_serial_rx_ctx
{
  os_usb_serial ser;
  uint8_t       buf[32];
  uint32_t      nread;
  volatile LONG entered;
  os_result     res;
} inf_serial_rx_ctx;

static DWORD WINAPI inf_serial_rx_worker(LPVOID arg)
{
  inf_serial_rx_ctx *ctx = (inf_serial_rx_ctx *)arg;
  InterlockedExchange(&ctx->entered, 1);
  ctx->res = os_usb_serial_read(ctx->ser, ctx->buf, sizeof(ctx->buf),
                                OS_DEADLINE_INFINITE, &ctx->nread);
  return 0u;
}

typedef struct inf_bulk_rx_ctx
{
  os_usb_bulk   bulk;
  uint8_t       buf[64];
  uint32_t      out_len;
  volatile LONG entered;
  os_result     res;
} inf_bulk_rx_ctx;

static DWORD WINAPI inf_bulk_rx_worker(LPVOID arg)
{
  inf_bulk_rx_ctx *ctx = (inf_bulk_rx_ctx *)arg;
  InterlockedExchange(&ctx->entered, 1);
  ctx->res = os_usb_bulk_recv_packet(ctx->bulk, ctx->buf, sizeof(ctx->buf),
                                     OS_DEADLINE_INFINITE, &ctx->out_len);
  return 0u;
}

static int test_d3_f01_f02_rx_arm_failure_wakes_infinite_readers(void)
{
  os_usb_serial ser = OS_USB_SERIAL_INVALID;
  os_usb_bulk bulk = OS_USB_BULK_INVALID;
  uint8_t buf[64];
  uint32_t nread = 0u;
  os_result res;
  const uint8_t ok_ser[] = "SER_OK";
  const uint8_t ok_blk[] = "BLK_OK";

  printf("[test] D3-F01/F02 usb_serial & usb_bulk RX arm failure wakes OS_DEADLINE_INFINITE readers...\n");

  /* [D3 F-01](a): Sync entry ep_rx() failure inside os_usb_serial_read(...,
   * OS_DEADLINE_INFINITE) returns OS_IO_ERROR immediately instead of deadlocking.
   */
  TEST_CHECK(boot_usb_composite(false, 256u, false).code == OS_OK);
  g_udc.out[2].fail_rx_count = 2u; /* fail SET_CONFIG + sync entry read */
  TEST_CHECK(connect_and_configure(OS_USB_SPEED_FULL));
  TEST_CHECK(os_usb_serial_open(&k_alias_cdc, &ser).code == OS_OK);
  TEST_CHECK(!g_udc.out[2].armed);

  nread = 77u;
  res = os_usb_serial_read(ser, buf, sizeof(buf), OS_DEADLINE_INFINITE, &nread);
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_USB &&
             nread == 0u);
  TEST_CHECK(!g_udc.out[2].armed);

  /* [D3 F-01](b1): Async ISR serial_fn_on_ep_out_done() error completion +
   * failing re-arm wakes an already-blocked OS_DEADLINE_INFINITE reader!
   */
  {
    inf_serial_rx_ctx rctx;
    HANDLE th;
    irqstate_t flags;

    memset(&rctx, 0, sizeof(rctx));
    rctx.ser = ser;
    rctx.nread = 55u;
    th = CreateThread(NULL, 0u, inf_serial_rx_worker, &rctx, 0u, NULL);
    TEST_CHECK(th != NULL);
    TEST_CHECK(host_wait_out_armed(&g_udc, 2u, 500u));
    Sleep(15u);

    flags = spin_lock_irqsave(&g_udc.lock);
    g_udc.out[2].fail_rx_count = 1u;
    g_udc.out[2].armed = false;
    spin_unlock_irqrestore(&g_udc.lock, flags);
    os_usb_udc_on_ep_out_done(g_udc.port, os_usb_ep_addr_out(2u), 9999u);

    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(rctx.res.code == OS_IO_ERROR &&
               rctx.res.domain == OS_DOMAIN_USB &&
               rctx.nread == 0u);
  }

  /* [D3 F-01](b2): Async ISR serial_fn_on_ep_out_done() ZLP completion +
   * failing re-arm wakes an already-blocked OS_DEADLINE_INFINITE reader!
   */
  {
    inf_serial_rx_ctx rctx;
    HANDLE th;
    irqstate_t flags;

    memset(&rctx, 0, sizeof(rctx));
    rctx.ser = ser;
    rctx.nread = 55u;
    th = CreateThread(NULL, 0u, inf_serial_rx_worker, &rctx, 0u, NULL);
    TEST_CHECK(th != NULL);
    TEST_CHECK(host_wait_out_armed(&g_udc, 2u, 500u));
    Sleep(15u);

    flags = spin_lock_irqsave(&g_udc.lock);
    g_udc.out[2].fail_rx_count = 1u;
    g_udc.out[2].armed = false;
    spin_unlock_irqrestore(&g_udc.lock, flags);
    os_usb_udc_on_ep_out_done(g_udc.port, os_usb_ep_addr_out(2u), 0u);

    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(rctx.res.code == OS_IO_ERROR &&
               rctx.res.domain == OS_DOMAIN_USB &&
               rctx.nread == 0u);
  }

  /* Recovery: next os_usb_serial_read() retries entry re-arm and succeeds */
  {
    inf_serial_rx_ctx rctx;
    HANDLE th;

    memset(&rctx, 0, sizeof(rctx));
    rctx.ser = ser;
    th = CreateThread(NULL, 0u, inf_serial_rx_worker, &rctx, 0u, NULL);
    TEST_CHECK(th != NULL);
    TEST_CHECK(host_wait_out_armed(&g_udc, 2u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 2u, ok_ser,
                                      (uint32_t)sizeof(ok_ser) - 1u));
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(rctx.res.code == OS_OK &&
               rctx.nread == (uint32_t)sizeof(ok_ser) - 1u &&
               memcmp(rctx.buf, ok_ser, rctx.nread) == 0);
  }

  /* [D3 F-02]: Async ISR bulk_fn_on_ep_out_done() error completion + failing
   * bulk_arm_rx() wakes an already-blocked OS_DEADLINE_INFINITE reader!
   */
  TEST_CHECK(os_usb_bulk_open(&k_alias_bulk, &bulk).code == OS_OK);
  TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
  {
    inf_bulk_rx_ctx bctx;
    HANDLE th;
    irqstate_t flags;

    memset(&bctx, 0, sizeof(bctx));
    bctx.bulk = bulk;
    bctx.out_len = 88u;
    th = CreateThread(NULL, 0u, inf_bulk_rx_worker, &bctx, 0u, NULL);
    TEST_CHECK(th != NULL);
    while (InterlockedCompareExchange(&bctx.entered, 0, 0) == 0)
      {
        Sleep(1u);
      }
    Sleep(15u);

    flags = spin_lock_irqsave(&g_udc.lock);
    g_udc.out[3].fail_rx_count = 1u;
    g_udc.out[3].armed = false;
    spin_unlock_irqrestore(&g_udc.lock, flags);
    os_usb_udc_on_ep_out_done(g_udc.port, os_usb_ep_addr_out(3u), 9999u);

    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(bctx.res.code == OS_IO_ERROR &&
               bctx.res.domain == OS_DOMAIN_USB &&
               bctx.out_len == 0u);
    TEST_CHECK(!g_udc.out[3].armed);
  }

  /* Recovery: subsequent recv_packet() re-arms cleanly and receives data */
  {
    inf_bulk_rx_ctx bctx;
    HANDLE th;

    memset(&bctx, 0, sizeof(bctx));
    bctx.bulk = bulk;
    th = CreateThread(NULL, 0u, inf_bulk_rx_worker, &bctx, 0u, NULL);
    TEST_CHECK(th != NULL);
    TEST_CHECK(host_wait_out_armed(&g_udc, 3u, 500u));
    TEST_CHECK(host_inject_out_packet(&g_udc, 3u, ok_blk,
                                      (uint32_t)sizeof(ok_blk) - 1u));
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(bctx.res.code == OS_OK &&
               bctx.out_len == (uint32_t)sizeof(ok_blk) - 1u &&
               memcmp(bctx.buf, ok_blk, bctx.out_len) == 0);
  }

  TEST_CHECK(os_usb_bulk_close(bulk, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_serial_close(ser, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

int main(void)
{
  if (run_serial_suite(false) != 0)
    {
      return 1;
    }
  if (run_serial_suite(true) != 0)
    {
      return 1;
    }
  if (run_bulk_suite(false) != 0)
    {
      return 1;
    }
  if (run_bulk_suite(true) != 0)
    {
      return 1;
    }
  if (run_reverse_reset_stress() != 0)
    {
      return 1;
    }
  if (run_open_device_tests() != 0)
    {
      return 1;
    }
  if (run_get_info_and_session_close_tests() != 0)
    {
      return 1;
    }
  if (run_serial_disconnect_first_reset_test() != 0)
    {
      return 1;
    }
  if (run_serial_tx_gate_and_fault_tests() != 0)
    {
      return 1;
    }
  if (run_bulk_disconnect_first_reset_test() != 0)
    {
      return 1;
    }
  if (run_bulk_contention_overflow_and_fault_tests() != 0)
    {
      return 1;
    }
  if (test_b4_stream_send_buf_rejects_zero_chunk() != 0)
    {
      return 1;
    }
  if (test_r2_usb_serial_bulk_probe_race_and_lock_reuse() != 0)
    {
      return 1;
    }
  if (test_gb1_abort_single_tx_gate_ep_abort() != 0)
    {
      return 1;
    }
  if (test_d3_p2_cdc_recipient_and_wvalue_validation() != 0)
    {
      return 1;
    }
  if (test_d3_f1_serial_rx_starvation_recovery() != 0)
    {
      return 1;
    }
  if (test_d3_f1_bulk_clear_halt_and_rx_submit_errors() != 0)
    {
      return 1;
    }
  if (test_d3_f01_f02_rx_arm_failure_wakes_infinite_readers() != 0)
    {
      return 1;
    }

  printf("PASS: test_usb_serial_bulk (FS 64B + HS 512B + reverse reset + Wave 5B + B4 + R2 + GB1 + D3-P2 + D3-F1)\n");
  return 0;
}
