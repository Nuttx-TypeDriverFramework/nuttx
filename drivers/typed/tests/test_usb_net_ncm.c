#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#  include <unistd.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>
#include <drivers/typed/usb/usb_class_common.h>
#include <drivers/typed/usb/usb_net_internal.h>
#include <host_fault_inject.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/typed/backend/netdev_bridge.h>
#include <drivers/typed/tests/host_netdev_bridge.h>
#include <nuttx/typed/backend/usb_bulk_storage.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_dev_storage.h>
#include <nuttx/typed/backend/usb_msc_storage.h>
#include <nuttx/typed/backend/usb_net_storage.h>
#include <nuttx/typed/backend/usb_serial_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/usb_dev.h>
#include <nuttx/typed/usb_net.h>
#include <nuttx/typed/usb_spec.h>
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(os_usb_net) == 4u, "os_usb_net must be 4 bytes");
_Static_assert(OS_FAMILY_USB_NET == 10u, "OS_FAMILY_USB_NET must be 10u");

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

#define NCM_COMM_IF      0u
#define NCM_DATA_IF      1u
#define NCM_EP_INT_NUM   1u
#define NCM_EP_BULK_NUM  2u
#define NCM_EP_INT_ADDR  os_usb_ep_addr_in(NCM_EP_INT_NUM)
#define NCM_EP_IN_ADDR   os_usb_ep_addr_in(NCM_EP_BULK_NUM)
#define NCM_EP_OUT_ADDR  os_usb_ep_addr_out(NCM_EP_BULK_NUM)

#define TX_RECORD_CAP    16u
#define TX_BUF_MAX       4096u

/* =========================================================================
 * Mock UDC for CDC-NCM Dual-Speed (FS=64B & HS=512B) Testing
 * ========================================================================= */

typedef struct tx_record
{
  uint8_t  ep_in;
  uint32_t len;
  uint8_t  data[TX_BUF_MAX];
} tx_record;

typedef struct mock_udc
{
  os_usb_udc_backend base;
  os_usb_dev_port   *port;
  bool               started;
  uint8_t            address;
  bool               ep_in_open[OS_USB_DEV_MAX_ENDPOINTS];
  uint16_t           ep_in_mps[OS_USB_DEV_MAX_ENDPOINTS];
  bool               ep_in_stalled[OS_USB_DEV_MAX_ENDPOINTS];
  bool               ep_in_busy[OS_USB_DEV_MAX_ENDPOINTS];
  uint32_t           ep_in_last_len[OS_USB_DEV_MAX_ENDPOINTS];
  uint32_t           ep_in_abort_count[OS_USB_DEV_MAX_ENDPOINTS];

  bool               ep_out_open[OS_USB_DEV_MAX_ENDPOINTS];
  uint16_t           ep_out_mps[OS_USB_DEV_MAX_ENDPOINTS];
  bool               ep_out_stalled[OS_USB_DEV_MAX_ENDPOINTS];
  bool               ep_out_armed[OS_USB_DEV_MAX_ENDPOINTS];
  uint8_t           *ep_out_buf[OS_USB_DEV_MAX_ENDPOINTS];
  uint32_t           ep_out_max[OS_USB_DEV_MAX_ENDPOINTS];
  uint32_t           ep_out_abort_count[OS_USB_DEV_MAX_ENDPOINTS];

  /* EP0 capture */
  uint8_t            ep0_in_buf[512];
  uint32_t           ep0_in_len;
  bool               ep0_stalled;
  uint32_t           ep0_status_in_count;

  /* Non-EP0 IN capture (Int IN & Bulk IN) */
  tx_record          tx_log[TX_RECORD_CAP];
  uint32_t           tx_log_count;
  uint32_t           bulk_zlp_count;
  uint8_t            fail_ep_open_addr;
  uint32_t           fail_ep_rx_count;
} mock_udc;

static mock_udc g_udc;

static os_result mudc_start(os_usb_udc_backend *hw, uintptr_t setup_dma)
{
  mock_udc *m = OS_CONTAINER_OF(hw, mock_udc, base);
  (void)setup_dma;
  m->started = true;
  return OS_RESULT_OK;
}

static void mudc_stop(os_usb_udc_backend *hw)
{
  mock_udc *m = OS_CONTAINER_OF(hw, mock_udc, base);
  m->started = false;
}

static os_result mudc_set_address(os_usb_udc_backend *hw, uint8_t addr)
{
  mock_udc *m = OS_CONTAINER_OF(hw, mock_udc, base);
  m->address = addr;
  return OS_RESULT_OK;
}

static os_result mudc_arm_setup(os_usb_udc_backend *hw, uintptr_t setup_dma)
{
  (void)hw;
  (void)setup_dma;
  return OS_RESULT_OK;
}

static os_result mudc_ep_open(os_usb_udc_backend *hw,
                              uint8_t ep_addr,
                              os_usb_ep_type type,
                              uint16_t mps)
{
  mock_udc *m = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  (void)type;
  if (n >= OS_USB_DEV_MAX_ENDPOINTS)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_USB, 0u, 0u);
    }
  if (m->fail_ep_open_addr != 0u && ep_addr == m->fail_ep_open_addr)
    {
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_USB, 0u, 0u);
    }
  if (os_usb_ep_is_in(ep_addr))
    {
      m->ep_in_open[n] = true;
      m->ep_in_mps[n] = mps;
      m->ep_in_stalled[n] = false;
      m->ep_in_busy[n] = false;
    }
  else
    {
      m->ep_out_open[n] = true;
      m->ep_out_mps[n] = mps;
      m->ep_out_stalled[n] = false;
      m->ep_out_armed[n] = false;
    }
  return OS_RESULT_OK;
}

static void mudc_ep_close(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  mock_udc *m = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  if (n >= OS_USB_DEV_MAX_ENDPOINTS)
    {
      return;
    }
  if (os_usb_ep_is_in(ep_addr))
    {
      m->ep_in_open[n] = false;
      m->ep_in_mps[n] = 0u;
      m->ep_in_busy[n] = false;
    }
  else
    {
      m->ep_out_open[n] = false;
      m->ep_out_mps[n] = 0u;
      m->ep_out_armed[n] = false;
      m->ep_out_buf[n] = NULL;
      m->ep_out_max[n] = 0u;
    }
}

static os_result mudc_ep_stall(os_usb_udc_backend *hw,
                               uint8_t ep_addr,
                               bool stall)
{
  mock_udc *m = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  if (n == 0u && stall)
    {
      m->ep0_stalled = true;
    }
  if (os_usb_ep_is_in(ep_addr))
    {
      m->ep_in_stalled[n] = stall;
    }
  else
    {
      m->ep_out_stalled[n] = stall;
    }
  return OS_RESULT_OK;
}

static bool mudc_ep_is_stalled(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  mock_udc *m = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  return os_usb_ep_is_in(ep_addr) ? m->ep_in_stalled[n] : m->ep_out_stalled[n];
}

static os_result mudc_ep_tx_irq(os_usb_udc_backend *hw,
                                uint8_t ep_in,
                                const uint8_t *buf,
                                uint32_t len)
{
  mock_udc *m = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_in);

  if (n == 0u)
    {
      if (len == 0u)
        {
          m->ep0_status_in_count++;
        }
      else if (m->ep0_in_len + len <= sizeof(m->ep0_in_buf))
        {
          memcpy(m->ep0_in_buf + m->ep0_in_len, buf, len);
          m->ep0_in_len += len;
        }
      m->ep_in_busy[0] = true;
      m->ep_in_last_len[0] = len;
      return OS_RESULT_OK;
    }

  if (!m->ep_in_open[n])
    {
      return os_typed_res(OS_DISCONNECTED, OS_DOMAIN_USB, 0u, 0u);
    }

  if (m->ep_in_busy[n])
    {
      return os_typed_res(OS_BUSY, OS_DOMAIN_USB, 0u, 0u);
    }

  m->ep_in_busy[n] = true;
  m->ep_in_last_len[n] = len;

  if (n == NCM_EP_BULK_NUM && len == 0u)
    {
      m->bulk_zlp_count++;
    }

  if (m->tx_log_count < TX_RECORD_CAP)
    {
      tx_record *rec = &m->tx_log[m->tx_log_count++];
      rec->ep_in = ep_in;
      rec->len = len;
      if (len > 0u && buf != NULL && len <= sizeof(rec->data))
        {
          memcpy(rec->data, buf, len);
        }
    }

  return OS_RESULT_OK;
}

static os_result mudc_ep_rx_irq(os_usb_udc_backend *hw,
                                uint8_t ep_out,
                                uint8_t *buf,
                                uint32_t max_len)
{
  mock_udc *m = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_out);

  if (n != 0u && !m->ep_out_open[n])
    {
      return os_typed_res(OS_DISCONNECTED, OS_DOMAIN_USB, 0u, 0u);
    }

  if (n != 0u && m->ep_out_stalled[n])
    {
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_USB, 0u, 0u);
    }

  if (n != 0u && m->fail_ep_rx_count > 0u)
    {
      m->fail_ep_rx_count--;
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_USB, 0u, 0u);
    }

  m->ep_out_armed[n] = true;
  m->ep_out_buf[n] = buf;
  m->ep_out_max[n] = max_len;
  return OS_RESULT_OK;
}

static void mudc_ep_abort(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  mock_udc *m = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  if (os_usb_ep_is_in(ep_addr))
    {
      m->ep_in_busy[n] = false;
      m->ep_in_abort_count[n]++;
    }
  else
    {
      m->ep_out_armed[n] = false;
      m->ep_out_abort_count[n]++;
    }
}

static const os_usb_udc_backend_ops g_mudc_ops =
{
  .start         = mudc_start,
  .stop          = mudc_stop,
  .set_address   = mudc_set_address,
  .ep0_arm_setup = mudc_arm_setup,
  .ep_open       = mudc_ep_open,
  .ep_close      = mudc_ep_close,
  .ep_stall      = mudc_ep_stall,
  .ep_is_stalled = mudc_ep_is_stalled,
  .ep_tx_irq     = mudc_ep_tx_irq,
  .ep_rx_irq     = mudc_ep_rx_irq,
  .ep_tx_dma     = NULL,
  .ep_rx_dma     = NULL,
  .ep_abort      = mudc_ep_abort
};

/* =========================================================================
 * Static Test Device Fixtures & Descriptors
 * ========================================================================= */

static const uint8_t k_dev_desc[18] =
{
  18u, 0x01u, 0x00u, 0x02u, 0xEFu, 0x02u, 0x01u, 64u,
  0x09u, 0x12u, 0x30u, 0x72u, 0x00u, 0x01u, 1u, 2u, 3u, 1u
};

static const uint8_t k_dev_qual_desc[10] =
{
  10u, 0x06u, 0x00u, 0x02u, 0xEFu, 0x02u, 0x01u, 64u, 1u, 0u
};

static const uint8_t k_cfg_desc[9] =
{
  9u, 0x02u, 9u, 0u, 2u, 1u, 0u, 0xC0u, 125u
};

static const uint8_t k_str_table[] =
{
  4u, 0x03u, 0x09u, 0x04u,
  6u, 0x03u, 'I', 0u, 'C', 0u,
  6u, 0x03u, 'N', 0u, 'C', 0u,
  6u, 0x03u, '0', 0u, '1', 0u
};

static const uint8_t k_valid_mac[6] = { 0x02u, 0x49u, 0x43u, 0x53u, 0x72u, 0x30u };

static _Alignas(32) uint8_t g_ep0_buf[512];
static _Alignas(32) uint8_t g_setup_dma_buf[32];
static _Alignas(32) uint8_t g_ntb_rx_buf[2048];
static _Alignas(32) uint8_t g_ntb_tx_buf[2048];
static _Alignas(32) uint8_t g_notify_buf[32];

static os_usb_dev_instance g_usb_dev_inst;
static os_usb_net_instance g_usb_net_inst;

static os_usb_dev_family_config_t g_usb_dev_cfg;
static os_usb_net_family_config_t g_usb_net_cfg;

static os_device_desc g_devs[2];
static os_alias_entry g_aliases[2];
static os_platform_boot_desc g_boot_desc;

static os_result mock_udc_probe(const os_device_desc *dev)
{
  os_result res;
  memset(&g_udc, 0, sizeof(g_udc));
  g_udc.base.ops = &g_mudc_ops;
  res = os_usb_dev_register_device(dev, &g_udc.base);
  g_udc.port = (res.code == OS_OK)
                 ? __atomic_load_n(&g_udc.base.owner, __ATOMIC_ACQUIRE)
                 : NULL;
  return res.code == OS_OK && g_udc.port != NULL
           ? OS_RESULT_OK
           : os_typed_res(OS_IO_ERROR, OS_DOMAIN_USB, 0u, 0u);
}

static void init_fixture(bool hs_capable)
{
  os_platform_reset();
  os_usb_net_family_reset();
  os_usb_dev_family_reset();

  memset(&g_usb_dev_inst, 0, sizeof(g_usb_dev_inst));
  memset(&g_usb_net_inst, 0, sizeof(g_usb_net_inst));
  memset(&g_usb_dev_cfg, 0, sizeof(g_usb_dev_cfg));
  memset(&g_usb_net_cfg, 0, sizeof(g_usb_net_cfg));
  memset(g_devs, 0, sizeof(g_devs));
  memset(g_aliases, 0, sizeof(g_aliases));
  memset(&g_boot_desc, 0, sizeof(g_boot_desc));

  g_usb_dev_cfg.device_desc.data = k_dev_desc;
  g_usb_dev_cfg.device_desc.len = sizeof(k_dev_desc);
  g_usb_dev_cfg.fs_config_desc.data = k_cfg_desc;
  g_usb_dev_cfg.fs_config_desc.len = sizeof(k_cfg_desc);
  if (hs_capable)
    {
      g_usb_dev_cfg.device_qualifier_desc.data = k_dev_qual_desc;
      g_usb_dev_cfg.device_qualifier_desc.len = sizeof(k_dev_qual_desc);
      g_usb_dev_cfg.hs_config_desc.data = k_cfg_desc;
      g_usb_dev_cfg.hs_config_desc.len = sizeof(k_cfg_desc);
    }
  g_usb_dev_cfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  g_usb_dev_cfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  g_usb_dev_cfg.string_table.data = k_str_table;
  g_usb_dev_cfg.string_table.len = sizeof(k_str_table);
  g_usb_dev_cfg.ep0_buf = g_ep0_buf;
  g_usb_dev_cfg.ep0_buf_bytes = sizeof(g_ep0_buf);
  g_usb_dev_cfg.setup_dma_buf = g_setup_dma_buf;
  g_usb_dev_cfg.setup_dma_buf_bytes = sizeof(g_setup_dma_buf);
  g_usb_dev_cfg.max_endpoints = 9u;
  g_usb_dev_cfg.hs_capable = hs_capable;

  g_usb_net_cfg.netif_prefix = "usb";
  g_usb_net_cfg.mac.data = k_valid_mac;
  g_usb_net_cfg.mac.len = sizeof(k_valid_mac);
  g_usb_net_cfg.ntb_rx_buf = g_ntb_rx_buf;
  g_usb_net_cfg.ntb_rx_bytes = sizeof(g_ntb_rx_buf);
  g_usb_net_cfg.ntb_tx_buf = g_ntb_tx_buf;
  g_usb_net_cfg.ntb_tx_bytes = sizeof(g_ntb_tx_buf);
  g_usb_net_cfg.notify_buf = g_notify_buf;
  g_usb_net_cfg.notify_buf_bytes = sizeof(g_notify_buf);
  g_usb_net_cfg.ntb_in_max_bytes = 2048u;
  g_usb_net_cfg.ntb_out_max_bytes = 2048u;
  g_usb_net_cfg.fs_mps = OS_USB_FS_BULK_MPS;
  g_usb_net_cfg.hs_mps = hs_capable ? OS_USB_HS_BULK_MPS : OS_USB_FS_BULK_MPS;
  g_usb_net_cfg.first_interface = NCM_COMM_IF;
  g_usb_net_cfg.interface_count = 2u;
  g_usb_net_cfg.ep_int_in = NCM_EP_INT_NUM;
  g_usb_net_cfg.ep_bulk_in = NCM_EP_BULK_NUM;
  g_usb_net_cfg.ep_bulk_out = NCM_EP_BULK_NUM;

  g_devs[0].name = "usb0";
  g_devs[0].family = OS_FAMILY_USB_DEV;
  g_devs[0].init_level = OS_INIT_LEVEL_BUS;
  g_devs[0].runtime = (uint8_t *)&g_usb_dev_inst;
  g_devs[0].family_config = (uint8_t *)&g_usb_dev_cfg;
  g_devs[0].state = OS_DEVICE_STATE_READY;

  g_devs[1].name = "usb_net0";
  g_devs[1].family = OS_FAMILY_USB_NET;
  g_devs[1].init_level = OS_INIT_LEVEL_EXTERNAL;
  g_devs[1].parent = &g_devs[0];
  g_devs[1].runtime = (uint8_t *)&g_usb_net_inst;
  g_devs[1].family_config = (uint8_t *)&g_usb_net_cfg;
  g_devs[1].hw_config = NULL;
  g_devs[1].state = OS_DEVICE_STATE_READY;

  g_aliases[0].alias = "usb0";
  g_aliases[0].family = OS_FAMILY_USB_DEV;
  g_aliases[0].target = &g_devs[0];

  g_aliases[1].alias = "usb_net0";
  g_aliases[1].family = OS_FAMILY_USB_NET;
  g_aliases[1].target = &g_devs[1];
}

/* =========================================================================
 * EP0 Control Transfer & Bulk Helpers
 * ========================================================================= */

static void send_ep0_in_setup(uint8_t bm_req, uint8_t b_req,
                              uint16_t w_val, uint16_t w_idx, uint16_t w_len)
{
  uint8_t raw[8];
  raw[0] = bm_req;
  raw[1] = b_req;
  os_usb_put_le16(&raw[2], w_val);
  os_usb_put_le16(&raw[4], w_idx);
  os_usb_put_le16(&raw[6], w_len);

  g_udc.ep0_in_len = 0u;
  g_udc.ep0_stalled = false;
  g_udc.ep0_status_in_count = 0u;

  os_usb_udc_on_setup(g_udc.port, raw);
  while (g_udc.ep_in_busy[0])
    {
      uint32_t sent = g_udc.ep_in_last_len[0];
      g_udc.ep_in_busy[0] = false;
      os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), sent);
    }
  if (g_udc.ep_out_armed[0])
    {
      g_udc.ep_out_armed[0] = false;
      os_usb_udc_on_ep_out_done(g_udc.port, os_usb_ep_addr_out(0u), 0u);
    }
}

static void send_ep0_out_setup(uint8_t bm_req, uint8_t b_req,
                               uint16_t w_val, uint16_t w_idx,
                               const uint8_t *data, uint16_t w_len)
{
  uint8_t raw[8];
  raw[0] = bm_req;
  raw[1] = b_req;
  os_usb_put_le16(&raw[2], w_val);
  os_usb_put_le16(&raw[4], w_idx);
  os_usb_put_le16(&raw[6], w_len);

  g_udc.ep0_in_len = 0u;
  g_udc.ep0_stalled = false;
  g_udc.ep0_status_in_count = 0u;

  os_usb_udc_on_setup(g_udc.port, raw);
  if (w_len > 0u && g_udc.ep_out_armed[0] && g_udc.ep_out_buf[0] != NULL)
    {
      memcpy(g_udc.ep_out_buf[0], data, w_len);
      g_udc.ep_out_armed[0] = false;
      os_usb_udc_on_ep_out_done(g_udc.port, os_usb_ep_addr_out(0u), w_len);
    }
  if (g_udc.ep_in_busy[0])
    {
      uint32_t sent = g_udc.ep_in_last_len[0];
      g_udc.ep_in_busy[0] = false;
      os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), sent);
    }
}

static void complete_ep_in(uint8_t ep_addr)
{
  uint8_t n = os_usb_ep_num(ep_addr);
  if (g_udc.ep_in_busy[n])
    {
      uint32_t len = g_udc.ep_in_last_len[n];
      g_udc.ep_in_busy[n] = false;
      os_usb_udc_on_ep_in_done(g_udc.port, ep_addr, len);
    }
}

static void inject_bulk_out_chunk(const uint8_t *chunk, uint32_t len)
{
  if (!g_udc.ep_out_armed[NCM_EP_BULK_NUM])
    {
      return;
    }
  if (len > 0u && chunk != NULL && len <= g_udc.ep_out_max[NCM_EP_BULK_NUM])
    {
      memcpy(g_udc.ep_out_buf[NCM_EP_BULK_NUM], chunk, len);
    }
  g_udc.ep_out_armed[NCM_EP_BULK_NUM] = false;
  os_usb_udc_on_ep_out_done(g_udc.port, NCM_EP_OUT_ADDR, len);
}

static void inject_bulk_out(const uint8_t *ntb, uint32_t len)
{
  uint32_t off = 0u;

  if (!g_udc.ep_out_armed[NCM_EP_BULK_NUM])
    {
      return;
    }

  if (len == 0u)
    {
      inject_bulk_out_chunk(NULL, 0u);
      return;
    }

  while (off < len && g_udc.ep_out_armed[NCM_EP_BULK_NUM])
    {
      uint32_t max_len = g_udc.ep_out_max[NCM_EP_BULK_NUM];
      uint32_t rem = len - off;
      uint32_t chunk = (max_len > 0u && rem > max_len) ? max_len : rem;
      inject_bulk_out_chunk(ntb + off, chunk);
      off += chunk;
    }
}

typedef struct test_net_cb_ctx
{
  os_usb_net_listener listener;
  uint32_t            up_count;
  uint32_t            down_count;
  uint32_t            last_events;
} test_net_cb_ctx;

static void on_net_ev(os_usb_net_listener *self, uint32_t events)
{
  test_net_cb_ctx *ctx = OS_CONTAINER_OF(self, test_net_cb_ctx, listener);
  ctx->last_events = events;
  if ((events & OS_USB_NET_EV_LINK_UP) != 0u)
    {
      ctx->up_count++;
    }
  if ((events & OS_USB_NET_EV_LINK_DOWN) != 0u)
    {
      ctx->down_count++;
    }
}

/* =========================================================================
 * Helper: Build a Valid Single- or Multi-Frame NTB-16
 * ========================================================================= */

static uint32_t build_valid_ntb16_multi(uint8_t *out,
                                        uint32_t cap,
                                        uint16_t seq,
                                        const uint8_t *const *frames,
                                        const uint16_t *lens,
                                        uint32_t frame_count)
{
  uint16_t ndp_len = (uint16_t)(8u + (frame_count + 1u) * 4u);
  uint16_t payload_off = (uint16_t)((12u + ndp_len + 3u) & ~3u);
  uint32_t cur = payload_off;
  uint32_t i;

  memset(out, 0, cap);

  /* NDP16 at offset 12 */
  os_usb_put_le32(&out[12], OS_USB_NCM_NDP16_NOCRC_SIG);
  os_usb_put_le16(&out[16], ndp_len);
  os_usb_put_le16(&out[18], 0u);

  for (i = 0u; i < frame_count; i++)
    {
      uint32_t aligned = (cur + 3u) & ~3u;
      memcpy(out + aligned, frames[i], lens[i]);
      os_usb_put_le16(&out[20u + i * 4u], (uint16_t)aligned);
      os_usb_put_le16(&out[22u + i * 4u], lens[i]);
      cur = aligned + lens[i];
    }

  /* Terminator entry {0, 0} */
  os_usb_put_le16(&out[20u + frame_count * 4u], 0u);
  os_usb_put_le16(&out[22u + frame_count * 4u], 0u);

  /* NTH16 at offset 0 */
  os_usb_put_le32(&out[0], OS_USB_NCM_NTH16_SIG);
  os_usb_put_le16(&out[4], OS_USB_NCM_NTH16_LEN);
  os_usb_put_le16(&out[6], seq);
  os_usb_put_le16(&out[8], (uint16_t)cur);
  os_usb_put_le16(&out[10], OS_USB_NCM_NTH16_LEN);
  return cur;
}

/* =========================================================================
 * Dual-Speed Core Test Suite (FS 64B & HS 512B)
 * ========================================================================= */

static int run_speed_suite(os_usb_speed speed)
{
  bool is_hs = (speed == OS_USB_SPEED_HIGH);
  uint16_t exp_mps = is_hs ? OS_USB_HS_BULK_MPS : OS_USB_FS_BULK_MPS;
  uint32_t exp_bps = is_hs ? OS_USB_NCM_HS_LINK_BPS : OS_USB_NCM_FS_LINK_BPS;
  os_usb_net_info info;
  os_usb_net_state state;
  os_netdev_host_bridge_stats bstats;
  test_net_cb_ctx cb_ctx;
  os_netdev_host_pkt pkt1;
  os_netdev_host_pkt pkt2;
  os_netdev_host_pkt rx_out;
  uint8_t ntb_buf[2048];
  uint32_t ntb_len;
  uint8_t size_le[4];
  os_result res;

  init_fixture(is_hs);
  TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], g_devs[1].hw_config).code == OS_OK);

  /* Verify bridge registered with "%s%%d" -> "usb0" and distinct DEVICE MAC
   * (Host MAC = k_valid_mac via iMACAddress, Device MAC = Host MAC ^ 0x01).
   */
  TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge, &bstats));
  TEST_CHECK(bstats.registered);
  TEST_CHECK(!bstats.carrier_on);
  TEST_CHECK(!bstats.ifup);
  TEST_CHECK(strcmp(bstats.ifname, "usb0") == 0);
  TEST_CHECK(os_netdev_bridge_host_ifup(&g_usb_net_inst.port.bridge) == 0);
  {
    uint8_t expected_dev_mac[6];
    memcpy(expected_dev_mac, k_valid_mac, 6u);
    expected_dev_mac[5] ^= 0x01u;
    TEST_CHECK(memcmp(bstats.mac, expected_dev_mac, 6u) == 0);
    TEST_CHECK(memcmp(bstats.mac, k_valid_mac, 6u) != 0);
  }

  /* Open public observational handle via os_usb_net_open_device() */
  os_usb_net net_h = OS_USB_NET_INVALID;
  TEST_CHECK(os_usb_net_open_device(&g_devs[1], &net_h).code == OS_OK);

  memset(&cb_ctx, 0, sizeof(cb_ctx));
  cb_ctx.listener.on_event = on_net_ev;
  TEST_CHECK(os_usb_net_set_listener(net_h, &cb_ctx.listener,
                                     OS_USB_NET_EV_ALL).code == OS_OK);

  /* Explicit connect (USB-DEC-3: starts soft-disconnected after probe) */
  {
    os_usb_dev dev_h = OS_USB_DEV_INVALID;
    TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &dev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(dev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(dev_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }
  TEST_CHECK(g_udc.started);

  /* Simulate USB Reset -> EnumDone(FS/HS) -> SET_CONFIGURATION(1) */
  os_usb_udc_on_reset(g_udc.port, speed);
  send_ep0_out_setup(0x00u, OS_USB_REQ_SET_ADDRESS, 5u, 0u, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled && g_udc.address == 5u);
  send_ep0_out_setup(0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);

  /* After SET_CONFIGURATION: Int IN open, Bulk EPs still closed (Alt 0) */
  TEST_CHECK(g_udc.ep_in_open[NCM_EP_INT_NUM]);
  TEST_CHECK(!g_udc.ep_in_open[NCM_EP_BULK_NUM]);
  TEST_CHECK(!g_udc.ep_out_open[NCM_EP_BULK_NUM]);

  /* 1. GET_NTB_PARAMETERS (0x80) 28-byte Win11 usbncm.sys assertions */
  send_ep0_in_setup(0xA1u, OS_USB_CDC_REQ_GET_NTB_PARAMETERS,
                    0u, NCM_COMM_IF, 28u);
  TEST_CHECK(!g_udc.ep0_stalled);
  TEST_CHECK(g_udc.ep0_in_len == 28u);
  TEST_CHECK(os_usb_get_le16(&g_udc.ep0_in_buf[0]) == 28u);
  TEST_CHECK(os_usb_get_le16(&g_udc.ep0_in_buf[2]) == 0x0001u); /* NTB-16 */
  TEST_CHECK(os_usb_get_le32(&g_udc.ep0_in_buf[4]) == 2048u);   /* dwNtbInMaxSize */
  TEST_CHECK(os_usb_get_le16(&g_udc.ep0_in_buf[8]) == 4u);      /* wNdpInDivisor */
  TEST_CHECK(os_usb_get_le16(&g_udc.ep0_in_buf[10]) == 0u);     /* wNdpInPayloadRemainder */
  TEST_CHECK(os_usb_get_le16(&g_udc.ep0_in_buf[12]) == 4u);     /* wNdpInAlignment */
  TEST_CHECK(os_usb_get_le32(&g_udc.ep0_in_buf[16]) == 2048u);  /* dwNtbOutMaxSize */
  TEST_CHECK(os_usb_get_le16(&g_udc.ep0_in_buf[20]) == 4u);     /* wNdpOutDivisor */
  TEST_CHECK(os_usb_get_le16(&g_udc.ep0_in_buf[22]) == 0u);     /* wNdpOutPayloadRemainder */
  TEST_CHECK(os_usb_get_le16(&g_udc.ep0_in_buf[24]) == 4u);     /* wNdpOutAlignment */
  TEST_CHECK(os_usb_get_le16(&g_udc.ep0_in_buf[26]) ==
             (uint16_t)OS_USB_NET_MAX_RX_DATAGRAMS);            /* wNtbOutMaxDatagrams */

  /* GET_NET_ADDRESS returns HOST MAC (k_valid_mac), distinct from device MAC */
  send_ep0_in_setup(0xA1u, OS_USB_CDC_REQ_GET_NET_ADDRESS, 0u, NCM_COMM_IF, 6u);
  TEST_CHECK(!g_udc.ep0_stalled && g_udc.ep0_in_len == 6u &&
             memcmp(g_udc.ep0_in_buf, k_valid_mac, 6u) == 0 &&
             memcmp(g_udc.ep0_in_buf, bstats.mac, 6u) != 0);

  /* GET/SET_NTB_FORMAT: 0 OK, 1 STALL */
  send_ep0_in_setup(0xA1u, OS_USB_CDC_REQ_GET_NTB_FORMAT, 0u, NCM_COMM_IF, 2u);
  TEST_CHECK(!g_udc.ep0_stalled && g_udc.ep0_in_len == 2u &&
             os_usb_get_le16(g_udc.ep0_in_buf) == 0u);
  send_ep0_out_setup(0x21u, OS_USB_CDC_REQ_SET_NTB_FORMAT, 0u, NCM_COMM_IF, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);
  send_ep0_out_setup(0x21u, OS_USB_CDC_REQ_SET_NTB_FORMAT, 1u, NCM_COMM_IF, NULL, 0u);
  TEST_CHECK(g_udc.ep0_stalled);

  /* GET/SET_NTB_INPUT_SIZE: 2048 OK, <2048 or >max STALL */
  send_ep0_in_setup(0xA1u, OS_USB_CDC_REQ_GET_NTB_INPUT_SIZE, 0u, NCM_COMM_IF, 4u);
  TEST_CHECK(!g_udc.ep0_stalled && g_udc.ep0_in_len == 4u &&
             os_usb_get_le32(g_udc.ep0_in_buf) == 2048u);
  os_usb_put_le32(size_le, 1024u);
  send_ep0_out_setup(0x21u, OS_USB_CDC_REQ_SET_NTB_INPUT_SIZE, 0u, NCM_COMM_IF, size_le, 4u);
  TEST_CHECK(g_udc.ep0_stalled);
  os_usb_put_le32(size_le, 4096u);
  send_ep0_out_setup(0x21u, OS_USB_CDC_REQ_SET_NTB_INPUT_SIZE, 0u, NCM_COMM_IF, size_le, 4u);
  TEST_CHECK(g_udc.ep0_stalled);
  os_usb_put_le32(size_le, 2048u);
  send_ep0_out_setup(0x21u, OS_USB_CDC_REQ_SET_NTB_INPUT_SIZE, 0u, NCM_COMM_IF, size_le, 4u);
  TEST_CHECK(!g_udc.ep0_stalled);

  /* SET_ETHERNET_PACKET_FILTER (0x43): silent ACK */
  send_ep0_out_setup(0x21u, OS_USB_CDC_REQ_SET_ETH_PACKET_FILTER, 0x000Fu, NCM_COMM_IF, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);

  /* Transmit while Link Down (Alt 0) -> MUST return -EBUSY and NOT free pkt */
  memset(&pkt1, 0, sizeof(pkt1));
  pkt1.len = 60u;
  pkt1.freed = false;
  TEST_CHECK(os_netdev_bridge_host_transmit(&g_usb_net_inst.port.bridge, &pkt1) == -EBUSY);
  TEST_CHECK(!pkt1.freed);

  /* 2. Switch Data IF to Alt 1 -> Bulk EPs opened, CONNECTION_SPEED_CHANGE -> NETWORK_CONNECTION(1) */
  g_udc.tx_log_count = 0u;
  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 1u, NCM_DATA_IF, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);
  TEST_CHECK(g_udc.ep_in_open[NCM_EP_BULK_NUM] && g_udc.ep_in_mps[NCM_EP_BULK_NUM] == exp_mps);
  TEST_CHECK(g_udc.ep_out_open[NCM_EP_BULK_NUM] && g_udc.ep_out_mps[NCM_EP_BULK_NUM] == exp_mps);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == exp_mps);
  TEST_CHECK(cb_ctx.up_count == 1u && cb_ctx.down_count == 0u);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge, &bstats));
  TEST_CHECK(bstats.carrier_on && bstats.carrier_on_count == 1u);

  /* GET_INTERFACE confirms Alt 1 */
  send_ep0_in_setup(0x81u, OS_USB_REQ_GET_INTERFACE, 0u, NCM_DATA_IF, 1u);
  TEST_CHECK(!g_udc.ep0_stalled && g_udc.ep0_in_len == 1u && g_udc.ep0_in_buf[0] == 1u);

  /* Verify 1st notification: 16B CONNECTION_SPEED_CHANGE */
  TEST_CHECK(g_udc.tx_log_count == 1u);
  TEST_CHECK(g_udc.tx_log[0].ep_in == NCM_EP_INT_ADDR);
  TEST_CHECK(g_udc.tx_log[0].len == 16u);
  TEST_CHECK(g_udc.tx_log[0].data[0] == 0xA1u);
  TEST_CHECK(g_udc.tx_log[0].data[1] == OS_USB_CDC_NOTIF_CONN_SPEED_CHANGE);
  TEST_CHECK(os_usb_get_le32(&g_udc.tx_log[0].data[8]) == exp_bps);
  TEST_CHECK(os_usb_get_le32(&g_udc.tx_log[0].data[12]) == exp_bps);

  /* Complete 1st Int IN -> triggers 2nd notification: 8B NETWORK_CONNECTION(1) */
  complete_ep_in(NCM_EP_INT_ADDR);
  TEST_CHECK(g_udc.tx_log_count == 2u);
  TEST_CHECK(g_udc.tx_log[1].ep_in == NCM_EP_INT_ADDR);
  TEST_CHECK(g_udc.tx_log[1].len == 8u);
  TEST_CHECK(g_udc.tx_log[1].data[0] == 0xA1u);
  TEST_CHECK(g_udc.tx_log[1].data[1] == OS_USB_CDC_NOTIF_NETWORK_CONNECTION);
  TEST_CHECK(os_usb_get_le16(&g_udc.tx_log[1].data[2]) == 1u);
  TEST_CHECK(os_usb_get_le16(&g_udc.tx_log[1].data[4]) == NCM_COMM_IF);
  complete_ep_in(NCM_EP_INT_ADDR);

  /* 3. TX NTB-16 packing + quota=1 deferred reclaim + busy -EBUSY + txdone retry */
  g_udc.tx_log_count = 0u;
  g_udc.bulk_zlp_count = 0u;
  memset(&pkt1, 0, sizeof(pkt1));
  pkt1.len = 60u;
  for (uint32_t i = 0u; i < pkt1.len; i++)
    {
      pkt1.data[i] = (uint8_t)(0xA0u + (i & 0x1Fu));
    }

  TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge, &bstats));
  TEST_CHECK(bstats.tx_quota == 1);

  TEST_CHECK(os_netdev_bridge_host_transmit(&g_usb_net_inst.port.bridge, &pkt1) == 0);
  /* P1 #3: Packet stays owned by lower half (quota=0, !freed) until Bulk IN completes */
  TEST_CHECK(!pkt1.freed);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge, &bstats));
  TEST_CHECK(bstats.tx_inflight_count == 1u && bstats.tx_reclaim_pending == 0u && bstats.tx_quota == 0);
  /* Premature reclaim while Bulk IN still in flight MUST NOT free pkt1 */
  os_netdev_bridge_host_reclaim(&g_usb_net_inst.port.bridge);
  TEST_CHECK(!pkt1.freed);
  TEST_CHECK(g_udc.tx_log_count == 1u);
  TEST_CHECK(g_udc.tx_log[0].ep_in == NCM_EP_IN_ADDR);
  TEST_CHECK(g_udc.tx_log[0].len == 28u + 60u);
  TEST_CHECK(os_usb_get_le32(&g_udc.tx_log[0].data[0]) == OS_USB_NCM_NTH16_SIG);
  TEST_CHECK(os_usb_get_le16(&g_udc.tx_log[0].data[6]) == 0u); /* seq 0 */
  TEST_CHECK(os_usb_get_le16(&g_udc.tx_log[0].data[8]) == 88u);
  TEST_CHECK(os_usb_get_le16(&g_udc.tx_log[0].data[10]) == 12u);
  TEST_CHECK(os_usb_get_le32(&g_udc.tx_log[0].data[12]) == OS_USB_NCM_NDP16_NOCRC_SIG);
  TEST_CHECK(os_usb_get_le16(&g_udc.tx_log[0].data[20]) == 28u);
  TEST_CHECK(os_usb_get_le16(&g_udc.tx_log[0].data[22]) == 60u);
  TEST_CHECK(memcmp(&g_udc.tx_log[0].data[28], pkt1.data, 60u) == 0);

  /* While pkt1 Bulk IN is still in flight, pkt2 MUST get -EBUSY and NOT be freed! */
  memset(&pkt2, 0, sizeof(pkt2));
  pkt2.len = (uint32_t)(exp_mps - 28u); /* exact active_mps NTB -> tests auto ZLP! */
  for (uint32_t i = 0u; i < pkt2.len; i++)
    {
      pkt2.data[i] = (uint8_t)(0x55u ^ (i & 0xFFu));
    }
  TEST_CHECK(os_netdev_bridge_host_transmit(&g_usb_net_inst.port.bridge, &pkt2) == -EBUSY);
  TEST_CHECK(!pkt2.freed);

  /* Complete pkt1 -> fires txdone & marks reclaim ready -> reclaim frees pkt1 & restores quota=1! */
  complete_ep_in(NCM_EP_IN_ADDR);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge, &bstats));
  TEST_CHECK(bstats.txdone_count == 1u && bstats.tx_reclaim_pending == 1u && !pkt1.freed);
  os_netdev_bridge_host_reclaim(&g_usb_net_inst.port.bridge);
  TEST_CHECK(pkt1.freed);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge, &bstats));
  TEST_CHECK(bstats.tx_inflight_count == 0u && bstats.tx_quota == 1 && bstats.tx_reclaim_count == 1u);

  TEST_CHECK(os_netdev_bridge_host_transmit(&g_usb_net_inst.port.bridge, &pkt2) == 0);
  TEST_CHECK(!pkt2.freed);
  TEST_CHECK(g_udc.tx_log_count == 2u);
  TEST_CHECK(g_udc.tx_log[1].len == exp_mps);
  TEST_CHECK(os_usb_get_le16(&g_udc.tx_log[1].data[6]) == 1u); /* seq 1 */
  /* Complete data packet -> automatically submits ZLP (pkt2 still in flight)! */
  complete_ep_in(NCM_EP_IN_ADDR);
  TEST_CHECK(g_udc.bulk_zlp_count == 1u);
  TEST_CHECK(g_udc.ep_in_busy[NCM_EP_BULK_NUM]);
  os_netdev_bridge_host_reclaim(&g_usb_net_inst.port.bridge);
  TEST_CHECK(!pkt2.freed);
  /* Complete ZLP -> fires txdone #2 -> reclaim frees pkt2! */
  complete_ep_in(NCM_EP_IN_ADDR);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge, &bstats));
  TEST_CHECK(bstats.txdone_count == 2u && bstats.tx_reclaim_pending == 1u);
  os_netdev_bridge_host_reclaim(&g_usb_net_inst.port.bridge);
  TEST_CHECK(pkt2.freed);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge, &bstats));
  TEST_CHECK(bstats.tx_quota == 1 && bstats.tx_reclaim_count == 2u);

  /* 4. RX NTB-16 multi-frame unpacking (3 frames in 1 NTB) */
  {
    uint8_t f0[64], f1[128], f2[42];
    const uint8_t *frames[3] = { f0, f1, f2 };
    uint16_t flens[3] = { sizeof(f0), sizeof(f1), sizeof(f2) };
    memset(f0, 0x11, sizeof(f0));
    memset(f1, 0x22, sizeof(f1));
    memset(f2, 0x33, sizeof(f2));

    ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 7u,
                                      frames, flens, 3u);
    TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
    inject_bulk_out(ntb_buf, ntb_len);

    /* Bulk OUT stays paused (backpressure) until all 3 frames are consumed */
    TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
    TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge, &bstats));
    TEST_CHECK(bstats.rxready_count == 1u);

    TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
    TEST_CHECK(rx_out.len == sizeof(f0) && memcmp(rx_out.data, f0, sizeof(f0)) == 0);
    TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

    TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
    TEST_CHECK(rx_out.len == sizeof(f1) && memcmp(rx_out.data, f1, sizeof(f1)) == 0);
    TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

    TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
    TEST_CHECK(rx_out.len == sizeof(f2) && memcmp(rx_out.data, f2, sizeof(f2)) == 0);
    /* All 3 consumed -> Bulk OUT immediately re-armed! */
    TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
    TEST_CHECK(!os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));

    /* 4b. P1 #4 regression: RX alloc failure in multi-frame NTB MUST keep
     * draining remaining datagrams and NEVER wedge Bulk OUT!
     */
    ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 8u,
                                      frames, flens, 3u);
    inject_bulk_out(ntb_buf, ntb_len);
    TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
    /* Fail alloc on frame 0 only -> receive() MUST skip f0 and immediately return f1! */
    os_netdev_bridge_host_fail_next_rx_alloc(&g_usb_net_inst.port.bridge, 1u);
    TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
    TEST_CHECK(rx_out.len == sizeof(f1) && memcmp(rx_out.data, f1, sizeof(f1)) == 0);
    TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
    TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
    TEST_CHECK(rx_out.len == sizeof(f2) && memcmp(rx_out.data, f2, sizeof(f2)) == 0);
    TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

    /* Fail alloc on ALL 3 frames -> single receive() drains all 3 & re-arms Bulk OUT! */
    ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 9u,
                                      frames, flens, 3u);
    inject_bulk_out(ntb_buf, ntb_len);
    TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
    os_netdev_bridge_host_fail_next_rx_alloc(&g_usb_net_inst.port.bridge, 3u);
    TEST_CHECK(!os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
    TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  }

  /* 5. Malformed NTB-16 fuzz/negative injection (zero OOB under ASan!) */
  {
    uint32_t expected_malformed = 0u;

    /* 5a. Truncated (<12B) */
    uint8_t tiny[8] = { 'N', 'C', 'M', 'H', 12u, 0u, 0u, 0u };
    inject_bulk_out(tiny, sizeof(tiny));
    expected_malformed++;
    TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

    /* 5b. Wrong NTH16 signature */
    memset(ntb_buf, 0, 64u);
    os_usb_put_le32(&ntb_buf[0], 0xDEADBEEFu);
    os_usb_put_le16(&ntb_buf[4], 12u);
    os_usb_put_le16(&ntb_buf[8], 64u);
    os_usb_put_le16(&ntb_buf[10], 12u);
    inject_bulk_out(ntb_buf, 64u);
    expected_malformed++;
    TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

    /* 5c. wBlockLength > rx_len (short Stage 1 packet < active_mps) */
    memset(ntb_buf, 0, 48u);
    os_usb_put_le32(&ntb_buf[0], OS_USB_NCM_NTH16_SIG);
    os_usb_put_le16(&ntb_buf[4], 12u);
    os_usb_put_le16(&ntb_buf[8], 500u);
    os_usb_put_le16(&ntb_buf[10], 12u);
    inject_bulk_out(ntb_buf, 48u);
    expected_malformed++;
    TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

    /* 5d. Misaligned wNdpIndex (13) */
    memset(ntb_buf, 0, 64u);
    os_usb_put_le32(&ntb_buf[0], OS_USB_NCM_NTH16_SIG);
    os_usb_put_le16(&ntb_buf[4], 12u);
    os_usb_put_le16(&ntb_buf[8], 64u);
    os_usb_put_le16(&ntb_buf[10], 13u);
    inject_bulk_out(ntb_buf, 64u);
    expected_malformed++;
    TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

    /* 5e. Out-of-bounds datagram (wDatagramIndex + wDatagramLength > wBlockLength) */
    memset(ntb_buf, 0, 64u);
    os_usb_put_le32(&ntb_buf[0], OS_USB_NCM_NTH16_SIG);
    os_usb_put_le16(&ntb_buf[4], 12u);
    os_usb_put_le16(&ntb_buf[8], 64u);
    os_usb_put_le16(&ntb_buf[10], 12u);
    os_usb_put_le32(&ntb_buf[12], OS_USB_NCM_NDP16_NOCRC_SIG);
    os_usb_put_le16(&ntb_buf[16], 16u);
    os_usb_put_le16(&ntb_buf[18], 0u);
    os_usb_put_le16(&ntb_buf[20], 40u);
    os_usb_put_le16(&ntb_buf[22], 100u); /* 40+100 > 64! */
    inject_bulk_out(ntb_buf, 64u);
    expected_malformed++;
    TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

    /* 5f. Self-looping wNextNdpIndex == 12 (DoS infinite loop attack) */
    memset(ntb_buf, 0, 64u);
    os_usb_put_le32(&ntb_buf[0], OS_USB_NCM_NTH16_SIG);
    os_usb_put_le16(&ntb_buf[4], 12u);
    os_usb_put_le16(&ntb_buf[8], 64u);
    os_usb_put_le16(&ntb_buf[10], 12u);
    os_usb_put_le32(&ntb_buf[12], OS_USB_NCM_NDP16_NOCRC_SIG);
    os_usb_put_le16(&ntb_buf[16], 16u);
    os_usb_put_le16(&ntb_buf[18], 12u); /* SELF-LOOP! */
    inject_bulk_out(ntb_buf, 64u);
    expected_malformed++;
    TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

    /* 5g. 2-node NDP cycle (12 -> 28 -> 12) */
    memset(ntb_buf, 0, 64u);
    os_usb_put_le32(&ntb_buf[0], OS_USB_NCM_NTH16_SIG);
    os_usb_put_le16(&ntb_buf[4], 12u);
    os_usb_put_le16(&ntb_buf[8], 64u);
    os_usb_put_le16(&ntb_buf[10], 12u);
    os_usb_put_le32(&ntb_buf[12], OS_USB_NCM_NDP16_NOCRC_SIG);
    os_usb_put_le16(&ntb_buf[16], 16u);
    os_usb_put_le16(&ntb_buf[18], 28u);
    os_usb_put_le32(&ntb_buf[28], OS_USB_NCM_NDP16_NOCRC_SIG);
    os_usb_put_le16(&ntb_buf[32], 16u);
    os_usb_put_le16(&ntb_buf[34], 12u); /* CYCLE BACK! */
    inject_bulk_out(ntb_buf, 64u);
    expected_malformed++;
    TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

    /* 5h. Oversized datagram (1515B > 1514B) */
    memset(ntb_buf, 0, 1600u);
    os_usb_put_le32(&ntb_buf[0], OS_USB_NCM_NTH16_SIG);
    os_usb_put_le16(&ntb_buf[4], 12u);
    os_usb_put_le16(&ntb_buf[8], 1600u);
    os_usb_put_le16(&ntb_buf[10], 12u);
    os_usb_put_le32(&ntb_buf[12], OS_USB_NCM_NDP16_NOCRC_SIG);
    os_usb_put_le16(&ntb_buf[16], 16u);
    os_usb_put_le16(&ntb_buf[18], 0u);
    os_usb_put_le16(&ntb_buf[20], 28u);
    os_usb_put_le16(&ntb_buf[22], 1515u);
    inject_bulk_out(ntb_buf, 1600u);
    expected_malformed++;
    TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

    TEST_CHECK(!os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));

    res = os_usb_net_get_state(net_h, &state);
    TEST_CHECK(res.code == OS_OK);
    TEST_CHECK(state.configured && state.link_up && state.netdev_registered);
    TEST_CHECK(state.active_mps == exp_mps && state.active_ntb_in_max == 2048u);
    TEST_CHECK(state.rx_malformed_ntb == expected_malformed);
    TEST_CHECK(state.rx_frames == 5u);
    TEST_CHECK(state.rx_dropped_frames == 4u);
    TEST_CHECK(state.tx_frames == 2u);
    TEST_CHECK(state.tx_ntb_count == 2u);
    TEST_CHECK(state.tx_busy_count >= 1u);
  }

  /* 6. Switch back to Alt 0 WHILE a TX packet is in flight -> MUST signal
   *    txdone & allow reclaim() to return the packet & restore TX quota=1!
   */
  memset(&pkt1, 0, sizeof(pkt1));
  pkt1.len = 60u;
  pkt1.freed = false;
  TEST_CHECK(os_netdev_bridge_host_transmit(&g_usb_net_inst.port.bridge, &pkt1) == 0);
  TEST_CHECK(!pkt1.freed);

  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 0u, NCM_DATA_IF, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);
  TEST_CHECK(!g_udc.ep_in_open[NCM_EP_BULK_NUM]);
  TEST_CHECK(!g_udc.ep_out_open[NCM_EP_BULK_NUM]);
  TEST_CHECK(cb_ctx.down_count == 1u);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge, &bstats));
  TEST_CHECK(!bstats.carrier_on && bstats.carrier_off_count == 1u);
  TEST_CHECK(bstats.tx_reclaim_pending == 1u);
  os_netdev_bridge_host_reclaim(&g_usb_net_inst.port.bridge);
  TEST_CHECK(pkt1.freed);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge, &bstats));
  TEST_CHECK(bstats.tx_quota == 1 && bstats.tx_inflight_count == 0u);

  res = os_usb_net_get_info(net_h, &info);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(strcmp(info.ifname, "usb0") == 0);
  TEST_CHECK(info.mtu == 1500u && info.ntb_in_max_bytes == 2048u &&
             info.ntb_out_max_bytes == 2048u);

  res = os_usb_net_get_state(net_h, &state);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(state.active_mps == exp_mps);
  TEST_CHECK(state.configured && !state.link_up && state.netdev_registered);

  /* Observational close keeps netdev registered */
  TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge, &bstats));
  TEST_CHECK(bstats.registered);
  /* Stale handle rejected */
  TEST_CHECK(os_usb_net_get_info(net_h, &info).code == OS_NOT_FOUND);

  /* 7. Reverse family reset order (child USB_NET before parent USB_DEV) */
  os_usb_net_family_reset();
  os_usb_dev_family_reset();
  os_platform_reset();
  TEST_CHECK(!os_typed_dev_is_ready_acq(
    &((const os_typed_dev_sync *)(uintptr_t)g_usb_net_inst.port.sync_storage)->slot_state));
  TEST_CHECK(!os_netdev_bridge_is_registered(&g_usb_net_inst.port.bridge));
  return 0;
}

/* =========================================================================
 * Gate 6 Negative Probe Tests (netif_prefix & MAC & buffer bounds)
 * ========================================================================= */

static int test_gate6_probe_negatives(void)
{
  static const char *const bad_prefixes[] =
  {
    "",
    "usb%d",
    "usb0",
    "usb-net",
    "abcdefghijk" /* 11 chars > 10 */
  };
  static const uint8_t multicast_mac[6] = { 0x03u, 0x49u, 0x43u, 0x53u, 0x72u, 0x30u };
  static const uint8_t global_mac[6]    = { 0x00u, 0x49u, 0x43u, 0x53u, 0x72u, 0x30u };
  static const uint8_t short_mac[5]     = { 0x02u, 0x49u, 0x43u, 0x53u, 0x72u };
  size_t i;

  for (i = 0u; i < sizeof(bad_prefixes) / sizeof(bad_prefixes[0]); i++)
    {
      init_fixture(false);
      TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
      g_usb_net_cfg.netif_prefix = bad_prefixes[i];
      TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], g_devs[1].hw_config).code == OS_INVALID_ARGUMENT);
    }

  /* Multicast MAC rejected */
  init_fixture(false);
  TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
  g_usb_net_cfg.mac.data = multicast_mac;
  g_usb_net_cfg.mac.len = sizeof(multicast_mac);
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], g_devs[1].hw_config).code == OS_INVALID_ARGUMENT);

  /* Globally unique MAC rejected */
  init_fixture(false);
  TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
  g_usb_net_cfg.mac.data = global_mac;
  g_usb_net_cfg.mac.len = sizeof(global_mac);
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], g_devs[1].hw_config).code == OS_INVALID_ARGUMENT);

  /* Wrong MAC length rejected */
  init_fixture(false);
  TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
  g_usb_net_cfg.mac.data = short_mac;
  g_usb_net_cfg.mac.len = sizeof(short_mac);
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], g_devs[1].hw_config).code == OS_INVALID_ARGUMENT);

  /* Undersized NTB (<2048) rejected */
  init_fixture(false);
  TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
  g_usb_net_cfg.ntb_in_max_bytes = 1024u;
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], g_devs[1].hw_config).code == OS_INVALID_ARGUMENT);

  /* Unaligned RX buffer rejected */
  init_fixture(false);
  TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
  g_usb_net_cfg.ntb_rx_buf = g_ntb_rx_buf + 1u;
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], g_devs[1].hw_config).code == OS_INVALID_ARGUMENT);

  os_usb_net_family_reset();
  os_usb_dev_family_reset();
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Two-Stage NTB-16 Bulk OUT RX & P1-4 Int IN Abort Regression Suites
 * ========================================================================= */

static int bring_up_ncm_link(os_usb_speed speed, os_usb_net *out_handle)
{
  bool is_hs = (speed == OS_USB_SPEED_HIGH);

  init_fixture(is_hs);
  TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], g_devs[1].hw_config).code == OS_OK);
  TEST_CHECK(os_netdev_bridge_host_ifup(&g_usb_net_inst.port.bridge) == 0);

  TEST_CHECK(os_usb_net_open_device(&g_devs[1], out_handle).code == OS_OK);

  {
    os_usb_dev dev_h = OS_USB_DEV_INVALID;
    TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &dev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(dev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(dev_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  os_usb_udc_on_reset(g_udc.port, speed);
  send_ep0_out_setup(0x00u, OS_USB_REQ_SET_ADDRESS, 7u, 0u, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);
  send_ep0_out_setup(0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);

  g_udc.tx_log_count = 0u;
  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 1u, NCM_DATA_IF, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);
  return 0;
}

static void fill_pattern(uint8_t *buf, uint32_t len, uint8_t seed)
{
  uint32_t i;
  for (i = 0u; i < len; i++)
    {
      buf[i] = (uint8_t)(seed + (i * 13u));
    }
}

static int test_two_stage_rx_fs(void)
{
  os_usb_net net_h = OS_USB_NET_INVALID;
  os_usb_net_state state;
  os_netdev_host_pkt rx_out;
  uint8_t ntb_buf[2048];
  uint8_t frame_buf[OS_USB_NET_ETH_MAX_LEN];
  const uint8_t *frame_ptr = frame_buf;
  uint16_t frame_len;
  uint32_t ntb_len;

  if (bring_up_ncm_link(OS_USB_SPEED_FULL, &net_h) != 0)
    {
      return 1;
    }
  complete_ep_in(NCM_EP_INT_ADDR);
  complete_ep_in(NCM_EP_INT_ADDR);

  /* (a1) Exact 2 x 64B = 128B no-ZLP NTB-16 (Win10 ping -l 56 regression) */
  frame_len = 100u; /* 28B NTH16+NDP16 + 100B Eth = 128B exact */
  fill_pattern(frame_buf, frame_len, 0x11u);
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 1u,
                                    &frame_ptr, &frame_len, 1u);
  TEST_CHECK(ntb_len == 128u);

  /* Stage 1 must arm exactly 64B at ntb_rx_buf[0] */
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 64u);

  inject_bulk_out_chunk(ntb_buf, 64u);
  /* Stage 2 must arm exactly 64B at ntb_rx_buf + 64 (zero ZLP wait!) */
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf + 64u);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 64u);
  TEST_CHECK(!os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));

  inject_bulk_out_chunk(ntb_buf + 64u, 64u);
  /* Immediately delivered without waiting for a trailing ZLP */
  TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(rx_out.len == frame_len &&
             memcmp(rx_out.data, frame_buf, frame_len) == 0);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 64u);

  /* (a2) Exact 3 x 64B = 192B no-ZLP NTB-16 (Win10 ping -l 120 regression) */
  frame_len = 164u; /* 28B NTH16+NDP16 + 164B Eth = 192B exact */
  fill_pattern(frame_buf, frame_len, 0x22u);
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 2u,
                                    &frame_ptr, &frame_len, 1u);
  TEST_CHECK(ntb_len == 192u);

  inject_bulk_out_chunk(ntb_buf, 64u);
  /* Stage 2 must arm exactly 128B at ntb_rx_buf + 64 */
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf + 64u);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 128u);

  inject_bulk_out_chunk(ntb_buf + 64u, 128u);
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(rx_out.len == frame_len &&
             memcmp(rx_out.data, frame_buf, frame_len) == 0);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 64u);

  TEST_CHECK(os_usb_net_get_state(net_h, &state).code == OS_OK);
  TEST_CHECK(state.rx_malformed_ntb == 0u && state.rx_frames == 2u);

  /* (b1) Non-64B multiple (104B) two-stage RX + trailing stray ZLP absorption */
  frame_len = 76u; /* 28B + 76B = 104B */
  fill_pattern(frame_buf, frame_len, 0x33u);
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 3u,
                                    &frame_ptr, &frame_len, 1u);
  TEST_CHECK(ntb_len == 104u);

  inject_bulk_out_chunk(ntb_buf, 64u);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf + 64u);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 64u);

  inject_bulk_out_chunk(ntb_buf + 64u, 40u);
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(rx_out.len == frame_len &&
             memcmp(rx_out.data, frame_buf, frame_len) == 0);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             g_udc.ep_out_max[NCM_EP_BULK_NUM] == 64u);

  /* Stray trailing ZLP from Linux/macOS/Win11 host must be silently absorbed */
  inject_bulk_out_chunk(NULL, 0u);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf &&
             g_udc.ep_out_max[NCM_EP_BULK_NUM] == 64u);
  TEST_CHECK(!os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));

  /* (b2) Full-MTU 1544B NTB-16 (1514B Eth + 28B hdr + 2B pad) + stray ZLP + next pkt */
  frame_len = OS_USB_NET_ETH_MAX_LEN; /* 1514B */
  fill_pattern(frame_buf, frame_len, 0x44u);
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 4u,
                                    &frame_ptr, &frame_len, 1u);
  TEST_CHECK(ntb_len == 1542u);
  os_usb_put_le16(&ntb_buf[8], 1544u); /* wBlockLength = 1544B */
  ntb_len = 1544u;

  inject_bulk_out_chunk(ntb_buf, 64u);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf + 64u);
  /* rem = 1544 - 64 = 1480 -> AlignUp(1480, 64) = 1536 */
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 1536u);

  inject_bulk_out_chunk(ntb_buf + 64u, 1480u);
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(rx_out.len == OS_USB_NET_ETH_MAX_LEN &&
             memcmp(rx_out.data, frame_buf, OS_USB_NET_ETH_MAX_LEN) == 0);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             g_udc.ep_out_max[NCM_EP_BULK_NUM] == 64u);

  /* Stray ZLP followed immediately by another valid NTB */
  inject_bulk_out_chunk(NULL, 0u);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             g_udc.ep_out_max[NCM_EP_BULK_NUM] == 64u);

  frame_len = 76u;
  fill_pattern(frame_buf, frame_len, 0x55u);
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 5u,
                                    &frame_ptr, &frame_len, 1u);
  inject_bulk_out(ntb_buf, ntb_len);
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(rx_out.len == frame_len &&
             memcmp(rx_out.data, frame_buf, frame_len) == 0);

  /* Dynamic wBlockLength == 0 (CDC-NCM 1.0 §3.2.1 short-packet terminated NTB) */
  frame_len = 76u;
  fill_pattern(frame_buf, frame_len, 0x66u);
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 6u,
                                    &frame_ptr, &frame_len, 1u);
  os_usb_put_le16(&ntb_buf[8], 0u); /* wBlockLength = 0 */
  inject_bulk_out_chunk(ntb_buf, 64u);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf + 64u);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 2048u - 64u);
  inject_bulk_out_chunk(ntb_buf + 64u, 40u);
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(rx_out.len == frame_len &&
             memcmp(rx_out.data, frame_buf, frame_len) == 0);

  TEST_CHECK(os_usb_net_get_state(net_h, &state).code == OS_OK);
  TEST_CHECK(state.rx_malformed_ntb == 0u && state.rx_frames == 6u);

  /* (d) Truncated Stage 2 NTB recovery (short packet & premature ZLP) */
  memset(ntb_buf, 0, 64u);
  os_usb_put_le32(&ntb_buf[0], OS_USB_NCM_NTH16_SIG);
  os_usb_put_le16(&ntb_buf[4], OS_USB_NCM_NTH16_LEN);
  os_usb_put_le16(&ntb_buf[8], 300u); /* expects 300B */
  os_usb_put_le16(&ntb_buf[10], OS_USB_NCM_NTH16_LEN);
  inject_bulk_out_chunk(ntb_buf, 64u);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf + 64u);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 256u); /* AlignUp(236, 64) */

  /* Deliver truncated Stage 2 chunk (only 40B -> 104B < 300B) */
  inject_bulk_out_chunk(ntb_buf, 40u);
  TEST_CHECK(!os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 64u);

  /* Deliver Stage 1 expecting 192B, then premature Stage 2 ZLP (0B) */
  os_usb_put_le16(&ntb_buf[8], 192u);
  inject_bulk_out_chunk(ntb_buf, 64u);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             g_udc.ep_out_max[NCM_EP_BULK_NUM] == 128u);
  inject_bulk_out_chunk(NULL, 0u);
  TEST_CHECK(!os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf &&
             g_udc.ep_out_max[NCM_EP_BULK_NUM] == 64u);

  TEST_CHECK(os_usb_net_get_state(net_h, &state).code == OS_OK);
  TEST_CHECK(state.rx_malformed_ntb == 2u);

  /* Confirm clean recovery by receiving a valid 128B NTB right afterward */
  frame_len = 100u;
  fill_pattern(frame_buf, frame_len, 0x77u);
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 7u,
                                    &frame_ptr, &frame_len, 1u);
  inject_bulk_out(ntb_buf, ntb_len);
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(rx_out.len == frame_len &&
             memcmp(rx_out.data, frame_buf, frame_len) == 0);
  TEST_CHECK(os_usb_net_get_state(net_h, &state).code == OS_OK);
  TEST_CHECK(state.rx_malformed_ntb == 2u && state.rx_frames == 7u);

  TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_usb_net_family_reset();
  os_usb_dev_family_reset();
  os_platform_reset();
  return 0;
}

static int test_two_stage_rx_hs(void)
{
  os_usb_net net_h = OS_USB_NET_INVALID;
  os_usb_net_state state;
  os_netdev_host_pkt rx_out;
  uint8_t ntb_buf[2048];
  uint8_t frame_buf[OS_USB_NET_ETH_MAX_LEN];
  const uint8_t *frame_ptr = frame_buf;
  uint16_t frame_len;
  uint32_t ntb_len;

  if (bring_up_ncm_link(OS_USB_SPEED_HIGH, &net_h) != 0)
    {
      return 1;
    }
  complete_ep_in(NCM_EP_INT_ADDR);
  complete_ep_in(NCM_EP_INT_ADDR);

  /* (c) HS 512B MPS exact 2 x 512B = 1024B no-ZLP two-stage NTB-16 RX */
  frame_len = 996u; /* 28B NTH16+NDP16 + 996B Eth = 1024B exact */
  fill_pattern(frame_buf, frame_len, 0x88u);
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 10u,
                                    &frame_ptr, &frame_len, 1u);
  TEST_CHECK(ntb_len == 1024u);

  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 512u);

  inject_bulk_out_chunk(ntb_buf, 512u);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf + 512u);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 512u);
  TEST_CHECK(!os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));

  inject_bulk_out_chunk(ntb_buf + 512u, 512u);
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(rx_out.len == frame_len &&
             memcmp(rx_out.data, frame_buf, frame_len) == 0);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf &&
             g_udc.ep_out_max[NCM_EP_BULK_NUM] == 512u);

  /* Truncated Stage 2 in HS (512B + 100B < 1024B) -> malformed & recover */
  memset(ntb_buf, 0, 512u);
  os_usb_put_le32(&ntb_buf[0], OS_USB_NCM_NTH16_SIG);
  os_usb_put_le16(&ntb_buf[4], OS_USB_NCM_NTH16_LEN);
  os_usb_put_le16(&ntb_buf[8], 1024u);
  os_usb_put_le16(&ntb_buf[10], OS_USB_NCM_NTH16_LEN);
  inject_bulk_out_chunk(ntb_buf, 512u);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             g_udc.ep_out_max[NCM_EP_BULK_NUM] == 512u);
  inject_bulk_out_chunk(ntb_buf, 100u);
  TEST_CHECK(!os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             g_udc.ep_out_buf[NCM_EP_BULK_NUM] == g_ntb_rx_buf &&
             g_udc.ep_out_max[NCM_EP_BULK_NUM] == 512u);

  TEST_CHECK(os_usb_net_get_state(net_h, &state).code == OS_OK);
  TEST_CHECK(state.rx_malformed_ntb == 1u && state.rx_frames == 1u);

  TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_usb_net_family_reset();
  os_usb_dev_family_reset();
  os_platform_reset();
  return 0;
}

static int test_int_in_abort_on_alt_switch(void)
{
  os_usb_net net_h = OS_USB_NET_INVALID;
  uint32_t aborts_before;

  /* (e) Unconsumed ep_int_in during Alt 1 -> Alt 0 -> Alt 1 and Alt 1 -> Alt 1 */
  if (bring_up_ncm_link(OS_USB_SPEED_FULL, &net_h) != 0)
    {
      return 1;
    }

  /* Leave 1st SPEED_CHANGE unconsumed on ep_int_in (ep_in_busy == true!) */
  TEST_CHECK(g_udc.tx_log_count == 1u);
  TEST_CHECK(g_udc.tx_log[0].ep_in == NCM_EP_INT_ADDR);
  TEST_CHECK(g_udc.tx_log[0].data[1] == OS_USB_CDC_NOTIF_CONN_SPEED_CHANGE);
  TEST_CHECK(g_udc.ep_in_busy[NCM_EP_INT_NUM]);

  /* Alt 1 -> Alt 0 MUST abort ep_int_in */
  aborts_before = g_udc.ep_in_abort_count[NCM_EP_INT_NUM];
  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 0u, NCM_DATA_IF, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);
  TEST_CHECK(g_udc.ep_in_abort_count[NCM_EP_INT_NUM] == aborts_before + 1u);
  TEST_CHECK(!g_udc.ep_in_busy[NCM_EP_INT_NUM]);

  /* Alt 0 -> Alt 1 MUST abort ep_int_in and emit full SPEED_CHANGE -> NETWORK_CONNECTION(1) */
  g_udc.tx_log_count = 0u;
  aborts_before = g_udc.ep_in_abort_count[NCM_EP_INT_NUM];
  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 1u, NCM_DATA_IF, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);
  TEST_CHECK(g_udc.ep_in_abort_count[NCM_EP_INT_NUM] == aborts_before + 1u);
  TEST_CHECK(g_udc.tx_log_count == 1u);
  TEST_CHECK(g_udc.tx_log[0].ep_in == NCM_EP_INT_ADDR);
  TEST_CHECK(g_udc.tx_log[0].len == 16u);
  TEST_CHECK(g_udc.tx_log[0].data[0] ==
             (uint8_t)(OS_USB_REQ_DIR_IN | OS_USB_REQ_TYPE_CLASS |
                       OS_USB_REQ_RECIP_INTERFACE));
  TEST_CHECK(g_udc.tx_log[0].data[1] == OS_USB_CDC_NOTIF_CONN_SPEED_CHANGE);

  complete_ep_in(NCM_EP_INT_ADDR);
  TEST_CHECK(g_udc.tx_log_count == 2u);
  TEST_CHECK(g_udc.tx_log[1].ep_in == NCM_EP_INT_ADDR);
  TEST_CHECK(g_udc.tx_log[1].len == 8u);
  TEST_CHECK(g_udc.tx_log[1].data[1] == OS_USB_CDC_NOTIF_NETWORK_CONNECTION);
  TEST_CHECK(os_usb_get_le16(&g_udc.tx_log[1].data[2]) == 1u);

  /* Leave NETWORK_CONNECTION(1) unconsumed and directly re-issue Alt 1 -> Alt 1 */
  TEST_CHECK(g_udc.ep_in_busy[NCM_EP_INT_NUM]);
  g_udc.tx_log_count = 0u;
  aborts_before = g_udc.ep_in_abort_count[NCM_EP_INT_NUM];
  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 1u, NCM_DATA_IF, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);
  TEST_CHECK(g_udc.ep_in_abort_count[NCM_EP_INT_NUM] == aborts_before + 1u);
  TEST_CHECK(g_udc.tx_log_count == 1u);
  TEST_CHECK(g_udc.tx_log[0].data[1] == OS_USB_CDC_NOTIF_CONN_SPEED_CHANGE);

  complete_ep_in(NCM_EP_INT_ADDR);
  TEST_CHECK(g_udc.tx_log_count == 2u);
  TEST_CHECK(g_udc.tx_log[1].data[1] == OS_USB_CDC_NOTIF_NETWORK_CONNECTION);
  TEST_CHECK(os_usb_get_le16(&g_udc.tx_log[1].data[2]) == 1u);
  complete_ep_in(NCM_EP_INT_ADDR);

  TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_usb_net_family_reset();
  os_usb_dev_family_reset();
  os_platform_reset();
  return 0;
}

static int test_two_stage_rx_unaligned_ntb_max_hs(void)
{
  static _Alignas(32) uint8_t rx_buf_2560[2560];
  static uint8_t ntb_buf[2560];
  os_usb_net net_h = OS_USB_NET_INVALID;
  os_usb_net_state state;
  os_netdev_host_pkt rx_out;
  uint8_t frame_buf[1514];
  const uint8_t *frame_ptr = frame_buf;
  uint16_t frame_len = 1514u;
  uint32_t ntb_len;

  /* Non-MPS-multiple ntb_out_max_bytes (2050) with MPS-aligned ntb_rx_bytes (2560):
   * Stage 2 MUST arm MPS-aligned 2048B (never truncated to unaligned 1538B!).
   */
  init_fixture(true);
  g_usb_net_cfg.ntb_out_max_bytes = 2050u;
  g_usb_net_cfg.ntb_rx_buf = rx_buf_2560;
  g_usb_net_cfg.ntb_rx_bytes = sizeof(rx_buf_2560);

  TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], g_devs[1].hw_config).code == OS_OK);
  TEST_CHECK(os_netdev_bridge_host_ifup(&g_usb_net_inst.port.bridge) == 0);

  TEST_CHECK(os_usb_net_open_device(&g_devs[1], &net_h).code == OS_OK);

  {
    os_usb_dev dev_h = OS_USB_DEV_INVALID;
    TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &dev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(dev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(dev_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
  send_ep0_out_setup(0x00u, OS_USB_REQ_SET_ADDRESS, 7u, 0u, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);
  send_ep0_out_setup(0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);
  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 1u, NCM_DATA_IF, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);
  complete_ep_in(NCM_EP_INT_ADDR);
  complete_ep_in(NCM_EP_INT_ADDR);

  /* Case 1: block_len = 2050 -> Stage 2 rem=1538 -> AlignUp(1538, 512)=2048 <= 2048 */
  fill_pattern(frame_buf, frame_len, 0x33u);
  memset(ntb_buf, 0, sizeof(ntb_buf));
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 1u,
                                    &frame_ptr, &frame_len, 1u);
  TEST_CHECK(ntb_len == 1542u);
  os_usb_put_le16(&ntb_buf[8], 2050u); /* padded block_len = 2050 */

  inject_bulk_out_chunk(ntb_buf, 512u);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_buf[NCM_EP_BULK_NUM] == rx_buf_2560 + 512u);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 2048u);
  TEST_CHECK((g_udc.ep_out_max[NCM_EP_BULK_NUM] % 512u) == 0u);

  inject_bulk_out_chunk(ntb_buf + 512u, 2050u - 512u);
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(rx_out.len == frame_len &&
             memcmp(rx_out.data, frame_buf, frame_len) == 0);

  /* Case 2: dynamic block_len == 0 -> Stage 2 armed 2048B, overlong 2052B rejected */
  os_usb_put_le16(&ntb_buf[8], 0u);
  inject_bulk_out_chunk(ntb_buf, 512u);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_max[NCM_EP_BULK_NUM] == 2048u);
  inject_bulk_out_chunk(ntb_buf + 512u, 2052u - 512u);
  TEST_CHECK(!os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             g_udc.ep_out_buf[NCM_EP_BULK_NUM] == rx_buf_2560 &&
             g_udc.ep_out_max[NCM_EP_BULK_NUM] == 512u);

  TEST_CHECK(os_usb_net_get_state(net_h, &state).code == OS_OK);
  TEST_CHECK(state.rx_frames == 1u && state.rx_malformed_ntb == 1u);

  TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_usb_net_family_reset();
  os_usb_dev_family_reset();
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * open_device() & close(deadline) Quiesce/Rollback Tests for usb_net
 * ========================================================================= */

typedef struct net_block_cb_ctx
{
  os_usb_net_listener listener;
  sem_t               entered_sem;
  sem_t               release_sem;
  volatile uint32_t   calls;
} net_block_cb_ctx;

static void net_blocking_ev_cb(os_usb_net_listener *self, uint32_t events)
{
  net_block_cb_ctx *ctx = OS_CONTAINER_OF(self, net_block_cb_ctx, listener);
  (void)events;
  ctx->calls++;
  (void)nxsem_post(&ctx->entered_sem);
  (void)nxsem_wait_uninterruptible(&ctx->release_sem);
}

#ifdef _WIN32
typedef HANDLE net_test_thread_t;
static DWORD WINAPI net_fire_link_down_fn(LPVOID arg)
{
  (void)arg;
  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 0u, NCM_DATA_IF, NULL, 0u);
  return 0u;
}
static DWORD WINAPI net_delayed_release_fn(LPVOID arg)
{
  sem_t *sem = (sem_t *)arg;
  Sleep(25u);
  (void)nxsem_post(sem);
  return 0u;
}
#else
typedef pthread_t net_test_thread_t;
static void *net_fire_link_down_fn(void *arg)
{
  (void)arg;
  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 0u, NCM_DATA_IF, NULL, 0u);
  return NULL;
}
static void *net_delayed_release_fn(void *arg)
{
  sem_t *sem = (sem_t *)arg;
  usleep(25000u);
  (void)nxsem_post(sem);
  return NULL;
}
#endif

static int test_open_device_and_close_deadline(void)
{
  os_usb_net net_h = OS_USB_NET_INVALID;
  os_usb_net net_h2 = OS_USB_NET_INVALID;
  os_usb_net_state state;
  os_device_desc bad_dev;
  net_block_cb_ctx bctx;
  net_test_thread_t ev_th;
  net_test_thread_t rel_th;

  if (bring_up_ncm_link(OS_USB_SPEED_FULL, &net_h) != 0)
    {
      return 1;
    }
  complete_ep_in(NCM_EP_INT_ADDR);
  complete_ep_in(NCM_EP_INT_ADDR);

  /* Double open rejected; negative contract checks */
  TEST_CHECK(os_usb_net_open_device(&g_devs[1], &net_h2).code == OS_BUSY);
  TEST_CHECK(os_usb_net_open_device(NULL, &net_h2).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_net_open_device(&g_devs[1], NULL).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_net_open_device(&g_devs[0], &net_h2).code ==
             OS_TYPE_MISMATCH);

  memset(&bad_dev, 0, sizeof(bad_dev));
  bad_dev.family = OS_FAMILY_USB_NET;
  bad_dev.state = OS_DEVICE_STATE_FAILED;
  TEST_CHECK(os_usb_net_open_device(&bad_dev, &net_h2).code == OS_UNAVAILABLE);

  g_host_in_isr = true;
  TEST_CHECK(os_usb_net_open_device(&g_devs[1], &net_h2).code ==
             OS_INVALID_CONTEXT);
  {
    os_usb_net_info ninfo;
    TEST_CHECK(os_usb_net_get_info(net_h, &ninfo).code == OS_OK);
  }
  g_host_in_isr = false;
  {
    os_usb_net_info ninfo;
    TEST_CHECK(os_usb_net_get_info(net_h, NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_usb_net_get_info(OS_USB_NET_INVALID, &ninfo).code ==
               OS_NOT_FOUND);
  }

  /* Timed close quiesce while listener callback is blocked */
  memset(&bctx, 0, sizeof(bctx));
  bctx.listener.on_event = net_blocking_ev_cb;
  TEST_CHECK(nxsem_init(&bctx.entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&bctx.release_sem, 0, 0) == 0);
  TEST_CHECK(os_usb_net_set_listener(net_h, &bctx.listener,
                                     OS_USB_NET_EV_LINK_DOWN).code == OS_OK);

#ifdef _WIN32
  ev_th = CreateThread(NULL, 0u, net_fire_link_down_fn, NULL, 0u, NULL);
  TEST_CHECK(ev_th != NULL);
#else
  TEST_CHECK(pthread_create(&ev_th, NULL, net_fire_link_down_fn, NULL) == 0);
#endif
  TEST_CHECK(nxsem_wait_uninterruptible(&bctx.entered_sem) == 0);

  /* Immediate & short deadlines return OS_TIMEOUT and roll back closing=false */
  TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);
  TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_MS(25u)).code == OS_TIMEOUT);
  TEST_CHECK(os_usb_net_get_state(net_h, &state).code == OS_OK);

  /* Release callback mid-close -> close(500ms) succeeds cleanly */
#ifdef _WIN32
  rel_th = CreateThread(NULL, 0u, net_delayed_release_fn,
                        &bctx.release_sem, 0u, NULL);
  TEST_CHECK(rel_th != NULL);
#else
  TEST_CHECK(pthread_create(&rel_th, NULL, net_delayed_release_fn,
                            &bctx.release_sem) == 0);
#endif

  TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_MS(500u)).code == OS_OK);
#ifdef _WIN32
  TEST_CHECK(WaitForSingleObject(ev_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(rel_th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(ev_th);
  CloseHandle(rel_th);
#else
  TEST_CHECK(pthread_join(ev_th, NULL) == 0);
  TEST_CHECK(pthread_join(rel_th, NULL) == 0);
#endif

  (void)nxsem_destroy(&bctx.entered_sem);
  (void)nxsem_destroy(&bctx.release_sem);

  /* Stale handle rejected; re-open produces a fresh generation */
  TEST_CHECK(os_usb_net_get_state(net_h, &state).code == OS_NOT_FOUND);
  TEST_CHECK(os_usb_net_open_device(&g_devs[1], &net_h2).code == OS_OK);
  TEST_CHECK(net_h2.v != net_h.v);
  TEST_CHECK(os_usb_net_close(net_h2, OS_DEADLINE_MS(500u)).code == OS_OK);

  os_usb_net_family_reset();
  os_usb_dev_family_reset();
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Wave 5B Regression Tests: [T-W5-USBN-1], [T-W5-USBN-2]
 * Disconnect-First reset ordering, os_usb_dev_uses_dma(), dynamic
 * os_dma_cache_line_bytes() notify alignment, 7 link-down/txdone paths,
 * set_listener error-code parity, and worker TLS fault injection.
 * ========================================================================= */

static _Alignas(64) uint8_t g_w5_ep0_buf[512];
static _Alignas(64) uint8_t g_w5_setup_buf[64];
static _Alignas(64) uint8_t g_w5_ntb_rx_buf[2048];
static _Alignas(64) uint8_t g_w5_ntb_tx_buf[2048];
static _Alignas(64) uint8_t g_w5_notify_buf[64];

static void w5_dummy_cache_op(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
}

static const os_cache_ops g_w5_cache_ops =
{
  .clean            = w5_dummy_cache_op,
  .invalidate       = w5_dummy_cache_op,
  .clean_invalidate = w5_dummy_cache_op
};

static os_result w5_dummy_ep_tx_dma(os_usb_udc_backend *hw,
                                    uint8_t ep_in,
                                    uintptr_t safe_dma_addr,
                                    uint32_t len)
{
  (void)hw;
  (void)ep_in;
  (void)safe_dma_addr;
  (void)len;
  return OS_RESULT_OK;
}

static os_result w5_dummy_ep_rx_dma(os_usb_udc_backend *hw,
                                    uint8_t ep_out,
                                    uintptr_t safe_dma_addr,
                                    uint32_t max_len)
{
  (void)hw;
  (void)ep_out;
  (void)safe_dma_addr;
  (void)max_len;
  return OS_RESULT_OK;
}

static void w5_sleep_ms(uint32_t ms)
{
#ifdef _WIN32
  Sleep(ms);
#else
  usleep(ms * 1000u);
#endif
}

typedef struct w5_net_cb_ctx
{
  os_usb_net_listener listener;
  sem_t               entered_sem;
  sem_t               release_sem;
  volatile int        cb_done;
} w5_net_cb_ctx;

static void w5_net_blocking_cb(os_usb_net_listener *self, uint32_t events)
{
  w5_net_cb_ctx *ctx = OS_CONTAINER_OF(self, w5_net_cb_ctx, listener);
  (void)events;
  (void)nxsem_post(&ctx->entered_sem);
  (void)nxsem_wait_uninterruptible(&ctx->release_sem);
  __atomic_store_n(&ctx->cb_done, 1, __ATOMIC_RELEASE);
}

typedef struct w5_net_reset_ctx
{
  bool     inject_ecanceled;
  uint32_t worker_hits;
} w5_net_reset_ctx;

typedef struct w5_net_set_lst_ctx
{
  os_usb_net           net_h;
  os_usb_net_listener *listener;
  uint32_t             mask;
  bool                 inject_enomem;
  uint32_t             worker_hits;
  os_result            res;
} w5_net_set_lst_ctx;

#ifdef _WIN32
static DWORD WINAPI w5_net_reset_worker(LPVOID arg)
{
  w5_net_reset_ctx *ctx = (w5_net_reset_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_ecanceled)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, 4u);
    }
  os_usb_net_family_reset();
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return 0u;
}
static DWORD WINAPI w5_net_close_worker(LPVOID arg)
{
  os_usb_net *h = (os_usb_net *)arg;
  (void)os_usb_net_close(*h, OS_DEADLINE_MS(2000u));
  return 0u;
}
static DWORD WINAPI w5_net_set_lst_worker(LPVOID arg)
{
  w5_net_set_lst_ctx *ctx = (w5_net_set_lst_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_enomem)
    {
      host_fault_inject_sem_init_err(-ENOMEM, 1u);
    }
  ctx->res = os_usb_net_set_listener(ctx->net_h, ctx->listener, ctx->mask);
  ctx->worker_hits = host_fault_inject_sem_init_hits();
  host_fault_inject_reset();
  return 0u;
}
static DWORD WINAPI w5_net_fire_alt1_worker(LPVOID arg)
{
  (void)arg;
  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 1u, NCM_DATA_IF, NULL, 0u);
  return 0u;
}
static bool w5_thread_spawn(net_test_thread_t *out,
                            DWORD (WINAPI *fn)(LPVOID),
                            void *arg)
{
  *out = CreateThread(NULL, 0u, fn, arg, 0u, NULL);
  return *out != NULL;
}
static bool w5_thread_join(net_test_thread_t th)
{
  DWORD r = WaitForSingleObject(th, 3000u);
  CloseHandle(th);
  return r == WAIT_OBJECT_0;
}
#else
static void *w5_net_reset_worker(void *arg)
{
  w5_net_reset_ctx *ctx = (w5_net_reset_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_ecanceled)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, 4u);
    }
  os_usb_net_family_reset();
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return NULL;
}
static void *w5_net_close_worker(void *arg)
{
  os_usb_net *h = (os_usb_net *)arg;
  (void)os_usb_net_close(*h, OS_DEADLINE_MS(2000u));
  return NULL;
}
static void *w5_net_set_lst_worker(void *arg)
{
  w5_net_set_lst_ctx *ctx = (w5_net_set_lst_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_enomem)
    {
      host_fault_inject_sem_init_err(-ENOMEM, 1u);
    }
  ctx->res = os_usb_net_set_listener(ctx->net_h, ctx->listener, ctx->mask);
  ctx->worker_hits = host_fault_inject_sem_init_hits();
  host_fault_inject_reset();
  return NULL;
}
static void *w5_net_fire_alt1_worker(void *arg)
{
  (void)arg;
  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 1u, NCM_DATA_IF, NULL, 0u);
  return NULL;
}
static bool w5_thread_spawn(net_test_thread_t *out,
                            void *(*fn)(void *),
                            void *arg)
{
  return pthread_create(out, NULL, fn, arg) == 0;
}
static bool w5_thread_join(net_test_thread_t th)
{
  return pthread_join(th, NULL) == 0;
}
#endif

static int w5_install_dma_window(uint8_t cache_policy, uint16_t line_bytes)
{
  static os_memory_window win;
  static os_memory_topology topo;

  os_dma_reset();
  memset(&win, 0, sizeof(win));
  win.name = "w5_sram";
  win.cpu_base = (uintptr_t)0x10000u;
  win.dma_base = (uintptr_t)0x10000u;
  win.size = (size_t)0x10000u;
  win.master_mask = UINT64_C(0x1);
  win.access = OS_MEMORY_ACCESS_RW;
  win.cache_policy = cache_policy;
  win.cache_line_bytes = line_bytes;

  memset(&topo, 0, sizeof(topo));
  topo.windows = &win;
  topo.window_count = 1u;
  topo.cache_ops = (cache_policy == OS_CACHE_POLICY_WRITE_BACK)
                     ? &g_w5_cache_ops
                     : NULL;

  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  return 0;
}

static void w5_point_aligned64_buffers(uint32_t notify_bytes)
{
  g_usb_dev_cfg.ep0_buf = g_w5_ep0_buf;
  g_usb_dev_cfg.ep0_buf_bytes = sizeof(g_w5_ep0_buf);
  g_usb_dev_cfg.setup_dma_buf = g_w5_setup_buf;
  g_usb_dev_cfg.setup_dma_buf_bytes = sizeof(g_w5_setup_buf);

  g_usb_net_cfg.ntb_rx_buf = g_w5_ntb_rx_buf;
  g_usb_net_cfg.ntb_rx_bytes = sizeof(g_w5_ntb_rx_buf);
  g_usb_net_cfg.ntb_tx_buf = g_w5_ntb_tx_buf;
  g_usb_net_cfg.ntb_tx_bytes = sizeof(g_w5_ntb_tx_buf);
  g_usb_net_cfg.notify_buf = g_w5_notify_buf;
  g_usb_net_cfg.notify_buf_bytes = notify_bytes;
}

/* [T-W5-USBN-1] v3 Disconnect-First family_reset with live tx_busy & active
 * callback under TLS -ECANCELED; os_usb_dev_uses_dma(); dynamic
 * os_dma_cache_line_bytes() notify buffer sizing (4 / 16 / 32 / 64 B).
 */
static int test_disconnect_first_dma_query_and_cache_line(void)
{
  os_usb_net net_h = OS_USB_NET_INVALID;
  os_netdev_host_pkt pkt1;
  os_netdev_host_bridge_stats bstats;
  w5_net_cb_ctx *cb;
  w5_net_reset_ctx rctx;
  net_test_thread_t ev_th;
  net_test_thread_t rst_th;
  net_test_thread_t rel_th;

  /* Subtest A: Disconnect-First while tx_busy==true & callback holds bus_ref */
  if (bring_up_ncm_link(OS_USB_SPEED_FULL, &net_h) != 0)
    {
      return 1;
    }
  complete_ep_in(NCM_EP_INT_ADDR);
  complete_ep_in(NCM_EP_INT_ADDR);

  memset(&pkt1, 0, sizeof(pkt1));
  pkt1.len = 60u;
  fill_pattern(pkt1.data, pkt1.len, 0xA5u);
  TEST_CHECK(os_netdev_bridge_host_transmit(&g_usb_net_inst.port.bridge,
                                            &pkt1) == 0);
  TEST_CHECK(!pkt1.freed && g_usb_net_inst.port.tx_busy);

  cb = (w5_net_cb_ctx *)calloc(1u, sizeof(*cb));
  TEST_CHECK(cb != NULL);
  cb->listener.on_event = w5_net_blocking_cb;
  TEST_CHECK(nxsem_init(&cb->entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&cb->release_sem, 0, 0) == 0);
  TEST_CHECK(os_usb_net_set_listener(net_h, &cb->listener,
                                     OS_USB_NET_EV_LINK_UP).code == OS_OK);

  /* Re-select Alt 1 on worker thread -> holds real usb_dev bus_ref in callback */
  TEST_CHECK(w5_thread_spawn(&ev_th, w5_net_fire_alt1_worker, NULL));
  TEST_CHECK(nxsem_wait_uninterruptible(&cb->entered_sem) == 0);

  /* Submit a second frame after Alt 1 reopen leaves link up & TX idle, or let
   * on_reset() clean carrier safely while bridge is still registered!
   */
  memset(&rctx, 0, sizeof(rctx));
  rctx.inject_ecanceled = true;
  TEST_CHECK(w5_thread_spawn(&rst_th, w5_net_reset_worker, &rctx));
  TEST_CHECK(w5_thread_spawn(&rel_th, net_delayed_release_fn,
                             &cb->release_sem));

  TEST_CHECK(w5_thread_join(rst_th));
  TEST_CHECK(__atomic_load_n(&cb->cb_done, __ATOMIC_ACQUIRE) == 1);
  TEST_CHECK(rctx.worker_hits > 0u);
  TEST_CHECK(!g_udc.started);
  TEST_CHECK(!os_typed_dev_is_ready_acq(
    &((const os_typed_dev_sync *)(uintptr_t)g_usb_net_inst.port.sync_storage)->slot_state));
  TEST_CHECK(!os_netdev_bridge_is_registered(&g_usb_net_inst.port.bridge));
  TEST_CHECK(pkt1.freed);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge,
                                             &bstats));
  TEST_CHECK(!bstats.registered && bstats.carrier_off_count >= 1u &&
             bstats.txdone_count >= 1u);

  (void)nxsem_destroy(&cb->entered_sem);
  (void)nxsem_destroy(&cb->release_sem);
  free(cb);
  TEST_CHECK(w5_thread_join(ev_th));
  TEST_CHECK(w5_thread_join(rel_th));

  os_usb_dev_family_reset();
  os_platform_reset();

  /* Subtest A2: Direct Disconnect-First with active tx_busy (no Alt reopen) */
  if (bring_up_ncm_link(OS_USB_SPEED_FULL, &net_h) != 0)
    {
      return 1;
    }
  complete_ep_in(NCM_EP_INT_ADDR);
  complete_ep_in(NCM_EP_INT_ADDR);
  memset(&pkt1, 0, sizeof(pkt1));
  pkt1.len = 60u;
  fill_pattern(pkt1.data, pkt1.len, 0x5Au);
  TEST_CHECK(os_netdev_bridge_host_transmit(&g_usb_net_inst.port.bridge,
                                            &pkt1) == 0);
  TEST_CHECK(!pkt1.freed && g_usb_net_inst.port.tx_busy);
  os_usb_net_family_reset();
  TEST_CHECK(!g_udc.started && !os_typed_dev_is_ready_acq(
    &((const os_typed_dev_sync *)(uintptr_t)g_usb_net_inst.port.sync_storage)->slot_state) &&
             !os_netdev_bridge_is_registered(&g_usb_net_inst.port.bridge));
  TEST_CHECK(pkt1.freed);
  os_usb_dev_family_reset();
  os_platform_reset();

  /* Subtest B: os_usb_dev_uses_dma() (NULL, UNINIT, IRQ, DMA) + MPS check */
  {
    os_usb_dev_port uninit_port;
    os_usb_udc_backend_ops dma_ops = g_mudc_ops;

    memset(&uninit_port, 0, sizeof(uninit_port));
    TEST_CHECK(!os_usb_dev_uses_dma(NULL));
    TEST_CHECK(!os_usb_dev_uses_dma(&uninit_port));

    TEST_CHECK(w5_install_dma_window(OS_CACHE_POLICY_WRITE_BACK, 32u) == 0);
    init_fixture(false);
    w5_point_aligned64_buffers(32u);
    TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
    TEST_CHECK(!os_usb_dev_uses_dma(g_udc.port));
    /* IRQ mode allows fs_mps == 16 even when dma_align == 32 */
    g_usb_net_cfg.fs_mps = 16u;
    g_usb_net_cfg.hs_mps = 16u;
    TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], NULL).code == OS_OK);
    os_usb_net_family_reset();
    os_usb_dev_family_reset();

    /* DMA mode returns true and rejects fs_mps not divisible by dma_align */
    init_fixture(false);
    w5_point_aligned64_buffers(32u);
    g_usb_dev_cfg.dma.tx_mode = OS_TRANSPORT_DMA;
    g_usb_dev_cfg.dma.rx_mode = OS_TRANSPORT_DMA;
    dma_ops.ep_tx_dma = w5_dummy_ep_tx_dma;
    dma_ops.ep_rx_dma = w5_dummy_ep_rx_dma;
    memset(&g_udc, 0, sizeof(g_udc));
    g_udc.base.ops = &dma_ops;
    TEST_CHECK(os_usb_dev_register_device(&g_devs[0], &g_udc.base).code ==
               OS_OK);
    g_udc.port = __atomic_load_n(&g_udc.base.owner, __ATOMIC_ACQUIRE);
    TEST_CHECK(g_udc.port != NULL);
    TEST_CHECK(os_usb_dev_uses_dma(g_udc.port));

    g_usb_net_cfg.fs_mps = 16u;
    g_usb_net_cfg.hs_mps = 16u;
    TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], NULL).code ==
               OS_INVALID_ARGUMENT);
    g_usb_net_cfg.fs_mps = 32u;
    g_usb_net_cfg.hs_mps = 32u;
    TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], NULL).code == OS_OK);
    os_usb_net_family_reset();
    os_usb_dev_family_reset();
  }

  /* Subtest C: Dynamic os_dma_cache_line_bytes() notify sizing (4/16/32/64B) */
  {
    const struct
    {
      uint8_t  policy;
      uint16_t line_bytes;
      uint32_t exp_align;
      uint32_t reject_bytes;
      uint32_t accept_bytes;
    } cases[4] =
    {
      { OS_CACHE_POLICY_NONE,       0u,  4u,  12u, 16u },
      { OS_CACHE_POLICY_WRITE_BACK, 16u, 16u,  8u, 16u },
      { OS_CACHE_POLICY_WRITE_BACK, 32u, 32u, 16u, 32u },
      { OS_CACHE_POLICY_WRITE_BACK, 64u, 64u, 32u, 64u }
    };
    uint32_t i;

    for (i = 0u; i < 4u; i++)
      {
        TEST_CHECK(w5_install_dma_window(cases[i].policy,
                                         cases[i].line_bytes) == 0);
        TEST_CHECK(os_typed_dma_align_bytes() == cases[i].exp_align);

        init_fixture(false);
        w5_point_aligned64_buffers(cases[i].reject_bytes);
        TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
        TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], NULL).code ==
                   OS_INVALID_ARGUMENT);

        g_usb_net_cfg.notify_buf_bytes = cases[i].accept_bytes;
        TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], NULL).code == OS_OK);

        os_usb_net_family_reset();
        os_usb_dev_family_reset();
      }
  }

  os_dma_reset();
  os_platform_reset();
  return 0;
}

static int w5_arm_link_with_inflight_tx(os_usb_net *out_net,
                                        test_net_cb_ctx *ev,
                                        os_netdev_host_pkt *pkt)
{
  if (bring_up_ncm_link(OS_USB_SPEED_FULL, out_net) != 0)
    {
      return 1;
    }
  complete_ep_in(NCM_EP_INT_ADDR);
  complete_ep_in(NCM_EP_INT_ADDR);

  memset(ev, 0, sizeof(*ev));
  ev->listener.on_event = on_net_ev;
  TEST_CHECK(os_usb_net_set_listener(*out_net, &ev->listener,
                                     OS_USB_NET_EV_ALL).code == OS_OK);

  memset(pkt, 0, sizeof(*pkt));
  pkt->len = 60u;
  fill_pattern(pkt->data, pkt->len, 0x3Cu);
  TEST_CHECK(os_netdev_bridge_host_transmit(&g_usb_net_inst.port.bridge,
                                            pkt) == 0);
  TEST_CHECK(!pkt->freed && g_usb_net_inst.port.tx_busy);
  return 0;
}

/* [T-W5-USBN-2] Verify all 7 link-down/txdone paths, set_listener return-code
 * consistency (unregistered / close / family_reset), worker TLS -ENOMEM
 * (worker_hits > 0), re-probe rejection, and probe rollback ordering.
 */
static int test_link_down_paths_listener_codes_and_faults(void)
{
  os_usb_net net_h = OS_USB_NET_INVALID;
  os_usb_dev dev_h = OS_USB_DEV_INVALID;
  test_net_cb_ctx ev;
  os_netdev_host_pkt pkt;
  os_netdev_host_bridge_stats bstats;
  uint32_t path_idx;

  /* 1. All 7 link-down / txdone cleanup paths */
  for (path_idx = 0u; path_idx < 7u; path_idx++)
    {
      bool expect_link_up = false;

      if (w5_arm_link_with_inflight_tx(&net_h, &ev, &pkt) != 0)
        {
          return 1;
        }

      switch (path_idx)
        {
          case 0u: /* SET_CONFIGURATION(0) */
            send_ep0_out_setup(0x00u, OS_USB_REQ_SET_CONFIGURATION, 0u, 0u,
                               NULL, 0u);
            break;

          case 1u: /* Re-SET_CONFIGURATION(1) while Alt 1 active */
            send_ep0_out_setup(0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u,
                               NULL, 0u);
            break;

          case 2u: /* SET_INTERFACE(Alt 0) */
            send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 0u,
                               NCM_DATA_IF, NULL, 0u);
            break;

          case 3u: /* SET_INTERFACE(Alt 1) reopen fails ep_open(IN) */
            g_udc.fail_ep_open_addr = NCM_EP_IN_ADDR;
            send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 1u,
                               NCM_DATA_IF, NULL, 0u);
            TEST_CHECK(g_udc.ep0_stalled);
            break;

          case 4u: /* SET_INTERFACE(Alt 1) reopen fails ep_open(OUT) */
            g_udc.fail_ep_open_addr = NCM_EP_OUT_ADDR;
            send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 1u,
                               NCM_DATA_IF, NULL, 0u);
            TEST_CHECK(g_udc.ep0_stalled);
            break;

          case 5u: /* SET_INTERFACE(Alt 1) reopen succeeds (reclaims TX, stays up) */
            send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 1u,
                               NCM_DATA_IF, NULL, 0u);
            expect_link_up = true;
            break;

          default: /* Bus reset */
            os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_FULL);
            break;
        }

      g_udc.fail_ep_open_addr = 0u;
      TEST_CHECK(!g_usb_net_inst.port.tx_busy);
      os_netdev_bridge_host_reclaim(&g_usb_net_inst.port.bridge);
      TEST_CHECK(pkt.freed);
      TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge,
                                                 &bstats));
      TEST_CHECK(bstats.tx_inflight_count == 0u && bstats.tx_quota == 1);
      TEST_CHECK(bstats.carrier_on == expect_link_up);
      if (expect_link_up)
        {
          TEST_CHECK(ev.up_count >= 1u);
          TEST_CHECK(g_usb_net_inst.port.link_up);
        }
      else
        {
          TEST_CHECK(ev.down_count == 1u);
          TEST_CHECK(!g_usb_net_inst.port.link_up);
        }

      TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_MS(500u)).code == OS_OK);
      os_usb_net_family_reset();
      os_usb_dev_family_reset();
      os_platform_reset();
    }

  /* 2. set_listener return-code parity: unregistered -> OS_NOT_FOUND */
  memset(&ev, 0, sizeof(ev));
  ev.listener.on_event = on_net_ev;
  TEST_CHECK(os_usb_net_set_listener(OS_USB_NET_INVALID, &ev.listener,
                                     OS_USB_NET_EV_ALL).code == OS_NOT_FOUND);
  TEST_CHECK(os_usb_net_set_listener(OS_USB_NET_INVALID, NULL, 0u).code ==
             OS_NOT_FOUND);

  /* Stale handle (after close) -> OS_NOT_FOUND for both &cb and NULL */
  if (bring_up_ncm_link(OS_USB_SPEED_FULL, &net_h) != 0)
    {
      return 1;
    }
  complete_ep_in(NCM_EP_INT_ADDR);
  complete_ep_in(NCM_EP_INT_ADDR);
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], NULL).code == OS_BUSY);
  TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], NULL).code ==
             OS_ALREADY_EXISTS);
  TEST_CHECK(os_usb_net_set_listener(net_h, &ev.listener,
                                     OS_USB_NET_EV_ALL).code == OS_NOT_FOUND);
  TEST_CHECK(os_usb_net_set_listener(net_h, NULL, 0u).code == OS_NOT_FOUND);

  /* 3. During close(): both &cb (mask!=0) and &cb (mask==0) return OS_CANCELLED
   *    and mask==0 drains active callback before returning.
   */
  {
    w5_net_cb_ctx *cb = (w5_net_cb_ctx *)calloc(1u, sizeof(*cb));
    net_test_thread_t ev_th;
    net_test_thread_t cl_th;
    net_test_thread_t rel_th;

    TEST_CHECK(cb != NULL);
    TEST_CHECK(os_usb_net_open_device(&g_devs[1], &net_h).code == OS_OK);
    cb->listener.on_event = w5_net_blocking_cb;
    TEST_CHECK(nxsem_init(&cb->entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&cb->release_sem, 0, 0) == 0);
    TEST_CHECK(os_usb_net_set_listener(net_h, &cb->listener,
                                       OS_USB_NET_EV_LINK_DOWN).code == OS_OK);

    TEST_CHECK(w5_thread_spawn(&ev_th, net_fire_link_down_fn, NULL));
    TEST_CHECK(nxsem_wait_uninterruptible(&cb->entered_sem) == 0);

    TEST_CHECK(w5_thread_spawn(&cl_th, w5_net_close_worker, &net_h));
    w5_sleep_ms(5u);

    TEST_CHECK(os_usb_net_set_listener(net_h, &ev.listener,
                                       OS_USB_NET_EV_ALL).code ==
               OS_CANCELLED);

    TEST_CHECK(w5_thread_spawn(&rel_th, net_delayed_release_fn,
                               &cb->release_sem));
    TEST_CHECK(os_usb_net_set_listener(net_h, &ev.listener, 0u).code ==
               OS_CANCELLED);
    TEST_CHECK(__atomic_load_n(&cb->cb_done, __ATOMIC_ACQUIRE) == 1);

    (void)nxsem_destroy(&cb->entered_sem);
    (void)nxsem_destroy(&cb->release_sem);
    free(cb);
    TEST_CHECK(w5_thread_join(cl_th));
    TEST_CHECK(w5_thread_join(ev_th));
    TEST_CHECK(w5_thread_join(rel_th));
  }

  os_usb_net_family_reset();
  os_usb_dev_family_reset();
  os_platform_reset();

  /* 4. During family_reset(): both &cb (mask!=0) and NULL return OS_UNAVAILABLE */
  {
    w5_net_cb_ctx *cb = (w5_net_cb_ctx *)calloc(1u, sizeof(*cb));
    w5_net_reset_ctx rctx;
    net_test_thread_t ev_th;
    net_test_thread_t rst_th;
    net_test_thread_t rel_th;

    if (bring_up_ncm_link(OS_USB_SPEED_FULL, &net_h) != 0)
      {
        free(cb);
        return 1;
      }
    complete_ep_in(NCM_EP_INT_ADDR);
    complete_ep_in(NCM_EP_INT_ADDR);

    TEST_CHECK(cb != NULL);
    cb->listener.on_event = w5_net_blocking_cb;
    TEST_CHECK(nxsem_init(&cb->entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&cb->release_sem, 0, 0) == 0);
    TEST_CHECK(os_usb_net_set_listener(net_h, &cb->listener,
                                       OS_USB_NET_EV_LINK_DOWN).code == OS_OK);

    TEST_CHECK(w5_thread_spawn(&ev_th, net_fire_link_down_fn, NULL));
    TEST_CHECK(nxsem_wait_uninterruptible(&cb->entered_sem) == 0);

    memset(&rctx, 0, sizeof(rctx));
    TEST_CHECK(w5_thread_spawn(&rst_th, w5_net_reset_worker, &rctx));
    w5_sleep_ms(5u);

    TEST_CHECK(os_usb_net_set_listener(net_h, &ev.listener,
                                       OS_USB_NET_EV_ALL).code ==
               OS_UNAVAILABLE);

    TEST_CHECK(w5_thread_spawn(&rel_th, net_delayed_release_fn,
                               &cb->release_sem));
    TEST_CHECK(os_usb_net_set_listener(net_h, NULL, 0u).code ==
               OS_UNAVAILABLE);
    TEST_CHECK(__atomic_load_n(&cb->cb_done, __ATOMIC_ACQUIRE) == 1);

    (void)nxsem_destroy(&cb->entered_sem);
    (void)nxsem_destroy(&cb->release_sem);
    free(cb);
    TEST_CHECK(w5_thread_join(rst_th));
    TEST_CHECK(w5_thread_join(ev_th));
    TEST_CHECK(w5_thread_join(rel_th));
    os_usb_dev_family_reset();
    os_platform_reset();
  }

  /* 5. Worker TLS -ENOMEM when contending on listener_slot update */
  {
    w5_net_cb_ctx *cb = (w5_net_cb_ctx *)calloc(1u, sizeof(*cb));
    w5_net_set_lst_ctx detach_ctx;
    w5_net_set_lst_ctx contend_ctx;
    net_test_thread_t ev_th;
    net_test_thread_t det_th;
    net_test_thread_t con_th;

    if (bring_up_ncm_link(OS_USB_SPEED_FULL, &net_h) != 0)
      {
        free(cb);
        return 1;
      }
    complete_ep_in(NCM_EP_INT_ADDR);
    complete_ep_in(NCM_EP_INT_ADDR);

    TEST_CHECK(cb != NULL);
    cb->listener.on_event = w5_net_blocking_cb;
    TEST_CHECK(nxsem_init(&cb->entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&cb->release_sem, 0, 0) == 0);
    TEST_CHECK(os_usb_net_set_listener(net_h, &cb->listener,
                                       OS_USB_NET_EV_LINK_DOWN).code == OS_OK);

    TEST_CHECK(w5_thread_spawn(&ev_th, net_fire_link_down_fn, NULL));
    TEST_CHECK(nxsem_wait_uninterruptible(&cb->entered_sem) == 0);

    memset(&detach_ctx, 0, sizeof(detach_ctx));
    detach_ctx.net_h = net_h;
    TEST_CHECK(w5_thread_spawn(&det_th, w5_net_set_lst_worker, &detach_ctx));
    w5_sleep_ms(10u);

    memset(&contend_ctx, 0, sizeof(contend_ctx));
    contend_ctx.net_h = net_h;
    contend_ctx.listener = &ev.listener;
    contend_ctx.mask = OS_USB_NET_EV_ALL;
    contend_ctx.inject_enomem = true;
    TEST_CHECK(w5_thread_spawn(&con_th, w5_net_set_lst_worker, &contend_ctx));
    TEST_CHECK(w5_thread_join(con_th));
    TEST_CHECK(contend_ctx.res.code == OS_NO_MEMORY &&
               contend_ctx.worker_hits > 0u);

    (void)nxsem_post(&cb->release_sem);
    TEST_CHECK(w5_thread_join(det_th));
    TEST_CHECK(detach_ctx.res.code == OS_OK);
    TEST_CHECK(w5_thread_join(ev_th));
    (void)nxsem_destroy(&cb->entered_sem);
    (void)nxsem_destroy(&cb->release_sem);
    free(cb);

    TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_MS(500u)).code == OS_OK);
    os_usb_net_family_reset();
    os_usb_dev_family_reset();
    os_platform_reset();
  }

  /* 6. Strict LIFO probe rollback: parent connected -> register_function fails
   *    with OS_BUSY and rolls back port->bridge cleanly!
   */
  init_fixture(false);
  TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
  TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &dev_h).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev_h).code == OS_OK);
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], NULL).code == OS_BUSY);
  TEST_CHECK(!os_typed_dev_is_ready_acq(
    &((const os_typed_dev_sync *)(uintptr_t)g_usb_net_inst.port.sync_storage)->slot_state));
  TEST_CHECK(!os_netdev_bridge_is_registered(&g_usb_net_inst.port.bridge));
  TEST_CHECK(os_usb_dev_disconnect(dev_h).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(dev_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  /* Subsequent probe while disconnected succeeds and reuses usb0 cleanly */
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], NULL).code == OS_OK);
  TEST_CHECK(os_netdev_bridge_is_registered(&g_usb_net_inst.port.bridge));

  os_usb_net_family_reset();
  os_usb_dev_family_reset();
  os_platform_reset();
  return 0;
}

typedef struct r2_net_probe_ctx
{
  const os_device_desc *dev;
  uint32_t             *ready;
  bool                 *go;
  os_result             res;
} r2_net_probe_ctx;

#ifdef _WIN32
static DWORD WINAPI r2_net_probe_worker(LPVOID arg)
{
  r2_net_probe_ctx *ctx = (r2_net_probe_ctx *)arg;

  __atomic_add_fetch(ctx->ready, 1u, __ATOMIC_ACQ_REL);
  while (!__atomic_load_n(ctx->go, __ATOMIC_ACQUIRE))
    {
      SwitchToThread();
    }
  ctx->res = os_usb_net_driver.probe(ctx->dev, NULL);
  return 0u;
}
#else
static void *r2_net_probe_worker(void *arg)
{
  r2_net_probe_ctx *ctx = (r2_net_probe_ctx *)arg;

  __atomic_add_fetch(ctx->ready, 1u, __ATOMIC_ACQ_REL);
  while (!__atomic_load_n(ctx->go, __ATOMIC_ACQUIRE))
    {
      w5_sleep_ms(1u);
    }
  ctx->res = os_usb_net_driver.probe(ctx->dev, NULL);
  return NULL;
}
#endif

static int test_r2_usb_net_probe_race_and_bridge_reuse(void)
{
  uint32_t round;

  /* [USBC-R2-P3-1] & [USBN-R2-P3-1]: round 0 cold-zeroed; rounds 1..15
   * post-reset WITHOUT memset(g_usb_net_inst), verifying lock_ready reuse and
   * valid netdev_bridge lifecycle without memset(&port->bridge, ...).
   */
  init_fixture(false);
  TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);

  for (round = 0u; round < 16u; round++)
    {
      r2_net_probe_ctx w[2];
      net_test_thread_t th[2];
      uint32_t ready = 0u;
      bool go = false;
      uint32_t ok_cnt = 0u;
      uint32_t rej_cnt = 0u;
      uint32_t t;
      os_usb_net nh = OS_USB_NET_INVALID;

      for (t = 0u; t < 2u; t++)
        {
          memset(&w[t], 0, sizeof(w[t]));
          w[t].dev = &g_devs[1];
          w[t].ready = &ready;
          w[t].go = &go;
          TEST_CHECK(w5_thread_spawn(&th[t], r2_net_probe_worker, &w[t]));
        }
      while (__atomic_load_n(&ready, __ATOMIC_ACQUIRE) < 2u)
        {
#ifdef _WIN32
          SwitchToThread();
#else
          w5_sleep_ms(1u);
#endif
        }
      __atomic_store_n(&go, true, __ATOMIC_RELEASE);
      for (t = 0u; t < 2u; t++)
        {
          TEST_CHECK(w5_thread_join(th[t]));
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
      TEST_CHECK(os_netdev_bridge_is_registered(&g_usb_net_inst.port.bridge));
      TEST_CHECK(g_usb_net_inst.port.bridge.reg_state ==
                 (uint8_t)OS_NETDEV_BRIDGE_REGISTERED);
      TEST_CHECK(os_usb_net_open_device(&g_devs[1], &nh).code == OS_OK);
      TEST_CHECK(os_usb_net_close(nh, OS_DEADLINE_MS(200u)).code == OS_OK);

      /* Deliberately omit memset(&g_usb_net_inst, ...) across rounds */
      os_usb_net_family_reset();
      TEST_CHECK(!os_netdev_bridge_is_registered(&g_usb_net_inst.port.bridge));
      TEST_CHECK(g_usb_net_inst.port.bridge.reg_state ==
                 (uint8_t)OS_NETDEV_BRIDGE_IDLE);
    }

  os_usb_dev_family_reset();
  os_platform_reset();
  return 0;
}

static int test_d3_f2_clear_halt_rearms_bulk_out(void)
{
  os_usb_net net_h = OS_USB_NET_INVALID;
  os_usb_net_state st;
  os_netdev_host_pkt rx_out;
  uint8_t f0[24];
  uint8_t f1[80];
  uint8_t f2[24];
  const uint8_t *frames[1];
  uint16_t lens[1];
  uint8_t ntb_buf[512];
  uint32_t ntb_len;

  if (bring_up_ncm_link(OS_USB_SPEED_FULL, &net_h) != 0)
    {
      return 1;
    }
  complete_ep_in(NCM_EP_INT_ADDR);
  complete_ep_in(NCM_EP_INT_ADDR);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_usb_net_inst.port.rx_armed);

  /* Halt Bulk OUT -> deliver a single-stage NTB (52B < 64B FS MPS) and consume
   * it so rx_dgram_count drops to 0 and net_arm_rx() fails while halted.
   */
  send_ep0_out_setup(0x02u, OS_USB_REQ_SET_FEATURE, OS_USB_FEAT_ENDPOINT_HALT,
                     NCM_EP_OUT_ADDR, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled && g_udc.ep_out_stalled[NCM_EP_BULK_NUM]);

  fill_pattern(f0, sizeof(f0), 0x11u);
  frames[0] = f0;
  lens[0] = (uint16_t)sizeof(f0);
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 1u,
                                    frames, lens, 1u);
  TEST_CHECK(ntb_len < OS_USB_FS_BULK_MPS);
  inject_bulk_out(ntb_buf, ntb_len);
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge,
                                           &rx_out));
  TEST_CHECK(rx_out.len == sizeof(f0) &&
             memcmp(rx_out.data, f0, sizeof(f0)) == 0);
  TEST_CHECK(g_usb_net_inst.port.rx_dgram_count == 0u);
  TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(!g_usb_net_inst.port.rx_armed);
  TEST_CHECK(os_usb_net_get_state(net_h, &st).code == OS_OK &&
             st.rx_dropped_frames == 1u);

  /* CLEAR_FEATURE(ENDPOINT_HALT) on Bulk IN must not spuriously arm Bulk OUT */
  send_ep0_out_setup(0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT,
                     NCM_EP_IN_ADDR, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);
  TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

  /* CLEAR_FEATURE(ENDPOINT_HALT) on Bulk OUT re-arms RX via on_ep_clear_halt */
  send_ep0_out_setup(0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT,
                     NCM_EP_OUT_ADDR, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled && !g_udc.ep_out_stalled[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_usb_net_inst.port.rx_armed);

  /* Multi-stage NTB-16 datagram (> 64B FS MPS) delivers cleanly after recovery */
  fill_pattern(f1, sizeof(f1), 0x42u);
  frames[0] = f1;
  lens[0] = (uint16_t)sizeof(f1);
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 2u,
                                    frames, lens, 1u);
  TEST_CHECK(ntb_len > OS_USB_FS_BULK_MPS);
  inject_bulk_out(ntb_buf, ntb_len);
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge,
                                           &rx_out));
  TEST_CHECK(rx_out.len == sizeof(f1) &&
             memcmp(rx_out.data, f1, sizeof(f1)) == 0);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

  /* Stage 2 arm failure while halted also recovers on CLEAR_FEATURE(HALT) */
  send_ep0_out_setup(0x02u, OS_USB_REQ_SET_FEATURE, OS_USB_FEAT_ENDPOINT_HALT,
                     NCM_EP_OUT_ADDR, NULL, 0u);
  inject_bulk_out(ntb_buf, ntb_len);
  TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             !g_usb_net_inst.port.rx_armed &&
             g_usb_net_inst.port.rx_dgram_count == 0u);
  send_ep0_out_setup(0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT,
                     NCM_EP_OUT_ADDR, NULL, 0u);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             g_usb_net_inst.port.rx_armed);

  /* Guard check: CLEAR_FEATURE(ENDPOINT_HALT) must NOT overwrite unconsumed
   * datagrams when rx_dgram_count > 0u.
   */
  fill_pattern(f2, sizeof(f2), 0x77u);
  frames[0] = f2;
  lens[0] = (uint16_t)sizeof(f2);
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 3u,
                                    frames, lens, 1u);
  TEST_CHECK(ntb_len < OS_USB_FS_BULK_MPS);
  inject_bulk_out(ntb_buf, ntb_len);
  TEST_CHECK(g_usb_net_inst.port.rx_dgram_count == 1u &&
             !g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

  send_ep0_out_setup(0x02u, OS_USB_REQ_SET_FEATURE, OS_USB_FEAT_ENDPOINT_HALT,
                     NCM_EP_OUT_ADDR, NULL, 0u);
  send_ep0_out_setup(0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT,
                     NCM_EP_OUT_ADDR, NULL, 0u);
  TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge,
                                           &rx_out));
  TEST_CHECK(rx_out.len == sizeof(f2) &&
             memcmp(rx_out.data, f2, sizeof(f2)) == 0);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

  TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_usb_net_family_reset();
  os_usb_dev_family_reset();
  os_platform_reset();
  return 0;
}

static int test_d3_f03_ncm_rx_arm_fail_closed_and_self_heal(void)
{
  os_usb_net net_h = OS_USB_NET_INVALID;
  os_usb_dev dev_h = OS_USB_DEV_INVALID;
  os_usb_net_state st;
  test_net_cb_ctx ev;
  os_netdev_host_pkt rx_out;
  os_netdev_host_pkt tx_pkt;
  uint8_t f0[24];
  uint8_t f1[24];
  const uint8_t *frames[1];
  uint16_t lens[1];
  uint8_t ntb_buf[256];
  uint32_t ntb_len;

  /* (a) Initial SET_INTERFACE(alt 1) with failing ep_rx MUST fail closed:
   *     data_alt stays 0, link_up stays false, carrier stays false, EV_LINK_UP
   *     NOT emitted, and Bulk EPs are closed cleanly.
   */
  init_fixture(false);
  TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], g_devs[1].hw_config).code ==
             OS_OK);
  TEST_CHECK(os_usb_net_open_device(&g_devs[1], &net_h).code == OS_OK);
  memset(&ev, 0, sizeof(ev));
  ev.listener.on_event = on_net_ev;
  TEST_CHECK(os_usb_net_set_listener(net_h, &ev.listener,
                                     OS_USB_NET_EV_ALL).code == OS_OK);

  TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &dev_h).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev_h).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(dev_h, OS_DEADLINE_MS(500u)).code == OS_OK);

  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_FULL);
  send_ep0_out_setup(0x00u, OS_USB_REQ_SET_ADDRESS, 7u, 0u, NULL, 0u);
  send_ep0_out_setup(0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);

  g_udc.fail_ep_rx_count = 1u;
  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 1u, NCM_DATA_IF,
                     NULL, 0u);
  TEST_CHECK(g_udc.ep0_stalled);
  TEST_CHECK(os_usb_net_get_state(net_h, &st).code == OS_OK);
  TEST_CHECK(!st.link_up && g_usb_net_inst.port.data_alt == 0u &&
             st.link_changes == 0u);
  TEST_CHECK(ev.up_count == 0u &&
             (ev.last_events & OS_USB_NET_EV_LINK_UP) == 0u);
  TEST_CHECK(!g_udc.ep_in_open[NCM_EP_BULK_NUM] &&
             !g_udc.ep_out_open[NCM_EP_BULK_NUM]);
  TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

  /* Retry SET_INTERFACE(alt 1) succeeds and brings link UP cleanly */
  TEST_CHECK(os_netdev_bridge_host_ifup(&g_usb_net_inst.port.bridge) == 0);
  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 1u, NCM_DATA_IF,
                     NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled);
  complete_ep_in(NCM_EP_INT_ADDR);
  complete_ep_in(NCM_EP_INT_ADDR);
  TEST_CHECK(os_usb_net_get_state(net_h, &st).code == OS_OK);
  TEST_CHECK(st.link_up && g_usb_net_inst.port.data_alt == 1u &&
             st.link_changes == 1u);
  TEST_CHECK(ev.up_count == 1u &&
             (ev.last_events & OS_USB_NET_EV_LINK_UP) != 0u);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

  /* (b1) Mid-session transient ep_rx failure recovers automatically via ifup */
  fill_pattern(f0, sizeof(f0), 0x21u);
  frames[0] = f0;
  lens[0] = (uint16_t)sizeof(f0);
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 1u,
                                    frames, lens, 1u);
  inject_bulk_out(ntb_buf, ntb_len);
  g_udc.fail_ep_rx_count = 1u;
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge,
                                           &rx_out));
  TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             !g_usb_net_inst.port.rx_armed);

  TEST_CHECK(g_usb_net_inst.port.bridge.ops->ifup(
               &g_usb_net_inst.port.bridge).code == OS_OK);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM] &&
             g_usb_net_inst.port.rx_armed);

  /* (b2) Mid-session transient ep_rx failure recovers automatically on TX */
  fill_pattern(f1, sizeof(f1), 0x33u);
  frames[0] = f1;
  lens[0] = (uint16_t)sizeof(f1);
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 2u,
                                    frames, lens, 1u);
  inject_bulk_out(ntb_buf, ntb_len);
  g_udc.fail_ep_rx_count = 1u;
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge,
                                           &rx_out));
  TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

  memset(&tx_pkt, 0, sizeof(tx_pkt));
  tx_pkt.len = 60u;
  fill_pattern(tx_pkt.data, tx_pkt.len, 0x5Au);
  TEST_CHECK(os_netdev_bridge_host_transmit(&g_usb_net_inst.port.bridge,
                                            &tx_pkt) == 0);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  complete_ep_in(NCM_EP_IN_ADDR);

  /* (b3) Transient ep_rx failure during TX recovers on Bulk IN ep_in_done */
  inject_bulk_out(ntb_buf, ntb_len);
  g_udc.fail_ep_rx_count = 3u; /* fail rx_consume + tx_begin + tx_commit */
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge,
                                           &rx_out));
  TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

  memset(&tx_pkt, 0, sizeof(tx_pkt));
  tx_pkt.len = 60u;
  fill_pattern(tx_pkt.data, tx_pkt.len, 0x6Bu);
  TEST_CHECK(os_netdev_bridge_host_transmit(&g_usb_net_inst.port.bridge,
                                            &tx_pkt) == 0);
  TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  complete_ep_in(NCM_EP_IN_ADDR);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

  /* Deliver another NTB-16 datagram cleanly after self-heal */
  inject_bulk_out(ntb_buf, ntb_len);
  TEST_CHECK(os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge,
                                           &rx_out));
  TEST_CHECK(rx_out.len == sizeof(f1) &&
             memcmp(rx_out.data, f1, sizeof(f1)) == 0);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

  TEST_CHECK(os_usb_net_set_listener(net_h, NULL, 0u).code == OS_OK);
  TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_usb_net_family_reset();
  os_usb_dev_family_reset();
  os_platform_reset();
  return 0;
}

/* [REAL-SILICON-REGRESSION] When netdev is DOWN (!ifup — boot default before
 * `ifup usb0` or after `ifdown usb0`), Bulk OUT MUST discard incoming NTBs and
 * immediately re-arm so the USB host (e.g. Win11 usbncm.sys) never hits a Bulk
 * OUT NAK timeout and resets the entire shared composite USB device.
 */
static int test_ifdown_drops_rx_and_rearms_bulk_out(void)
{
  os_usb_net net_h = OS_USB_NET_INVALID;
  os_usb_dev dev_h = OS_USB_DEV_INVALID;
  os_usb_net_state st;
  os_netdev_host_bridge_stats bstats;
  os_netdev_host_pkt rx_out;
  os_netdev_host_pkt tx_pkt;
  uint8_t f0[64];
  uint8_t f1[96];
  uint8_t f2[48];
  const uint8_t *frames[3] = { f0, f1, f2 };
  uint16_t lens[3] = { sizeof(f0), sizeof(f1), sizeof(f2) };
  uint8_t ntb_buf[512];
  uint32_t ntb_len;

  fill_pattern(f0, sizeof(f0), 0x11u);
  fill_pattern(f1, sizeof(f1), 0x22u);
  fill_pattern(f2, sizeof(f2), 0x33u);

  /* 1. Boot default: netdev is DOWN (!ifup) when host selects Alt 1 */
  init_fixture(false);
  TEST_CHECK(mock_udc_probe(&g_devs[0]).code == OS_OK);
  TEST_CHECK(os_usb_net_driver.probe(&g_devs[1], g_devs[1].hw_config).code == OS_OK);
  TEST_CHECK(os_usb_net_open_device(&g_devs[1], &net_h).code == OS_OK);
  TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &dev_h).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(dev_h).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(dev_h, OS_DEADLINE_MS(500u)).code == OS_OK);

  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_FULL);
  send_ep0_out_setup(0x00u, OS_USB_REQ_SET_ADDRESS, 7u, 0u, NULL, 0u);
  send_ep0_out_setup(0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u, NULL, 0u);
  send_ep0_out_setup(0x01u, OS_USB_REQ_SET_INTERFACE, 1u, NCM_DATA_IF, NULL, 0u);
  TEST_CHECK(!g_udc.ep0_stalled && g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  complete_ep_in(NCM_EP_INT_ADDR);
  complete_ep_in(NCM_EP_INT_ADDR);

  /* TX while !ifup rejected cleanly */
  memset(&tx_pkt, 0, sizeof(tx_pkt));
  tx_pkt.len = 60u;
  TEST_CHECK(os_netdev_bridge_host_transmit(&g_usb_net_inst.port.bridge, &tx_pkt) == -EBUSY);

  /* Send two consecutive multi-stage NTBs (3 frames each) while !ifup:
   * Bulk OUT MUST stay armed after BOTH, never wedging, with rxready_count == 0.
   */
  ntb_len = build_valid_ntb16_multi(ntb_buf, sizeof(ntb_buf), 1u, frames, lens, 3u);
  TEST_CHECK(ntb_len > OS_USB_FS_BULK_MPS);
  inject_bulk_out(ntb_buf, ntb_len);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_usb_net_inst.port.rx_dgram_count == 0u);

  inject_bulk_out(ntb_buf, ntb_len);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_usb_net_inst.port.rx_dgram_count == 0u);

  TEST_CHECK(os_netdev_bridge_host_get_stats(&g_usb_net_inst.port.bridge, &bstats));
  TEST_CHECK(!bstats.ifup && bstats.rxready_count == 0u);
  TEST_CHECK(!os_netdev_bridge_host_receive(&g_usb_net_inst.port.bridge, &rx_out));
  TEST_CHECK(os_usb_net_get_state(net_h, &st).code == OS_OK);
  TEST_CHECK(st.rx_ntb_count == 2u && st.rx_frames == 0u && st.rx_dropped_frames == 6u);

  /* 2. Bring netdev UP -> next NTB delivers normally with backpressure,
   *    then ifdown BEFORE consumption MUST flush queue and re-arm Bulk OUT!
   */
  TEST_CHECK(os_netdev_bridge_host_ifup(&g_usb_net_inst.port.bridge) == 0);
  inject_bulk_out(ntb_buf, ntb_len);
  TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_usb_net_inst.port.rx_dgram_count == 3u);

  os_netdev_bridge_host_ifdown(&g_usb_net_inst.port.bridge);
  TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  TEST_CHECK(g_usb_net_inst.port.rx_dgram_count == 0u);
  TEST_CHECK(os_usb_net_get_state(net_h, &st).code == OS_OK);
  TEST_CHECK(st.rx_dropped_frames == 9u);

  /* 3. Concurrent ifdown while rx_peek() is in progress on 3-frame NTB:
   *    rx_consume() MUST discard remaining 2 frames and re-arm Bulk OUT!
   */
  TEST_CHECK(os_netdev_bridge_host_ifup(&g_usb_net_inst.port.bridge) == 0);
  inject_bulk_out(ntb_buf, ntb_len);
  TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
  {
    const uint8_t *frame = NULL;
    uint16_t flen = 0u;
    uint32_t tok = 0u;
    TEST_CHECK(g_usb_net_inst.port.bridge.ops->rx_peek(
                 &g_usb_net_inst.port.bridge, &frame, &flen, &tok));
    TEST_CHECK(flen == sizeof(f0) && memcmp(frame, f0, sizeof(f0)) == 0);

    /* ifdown while peeking must NOT invalidate peeked frame or re-arm early */
    os_netdev_bridge_host_ifdown(&g_usb_net_inst.port.bridge);
    TEST_CHECK(!g_udc.ep_out_armed[NCM_EP_BULK_NUM]);

    /* Consuming peeked frame drops remaining 2 datagrams & immediately re-arms */
    TEST_CHECK(g_usb_net_inst.port.bridge.ops->rx_consume(
                 &g_usb_net_inst.port.bridge, tok, true));
    TEST_CHECK(g_udc.ep_out_armed[NCM_EP_BULK_NUM]);
    TEST_CHECK(g_usb_net_inst.port.rx_dgram_count == 0u);
  }
  TEST_CHECK(os_usb_net_get_state(net_h, &st).code == OS_OK);
  TEST_CHECK(st.rx_frames == 1u && st.rx_dropped_frames == 11u);

  TEST_CHECK(os_usb_net_close(net_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_usb_net_family_reset();
  os_usb_dev_family_reset();
  os_platform_reset();
  return 0;
}

int main(void)
{
  printf("Running test_usb_net_ncm (FS 64B)...\n");
  if (run_speed_suite(OS_USB_SPEED_FULL) != 0)
    {
      return 1;
    }

  printf("Running test_usb_net_ncm (HS 512B)...\n");
  if (run_speed_suite(OS_USB_SPEED_HIGH) != 0)
    {
      return 1;
    }

  printf("Running test_usb_net_ncm (Two-Stage RX FS 64B regressions)...\n");
  if (test_two_stage_rx_fs() != 0)
    {
      return 1;
    }

  printf("Running test_usb_net_ncm (Two-Stage RX HS 512B regressions)...\n");
  if (test_two_stage_rx_hs() != 0)
    {
      return 1;
    }

  printf("Running test_usb_net_ncm (Two-Stage RX Unaligned NTB Max HS)...\n");
  if (test_two_stage_rx_unaligned_ntb_max_hs() != 0)
    {
      return 1;
    }

  printf("Running test_usb_net_ncm (Int IN abort on Alt switch)...\n");
  if (test_int_in_abort_on_alt_switch() != 0)
    {
      return 1;
    }

  printf("Running test_usb_net_ncm (Gate 6 negatives)...\n");
  if (test_gate6_probe_negatives() != 0)
    {
      return 1;
    }

  printf("Running test_usb_net_ncm (open_device + close deadline)...\n");
  if (test_open_device_and_close_deadline() != 0)
    {
      return 1;
    }

  printf("Running test_usb_net_ncm ([T-W5-USBN-1] disconnect-first + DMA + cache-line)...\n");
  if (test_disconnect_first_dma_query_and_cache_line() != 0)
    {
      return 1;
    }

  printf("Running test_usb_net_ncm ([T-W5-USBN-2] link-down + set_listener + TLS faults)...\n");
  if (test_link_down_paths_listener_codes_and_faults() != 0)
    {
      return 1;
    }

  printf("Running test_usb_net_ncm ([T-R2-USBN] probe race + lock_ready + bridge reuse)...\n");
  if (test_r2_usb_net_probe_race_and_bridge_reuse() != 0)
    {
      return 1;
    }

  printf("Running test_usb_net_ncm ([D3-F2] CLEAR_FEATURE(ENDPOINT_HALT) Bulk OUT RX recovery)...\n");
  if (test_d3_f2_clear_halt_rearms_bulk_out() != 0)
    {
      return 1;
    }

  printf("Running test_usb_net_ncm ([D3-F03] fail-closed alt1 + mid-session self-heal)...\n");
  if (test_d3_f03_ncm_rx_arm_fail_closed_and_self_heal() != 0)
    {
      return 1;
    }

  printf("Running test_usb_net_ncm ([IFDOWN-RX] netdev down drops RX and re-arms Bulk OUT)...\n");
  if (test_ifdown_drops_rx_and_rearms_bulk_out() != 0)
    {
      return 1;
    }

  printf("ALL test_usb_net_ncm (FS + HS + Two-Stage RX + Int IN Abort + Malformed Fuzz + Gate 6 + Reset + Wave 5B + R2 + D3-F2 + IFDOWN-RX) PASSED!\n");
  return 0;
}
