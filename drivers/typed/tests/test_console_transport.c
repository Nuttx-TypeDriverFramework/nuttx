#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <errno.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <fcntl.h>
#include <poll.h>
#include <termios.h>

#include <nuttx/irq.h>
#include <nuttx/serial/tioctl.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/console_transport.h>
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_dev_storage.h>
#include <nuttx/typed/backend/usb_serial_storage.h>
#include <nuttx/typed/console.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>
#include <nuttx/typed/usb_dev.h>
#include <nuttx/typed/usb_serial.h>
#include <nuttx/typed/usb_spec.h>

#include <drivers/typed/core/internal.h>
#include <drivers/typed/platform/platform_internal.h>
#include <drivers/typed/tests/console_host_api.h>
#include <host_fault_inject.h>

#define TEST_CHECK(cond) \
  do \
    { \
      if (!(cond)) \
        { \
          fprintf(stderr, "FAIL: %s (%s:%d) last_boot_err='%s'\n", \
                  #cond, __FILE__, __LINE__, \
                  os_platform_last_boot_error() ? os_platform_last_boot_error() : ""); \
          return 1; \
        } \
    } \
  while (0)

#define FDT_MAGIC      UINT32_C(0xd00dfeed)
#define FDT_BEGIN_NODE UINT32_C(1)
#define FDT_END_NODE   UINT32_C(2)
#define FDT_PROP       UINT32_C(3)
#define FDT_END        UINT32_C(9)

/* =========================================================================
 * Host Shims for console.c
 * ========================================================================= */

static uint32_t g_register_driver_calls;
static char g_registered_path[32];
static spinlock_t g_poll_trace_lock = OS_TYPED_SPINLOCK_STATIC_INIT;

int nxsig_usleep(uint32_t usec)
{
  DWORD ms = (usec + 999u) / 1000u;
  Sleep(ms == 0u ? 1u : ms);
  return 0;
}

int register_driver(FAR const char *path,
                    FAR const struct file_operations *fops,
                    mode_t mode,
                    FAR void *priv)
{
  (void)fops;
  (void)mode;
  (void)priv;
  g_register_driver_calls++;
  if (path != NULL)
    {
      size_t n = strlen(path);
      if (n >= sizeof(g_registered_path))
        {
          n = sizeof(g_registered_path) - 1u;
        }
      memcpy(g_registered_path, path, n);
      g_registered_path[n] = '\0';
    }
  return 0;
}

void poll_notify(FAR struct pollfd **fds, int nfds, pollevent_t eventset)
{
  int i;
  irqstate_t flags = spin_lock_irqsave(&g_poll_trace_lock);
  for (i = 0; i < nfds; i++)
    {
      if (fds != NULL && fds[i] != NULL)
        {
          fds[i]->revents |= (fds[i]->events & eventset);
        }
    }
  spin_unlock_irqrestore(&g_poll_trace_lock, flags);
}

static void reset_console_shims(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_poll_trace_lock);
  g_register_driver_calls = 0u;
  g_registered_path[0] = '\0';
  spin_unlock_irqrestore(&g_poll_trace_lock, flags);
}

/* =========================================================================
 * Minimal Big-Endian ICS FDT Builder (with CRC32)
 * ========================================================================= */

typedef struct fdt_builder
{
  uint8_t  struct_buf[2048];
  uint32_t struct_len;
  char     str_buf[512];
  uint32_t str_len;
  uint32_t crc_sblk_off;
} fdt_builder;

static fdt_builder g_fb;
static uint8_t g_fdt_blob[3072];

static void put_be32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)((v >> 24) & 0xFFu);
  p[1] = (uint8_t)((v >> 16) & 0xFFu);
  p[2] = (uint8_t)((v >> 8) & 0xFFu);
  p[3] = (uint8_t)(v & 0xFFu);
}

static void fb_init(fdt_builder *fb)
{
  memset(fb, 0, sizeof(*fb));
}

static uint32_t fb_add_str(fdt_builder *fb, const char *s)
{
  uint32_t off = 0u;
  size_t slen = strlen(s) + 1u;
  while (off < fb->str_len)
    {
      if (strcmp(fb->str_buf + off, s) == 0)
        {
          return off;
        }
      off += (uint32_t)(strlen(fb->str_buf + off) + 1u);
    }
  off = fb->str_len;
  memcpy(fb->str_buf + off, s, slen);
  fb->str_len += (uint32_t)slen;
  return off;
}

static void fb_u32(fdt_builder *fb, uint32_t v)
{
  put_be32(fb->struct_buf + fb->struct_len, v);
  fb->struct_len += 4u;
}

static void fb_begin(fdt_builder *fb, const char *name)
{
  size_t len = strlen(name) + 1u;
  size_t padded = (len + 3u) & ~(size_t)3u;
  fb_u32(fb, FDT_BEGIN_NODE);
  memset(fb->struct_buf + fb->struct_len, 0, padded);
  memcpy(fb->struct_buf + fb->struct_len, name, len);
  fb->struct_len += (uint32_t)padded;
}

static void fb_end(fdt_builder *fb)
{
  fb_u32(fb, FDT_END_NODE);
}

static void fb_prop_raw(fdt_builder *fb,
                        const char *name,
                        const void *data,
                        uint32_t len)
{
  uint32_t nameoff = fb_add_str(fb, name);
  uint32_t padded = (len + 3u) & ~UINT32_C(3);
  fb_u32(fb, FDT_PROP);
  fb_u32(fb, len);
  fb_u32(fb, nameoff);
  if (padded > 0u)
    {
      memset(fb->struct_buf + fb->struct_len, 0, padded);
      if (len > 0u && data != NULL)
        {
          memcpy(fb->struct_buf + fb->struct_len, data, len);
        }
      fb->struct_len += padded;
    }
}

static void fb_prop_str(fdt_builder *fb, const char *name, const char *val)
{
  fb_prop_raw(fb, name, val, (uint32_t)(strlen(val) + 1u));
}

static void fb_prop_u32(fdt_builder *fb, const char *name, uint32_t val)
{
  uint8_t be[4];
  put_be32(be, val);
  fb_prop_raw(fb, name, be, 4u);
}

static void fb_begin_root(fdt_builder *fb, const char *board_name)
{
  static const uint8_t k_zero_fp[OS_DTB_FINGERPRINT_BYTES] = { 0u };
  fb_init(fb);
  fb_begin(fb, "");
  fb_prop_u32(fb, "format-version", OS_DTB_FORMAT_VERSION);
  fb->crc_sblk_off = fb->struct_len + 12u;
  fb_prop_u32(fb, "crc32", 0u);
  fb_prop_raw(fb, "firmware-fingerprint", k_zero_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_prop_str(fb, "board", board_name);
}

static uint32_t fb_finish(fdt_builder *fb, uint8_t *out, uint32_t cap)
{
  uint32_t off_mem_rsvmap = 40u;
  uint32_t off_dt_struct = 56u;
  uint32_t off_dt_strings;
  uint32_t total;
  uint32_t crc_off;
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  uint32_t i;

  fb_u32(fb, FDT_END);
  off_dt_strings = off_dt_struct + fb->struct_len;
  total = off_dt_strings + fb->str_len;
  if (total > cap)
    {
      return 0u;
    }

  memset(out, 0, total);
  put_be32(out + 0u, FDT_MAGIC);
  put_be32(out + 4u, total);
  put_be32(out + 8u, off_dt_struct);
  put_be32(out + 12u, off_dt_strings);
  put_be32(out + 16u, off_mem_rsvmap);
  put_be32(out + 20u, 17u);
  put_be32(out + 24u, 16u);
  put_be32(out + 28u, 0u);
  put_be32(out + 32u, fb->str_len);
  put_be32(out + 36u, fb->struct_len);
  memcpy(out + off_dt_struct, fb->struct_buf, fb->struct_len);
  memcpy(out + off_dt_strings, fb->str_buf, fb->str_len);

  crc_off = off_dt_struct + fb->crc_sblk_off;
  for (i = 0u; i < total; i++)
    {
      uint32_t b = (i >= crc_off && i < crc_off + 4u) ? 0u : out[i];
      int bit;
      crc ^= b;
      for (bit = 0; bit < 8; bit++)
        {
          crc = (crc & 1u) != 0u ? ((crc >> 1) ^ UINT32_C(0xEDB88320))
                                 : (crc >> 1);
        }
    }
  put_be32(out + crc_off, crc ^ UINT32_C(0xFFFFFFFF));
  return total;
}

/* =========================================================================
 * Shared Mock Clock Provider & Platform Pools
 * ========================================================================= */

static _Atomic int g_clk_active_count;
static _Atomic uint32_t g_clk_dis_calls;

struct mock_clk_cfg
{
  uint32_t id;
};

static os_result mock_clk_en(const struct mock_clk_cfg *cfg)
{
  (void)cfg;
  atomic_fetch_add(&g_clk_active_count, 1);
  return OS_RESULT_OK;
}

static os_result mock_clk_dis(const struct mock_clk_cfg *cfg)
{
  (void)cfg;
  atomic_fetch_sub(&g_clk_active_count, 1);
  atomic_fetch_add(&g_clk_dis_calls, 1u);
  return OS_RESULT_OK;
}

static os_result mock_clk_rate(const struct mock_clk_cfg *cfg, uint64_t *out_hz)
{
  (void)cfg;
  if (out_hz != NULL)
    {
      *out_hz = UINT64_C(64000000);
    }
  return OS_RESULT_OK;
}

OS_CLOCK_PROVIDER(g_test_clk_prov, struct mock_clk_cfg,
                  mock_clk_en, mock_clk_dis, mock_clk_rate);

static const os_dtb_field_desc g_clk_cfg_fields[] =
{
  { "id", OS_DTB_FIELD_U32, offsetof(struct mock_clk_cfg, id), sizeof(uint32_t),
    NULL, 0u, 0u, 0u, 0u }
};

struct dummy_hw_cfg
{
  uint8_t reserved;
};

static os_alias_entry g_aliases[6];

/* =========================================================================
 * Test 1: Real console.c + Real g_os_uart_console_ops
 * ========================================================================= */

static _Alignas(32) uint8_t g_uart_rx_ring[256];
static os_uart_family_config_t g_uart_fcfg;

typedef struct mock_uart_hw
{
  os_uart_backend base;
  os_uart_port   *port;
  spinlock_t      lock;
  uint8_t         tx_capture[256];
  uint32_t        tx_len;
  uint8_t         poll_rx_fifo[64];
  uint32_t        poll_rx_head;
  uint32_t        poll_rx_tail;
  uint32_t        rx_poll_calls;
  bool            rx_started;
  bool            inject_eintr_on_read;
} mock_uart_hw;

static mock_uart_hw g_mock_uart;

static os_result mock_uart_configure(os_uart_backend *hw,
                                     const os_uart_line *line,
                                     os_uart_line *actual)
{
  (void)hw;
  if (actual != NULL && line != NULL)
    {
      *actual = *line;
    }
  return OS_RESULT_OK;
}

static os_result mock_uart_tx_poll(os_uart_backend *hw,
                                   const uint8_t *buf,
                                   uint32_t len,
                                   os_deadline deadline,
                                   const volatile bool *abort_flag,
                                   uint32_t *out_sent)
{
  mock_uart_hw *m = OS_CONTAINER_OF(hw, mock_uart_hw, base);
  uint32_t space = (uint32_t)sizeof(m->tx_capture) - m->tx_len;
  uint32_t ncopy = len < space ? len : space;
  (void)deadline;
  (void)abort_flag;
  if (ncopy > 0u)
    {
      memcpy(m->tx_capture + m->tx_len, buf, ncopy);
      m->tx_len += ncopy;
    }
  if (out_sent != NULL)
    {
      *out_sent = len;
    }
  return OS_RESULT_OK;
}

static os_result mock_uart_rx_start_irq(os_uart_backend *hw)
{
  mock_uart_hw *m = OS_CONTAINER_OF(hw, mock_uart_hw, base);
  m->rx_started = true;
  return OS_RESULT_OK;
}

static os_result mock_uart_rx_stop(os_uart_backend *hw)
{
  mock_uart_hw *m = OS_CONTAINER_OF(hw, mock_uart_hw, base);
  m->rx_started = false;
  return OS_RESULT_OK;
}

static os_result mock_uart_shutdown(os_uart_backend *hw)
{
  mock_uart_hw *m = OS_CONTAINER_OF(hw, mock_uart_hw, base);
  m->rx_started = false;
  return OS_RESULT_OK;
}

static os_result mock_uart_rx_poll(os_uart_backend *hw,
                                   uint8_t *buf,
                                   uint32_t cap,
                                   os_deadline deadline,
                                   const volatile bool *abort_flag,
                                   os_uart_rx_info *out)
{
  mock_uart_hw *m = OS_CONTAINER_OF(hw, mock_uart_hw, base);
  uint32_t n = 0u;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }

  for (; ; )
    {
      irqstate_t flags;

      if (abort_flag != NULL && __atomic_load_n(abort_flag, __ATOMIC_ACQUIRE))
        {
          return os_typed_res(OS_CANCELLED, OS_DOMAIN_UART, 0u, 0u);
        }

      bool do_inject = false;

      flags = spin_lock_irqsave(&m->lock);
      m->rx_poll_calls++;
      while (n < cap && m->poll_rx_head != m->poll_rx_tail)
        {
          buf[n++] = m->poll_rx_fifo[m->poll_rx_tail];
          m->poll_rx_tail = (m->poll_rx_tail + 1u) %
                            (uint32_t)sizeof(m->poll_rx_fifo);
        }
      if (n > 0u && m->inject_eintr_on_read)
        {
          m->inject_eintr_on_read = false;
          do_inject = true;
        }
      spin_unlock_irqrestore(&m->lock, flags);

      if (n > 0u)
        {
          if (do_inject)
            {
              host_fault_inject_reset();
              host_fault_inject_mutex_lock_err(-EINTR, 5u);
            }

          if (out != NULL)
            {
              out->bytes_read = n;
            }
          return OS_RESULT_OK;
        }

      if (os_typed_deadline_expired(deadline))
        {
          return os_typed_res(OS_TIMEOUT, OS_DOMAIN_UART, 0u, 0u);
        }

      Sleep(1);
    }
}

static const os_uart_backend_ops g_mock_uart_ops =
{
  .configure    = mock_uart_configure,
  .tx_poll      = mock_uart_tx_poll,
  .rx_poll      = mock_uart_rx_poll,
  .rx_start_irq = mock_uart_rx_start_irq,
  .rx_stop      = mock_uart_rx_stop,
  .shutdown     = mock_uart_shutdown
};

static os_result mock_uart_probe(const os_device_desc *dev,
                                 const struct dummy_hw_cfg *cfg)
{
  os_device_desc *mdev = (os_device_desc *)(uintptr_t)dev;
  os_result res;
  (void)cfg;
  mdev->family_config = (uint8_t *)&g_uart_fcfg;
  g_mock_uart.base.ops = &g_mock_uart_ops;
  res = os_uart_register_device(dev, &g_mock_uart.base);
  g_mock_uart.port = (res.code == OS_OK)
                       ? __atomic_load_n(&g_mock_uart.base.owner,
                                         __ATOMIC_ACQUIRE)
                       : NULL;
  return res.code == OS_OK && g_mock_uart.port != NULL
           ? OS_RESULT_OK
           : os_plat_res(OS_IO_ERROR);
}

OS_DRIVER(g_mock_uart_drv, struct dummy_hw_cfg, mock_uart_probe);

static const os_family_entry g_mock_uart_fams[] =
{
  {
    .name = "uart",
    .family = OS_FAMILY_UART,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .family_fields = NULL,
    .family_field_count = 0u,
    .flags = OS_FAMILY_FLAG_SESSION_PARKED | OS_FAMILY_FLAG_CONSOLE_CAPABLE,
    .dev_stride = (uint32_t)sizeof(os_uart_dev),
    .dev_align = (uint32_t)_Alignof(os_uart_dev),
    .reset = os_uart_family_reset,
    .console_ops = &g_os_uart_console_ops
  }
};

static int boot_mock_uart_console(const char *board_name,
                                  os_transport_mode rx_transport,
                                  os_uart_rx_mode rx_mode,
                                  bool with_debug_alias)
{
  static const os_driver_entry drvs[] =
  {
    { .compatible = "test,uart", .driver = &g_mock_uart_drv, .family = OS_FAMILY_UART }
  };
  static const os_provider_entry provs[] =
  {
    { "g_test_clk_prov", &g_test_clk_prov.base, g_clk_cfg_fields, 1u }
  };
  os_platform_boot_desc bd;
  uint32_t dtb_len;
  os_result res;

  host_fault_inject_reset();
  os_console_host_reset();
  reset_console_shims();
  os_platform_reset();
  os_uart_family_reset();
  memset(&g_mock_uart, 0, sizeof(g_mock_uart));
  spin_lock_init(&g_mock_uart.lock);
  memset(&g_uart_fcfg, 0, sizeof(g_uart_fcfg));
  g_clk_active_count = 0;

  g_uart_fcfg.initial_line.baudrate = 115200u;
  g_uart_fcfg.initial_line.data_bits = 8u;
  g_uart_fcfg.initial_line.parity = OS_UART_PARITY_NONE;
  g_uart_fcfg.initial_line.stop_half_bits = 2u;
  if (rx_transport != OS_TRANSPORT_POLL)
    {
      g_uart_fcfg.rx_ring = g_uart_rx_ring;
      g_uart_fcfg.rx_ring_bytes = (uint32_t)sizeof(g_uart_rx_ring);
    }
  g_uart_fcfg.rx_mode = rx_mode;
  g_uart_fcfg.delimiter = (rx_mode == OS_UART_RX_DELIMITED) ?
                          OS_UART_DELIMITER_LF : OS_UART_DELIMITER_NONE;
  g_uart_fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  g_uart_fcfg.dma.rx_mode = rx_transport;

  fb_begin_root(&g_fb, board_name);
  fb_begin(&g_fb, "chosen");
    fb_prop_str(&g_fb, "console", "usart0");
  fb_end(&g_fb);
  fb_begin(&g_fb, "aliases");
  if (with_debug_alias)
    {
      fb_prop_str(&g_fb, "debug", "usart0");
    }
  fb_end(&g_fb);
  fb_begin(&g_fb, "providers");
    fb_prop_u32(&g_fb, "count", 1u);
    fb_begin(&g_fb, "g_test_clk_prov");
      fb_prop_u32(&g_fb, "phandle", 10u);
      fb_prop_str(&g_fb, "symbol", "g_test_clk_prov");
      fb_prop_u32(&g_fb, "kind", OS_RESOURCE_CLOCK);
    fb_end(&g_fb);
  fb_end(&g_fb);
  fb_begin(&g_fb, "devices");
    fb_prop_u32(&g_fb, "count", 1u);
    fb_begin(&g_fb, "usart0");
      fb_prop_u32(&g_fb, "phandle", 1u);
      fb_prop_str(&g_fb, "compatible", "test,uart");
      fb_prop_str(&g_fb, "family", "uart");
      fb_prop_u32(&g_fb, "init-level", 30u);
      fb_begin(&g_fb, "hw-config");
      fb_end(&g_fb);
      fb_begin(&g_fb, "resources");
        fb_prop_u32(&g_fb, "count", 1u);
        fb_begin(&g_fb, "item-0");
          fb_prop_u32(&g_fb, "provider", 10u);
          fb_prop_u32(&g_fb, "kind", OS_RESOURCE_CLOCK);
          fb_begin(&g_fb, "config");
            fb_prop_u32(&g_fb, "id", 1u);
          fb_end(&g_fb);
        fb_end(&g_fb);
      fb_end(&g_fb);
    fb_end(&g_fb);
  fb_end(&g_fb);
  fb_end(&g_fb);
  dtb_len = fb_finish(&g_fb, g_fdt_blob, (uint32_t)sizeof(g_fdt_blob));
  TEST_CHECK(dtb_len > 0u);

  memset(&bd, 0, sizeof(bd));
  bd.drivers = drvs;
  bd.driver_count = 1u;
  bd.providers = provs;
  bd.provider_count = 1u;
  bd.families = g_mock_uart_fams;
  bd.family_count = 1u;
  if (with_debug_alias)
    {
      memset(g_aliases, 0, sizeof(g_aliases));
      g_aliases[0].alias = "debug";
      g_aliases[0].family = OS_FAMILY_UART;
      bd.aliases = g_aliases;
      bd.alias_count = 1u;
    }

  os_platform_set_console_boot_clock_hold(true);
  res = os_platform_boot(g_fdt_blob, dtb_len, &bd);
  TEST_CHECK(res.code == OS_OK);
  return 0;
}

static int test_console_over_uart_ops(void)
{
  const struct file_operations *fops;
  struct file f;
  struct termios tc;
  struct pollfd pfd;
  char rx_out[32];
  int avail = 0;
  os_result res;
  ssize_t n;

  TEST_CHECK(boot_mock_uart_console("test-uart-console", OS_TRANSPORT_IRQ,
                                    OS_UART_RX_RAW, true) == 0);
  TEST_CHECK(g_clk_active_count == 1);
  TEST_CHECK(os_platform_find_family(OS_FAMILY_UART) == &g_mock_uart_fams[0]);
  TEST_CHECK(os_platform_chosen_console_ops() == &g_os_uart_console_ops);

  os_console_early_initialize();
  TEST_CHECK(g_register_driver_calls == 1u);
  TEST_CHECK(strcmp(g_registered_path, "/dev/console") == 0);

  res = os_console_late_initialize();
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(g_clk_active_count == 1); /* UART session holds clock now */
  TEST_CHECK(g_mock_uart.rx_started);

  fops = os_console_host_fops();
  memset(&f, 0, sizeof(f));
  memset(&tc, 0, sizeof(tc));
  TEST_CHECK(fops->ioctl(&f, TCGETS, (unsigned long)(uintptr_t)&tc) == 0);
  TEST_CHECK(tc.c_speed == 115200u);

  n = fops->write(&f, "hi\n", 3u);
  TEST_CHECK(n == 3);
  TEST_CHECK(g_mock_uart.tx_len == 4u);
  TEST_CHECK(memcmp(g_mock_uart.tx_capture, "hi\r\n", 4u) == 0);
  TEST_CHECK(fops->ioctl(&f, TCSETSW, (unsigned long)(uintptr_t)&tc) == 0);

  memset(&pfd, 0, sizeof(pfd));
  pfd.events = POLLIN | POLLOUT;
  TEST_CHECK(fops->poll(&f, &pfd, true) == 0);
  TEST_CHECK((pfd.revents & POLLOUT) != 0u);
  pfd.revents = 0u;

  {
    const uint8_t rx_in[] = "ok\r";
    os_uart_backend_rx_push(g_mock_uart.port, rx_in, 3u, 0u);
  }
  TEST_CHECK((pfd.revents & POLLIN) != 0u);
  TEST_CHECK(fops->poll(&f, &pfd, false) == 0);

  TEST_CHECK(fops->ioctl(&f, FIONREAD, (unsigned long)(uintptr_t)&avail) == 0);
  TEST_CHECK(avail == 3);

  memset(rx_out, 0, sizeof(rx_out));
  n = fops->read(&f, rx_out, sizeof(rx_out));
  TEST_CHECK(n == 3);
  TEST_CHECK(memcmp(rx_out, "ok\n", 3u) == 0);

  {
    const uint8_t junk[] = "abc";
    os_uart_backend_rx_push(g_mock_uart.port, junk, 3u, 0u);
  }
  TEST_CHECK(fops->ioctl(&f, TCFLSH, TCIFLUSH) == 0);
  avail = -1;
  TEST_CHECK(fops->ioctl(&f, FIONREAD, (unsigned long)(uintptr_t)&avail) == 0);
  TEST_CHECK(avail == 0);

  os_console_host_reset();
  TEST_CHECK(g_clk_active_count == 0);
  return 0;
}

/* =========================================================================
 * Test 2: Real console.c + Mock Non-UART Transport Ops (ZERO UART Anywhere)
 * ========================================================================= */

typedef struct mock_non_uart_transport
{
  spinlock_t               lock;
  bool                     open;
  uint32_t                 open_calls;
  uint32_t                 close_calls;
  uint32_t                 read_calls;
  uint32_t                 drain_calls;
  uint32_t                 listener_set_calls;
  uint32_t                 listener_clear_calls;
  os_console_rx_listener  *listener;
  uint8_t                  tx_buf[256];
  uint32_t                 tx_len;
  uint8_t                  rx_buf[128];
  uint32_t                 rx_head;
  uint32_t                 rx_tail;
  const os_device_desc    *opened_dev;
} mock_non_uart_transport;

static mock_non_uart_transport g_mock_xport;

static os_result mock_xport_open(os_console_transport_ctx *ctx,
                                 const os_device_desc *dev,
                                 uint32_t *out_handle,
                                 os_console_transport_caps *out_caps)
{
  irqstate_t flags;
  (void)ctx;
  if (dev == NULL || out_handle == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_mock_xport.lock);
  g_mock_xport.open = true;
  g_mock_xport.open_calls++;
  g_mock_xport.opened_dev = dev;
  *out_handle = UINT32_C(0x00010007);
  if (out_caps != NULL)
    {
      out_caps->baudrate = 921600u;
      out_caps->rx_enabled = true;
    }
  spin_unlock_irqrestore(&g_mock_xport.lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_xport_close(os_console_transport_ctx *ctx,
                                  uint32_t handle,
                                  os_deadline deadline)
{
  irqstate_t flags;
  (void)ctx;
  (void)deadline;
  if (handle != UINT32_C(0x00010007))
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  flags = spin_lock_irqsave(&g_mock_xport.lock);
  g_mock_xport.open = false;
  g_mock_xport.close_calls++;
  spin_unlock_irqrestore(&g_mock_xport.lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_xport_write(os_console_transport_ctx *ctx,
                                  uint32_t handle,
                                  const uint8_t *buf,
                                  uint32_t len,
                                  os_deadline deadline,
                                  uint32_t *out_sent)
{
  irqstate_t flags;
  uint32_t space;
  uint32_t ncopy;
  (void)ctx;
  (void)deadline;
  if (handle != UINT32_C(0x00010007))
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  flags = spin_lock_irqsave(&g_mock_xport.lock);
  space = (uint32_t)sizeof(g_mock_xport.tx_buf) - g_mock_xport.tx_len;
  ncopy = len < space ? len : space;
  if (ncopy > 0u)
    {
      memcpy(g_mock_xport.tx_buf + g_mock_xport.tx_len, buf, ncopy);
      g_mock_xport.tx_len += ncopy;
    }
  if (out_sent != NULL)
    {
      *out_sent = len;
    }
  spin_unlock_irqrestore(&g_mock_xport.lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_xport_read(os_console_transport_ctx *ctx,
                                 uint32_t handle,
                                 uint8_t *buf,
                                 uint32_t len,
                                 os_deadline deadline,
                                 uint32_t *out_read)
{
  irqstate_t flags;
  uint32_t n = 0u;
  (void)ctx;
  (void)deadline;
  if (handle != UINT32_C(0x00010007))
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  flags = spin_lock_irqsave(&g_mock_xport.lock);
  g_mock_xport.read_calls++;
  while (n < len && g_mock_xport.rx_head != g_mock_xport.rx_tail)
    {
      buf[n++] = g_mock_xport.rx_buf[g_mock_xport.rx_tail];
      g_mock_xport.rx_tail = (g_mock_xport.rx_tail + 1u) %
                             (uint32_t)sizeof(g_mock_xport.rx_buf);
    }
  if (out_read != NULL)
    {
      *out_read = n;
    }
  spin_unlock_irqrestore(&g_mock_xport.lock, flags);
  return n > 0u ? OS_RESULT_OK : os_plat_res(OS_TIMEOUT);
}

static os_result mock_xport_drain(os_console_transport_ctx *ctx,
                                  uint32_t handle,
                                  os_deadline deadline)
{
  irqstate_t flags;
  (void)ctx;
  (void)deadline;
  if (handle != UINT32_C(0x00010007))
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  flags = spin_lock_irqsave(&g_mock_xport.lock);
  g_mock_xport.drain_calls++;
  spin_unlock_irqrestore(&g_mock_xport.lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_xport_set_rx_listener(os_console_transport_ctx *ctx,
                                            uint32_t handle,
                                            os_console_rx_listener *listener)
{
  irqstate_t flags;
  (void)ctx;
  if (handle != UINT32_C(0x00010007))
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  flags = spin_lock_irqsave(&g_mock_xport.lock);
  g_mock_xport.listener = listener;
  if (listener != NULL)
    {
      g_mock_xport.listener_set_calls++;
    }
  else
    {
      g_mock_xport.listener_clear_calls++;
    }
  spin_unlock_irqrestore(&g_mock_xport.lock, flags);
  return OS_RESULT_OK;
}

static const os_console_transport_ops g_mock_non_uart_ops =
{
  .open_device     = mock_xport_open,
  .close           = mock_xport_close,
  .write           = mock_xport_write,
  .read            = mock_xport_read,
  .drain           = mock_xport_drain,
  .set_rx_listener = mock_xport_set_rx_listener
};

static os_result mock_noop_probe(const os_device_desc *dev,
                                 const struct dummy_hw_cfg *cfg)
{
  (void)dev;
  (void)cfg;
  return OS_RESULT_OK;
}

OS_DRIVER(g_mock_noop_drv, struct dummy_hw_cfg, mock_noop_probe);

static DWORD WINAPI delayed_rx_push_thread(LPVOID param)
{
  const char *msg = (const char *)param;
  os_console_rx_listener *listener;
  irqstate_t flags;
  uint32_t waited;
  size_t i;

  for (waited = 0u; waited < 2000u; waited++)
    {
      uint32_t calls;

      flags = spin_lock_irqsave(&g_mock_xport.lock);
      calls = g_mock_xport.read_calls;
      spin_unlock_irqrestore(&g_mock_xport.lock, flags);
      if (calls >= 1u)
        {
          break;
        }
      Sleep(1);
    }

  flags = spin_lock_irqsave(&g_mock_xport.lock);
  for (i = 0u; msg[i] != '\0'; i++)
    {
      uint32_t next = (g_mock_xport.rx_head + 1u) %
                      (uint32_t)sizeof(g_mock_xport.rx_buf);
      if (next != g_mock_xport.rx_tail)
        {
          g_mock_xport.rx_buf[g_mock_xport.rx_head] = (uint8_t)msg[i];
          g_mock_xport.rx_head = next;
        }
    }
  listener = g_mock_xport.listener;
  spin_unlock_irqrestore(&g_mock_xport.lock, flags);

  if (listener != NULL && listener->on_rx_ready != NULL)
    {
      listener->on_rx_ready(listener);
    }
  return 0;
}

static int test_console_over_mock_non_uart_ops(void)
{
  static const os_driver_entry drvs[] =
  {
    { .compatible = "test,mock-cdc", .driver = &g_mock_noop_drv, .family = OS_FAMILY_USB_SERIAL }
  };
  static const os_provider_entry provs[] =
  {
    { "g_test_clk_prov", &g_test_clk_prov.base, g_clk_cfg_fields, 1u }
  };
  static const os_family_entry fams[] =
  {
    {
      .name = "usb_serial",
      .family = OS_FAMILY_USB_SERIAL,
      .family_config_size = 0u,
      .family_config_align = 1u,
      .family_fields = NULL,
      .family_field_count = 0u,
      .flags = OS_FAMILY_FLAG_SESSION_PARKED | OS_FAMILY_FLAG_CONSOLE_CAPABLE,
      .dev_stride = (uint32_t)sizeof(uint32_t),
      .dev_align = (uint32_t)_Alignof(uint32_t),
      .console_ops = &g_mock_non_uart_ops
    }
  };
  os_platform_boot_desc bd;
  const struct file_operations *fops;
  struct file f;
  struct termios tc;
  struct pollfd pfd;
  char rx_out[32];
  HANDLE th;
  uint32_t dtb_len;
  os_result res;
  ssize_t n;

  os_console_host_reset();
  reset_console_shims();
  os_platform_reset();
  memset(&g_mock_xport, 0, sizeof(g_mock_xport));
  spin_lock_init(&g_mock_xport.lock);
  g_clk_active_count = 0;

  fb_begin_root(&g_fb, "test-mock-usb-console");
  fb_begin(&g_fb, "chosen");
    fb_prop_str(&g_fb, "console", "cdc0");
  fb_end(&g_fb);
  fb_begin(&g_fb, "aliases");
  fb_end(&g_fb);
  fb_begin(&g_fb, "providers");
    fb_prop_u32(&g_fb, "count", 1u);
    fb_begin(&g_fb, "g_test_clk_prov");
      fb_prop_u32(&g_fb, "phandle", 10u);
      fb_prop_str(&g_fb, "symbol", "g_test_clk_prov");
      fb_prop_u32(&g_fb, "kind", OS_RESOURCE_CLOCK);
    fb_end(&g_fb);
  fb_end(&g_fb);
  fb_begin(&g_fb, "devices");
    fb_prop_u32(&g_fb, "count", 1u);
    fb_begin(&g_fb, "cdc0");
      fb_prop_u32(&g_fb, "phandle", 1u);
      fb_prop_str(&g_fb, "compatible", "test,mock-cdc");
      fb_prop_str(&g_fb, "family", "usb_serial");
      fb_prop_u32(&g_fb, "init-level", 30u);
      fb_begin(&g_fb, "hw-config");
      fb_end(&g_fb);
      fb_begin(&g_fb, "resources");
        fb_prop_u32(&g_fb, "count", 1u);
        fb_begin(&g_fb, "item-0");
          fb_prop_u32(&g_fb, "provider", 10u);
          fb_prop_u32(&g_fb, "kind", OS_RESOURCE_CLOCK);
          fb_begin(&g_fb, "config");
            fb_prop_u32(&g_fb, "id", 7u);
          fb_end(&g_fb);
        fb_end(&g_fb);
      fb_end(&g_fb);
    fb_end(&g_fb);
  fb_end(&g_fb);
  fb_end(&g_fb);
  dtb_len = fb_finish(&g_fb, g_fdt_blob, (uint32_t)sizeof(g_fdt_blob));
  TEST_CHECK(dtb_len > 0u);

  memset(&bd, 0, sizeof(bd));
  bd.drivers = drvs;
  bd.driver_count = 1u;
  bd.providers = provs;
  bd.provider_count = 1u;
  bd.families = fams;
  bd.family_count = 1u;

  /* Boot clock hold must work for ANY session-parked chosen.console (no UART!) */
  os_platform_set_console_boot_clock_hold(true);
  res = os_platform_boot(g_fdt_blob, dtb_len, &bd);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(g_clk_active_count == 1);
  TEST_CHECK(os_platform_find_family(OS_FAMILY_UART) == NULL);
  TEST_CHECK(os_platform_chosen_console_ops() == &g_mock_non_uart_ops);

  res = os_console_late_initialize();
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(g_clk_active_count == 0); /* Released by os_console_late_initialize */
  TEST_CHECK(g_mock_xport.open);
  TEST_CHECK(g_mock_xport.open_calls == 1u);
  TEST_CHECK(g_mock_xport.listener_set_calls == 1u);
  TEST_CHECK(g_mock_xport.listener != NULL);
  TEST_CHECK(g_mock_xport.opened_dev != NULL);
  TEST_CHECK(strcmp(g_mock_xport.opened_dev->name, "cdc0") == 0);

  fops = os_console_host_fops();
  memset(&f, 0, sizeof(f));
  memset(&tc, 0, sizeof(tc));
  TEST_CHECK(fops->ioctl(&f, TCGETS, (unsigned long)(uintptr_t)&tc) == 0);
  TEST_CHECK(tc.c_speed == 921600u);

  n = fops->write(&f, "cdc\n", 4u);
  TEST_CHECK(n == 4);
  TEST_CHECK(g_mock_xport.tx_len == 5u);
  TEST_CHECK(memcmp(g_mock_xport.tx_buf, "cdc\r\n", 5u) == 0);

  TEST_CHECK(fops->ioctl(&f, TCSETSW, (unsigned long)(uintptr_t)&tc) == 0);
  TEST_CHECK(g_mock_xport.drain_calls == 1u);

  memset(&pfd, 0, sizeof(pfd));
  pfd.events = POLLIN;
  TEST_CHECK(fops->poll(&f, &pfd, true) == 0);
  TEST_CHECK(pfd.revents == 0u);

  th = CreateThread(NULL, 0, delayed_rx_push_thread, (LPVOID)"wake\r", 0, NULL);
  TEST_CHECK(th != NULL);

  memset(rx_out, 0, sizeof(rx_out));
  n = fops->read(&f, rx_out, sizeof(rx_out));
  TEST_CHECK(WaitForSingleObject(th, 2000) == WAIT_OBJECT_0);
  CloseHandle(th);

  TEST_CHECK(n == 5);
  TEST_CHECK(memcmp(rx_out, "wake\n", 5u) == 0);
  TEST_CHECK((pfd.revents & POLLIN) != 0u);
  TEST_CHECK(fops->poll(&f, &pfd, false) == 0);

  os_console_host_reset();
  TEST_CHECK(!g_mock_xport.open);
  TEST_CHECK(g_mock_xport.listener_clear_calls == 1u);
  TEST_CHECK(g_mock_xport.close_calls == 1u);
  return 0;
}

/* =========================================================================
 * Test 3: Real console.c + Real g_os_usb_serial_console_ops + Mock UDC
 * ========================================================================= */

typedef struct udc_tx_item
{
  uint8_t  ep_in;
  uint32_t len;
} udc_tx_item;

typedef struct console_mock_udc
{
  os_usb_udc_backend base;
  os_usb_dev_port   *port;
  spinlock_t         lock;
  bool               ep0_in_armed;
  uint32_t           ep0_in_len;
  uint8_t            in_capture[256];
  uint32_t           in_capture_len;
  uint8_t           *out_buf;
  uint32_t           out_max;
  bool               out_armed;
  HANDLE             tx_ev;
  HANDLE             tx_thread;
  bool               tx_stop;
  bool               stall_tx_in;
  udc_tx_item        q[16];
  uint32_t           q_head;
  uint32_t           q_tail;
  uint32_t           q_count;
} console_mock_udc;

static console_mock_udc g_udc;
static _Alignas(32) uint8_t g_usb_ep0_buf[256];
static _Alignas(32) uint8_t g_usb_setup_buf[32];
static _Alignas(32) uint8_t g_usb_ser_rx_ring[512];
static _Alignas(32) uint8_t g_usb_ser_rx_pkt[64];
static _Alignas(32) uint8_t g_usb_ser_tx_buf[256];
static os_usb_dev_family_config_t g_usb_dev_fcfg;
static os_usb_serial_family_config_t g_usb_ser_fcfg;

static const uint8_t k_usb_dev_desc[18] =
{
  18, 0x01, 0x00, 0x02, 0xEF, 0x02, 0x01, 64,
  0x09, 0x12, 0x30, 0x72, 0x00, 0x01, 1, 2, 3, 1
};

static const uint8_t k_usb_fs_cfg_desc[32] =
{
  9, 0x02, 32, 0, 2, 1, 0, 0xC0, 125,
  9, 0x04, 0, 0, 2, 0x02, 0x02, 0x01, 0,
  7, 0x05, 0x82, 0x02, 64, 0, 0,
  7, 0x05, 0x02, 0x02, 64, 0, 0
};

static const uint8_t k_usb_str_table[] =
{
  4, 0x03, 0x09, 0x04,
  8, 0x03, 'I', 0, 'C', 0, 'S', 0,
  8, 0x03, 'U', 0, 'S', 0, 'B', 0,
  10, 0x03, '0', 0, '0', 0, '0', 0, '1', 0
};

static DWORD WINAPI udc_tx_worker(LPVOID param)
{
  console_mock_udc *u = (console_mock_udc *)param;
  for (;;)
    {
      udc_tx_item item;
      bool have = false;
      irqstate_t flags;

      WaitForSingleObject(u->tx_ev, 50);
      for (;;)
        {
          flags = spin_lock_irqsave(&u->lock);
          if (u->q_count > 0u)
            {
              item = u->q[u->q_tail];
              u->q_tail = (u->q_tail + 1u) % 16u;
              u->q_count--;
              have = true;
            }
          else
            {
              have = false;
              if (u->tx_stop)
                {
                  spin_unlock_irqrestore(&u->lock, flags);
                  return 0;
                }
            }
          spin_unlock_irqrestore(&u->lock, flags);

          if (!have)
            {
              break;
            }
          os_usb_udc_on_ep_in_done(u->port, item.ep_in, item.len);
        }
    }
}

static os_result udc_start(os_usb_udc_backend *hw, uintptr_t setup_addr)
{
  (void)hw;
  (void)setup_addr;
  return OS_RESULT_OK;
}

static void udc_stop(os_usb_udc_backend *hw)
{
  (void)hw;
}

static os_result udc_set_address(os_usb_udc_backend *hw, uint8_t addr)
{
  (void)hw;
  (void)addr;
  return OS_RESULT_OK;
}

static os_result udc_arm_setup(os_usb_udc_backend *hw, uintptr_t setup_addr)
{
  (void)hw;
  (void)setup_addr;
  return OS_RESULT_OK;
}

static os_result udc_ep_open(os_usb_udc_backend *hw,
                             uint8_t ep_addr,
                             os_usb_ep_type type,
                             uint16_t mps)
{
  (void)hw;
  (void)ep_addr;
  (void)type;
  (void)mps;
  return OS_RESULT_OK;
}

static void udc_ep_close(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  (void)hw;
  (void)ep_addr;
}

static os_result udc_ep_stall(os_usb_udc_backend *hw, uint8_t ep_addr, bool s)
{
  (void)hw;
  (void)ep_addr;
  (void)s;
  return OS_RESULT_OK;
}

static bool udc_ep_is_stalled(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  (void)hw;
  (void)ep_addr;
  return false;
}

static os_result udc_ep_tx_irq(os_usb_udc_backend *hw,
                               uint8_t ep_in,
                               const uint8_t *buf,
                               uint32_t len)
{
  console_mock_udc *u = OS_CONTAINER_OF(hw, console_mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_in);
  irqstate_t flags;

  if (n == 0u)
    {
      u->ep0_in_armed = true;
      u->ep0_in_len = len;
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&u->lock);
  if (n == 2u && u->stall_tx_in)
    {
      spin_unlock_irqrestore(&u->lock, flags);
      return OS_RESULT_OK;
    }
  if (n == 2u && len > 0u && buf != NULL)
    {
      uint32_t space = (uint32_t)sizeof(u->in_capture) - u->in_capture_len;
      uint32_t ncopy = len < space ? len : space;
      if (ncopy > 0u)
        {
          memcpy(u->in_capture + u->in_capture_len, buf, ncopy);
          u->in_capture_len += ncopy;
        }
    }
  if (u->q_count < 16u)
    {
      u->q[u->q_head].ep_in = ep_in;
      u->q[u->q_head].len = len;
      u->q_head = (u->q_head + 1u) % 16u;
      u->q_count++;
    }
  spin_unlock_irqrestore(&u->lock, flags);
  SetEvent(u->tx_ev);
  return OS_RESULT_OK;
}

static os_result udc_ep_rx_irq(os_usb_udc_backend *hw,
                               uint8_t ep_out,
                               uint8_t *buf,
                               uint32_t max_len)
{
  console_mock_udc *u = OS_CONTAINER_OF(hw, console_mock_udc, base);
  if (os_usb_ep_num(ep_out) == 2u)
    {
      irqstate_t flags = spin_lock_irqsave(&u->lock);
      u->out_buf = buf;
      u->out_max = max_len;
      u->out_armed = true;
      spin_unlock_irqrestore(&u->lock, flags);
    }
  return OS_RESULT_OK;
}

static void udc_ep_abort(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  console_mock_udc *u = OS_CONTAINER_OF(hw, console_mock_udc, base);
  if (!os_usb_ep_is_in(ep_addr) && os_usb_ep_num(ep_addr) == 2u)
    {
      irqstate_t flags = spin_lock_irqsave(&u->lock);
      u->out_armed = false;
      spin_unlock_irqrestore(&u->lock, flags);
    }
}

static const os_usb_udc_backend_ops g_console_udc_ops =
{
  .start         = udc_start,
  .stop          = udc_stop,
  .set_address   = udc_set_address,
  .ep0_arm_setup = udc_arm_setup,
  .ep_open       = udc_ep_open,
  .ep_close      = udc_ep_close,
  .ep_stall      = udc_ep_stall,
  .ep_is_stalled = udc_ep_is_stalled,
  .ep_tx_irq     = udc_ep_tx_irq,
  .ep_rx_irq     = udc_ep_rx_irq,
  .ep_abort      = udc_ep_abort
};

static os_result console_udc_probe(const os_device_desc *dev,
                                   const struct dummy_hw_cfg *cfg)
{
  os_device_desc *mdev = (os_device_desc *)(uintptr_t)dev;
  os_result res;
  (void)cfg;
  mdev->family_config = (uint8_t *)&g_usb_dev_fcfg;
  g_udc.base.ops = &g_console_udc_ops;
  res = os_usb_dev_register_device(dev, &g_udc.base);
  g_udc.port = (res.code == OS_OK)
                 ? __atomic_load_n(&g_udc.base.owner, __ATOMIC_ACQUIRE)
                 : NULL;
  return res.code == OS_OK && g_udc.port != NULL ? OS_RESULT_OK
                                                 : os_plat_res(OS_IO_ERROR);
}

static os_result console_usb_serial_probe(const os_device_desc *dev)
{
  os_device_desc *mdev = (os_device_desc *)(uintptr_t)dev;
  mdev->family_config = (uint8_t *)&g_usb_ser_fcfg;
  return os_usb_serial_driver.probe(dev, NULL);
}

OS_DRIVER(g_console_udc_drv, struct dummy_hw_cfg, console_udc_probe);
OS_DRIVER_NO_CONFIG(g_console_usb_ser_drv, console_usb_serial_probe);

static int test_console_over_real_usb_serial_ops(void)
{
  static const os_driver_entry drvs[] =
  {
    { .compatible = "test,usb-udc",      .driver = &g_console_udc_drv,     .family = OS_FAMILY_USB_DEV },
    { .compatible = "typed,usb-cdc-acm", .driver = &g_console_usb_ser_drv, .family = OS_FAMILY_USB_SERIAL }
  };
  static const os_family_entry fams[] =
  {
    {
      .name = "usb_dev",
      .family = OS_FAMILY_USB_DEV,
      .family_config_size = 0u,
      .family_config_align = 1u,
      .family_fields = NULL,
      .family_field_count = 0u,
      .flags = 0u,
      .dev_stride = (uint32_t)sizeof(os_usb_dev_instance),
      .dev_align = (uint32_t)_Alignof(os_usb_dev_instance),
      .reset = os_usb_dev_family_reset,
      .console_ops = NULL
    },
    {
      .name = "usb_serial",
      .family = OS_FAMILY_USB_SERIAL,
      .family_config_size = 0u,
      .family_config_align = 1u,
      .family_fields = NULL,
      .family_field_count = 0u,
      .flags = OS_FAMILY_FLAG_CONSOLE_CAPABLE,
      .dev_stride = (uint32_t)sizeof(os_usb_serial_instance),
      .dev_align = (uint32_t)_Alignof(os_usb_serial_instance),
      .reset = os_usb_serial_family_reset,
      .console_ops = &g_os_usb_serial_console_ops
    }
  };
  static const uint8_t k_set_cfg_1[8] =
  {
    0x00u, 0x09u, 0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u
  };
  os_platform_boot_desc bd;
  const struct file_operations *fops;
  struct file f;
  struct termios tc;
  struct pollfd pfd;
  char rx_out[32];
  uint32_t dtb_len;
  uint32_t wait_ms;
  bool armed = false;
  os_result res;
  ssize_t n;

  os_console_host_reset();
  reset_console_shims();
  os_platform_reset();
  os_usb_serial_family_reset();
  os_usb_dev_family_reset();

  memset(&g_udc, 0, sizeof(g_udc));
  spin_lock_init(&g_udc.lock);
  g_udc.tx_ev = CreateEventA(NULL, FALSE, FALSE, NULL);
  TEST_CHECK(g_udc.tx_ev != NULL);
  g_udc.tx_thread = CreateThread(NULL, 0, udc_tx_worker, &g_udc, 0, NULL);
  TEST_CHECK(g_udc.tx_thread != NULL);

  memset(&g_usb_dev_fcfg, 0, sizeof(g_usb_dev_fcfg));
  g_usb_dev_fcfg.device_desc.data = k_usb_dev_desc;
  g_usb_dev_fcfg.device_desc.len = sizeof(k_usb_dev_desc);
  g_usb_dev_fcfg.fs_config_desc.data = k_usb_fs_cfg_desc;
  g_usb_dev_fcfg.fs_config_desc.len = sizeof(k_usb_fs_cfg_desc);
  g_usb_dev_fcfg.string_table.data = k_usb_str_table;
  g_usb_dev_fcfg.string_table.len = sizeof(k_usb_str_table);
  g_usb_dev_fcfg.ep0_buf = g_usb_ep0_buf;
  g_usb_dev_fcfg.ep0_buf_bytes = sizeof(g_usb_ep0_buf);
  g_usb_dev_fcfg.setup_dma_buf = g_usb_setup_buf;
  g_usb_dev_fcfg.setup_dma_buf_bytes = sizeof(g_usb_setup_buf);
  g_usb_dev_fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  g_usb_dev_fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  g_usb_dev_fcfg.max_endpoints = 6u;
  g_usb_dev_fcfg.hs_capable = false;

  memset(&g_usb_ser_fcfg, 0, sizeof(g_usb_ser_fcfg));
  g_usb_ser_fcfg.rx_ring_buf = g_usb_ser_rx_ring;
  g_usb_ser_fcfg.rx_ring_bytes = sizeof(g_usb_ser_rx_ring);
  g_usb_ser_fcfg.rx_pkt_buf = g_usb_ser_rx_pkt;
  g_usb_ser_fcfg.rx_pkt_bytes = sizeof(g_usb_ser_rx_pkt);
  g_usb_ser_fcfg.tx_buf = g_usb_ser_tx_buf;
  g_usb_ser_fcfg.tx_buf_bytes = sizeof(g_usb_ser_tx_buf);
  g_usb_ser_fcfg.fs_mps = 64u;
  g_usb_ser_fcfg.hs_mps = 64u;
  g_usb_ser_fcfg.first_interface = 0u;
  g_usb_ser_fcfg.interface_count = 2u;
  g_usb_ser_fcfg.ep_int_in = 1u;
  g_usb_ser_fcfg.ep_bulk_in = 2u;
  g_usb_ser_fcfg.ep_bulk_out = 2u;
  g_usb_ser_fcfg.require_dtr = false;

  fb_begin_root(&g_fb, "test-real-usb-console");
  fb_begin(&g_fb, "chosen");
    fb_prop_str(&g_fb, "console", "cdc0");
  fb_end(&g_fb);
  fb_begin(&g_fb, "aliases");
  fb_end(&g_fb);
  fb_begin(&g_fb, "providers");
    fb_prop_u32(&g_fb, "count", 0u);
  fb_end(&g_fb);
  fb_begin(&g_fb, "devices");
    fb_prop_u32(&g_fb, "count", 2u);
    fb_begin(&g_fb, "usb0");
      fb_prop_u32(&g_fb, "phandle", 1u);
      fb_prop_str(&g_fb, "compatible", "test,usb-udc");
      fb_prop_str(&g_fb, "family", "usb_dev");
      fb_prop_u32(&g_fb, "init-level", 30u);
      fb_begin(&g_fb, "hw-config");
      fb_end(&g_fb);
      fb_begin(&g_fb, "resources");
        fb_prop_u32(&g_fb, "count", 0u);
      fb_end(&g_fb);
    fb_end(&g_fb);
    fb_begin(&g_fb, "cdc0");
      fb_prop_u32(&g_fb, "phandle", 2u);
      fb_prop_u32(&g_fb, "parent", 1u);
      fb_prop_str(&g_fb, "compatible", "typed,usb-cdc-acm");
      fb_prop_str(&g_fb, "family", "usb_serial");
      fb_prop_u32(&g_fb, "init-level", 40u);
      fb_begin(&g_fb, "hw-config");
      fb_end(&g_fb);
      fb_begin(&g_fb, "resources");
        fb_prop_u32(&g_fb, "count", 0u);
      fb_end(&g_fb);
    fb_end(&g_fb);
  fb_end(&g_fb);
  fb_end(&g_fb);
  dtb_len = fb_finish(&g_fb, g_fdt_blob, (uint32_t)sizeof(g_fdt_blob));
  TEST_CHECK(dtb_len > 0u);

  memset(&bd, 0, sizeof(bd));
  bd.drivers = drvs;
  bd.driver_count = 2u;
  bd.families = fams;
  bd.family_count = 2u;

  res = os_platform_boot(g_fdt_blob, dtb_len, &bd);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(os_platform_chosen_console_ops() == &g_os_usb_serial_console_ops);

  res = os_console_late_initialize();
  TEST_CHECK(res.code == OS_OK);

  /* Connect USB controller, then enumerate -> SET_CONFIGURATION(1) connects CDC-ACM */
  {
    os_usb_dev udev = OS_USB_DEV_INVALID;
    TEST_CHECK(os_usb_dev_open_path("/dev/typed/usb0", &udev).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  }
  {
    static const uint8_t k_set_addr_1[8] =
    {
      0x00u, 0x05u, 0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u
    };
    os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_FULL);
    g_udc.ep0_in_armed = false;
    os_usb_udc_on_setup(g_udc.port, k_set_addr_1);
    TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 0u);
    os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 0u);
  }
  g_udc.ep0_in_armed = false;
  os_usb_udc_on_setup(g_udc.port, k_set_cfg_1);
  TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 0u);
  os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 0u);

  for (wait_ms = 0u; wait_ms < 200u; wait_ms++)
    {
      irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
      armed = g_udc.out_armed;
      spin_unlock_irqrestore(&g_udc.lock, flags);
      if (armed)
        {
          break;
        }
      Sleep(1);
    }
  TEST_CHECK(armed);

  fops = os_console_host_fops();
  memset(&f, 0, sizeof(f));
  memset(&tc, 0, sizeof(tc));
  TEST_CHECK(fops->ioctl(&f, TCGETS, (unsigned long)(uintptr_t)&tc) == 0);
  TEST_CHECK(tc.c_speed == 115200u);

  n = fops->write(&f, "usb\n", 4u);
  TEST_CHECK(n == 4);
  TEST_CHECK(fops->ioctl(&f, TCSETSW, (unsigned long)(uintptr_t)&tc) == 0);
  {
    irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
    uint32_t cap_len = g_udc.in_capture_len;
    bool match = (cap_len == 5u && memcmp(g_udc.in_capture, "usb\r\n", 5u) == 0);
    spin_unlock_irqrestore(&g_udc.lock, flags);
    TEST_CHECK(match);
  }

  memset(&pfd, 0, sizeof(pfd));
  pfd.events = POLLIN;
  TEST_CHECK(fops->poll(&f, &pfd, true) == 0);
  TEST_CHECK(pfd.revents == 0u);

  {
    const uint8_t host_rx[] = "ping\r";
    bool armed_ok;
    irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
    armed_ok = g_udc.out_armed && g_udc.out_buf != NULL && g_udc.out_max >= 5u;
    if (armed_ok)
      {
        memcpy(g_udc.out_buf, host_rx, 5u);
        g_udc.out_armed = false;
      }
    spin_unlock_irqrestore(&g_udc.lock, flags);
    TEST_CHECK(armed_ok);
    os_usb_udc_on_ep_out_done(g_udc.port, os_usb_ep_addr_out(2u), 5u);
  }
  TEST_CHECK((pfd.revents & POLLIN) != 0u);
  TEST_CHECK(fops->poll(&f, &pfd, false) == 0);

  memset(rx_out, 0, sizeof(rx_out));
  n = fops->read(&f, rx_out, sizeof(rx_out));
  TEST_CHECK(n == 5);
  TEST_CHECK(memcmp(rx_out, "ping\n", 5u) == 0);

  os_console_host_reset();
  {
    irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
    g_udc.tx_stop = true;
    spin_unlock_irqrestore(&g_udc.lock, flags);
    SetEvent(g_udc.tx_ev);
  }
  TEST_CHECK(WaitForSingleObject(g_udc.tx_thread, 2000) == WAIT_OBJECT_0);
  CloseHandle(g_udc.tx_thread);
  CloseHandle(g_udc.tx_ev);
  return 0;
}

static int test_usb_console_offline_and_nodtr_silent_drop(void)
{
  static const os_driver_entry drvs[] =
  {
    { .compatible = "test,usb-udc",      .driver = &g_console_udc_drv,     .family = OS_FAMILY_USB_DEV },
    { .compatible = "typed,usb-cdc-acm", .driver = &g_console_usb_ser_drv, .family = OS_FAMILY_USB_SERIAL }
  };
  static const os_family_entry fams[] =
  {
    {
      .name = "usb_dev",
      .family = OS_FAMILY_USB_DEV,
      .family_config_size = 0u,
      .family_config_align = 1u,
      .family_fields = NULL,
      .family_field_count = 0u,
      .flags = 0u,
      .dev_stride = (uint32_t)sizeof(os_usb_dev_instance),
      .dev_align = (uint32_t)_Alignof(os_usb_dev_instance),
      .reset = os_usb_dev_family_reset,
      .console_ops = NULL
    },
    {
      .name = "usb_serial",
      .family = OS_FAMILY_USB_SERIAL,
      .family_config_size = 0u,
      .family_config_align = 1u,
      .family_fields = NULL,
      .family_field_count = 0u,
      .flags = OS_FAMILY_FLAG_CONSOLE_CAPABLE,
      .dev_stride = (uint32_t)sizeof(os_usb_serial_instance),
      .dev_align = (uint32_t)_Alignof(os_usb_serial_instance),
      .reset = os_usb_serial_family_reset,
      .console_ops = &g_os_usb_serial_console_ops
    }
  };
  static const uint8_t k_set_addr_1[8] =
  {
    0x00u, 0x05u, 0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u
  };
  static const uint8_t k_set_cfg_1[8] =
  {
    0x00u, 0x09u, 0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u
  };
  static const uint8_t k_set_dtr_1[8] =
  {
    0x21u, 0x22u, 0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u
  };
  static const uint8_t k_set_dtr_0[8] =
  {
    0x21u, 0x22u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u
  };
  os_platform_boot_desc bd;
  const struct file_operations *fops;
  struct file f;
  struct termios tc;
  uint32_t dtb_len;
  uint32_t wait_ms;
  uint64_t t0_ms;
  bool armed = false;
  os_result res;
  ssize_t n;

  os_console_host_reset();
  reset_console_shims();
  os_platform_reset();
  os_usb_serial_family_reset();
  os_usb_dev_family_reset();

  memset(&g_udc, 0, sizeof(g_udc));
  spin_lock_init(&g_udc.lock);
  g_udc.tx_ev = CreateEventA(NULL, FALSE, FALSE, NULL);
  TEST_CHECK(g_udc.tx_ev != NULL);
  g_udc.tx_thread = CreateThread(NULL, 0, udc_tx_worker, &g_udc, 0, NULL);
  TEST_CHECK(g_udc.tx_thread != NULL);

  memset(&g_usb_dev_fcfg, 0, sizeof(g_usb_dev_fcfg));
  g_usb_dev_fcfg.device_desc.data = k_usb_dev_desc;
  g_usb_dev_fcfg.device_desc.len = sizeof(k_usb_dev_desc);
  g_usb_dev_fcfg.fs_config_desc.data = k_usb_fs_cfg_desc;
  g_usb_dev_fcfg.fs_config_desc.len = sizeof(k_usb_fs_cfg_desc);
  g_usb_dev_fcfg.string_table.data = k_usb_str_table;
  g_usb_dev_fcfg.string_table.len = sizeof(k_usb_str_table);
  g_usb_dev_fcfg.ep0_buf = g_usb_ep0_buf;
  g_usb_dev_fcfg.ep0_buf_bytes = sizeof(g_usb_ep0_buf);
  g_usb_dev_fcfg.setup_dma_buf = g_usb_setup_buf;
  g_usb_dev_fcfg.setup_dma_buf_bytes = sizeof(g_usb_setup_buf);
  g_usb_dev_fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  g_usb_dev_fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  g_usb_dev_fcfg.max_endpoints = 6u;
  g_usb_dev_fcfg.hs_capable = false;

  memset(&g_usb_ser_fcfg, 0, sizeof(g_usb_ser_fcfg));
  g_usb_ser_fcfg.rx_ring_buf = g_usb_ser_rx_ring;
  g_usb_ser_fcfg.rx_ring_bytes = sizeof(g_usb_ser_rx_ring);
  g_usb_ser_fcfg.rx_pkt_buf = g_usb_ser_rx_pkt;
  g_usb_ser_fcfg.rx_pkt_bytes = sizeof(g_usb_ser_rx_pkt);
  g_usb_ser_fcfg.tx_buf = g_usb_ser_tx_buf;
  g_usb_ser_fcfg.tx_buf_bytes = sizeof(g_usb_ser_tx_buf);
  g_usb_ser_fcfg.fs_mps = 64u;
  g_usb_ser_fcfg.hs_mps = 64u;
  g_usb_ser_fcfg.first_interface = 0u;
  g_usb_ser_fcfg.interface_count = 2u;
  g_usb_ser_fcfg.ep_int_in = 1u;
  g_usb_ser_fcfg.ep_bulk_in = 2u;
  g_usb_ser_fcfg.ep_bulk_out = 2u;
  g_usb_ser_fcfg.require_dtr = true;

  fb_begin_root(&g_fb, "test-usb-console-silent-drop");
  fb_begin(&g_fb, "chosen");
    fb_prop_str(&g_fb, "console", "cdc0");
  fb_end(&g_fb);
  fb_begin(&g_fb, "aliases");
  fb_end(&g_fb);
  fb_begin(&g_fb, "providers");
    fb_prop_u32(&g_fb, "count", 0u);
  fb_end(&g_fb);
  fb_begin(&g_fb, "devices");
    fb_prop_u32(&g_fb, "count", 2u);
    fb_begin(&g_fb, "usb0");
      fb_prop_u32(&g_fb, "phandle", 1u);
      fb_prop_str(&g_fb, "compatible", "test,usb-udc");
      fb_prop_str(&g_fb, "family", "usb_dev");
      fb_prop_u32(&g_fb, "init-level", 30u);
      fb_begin(&g_fb, "hw-config");
      fb_end(&g_fb);
      fb_begin(&g_fb, "resources");
        fb_prop_u32(&g_fb, "count", 0u);
      fb_end(&g_fb);
    fb_end(&g_fb);
    fb_begin(&g_fb, "cdc0");
      fb_prop_u32(&g_fb, "phandle", 2u);
      fb_prop_u32(&g_fb, "parent", 1u);
      fb_prop_str(&g_fb, "compatible", "typed,usb-cdc-acm");
      fb_prop_str(&g_fb, "family", "usb_serial");
      fb_prop_u32(&g_fb, "init-level", 40u);
      fb_begin(&g_fb, "hw-config");
      fb_end(&g_fb);
      fb_begin(&g_fb, "resources");
        fb_prop_u32(&g_fb, "count", 0u);
      fb_end(&g_fb);
    fb_end(&g_fb);
  fb_end(&g_fb);
  fb_end(&g_fb);
  dtb_len = fb_finish(&g_fb, g_fdt_blob, (uint32_t)sizeof(g_fdt_blob));
  TEST_CHECK(dtb_len > 0u);

  memset(&bd, 0, sizeof(bd));
  bd.drivers = drvs;
  bd.driver_count = 2u;
  bd.families = fams;
  bd.family_count = 2u;

  res = os_platform_boot(g_fdt_blob, dtb_len, &bd);
  TEST_CHECK(res.code == OS_OK);
  res = os_console_late_initialize();
  TEST_CHECK(res.code == OS_OK);

  fops = os_console_host_fops();
  memset(&f, 0, sizeof(f));
  memset(&tc, 0, sizeof(tc));
  TEST_CHECK(fops->ioctl(&f, TCGETS, (unsigned long)(uintptr_t)&tc) == 0);

  /* 1. Unconfigured (!configured): 0 ms silent drop & TCSETSW drain == 0 */
  t0_ms = (uint64_t)GetTickCount64();
  n = fops->write(&f, "off\n", 4u);
  TEST_CHECK(n == 4);
  TEST_CHECK(((uint64_t)GetTickCount64() - t0_ms) < 200u);
  TEST_CHECK(fops->ioctl(&f, TCSETSW, (unsigned long)(uintptr_t)&tc) == 0);
  {
    irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
    uint32_t cap_len = g_udc.in_capture_len;
    spin_unlock_irqrestore(&g_udc.lock, flags);
    TEST_CHECK(cap_len == 0u);
  }

  /* Enumerate USB -> SET_CONFIGURATION(1), keep DTR = 0 */
  {
    os_usb_dev udev = OS_USB_DEV_INVALID;
    TEST_CHECK(os_usb_dev_open_path("/dev/typed/usb0", &udev).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  }
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_FULL);
  g_udc.ep0_in_armed = false;
  os_usb_udc_on_setup(g_udc.port, k_set_addr_1);
  TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 0u);
  os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 0u);

  g_udc.ep0_in_armed = false;
  os_usb_udc_on_setup(g_udc.port, k_set_cfg_1);
  TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 0u);
  os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 0u);

  for (wait_ms = 0u; wait_ms < 200u; wait_ms++)
    {
      irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
      armed = g_udc.out_armed;
      spin_unlock_irqrestore(&g_udc.lock, flags);
      if (armed)
        {
          break;
        }
      Sleep(1);
    }
  TEST_CHECK(armed);

  /* 2. Configured + require_dtr=true + DTR=0: 0 ms silent drop & TCSETSW == 0 */
  t0_ms = (uint64_t)GetTickCount64();
  n = fops->write(&f, "nodtr\n", 6u);
  TEST_CHECK(n == 6);
  TEST_CHECK(((uint64_t)GetTickCount64() - t0_ms) < 200u);
  TEST_CHECK(fops->ioctl(&f, TCSETSW, (unsigned long)(uintptr_t)&tc) == 0);
  {
    irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
    uint32_t cap_len = g_udc.in_capture_len;
    spin_unlock_irqrestore(&g_udc.lock, flags);
    TEST_CHECK(cap_len == 0u);
  }

  /* 3. SET_CONTROL_LINE_STATE(DTR = 1) -> delivers "hi\r\n" to host */
  g_udc.ep0_in_armed = false;
  os_usb_udc_on_setup(g_udc.port, k_set_dtr_1);
  TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 0u);
  os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 0u);

  n = fops->write(&f, "hi\n", 3u);
  TEST_CHECK(n == 3);
  TEST_CHECK(fops->ioctl(&f, TCSETSW, (unsigned long)(uintptr_t)&tc) == 0);
  {
    irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
    bool match = (g_udc.in_capture_len == 4u &&
                  memcmp(g_udc.in_capture, "hi\r\n", 4u) == 0);
    g_udc.in_capture_len = 0u;
    spin_unlock_irqrestore(&g_udc.lock, flags);
    TEST_CHECK(match);
  }

  /* 4. DTR = 1 + host stops polling Bulk IN (timeout) -> silent drop, no error */
  {
    irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
    g_udc.stall_tx_in = true;
    spin_unlock_irqrestore(&g_udc.lock, flags);
  }
  n = fops->write(&f, "stalled\n", 8u);
  TEST_CHECK(n == 8);
  TEST_CHECK(fops->ioctl(&f, TCSETSW, (unsigned long)(uintptr_t)&tc) == 0);
  {
    irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
    uint32_t cap_len = g_udc.in_capture_len;
    g_udc.stall_tx_in = false;
    g_udc.in_capture_len = 0u;
    spin_unlock_irqrestore(&g_udc.lock, flags);
    TEST_CHECK(cap_len == 0u);
  }

  /* 5. SET_CONTROL_LINE_STATE(DTR = 0) -> resumes immediate 0 ms silent drop */
  g_udc.ep0_in_armed = false;
  os_usb_udc_on_setup(g_udc.port, k_set_dtr_0);
  TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 0u);
  os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 0u);

  t0_ms = (uint64_t)GetTickCount64();
  n = fops->write(&f, "bye\n", 4u);
  TEST_CHECK(n == 4);
  TEST_CHECK(((uint64_t)GetTickCount64() - t0_ms) < 200u);
  {
    irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
    uint32_t cap_len = g_udc.in_capture_len;
    spin_unlock_irqrestore(&g_udc.lock, flags);
    TEST_CHECK(cap_len == 0u);
  }

  /* 6. Orthogonal contrast: direct os_usb_serial_write() (igdbxrpc path)
   *    retains strict OS_UNAVAILABLE (DTR=0), OS_TIMEOUT (stalled Bulk IN),
   *    and OS_DISCONNECTED (!configured).
   */
  os_console_host_reset();
  {
    os_usb_serial ser = OS_USB_SERIAL_INVALID;
    uint32_t written = 99u;

    TEST_CHECK(os_usb_serial_open_path("/dev/typed/cdc0", &ser).code == OS_OK);

    res = os_usb_serial_write(ser, (const uint8_t *)"dbg", 3u,
                              OS_DEADLINE_MS(200u), &written);
    TEST_CHECK(res.code == OS_UNAVAILABLE);
    TEST_CHECK(written == 0u);

    g_udc.ep0_in_armed = false;
    os_usb_udc_on_setup(g_udc.port, k_set_dtr_1);
    TEST_CHECK(g_udc.ep0_in_armed && g_udc.ep0_in_len == 0u);
    os_usb_udc_on_ep_in_done(g_udc.port, os_usb_ep_addr_in(0u), 0u);
    {
      irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
      g_udc.stall_tx_in = true;
      spin_unlock_irqrestore(&g_udc.lock, flags);
    }
    written = 99u;
    res = os_usb_serial_write(ser, (const uint8_t *)"dbg", 3u,
                              OS_DEADLINE_MS(50u), &written);
    TEST_CHECK(res.code == OS_TIMEOUT);
    TEST_CHECK(written == 0u);
    {
      irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
      g_udc.stall_tx_in = false;
      spin_unlock_irqrestore(&g_udc.lock, flags);
    }

    os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_FULL);
    written = 99u;
    res = os_usb_serial_write(ser, (const uint8_t *)"dbg", 3u,
                              OS_DEADLINE_MS(200u), &written);
    TEST_CHECK(res.code == OS_DISCONNECTED);
    TEST_CHECK(written == 0u);

    TEST_CHECK(os_usb_serial_close(ser, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  {
    irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
    g_udc.tx_stop = true;
    spin_unlock_irqrestore(&g_udc.lock, flags);
    SetEvent(g_udc.tx_ev);
  }
  TEST_CHECK(WaitForSingleObject(g_udc.tx_thread, 2000) == WAIT_OBJECT_0);
  CloseHandle(g_udc.tx_thread);
  CloseHandle(g_udc.tx_ev);
  return 0;
}

/* =========================================================================
 * Test 4: DTB Decode Rejects Non-Console Family & Flag-Without-Ops Family
 * ========================================================================= */

static int test_dtb_decode_console_capability_gate(void)
{
  static const os_driver_entry drvs[] =
  {
    { .compatible = "test,spi", .driver = &g_mock_noop_drv, .family = OS_FAMILY_SPI }
  };
  static const os_family_entry fam_no_flag[] =
  {
    {
      .name = "spi",
      .family = OS_FAMILY_SPI,
      .family_config_size = 0u,
      .family_config_align = 1u,
      .flags = OS_FAMILY_FLAG_SESSION_PARKED,
      .dev_stride = (uint32_t)sizeof(uint32_t),
      .dev_align = (uint32_t)_Alignof(uint32_t),
      .console_ops = NULL
    }
  };
  static const os_family_entry fam_null_ops[] =
  {
    {
      .name = "spi",
      .family = OS_FAMILY_SPI,
      .family_config_size = 0u,
      .family_config_align = 1u,
      .flags = OS_FAMILY_FLAG_SESSION_PARKED | OS_FAMILY_FLAG_CONSOLE_CAPABLE,
      .dev_stride = (uint32_t)sizeof(uint32_t),
      .dev_align = (uint32_t)_Alignof(uint32_t),
      .console_ops = NULL
    }
  };
  os_platform_boot_desc bd;
  uint32_t dtb_len;
  os_result res;

  fb_begin_root(&g_fb, "test-bad-console");
  fb_begin(&g_fb, "chosen");
    fb_prop_str(&g_fb, "console", "spi0");
  fb_end(&g_fb);
  fb_begin(&g_fb, "aliases");
  fb_end(&g_fb);
  fb_begin(&g_fb, "providers");
    fb_prop_u32(&g_fb, "count", 0u);
  fb_end(&g_fb);
  fb_begin(&g_fb, "devices");
    fb_prop_u32(&g_fb, "count", 1u);
    fb_begin(&g_fb, "spi0");
      fb_prop_u32(&g_fb, "phandle", 1u);
      fb_prop_str(&g_fb, "compatible", "test,spi");
      fb_prop_str(&g_fb, "family", "spi");
      fb_prop_u32(&g_fb, "init-level", 30u);
      fb_begin(&g_fb, "hw-config");
      fb_end(&g_fb);
      fb_begin(&g_fb, "resources");
        fb_prop_u32(&g_fb, "count", 0u);
      fb_end(&g_fb);
    fb_end(&g_fb);
  fb_end(&g_fb);
  fb_end(&g_fb);
  dtb_len = fb_finish(&g_fb, g_fdt_blob, (uint32_t)sizeof(g_fdt_blob));
  TEST_CHECK(dtb_len > 0u);

  /* Case A: family without OS_FAMILY_FLAG_CONSOLE_CAPABLE */
  os_platform_reset();
  memset(&bd, 0, sizeof(bd));
  bd.drivers = drvs;
  bd.driver_count = 1u;
  bd.families = fam_no_flag;
  bd.family_count = 1u;

  res = os_platform_boot(g_fdt_blob, dtb_len, &bd);
  TEST_CHECK(res.code == OS_TYPE_MISMATCH);

  /* Case B: flag set, but console_ops is NULL */
  os_platform_reset();
  bd.families = fam_null_ops;
  res = os_platform_boot(g_fdt_blob, dtb_len, &bd);
  TEST_CHECK(res.code == OS_TYPE_MISMATCH);
  return 0;
}

/* =========================================================================
 * Test 5: Open External Device Aliases (OS_FAMILY_NONE + Compatible Gate)
 * ========================================================================= */

static os_result fail_probe(const os_device_desc *dev,
                            const struct dummy_hw_cfg *cfg)
{
  (void)dev;
  (void)cfg;
  return os_plat_res(OS_IO_ERROR);
}

OS_DRIVER(g_fail_drv, struct dummy_hw_cfg, fail_probe);

static int test_external_device_alias_resolution(void)
{
  static const os_driver_entry drvs[] =
  {
    { .compatible = "focaltech,ft5446u",        .driver = &g_mock_noop_drv, .family = OS_FAMILY_NONE },
    { .compatible = "st,stm32h7-fmc-sdram",     .driver = &g_mock_noop_drv, .family = OS_FAMILY_NONE },
    { .compatible = "focaltech,ft5446u-broken", .driver = &g_fail_drv,      .family = OS_FAMILY_NONE }
  };
  static const os_device_alias alias_touch0 =
  {
    .name = "touch0",
    .compatible = "focaltech,ft5446u",
    .optional = false
  };
  static const os_device_alias alias_opt_missing =
  {
    .name = "touch_opt",
    .compatible = "focaltech,ft5446u",
    .optional = true
  };
  static const os_device_alias alias_wrong_target =
  {
    .name = "sdram_alias",
    .compatible = "focaltech,ft5446u",
    .optional = false
  };
  static const os_device_alias alias_broken =
  {
    .name = "broken_touch",
    .compatible = "focaltech,ft5446u-broken",
    .optional = true
  };
  os_platform_boot_desc bd;
  const os_device_desc *dev = NULL;
  uint32_t dtb_len;
  os_result res;

  os_platform_reset();

  fb_begin_root(&g_fb, "test-ext-aliases");
  fb_begin(&g_fb, "chosen");
  fb_end(&g_fb);
  fb_begin(&g_fb, "aliases");
    fb_prop_str(&g_fb, "touch0", "ft5446u0");
    fb_prop_str(&g_fb, "sdram_alias", "sdram0");
    fb_prop_str(&g_fb, "broken_touch", "broken0");
  fb_end(&g_fb);
  fb_begin(&g_fb, "providers");
    fb_prop_u32(&g_fb, "count", 0u);
  fb_end(&g_fb);
  fb_begin(&g_fb, "devices");
    fb_prop_u32(&g_fb, "count", 3u);
    fb_begin(&g_fb, "ft5446u0");
      fb_prop_u32(&g_fb, "phandle", 1u);
      fb_prop_str(&g_fb, "compatible", "focaltech,ft5446u");
      fb_prop_str(&g_fb, "family", "none");
      fb_prop_u32(&g_fb, "init-level", 40u);
      fb_begin(&g_fb, "hw-config");
      fb_end(&g_fb);
      fb_begin(&g_fb, "resources");
        fb_prop_u32(&g_fb, "count", 0u);
      fb_end(&g_fb);
    fb_end(&g_fb);
    fb_begin(&g_fb, "sdram0");
      fb_prop_u32(&g_fb, "phandle", 2u);
      fb_prop_str(&g_fb, "compatible", "st,stm32h7-fmc-sdram");
      fb_prop_str(&g_fb, "family", "none");
      fb_prop_u32(&g_fb, "init-level", 20u);
      fb_begin(&g_fb, "hw-config");
      fb_end(&g_fb);
      fb_begin(&g_fb, "resources");
        fb_prop_u32(&g_fb, "count", 0u);
      fb_end(&g_fb);
    fb_end(&g_fb);
    fb_begin(&g_fb, "broken0");
      fb_prop_u32(&g_fb, "phandle", 3u);
      fb_prop_str(&g_fb, "compatible", "focaltech,ft5446u-broken");
      fb_prop_str(&g_fb, "family", "none");
      fb_prop_u32(&g_fb, "init-level", 50u);
      fb_begin(&g_fb, "hw-config");
      fb_end(&g_fb);
      fb_begin(&g_fb, "resources");
        fb_prop_u32(&g_fb, "count", 0u);
      fb_end(&g_fb);
    fb_end(&g_fb);
  fb_end(&g_fb);
  fb_end(&g_fb);
  dtb_len = fb_finish(&g_fb, g_fdt_blob, (uint32_t)sizeof(g_fdt_blob));
  TEST_CHECK(dtb_len > 0u);

  memset(g_aliases, 0, sizeof(g_aliases));
  g_aliases[0].alias = "touch0";
  g_aliases[0].family = OS_FAMILY_NONE;
  g_aliases[0].optional = false;
  g_aliases[1].alias = "touch_opt";
  g_aliases[1].family = OS_FAMILY_NONE;
  g_aliases[1].optional = true;
  g_aliases[2].alias = "sdram_alias";
  g_aliases[2].family = OS_FAMILY_NONE;
  g_aliases[2].optional = false;
  g_aliases[3].alias = "broken_touch";
  g_aliases[3].family = OS_FAMILY_NONE;
  g_aliases[3].optional = true;

  memset(&bd, 0, sizeof(bd));
  bd.drivers = drvs;
  bd.driver_count = 3u;
  bd.aliases = g_aliases;
  bd.alias_count = 4u;

  res = os_platform_boot(g_fdt_blob, dtb_len, &bd);
  TEST_CHECK(res.code == OS_OK);

  /* Matching compatible via os_device_alias */
  res = os_platform_resolve_device_alias(&alias_touch0, "focaltech,ft5446u", &dev);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(dev != NULL);
  TEST_CHECK(dev->family == OS_FAMILY_NONE);
  TEST_CHECK(strcmp(dev->name, "ft5446u0") == 0);
  TEST_CHECK(strcmp(dev->compatible, "focaltech,ft5446u") == 0);

  /* Caller asks for wrong compatible -> OS_TYPE_MISMATCH */
  dev = NULL;
  res = os_platform_resolve_device_alias(&alias_touch0, "goodix,gt911", &dev);
  TEST_CHECK(res.code == OS_TYPE_MISMATCH);
  TEST_CHECK(dev == NULL);

  /* Alias claims ft5446u, but resolved device is actually sdram -> OS_TYPE_MISMATCH */
  dev = NULL;
  res = os_platform_resolve_device_alias(&alias_wrong_target, "focaltech,ft5446u", &dev);
  TEST_CHECK(res.code == OS_TYPE_MISMATCH);
  TEST_CHECK(dev == NULL);

  /* Missing optional alias -> OS_NOT_FOUND */
  dev = NULL;
  res = os_platform_resolve_device_alias(&alias_opt_missing, "focaltech,ft5446u", &dev);
  TEST_CHECK(res.code == OS_NOT_FOUND);
  TEST_CHECK(dev == NULL);

  /* Failed probe device -> OS_UNAVAILABLE */
  dev = NULL;
  res = os_platform_resolve_device_alias(&alias_broken, "focaltech,ft5446u-broken", &dev);
  TEST_CHECK(res.code == OS_UNAVAILABLE);
  TEST_CHECK(dev == NULL);

  /* Path resolution by alias name & by device name */
  dev = NULL;
  res = os_platform_resolve_device_path("/dev/typed/touch0", "focaltech,ft5446u", &dev);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(dev != NULL && strcmp(dev->name, "ft5446u0") == 0);

  dev = NULL;
  res = os_platform_resolve_device_path("/dev/typed/ft5446u0", "focaltech,ft5446u", &dev);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(dev != NULL && strcmp(dev->name, "ft5446u0") == 0);

  /* Path resolution type mismatch / not found / unavailable / bad args */
  res = os_platform_resolve_device_path("/dev/typed/sdram0", "focaltech,ft5446u", &dev);
  TEST_CHECK(res.code == OS_TYPE_MISMATCH);

  res = os_platform_resolve_device_path("/dev/typed/nonexistent", "focaltech,ft5446u", &dev);
  TEST_CHECK(res.code == OS_NOT_FOUND);

  res = os_platform_resolve_device_path("/dev/typed/broken0", "focaltech,ft5446u-broken", &dev);
  TEST_CHECK(res.code == OS_UNAVAILABLE);

  res = os_platform_resolve_device_path("/tmp/touch0", "focaltech,ft5446u", &dev);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);

  res = os_platform_resolve_device_alias(NULL, "focaltech,ft5446u", &dev);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);

  res = os_platform_resolve_device_alias(&alias_touch0, "", &dev);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);

  return 0;
}

typedef struct delayed_poll_push_arg
{
  const char *msg;
  uint32_t    min_poll_calls;
} delayed_poll_push_arg;

static DWORD WINAPI delayed_uart_poll_push_thread(LPVOID param)
{
  const delayed_poll_push_arg *arg = (const delayed_poll_push_arg *)param;
  const char *msg = arg->msg;
  irqstate_t flags;
  uint32_t waited;
  size_t i;

  for (waited = 0u; waited < 2000u; waited++)
    {
      uint32_t calls;

      flags = spin_lock_irqsave(&g_mock_uart.lock);
      calls = g_mock_uart.rx_poll_calls;
      spin_unlock_irqrestore(&g_mock_uart.lock, flags);
      if (calls >= arg->min_poll_calls)
        {
          break;
        }
      Sleep(1);
    }

  flags = spin_lock_irqsave(&g_mock_uart.lock);
  for (i = 0u; msg[i] != '\0'; i++)
    {
      uint32_t next = (g_mock_uart.poll_rx_head + 1u) %
                      (uint32_t)sizeof(g_mock_uart.poll_rx_fifo);
      if (next != g_mock_uart.poll_rx_tail)
        {
          g_mock_uart.poll_rx_fifo[g_mock_uart.poll_rx_head] =
            (uint8_t)msg[i];
          g_mock_uart.poll_rx_head = next;
        }
    }
  spin_unlock_irqrestore(&g_mock_uart.lock, flags);
  return 0u;
}

static int run_uart_poll_console_mode(os_uart_rx_mode rx_mode)
{
  const struct file_operations *fops;
  struct file f;
  char rx_out[32];
  delayed_poll_push_arg push_arg;
  HANDLE th;
  os_result res;
  ssize_t n;

  TEST_CHECK(boot_mock_uart_console("test-uart-poll-console", OS_TRANSPORT_POLL,
                                    rx_mode, false) == 0);

  os_console_early_initialize();
  res = os_console_late_initialize();
  TEST_CHECK(res.code == OS_OK);

  fops = os_console_host_fops();
  memset(&f, 0, sizeof(f));

  if (rx_mode == OS_UART_RX_DELIMITED)
    {
      int avail = -1;
      uint32_t calls_before;

      /* Pre-stage incomplete line "he" before delimiter arrives. */
      g_mock_uart.poll_rx_fifo[0] = 'h';
      g_mock_uart.poll_rx_fifo[1] = 'e';
      g_mock_uart.poll_rx_head = 2u;
      g_mock_uart.poll_rx_tail = 0u;
      calls_before = g_mock_uart.rx_poll_calls;

      /* FIONREAD must NOT burn partial bytes in delimited polling mode. */
      TEST_CHECK(fops->ioctl(&f, FIONREAD, (unsigned long)(uintptr_t)&avail) == 0);
      TEST_CHECK(avail == 0);
      TEST_CHECK(g_mock_uart.rx_poll_calls == calls_before);
      TEST_CHECK(g_mock_uart.poll_rx_tail == 0u);

      push_arg.msg = "llo\n";
      push_arg.min_poll_calls = calls_before + 1u;
      th = CreateThread(NULL, 0u, delayed_uart_poll_push_thread,
                        &push_arg, 0u, NULL);
      TEST_CHECK(th != NULL);
      memset(rx_out, 0, sizeof(rx_out));
      n = fops->read(&f, rx_out, sizeof(rx_out));
      TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
      CloseHandle(th);
      TEST_CHECK(n == 6);
      TEST_CHECK(memcmp(rx_out, "hello\n", 6u) == 0);
    }
  else
    {
      push_arg.msg = "go\r";
      push_arg.min_poll_calls = g_mock_uart.rx_poll_calls + 2u;
      th = CreateThread(NULL, 0u, delayed_uart_poll_push_thread,
                        &push_arg, 0u, NULL);
      TEST_CHECK(th != NULL);
      memset(rx_out, 0, sizeof(rx_out));
      n = fops->read(&f, rx_out, sizeof(rx_out));
      TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
      CloseHandle(th);
      TEST_CHECK(n == 3);
      TEST_CHECK(memcmp(rx_out, "go\n", 3u) == 0);
    }

  os_console_host_reset();
  TEST_CHECK(g_clk_active_count == 0);
  return 0;
}

static int test_console_over_uart_poll_modes(void)
{
  if (run_uart_poll_console_mode(OS_UART_RX_RAW) != 0)
    {
      return 1;
    }
  if (run_uart_poll_console_mode(OS_UART_RX_DELIMITED) != 0)
    {
      return 1;
    }
  return 0;
}

static int test_console_read_eintr_s1_bug_19(void)
{
  const struct file_operations *fops;
  struct file f;
  struct termios tc;
  char rx_out[32];
  HANDLE th;
  uint32_t hits;
  int avail = -1;
  os_result res;
  ssize_t n;

  TEST_CHECK(boot_mock_uart_console("test-console-read-eintr", OS_TRANSPORT_POLL,
                                    OS_UART_RX_RAW, false) == 0);

  os_console_early_initialize();
  res = os_console_late_initialize();
  TEST_CHECK(res.code == OS_OK);

  fops = os_console_host_fops();
  memset(&f, 0, sizeof(f));
  memset(&tc, 0, sizeof(tc));
  TEST_CHECK(fops->ioctl(&f, TCGETS, (unsigned long)(uintptr_t)&tc) == 0);
  tc.c_lflag &= ~(tcflag_t)ECHO;
  TEST_CHECK(fops->ioctl(&f, TCSETS, (unsigned long)(uintptr_t)&tc) == 0);

  /* S1-BUG-19: inject -EINTR (count=5) when blocking ops->read() returns
   * bytes_read so console_read() must re-acquire rx_lock via
   * console_mutex_lock_force(), preserve bytes_read, and clear
   * rx_blocking_read under lock.
   */
  g_mock_uart.inject_eintr_on_read = true;
  {
    delayed_poll_push_arg push_arg;

    push_arg.msg = "abc\r";
    push_arg.min_poll_calls = g_mock_uart.rx_poll_calls + 2u;
    th = CreateThread(NULL, 0u, delayed_uart_poll_push_thread,
                      &push_arg, 0u, NULL);
    TEST_CHECK(th != NULL);

    memset(rx_out, 0, sizeof(rx_out));
    n = fops->read(&f, rx_out, sizeof(rx_out));
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
  }

  hits = host_fault_inject_mutex_lock_hits();
  host_fault_inject_reset();
  TEST_CHECK(hits > 0u);
  TEST_CHECK(n == 4);
  TEST_CHECK(memcmp(rx_out, "abc\n", 4u) == 0);

  /* Stage 2 new bytes and verify FIONREAD succeeds (proves rx_blocking_read
   * was cleared to false and rx_lock was cleanly released).
   */
  g_mock_uart.poll_rx_fifo[g_mock_uart.poll_rx_head] = 'x';
  g_mock_uart.poll_rx_head = (g_mock_uart.poll_rx_head + 1u) %
                             (uint32_t)sizeof(g_mock_uart.poll_rx_fifo);
  g_mock_uart.poll_rx_fifo[g_mock_uart.poll_rx_head] = 'y';
  g_mock_uart.poll_rx_head = (g_mock_uart.poll_rx_head + 1u) %
                             (uint32_t)sizeof(g_mock_uart.poll_rx_fifo);
  TEST_CHECK(fops->ioctl(&f, FIONREAD, (unsigned long)(uintptr_t)&avail) == 0);
  TEST_CHECK(avail == 2);

  os_console_host_reset();
  TEST_CHECK(g_clk_active_count == 0);
  return 0;
}

static int test_console_late_init_eintr_s1_bug_20(void)
{
  const struct file_operations *fops;
  struct file f;
  char rx_out[16];
  uint32_t hits;
  os_result res;
  ssize_t n;

  TEST_CHECK(boot_mock_uart_console("test-console-late-init-eintr",
                                    OS_TRANSPORT_IRQ, OS_UART_RX_RAW,
                                    false) == 0);

  os_console_early_initialize();

  /* S1-BUG-20: inject -EINTR (count=5) across os_console_late_initialize()
   * and verify both tx_lock and rx_lock are force-acquired and cleanly
   * unlocked with hits >= 2.
   */
  host_fault_inject_reset();
  host_fault_inject_mutex_lock_err(-EINTR, 5u);
  res = os_console_late_initialize();
  hits = host_fault_inject_mutex_lock_hits();
  host_fault_inject_reset();

  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(hits >= 2u);

  fops = os_console_host_fops();
  memset(&f, 0, sizeof(f));
  n = fops->write(&f, "ok\n", 3u);
  TEST_CHECK(n == 3);
  TEST_CHECK(g_mock_uart.tx_len == 4u);
  TEST_CHECK(memcmp(g_mock_uart.tx_capture, "ok\r\n", 4u) == 0);

  {
    const uint8_t rx_in[] = "hi\r";
    os_uart_backend_rx_push(g_mock_uart.port, rx_in, 3u, 0u);
  }
  memset(rx_out, 0, sizeof(rx_out));
  n = fops->read(&f, rx_out, sizeof(rx_out));
  TEST_CHECK(n == 3);
  TEST_CHECK(memcmp(rx_out, "hi\n", 3u) == 0);

  os_console_host_reset();
  TEST_CHECK(g_clk_active_count == 0);
  return 0;
}

/* =========================================================================
 * Wave 6A Regression Tests ([T-W6-CON-1] .. [T-W6-CON-4])
 * ========================================================================= */

typedef struct w6_mock_xport
{
  spinlock_t              lock;
  _Atomic uint32_t        in_write;
  _Atomic uint32_t        in_drain;
  _Atomic uint32_t        overlap_count;
  _Atomic uint32_t        write_calls;
  _Atomic uint32_t        drain_calls;
  _Atomic uint32_t        read_calls;
  _Atomic uint32_t        blocking_read_entered;
  _Atomic uint32_t        close_calls;
  _Atomic uint32_t        open_calls;
  _Atomic uint32_t        listener_set_calls;
  _Atomic bool            return_zero_handle;
  _Atomic bool            no_listener_support;
  _Atomic bool            fail_listener_io;
  _Atomic bool            validate_oflag_lines;
  _Atomic bool            bad_oflag_line;
  os_console_rx_listener *listener;

  /* Optional synchronization hooks for open / write / drain serialization */
  HANDLE                  open_entered_ev;
  HANDLE                  open_release_ev;
  HANDLE                  write_entered_ev;
  HANDLE                  write_release_ev;
  HANDLE                  drain_entered_ev;
  HANDLE                  drain_release_ev;

  /* Optional worker callback invoked inside ops->write (runs on caller TLS) */
  void                  (*on_write_cb)(const uint8_t *buf, uint32_t len,
                                       void *ctx);
  void                   *on_write_ctx;

  /* Scripted per-call partial write behavior (for syslog partial TX) */
  uint32_t                script_len;
  uint32_t                script_idx;
  uint32_t                script_sent[8];
  uint16_t                script_code[8];

  /* Wire captures (chronological combined stream + separate typed/lowputc) */
  uint8_t                 typed_buf[1024];
  uint32_t                typed_len;
  uint8_t                 lowputc_buf[1024];
  uint32_t                lowputc_len;
  uint8_t                 wire_buf[1024];
  uint32_t                wire_len;

  /* RX FIFO */
  uint8_t                 rx_fifo[512];
  uint32_t                rx_head;
  uint32_t                rx_tail;
  uint32_t                rx_count;
  HANDLE                  rx_avail_ev;
  bool                    inject_ecanceled_on_block_read;
} w6_mock_xport;

static w6_mock_xport g_w6;

static void w6_lowputc_capture(uint8_t ch)
{
  irqstate_t flags = spin_lock_irqsave(&g_w6.lock);
  if (g_w6.lowputc_len < (uint32_t)sizeof(g_w6.lowputc_buf))
    {
      g_w6.lowputc_buf[g_w6.lowputc_len++] = ch;
    }
  if (g_w6.wire_len < (uint32_t)sizeof(g_w6.wire_buf))
    {
      g_w6.wire_buf[g_w6.wire_len++] = ch;
    }
  spin_unlock_irqrestore(&g_w6.lock, flags);
}

static void w6_clear_captures(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_w6.lock);
  g_w6.typed_len = 0u;
  g_w6.lowputc_len = 0u;
  g_w6.wire_len = 0u;
  g_w6.script_len = 0u;
  g_w6.script_idx = 0u;
  spin_unlock_irqrestore(&g_w6.lock, flags);
}

static void w6_set_on_write_cb(void (*cb)(const uint8_t *buf, uint32_t len,
                                          void *ctx),
                               void *ctx)
{
  irqstate_t flags = spin_lock_irqsave(&g_w6.lock);
  g_w6.on_write_cb = cb;
  g_w6.on_write_ctx = ctx;
  spin_unlock_irqrestore(&g_w6.lock, flags);
}

static void w6_rx_push(const uint8_t *data, uint32_t len, bool notify)
{
  os_console_rx_listener *cb = NULL;
  uint32_t i;
  irqstate_t flags = spin_lock_irqsave(&g_w6.lock);

  for (i = 0u; i < len && g_w6.rx_count < (uint32_t)sizeof(g_w6.rx_fifo); i++)
    {
      g_w6.rx_fifo[g_w6.rx_head] = data[i];
      g_w6.rx_head = (g_w6.rx_head + 1u) % (uint32_t)sizeof(g_w6.rx_fifo);
      g_w6.rx_count++;
    }
  if (notify)
    {
      cb = g_w6.listener;
    }
  spin_unlock_irqrestore(&g_w6.lock, flags);

  if (g_w6.rx_avail_ev != NULL)
    {
      SetEvent(g_w6.rx_avail_ev);
    }
  if (cb != NULL && cb->on_rx_ready != NULL)
    {
      cb->on_rx_ready(cb);
    }
}

static os_result w6_open(os_console_transport_ctx *ctx,
                         const os_device_desc *dev,
                         uint32_t *out_handle,
                         os_console_transport_caps *out_caps)
{
  HANDLE entered_ev;
  HANDLE release_ev;
  irqstate_t flags;
  (void)dev;

  atomic_fetch_add(&g_w6.open_calls, 1u);

  /* transport_ctx MUST arrive zeroed on every open_device() (no stale bytes) */
  if (ctx != NULL)
    {
      size_t i;
      for (i = 0u; i < sizeof(ctx->priv_storage) / sizeof(ctx->priv_storage[0]);
           i++)
        {
          if (ctx->priv_storage[i] != 0u)
            {
              return os_plat_res(OS_IO_ERROR);
            }
        }
    }

  flags = spin_lock_irqsave(&g_w6.lock);
  entered_ev = g_w6.open_entered_ev;
  release_ev = g_w6.open_release_ev;
  g_w6.open_entered_ev = NULL;
  g_w6.open_release_ev = NULL;
  spin_unlock_irqrestore(&g_w6.lock, flags);

  if (entered_ev != NULL)
    {
      if (ctx != NULL)
        {
          ctx->priv_storage[0] = UINT64_C(0xC0DEC0DE12345678);
        }
      SetEvent(entered_ev);
    }
  if (release_ev != NULL)
    {
      (void)WaitForSingleObject(release_ev, 3000u);
      if (ctx != NULL && ctx->priv_storage[0] != UINT64_C(0xC0DEC0DE12345678))
        {
          return os_plat_res(OS_IO_ERROR);
        }
    }

  if (out_caps != NULL)
    {
      out_caps->baudrate = 115200u;
      out_caps->rx_enabled = true;
    }
  if (atomic_load(&g_w6.return_zero_handle))
    {
      if (ctx != NULL)
        {
          memset(ctx->priv_storage, 0xA5, sizeof(ctx->priv_storage));
        }
      *out_handle = 0u;
    }
  else
    {
      *out_handle = UINT32_C(0x00020001);
    }
  return OS_RESULT_OK;
}

static os_result w6_close(os_console_transport_ctx *ctx,
                          uint32_t handle,
                          os_deadline deadline)
{
  (void)ctx;
  (void)deadline;
  if (handle == 0u)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  atomic_fetch_add(&g_w6.close_calls, 1u);
  return OS_RESULT_OK;
}

static os_result w6_write(os_console_transport_ctx *ctx,
                          uint32_t handle,
                          const uint8_t *buf,
                          uint32_t len,
                          os_deadline deadline,
                          uint32_t *out_sent)
{
  uint32_t report_sent = len;
  uint32_t copy_len = len;
  uint16_t code = OS_OK;
  void (*cb)(const uint8_t *, uint32_t, void *) = NULL;
  void *cb_ctx = NULL;
  HANDLE entered_ev;
  HANDLE release_ev;
  irqstate_t flags;

  (void)ctx;
  (void)deadline;
  if (handle != UINT32_C(0x00020001))
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  atomic_fetch_add(&g_w6.write_calls, 1u);
  if (atomic_fetch_add(&g_w6.in_write, 1u) > 0u ||
      atomic_load(&g_w6.in_drain) > 0u)
    {
      atomic_fetch_add(&g_w6.overlap_count, 1u);
    }

  flags = spin_lock_irqsave(&g_w6.lock);
  entered_ev = g_w6.write_entered_ev;
  release_ev = g_w6.write_release_ev;
  g_w6.write_entered_ev = NULL;
  g_w6.write_release_ev = NULL;
  cb = g_w6.on_write_cb;
  cb_ctx = g_w6.on_write_ctx;
  spin_unlock_irqrestore(&g_w6.lock, flags);

  if (entered_ev != NULL)
    {
      SetEvent(entered_ev);
    }
  if (release_ev != NULL)
    {
      WaitForSingleObject(release_ev, 3000u);
    }

  if (atomic_load(&g_w6.validate_oflag_lines))
    {
      bool ok_raw = (len == 5u && memcmp(buf, "line\n", 5u) == 0);
      bool ok_crlf = (len == 6u && memcmp(buf, "line\r\n", 6u) == 0);
      if (!ok_raw && !ok_crlf)
        {
          atomic_store(&g_w6.bad_oflag_line, true);
        }
    }

  flags = spin_lock_irqsave(&g_w6.lock);
  if (g_w6.script_idx < g_w6.script_len)
    {
      uint32_t idx = g_w6.script_idx++;
      report_sent = g_w6.script_sent[idx];
      code = g_w6.script_code[idx];
      copy_len = report_sent < len ? report_sent : len;
    }
  if (copy_len > 0u)
    {
      uint32_t tsp = (uint32_t)sizeof(g_w6.typed_buf) - g_w6.typed_len;
      uint32_t tn = copy_len < tsp ? copy_len : tsp;
      uint32_t wsp = (uint32_t)sizeof(g_w6.wire_buf) - g_w6.wire_len;
      uint32_t wn = copy_len < wsp ? copy_len : wsp;
      if (tn > 0u)
        {
          memcpy(g_w6.typed_buf + g_w6.typed_len, buf, tn);
          g_w6.typed_len += tn;
        }
      if (wn > 0u)
        {
          memcpy(g_w6.wire_buf + g_w6.wire_len, buf, wn);
          g_w6.wire_len += wn;
        }
    }
  spin_unlock_irqrestore(&g_w6.lock, flags);

  if (cb != NULL)
    {
      cb(buf, len, cb_ctx);
    }

  if (out_sent != NULL)
    {
      *out_sent = report_sent;
    }

  atomic_fetch_sub(&g_w6.in_write, 1u);
  return code == OS_OK ? OS_RESULT_OK : os_plat_res(code);
}

static os_result w6_read(os_console_transport_ctx *ctx,
                         uint32_t handle,
                         uint8_t *buf,
                         uint32_t len,
                         os_deadline deadline,
                         uint32_t *out_read)
{
  uint32_t n = 0u;
  bool blocking = (deadline.monotonic_ns != 0u);
  (void)ctx;

  if (out_read != NULL)
    {
      *out_read = 0u;
    }
  if (handle != UINT32_C(0x00020001))
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  atomic_fetch_add(&g_w6.read_calls, 1u);
  if (blocking)
    {
      atomic_fetch_add(&g_w6.blocking_read_entered, 1u);
    }
  for (; ; )
    {
      bool do_inject = false;
      irqstate_t flags = spin_lock_irqsave(&g_w6.lock);
      while (n < len && g_w6.rx_count > 0u)
        {
          buf[n++] = g_w6.rx_fifo[g_w6.rx_tail];
          g_w6.rx_tail = (g_w6.rx_tail + 1u) % (uint32_t)sizeof(g_w6.rx_fifo);
          g_w6.rx_count--;
        }
      if (n > 0u && blocking && g_w6.inject_ecanceled_on_block_read)
        {
          g_w6.inject_ecanceled_on_block_read = false;
          do_inject = true;
        }
      spin_unlock_irqrestore(&g_w6.lock, flags);

      if (n > 0u)
        {
          if (do_inject)
            {
              host_fault_inject_reset();
              host_fault_inject_mutex_lock_err(-ECANCELED, 4u);
            }
          if (out_read != NULL)
            {
              *out_read = n;
            }
          return OS_RESULT_OK;
        }

      if (!blocking || os_typed_deadline_expired(deadline))
        {
          return os_plat_res(OS_TIMEOUT);
        }

      if (g_w6.rx_avail_ev != NULL)
        {
          WaitForSingleObject(g_w6.rx_avail_ev, 20u);
        }
      else
        {
          Sleep(1);
        }
    }
}

static bool w6_wait_blocking_read_entered(uint32_t timeout_ms)
{
  uint32_t waited;
  for (waited = 0u; waited < timeout_ms; waited++)
    {
      if (atomic_load(&g_w6.blocking_read_entered) > 0u)
        {
          return true;
        }
      Sleep(1);
    }
  return atomic_load(&g_w6.blocking_read_entered) > 0u;
}

static os_result w6_drain(os_console_transport_ctx *ctx,
                          uint32_t handle,
                          os_deadline deadline)
{
  HANDLE entered_ev;
  HANDLE release_ev;
  irqstate_t flags;

  (void)ctx;
  (void)deadline;
  if (handle != UINT32_C(0x00020001))
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  atomic_fetch_add(&g_w6.drain_calls, 1u);
  if (atomic_fetch_add(&g_w6.in_drain, 1u) > 0u ||
      atomic_load(&g_w6.in_write) > 0u)
    {
      atomic_fetch_add(&g_w6.overlap_count, 1u);
    }

  flags = spin_lock_irqsave(&g_w6.lock);
  entered_ev = g_w6.drain_entered_ev;
  release_ev = g_w6.drain_release_ev;
  g_w6.drain_entered_ev = NULL;
  g_w6.drain_release_ev = NULL;
  spin_unlock_irqrestore(&g_w6.lock, flags);

  if (entered_ev != NULL)
    {
      SetEvent(entered_ev);
    }
  if (release_ev != NULL)
    {
      WaitForSingleObject(release_ev, 3000u);
    }

  atomic_fetch_sub(&g_w6.in_drain, 1u);
  return OS_RESULT_OK;
}

static os_result w6_set_rx_listener(os_console_transport_ctx *ctx,
                                    uint32_t handle,
                                    os_console_rx_listener *listener)
{
  irqstate_t flags;
  (void)ctx;

  if (handle != UINT32_C(0x00020001))
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  if (listener != NULL && atomic_load(&g_w6.no_listener_support))
    {
      return os_plat_res(OS_UNSUPPORTED);
    }
  if (listener != NULL && atomic_load(&g_w6.fail_listener_io))
    {
      return os_plat_res(OS_IO_ERROR);
    }
  flags = spin_lock_irqsave(&g_w6.lock);
  g_w6.listener = listener;
  spin_unlock_irqrestore(&g_w6.lock, flags);
  if (listener != NULL)
    {
      atomic_fetch_add(&g_w6.listener_set_calls, 1u);
    }
  return OS_RESULT_OK;
}

static const os_console_transport_ops g_w6_ops =
{
  .open_device     = w6_open,
  .close           = w6_close,
  .write           = w6_write,
  .read            = w6_read,
  .drain           = w6_drain,
  .set_rx_listener = w6_set_rx_listener
};

static int w6_boot_console(bool hold_clk, bool do_late_init)
{
  static const os_driver_entry drvs[] =
  {
    { .compatible = "test,w6-con", .driver = &g_mock_noop_drv, .family = OS_FAMILY_USB_SERIAL }
  };
  static const os_provider_entry provs[] =
  {
    { "g_test_clk_prov", &g_test_clk_prov.base, g_clk_cfg_fields, 1u }
  };
  static const os_family_entry fams[] =
  {
    {
      .name = "usb_serial",
      .family = OS_FAMILY_USB_SERIAL,
      .family_config_size = 0u,
      .family_config_align = 1u,
      .flags = OS_FAMILY_FLAG_SESSION_PARKED | OS_FAMILY_FLAG_CONSOLE_CAPABLE,
      .dev_stride = (uint32_t)sizeof(uint32_t),
      .dev_align = (uint32_t)_Alignof(uint32_t),
      .console_ops = &g_w6_ops
    }
  };
  os_platform_boot_desc bd;
  uint32_t dtb_len;
  os_result res;

  host_fault_inject_reset();
  os_console_host_reset();
  reset_console_shims();
  os_platform_reset();
  memset(&g_w6, 0, sizeof(g_w6));
  spin_lock_init(&g_w6.lock);
  g_clk_active_count = 0;
  g_clk_dis_calls = 0u;

  fb_begin_root(&g_fb, "test-w6-console");
  fb_begin(&g_fb, "chosen");
    fb_prop_str(&g_fb, "console", "w6con0");
  fb_end(&g_fb);
  fb_begin(&g_fb, "aliases");
  fb_end(&g_fb);
  fb_begin(&g_fb, "providers");
    fb_prop_u32(&g_fb, "count", 1u);
    fb_begin(&g_fb, "g_test_clk_prov");
      fb_prop_u32(&g_fb, "phandle", 10u);
      fb_prop_str(&g_fb, "symbol", "g_test_clk_prov");
      fb_prop_u32(&g_fb, "kind", OS_RESOURCE_CLOCK);
    fb_end(&g_fb);
  fb_end(&g_fb);
  fb_begin(&g_fb, "devices");
    fb_prop_u32(&g_fb, "count", 1u);
    fb_begin(&g_fb, "w6con0");
      fb_prop_u32(&g_fb, "phandle", 1u);
      fb_prop_str(&g_fb, "compatible", "test,w6-con");
      fb_prop_str(&g_fb, "family", "usb_serial");
      fb_prop_u32(&g_fb, "init-level", 30u);
      fb_begin(&g_fb, "hw-config");
      fb_end(&g_fb);
      fb_begin(&g_fb, "resources");
        fb_prop_u32(&g_fb, "count", 1u);
        fb_begin(&g_fb, "item-0");
          fb_prop_u32(&g_fb, "provider", 10u);
          fb_prop_u32(&g_fb, "kind", OS_RESOURCE_CLOCK);
          fb_begin(&g_fb, "config");
            fb_prop_u32(&g_fb, "id", 1u);
          fb_end(&g_fb);
        fb_end(&g_fb);
      fb_end(&g_fb);
    fb_end(&g_fb);
  fb_end(&g_fb);
  fb_end(&g_fb);
  dtb_len = fb_finish(&g_fb, g_fdt_blob, (uint32_t)sizeof(g_fdt_blob));
  TEST_CHECK(dtb_len > 0u);

  memset(&bd, 0, sizeof(bd));
  bd.drivers = drvs;
  bd.driver_count = 1u;
  bd.providers = provs;
  bd.provider_count = 1u;
  bd.families = fams;
  bd.family_count = 1u;

  os_platform_set_console_boot_clock_hold(hold_clk);
  res = os_platform_boot(g_fdt_blob, dtb_len, &bd);
  TEST_CHECK(res.code == OS_OK);
  os_console_early_initialize();

  if (do_late_init)
    {
      res = os_console_late_initialize();
      TEST_CHECK(res.code == OS_OK);
    }

  return 0;
}

/* [T-W6-CON-1] Atomic c_oflag write vs TCSETS + TCSETSW/TCSETSF tx_lock */

typedef struct w6_oflag_race_ctx
{
  const struct file_operations *fops;
  _Atomic bool                  stop;
  _Atomic uint32_t              iters;
  _Atomic int                   err;
} w6_oflag_race_ctx;

static DWORD WINAPI w6_tcsets_toggler_thread(LPVOID param)
{
  w6_oflag_race_ctx *ctx = (w6_oflag_race_ctx *)param;
  struct file f;
  struct termios tc;
  uint32_t i = 0u;

  memset(&f, 0, sizeof(f));
  memset(&tc, 0, sizeof(tc));
  tc.c_iflag = ICRNL;
  tc.c_cflag = CS8 | CREAD | CLOCAL;
  tc.c_lflag = ECHO | ICANON;
  tc.c_speed = B115200;

  while (!atomic_load(&ctx->stop))
    {
      tc.c_oflag = ((i++ & 1u) == 0u) ? (OPOST | ONLCR) : 0u;
      if (ctx->fops->ioctl(&f, TCSETS, (unsigned long)(uintptr_t)&tc) != 0)
        {
          atomic_store(&ctx->err, -1);
          return 1u;
        }
      atomic_fetch_add(&ctx->iters, 1u);
    }
  return 0u;
}

typedef struct w6_write_arg
{
  const struct file_operations *fops;
  const char                   *data;
  size_t                        len;
  ssize_t                       ret;
} w6_write_arg;

static DWORD WINAPI w6_write_thread(LPVOID param)
{
  w6_write_arg *a = (w6_write_arg *)param;
  struct file f;
  memset(&f, 0, sizeof(f));
  a->ret = a->fops->write(&f, a->data, a->len);
  return 0u;
}

typedef struct w6_ioctl_arg
{
  const struct file_operations *fops;
  int                           cmd;
  struct termios                tc;
  int                           ret;
  int                           inject_err;
  uint32_t                      inject_count;
  uint32_t                      worker_hits;
} w6_ioctl_arg;

static DWORD WINAPI w6_ioctl_thread(LPVOID param)
{
  w6_ioctl_arg *a = (w6_ioctl_arg *)param;
  struct file f;
  memset(&f, 0, sizeof(f));
  host_fault_inject_reset();
  if (a->inject_count > 0u)
    {
      host_fault_inject_mutex_lock_err(a->inject_err, a->inject_count);
    }
  a->ret = a->fops->ioctl(&f, a->cmd, (unsigned long)(uintptr_t)&a->tc);
  a->worker_hits = host_fault_inject_mutex_lock_hits();
  host_fault_inject_reset();
  return 0u;
}

static int test_console_oflag_atomic_and_tcsetsw_tx_lock(void)
{
  const struct file_operations *fops;
  w6_oflag_race_ctx rctx;
  struct file f;
  struct termios tc_raw;
  struct termios tc_crlf;
  struct termios tc_cur;
  HANDLE th_tog;
  HANDLE th_w1;
  HANDLE th_w2;
  HANDLE th_io;
  HANDLE w_ent;
  HANDLE w_rel;
  HANDLE d_ent;
  HANDLE d_rel;
  w6_write_arg w1;
  w6_write_arg w2;
  w6_ioctl_arg io;
  int avail = -1;
  uint32_t i;

  TEST_CHECK(w6_boot_console(false, true) == 0);
  fops = os_console_host_fops();
  memset(&f, 0, sizeof(f));

  /* Part A: concurrent console_write vs TCSETS toggling c_oflag */
  atomic_store(&g_w6.validate_oflag_lines, true);
  memset(&rctx, 0, sizeof(rctx));
  rctx.fops = fops;
  th_tog = CreateThread(NULL, 0u, w6_tcsets_toggler_thread, &rctx, 0u, NULL);
  TEST_CHECK(th_tog != NULL);

  for (i = 0u; i < 2000u && atomic_load(&rctx.iters) == 0u; i++)
    {
      Sleep(1);
    }
  TEST_CHECK(atomic_load(&rctx.iters) > 0u);

  for (i = 0u; i < 400u || (atomic_load(&rctx.iters) < 50u && i < 2000u); i++)
    {
      ssize_t n = fops->write(&f, "line\n", 5u);
      TEST_CHECK(n == 5);
      if (i >= 400u)
        {
          Sleep(1);
        }
    }

  atomic_store(&rctx.stop, true);
  TEST_CHECK(WaitForSingleObject(th_tog, 3000u) == WAIT_OBJECT_0);
  CloseHandle(th_tog);
  atomic_store(&g_w6.validate_oflag_lines, false);
  TEST_CHECK(atomic_load(&rctx.err) == 0);
  TEST_CHECK(atomic_load(&rctx.iters) > 0u);
  TEST_CHECK(!atomic_load(&g_w6.bad_oflag_line));
  TEST_CHECK(atomic_load(&g_w6.overlap_count) == 0u);

  /* Part B: TCSETSW serializes with in-flight write & post-drain write sees new oflag */
  TEST_CHECK(fops->ioctl(&f, TCGETS, (unsigned long)(uintptr_t)&tc_crlf) == 0);
  tc_crlf.c_oflag = OPOST | ONLCR;
  TEST_CHECK(fops->ioctl(&f, TCSETS, (unsigned long)(uintptr_t)&tc_crlf) == 0);
  tc_raw = tc_crlf;
  tc_raw.c_oflag = 0u;

  w_ent = CreateEventA(NULL, TRUE, FALSE, NULL);
  w_rel = CreateEventA(NULL, TRUE, FALSE, NULL);
  d_ent = CreateEventA(NULL, TRUE, FALSE, NULL);
  d_rel = CreateEventA(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(w_ent != NULL && w_rel != NULL && d_ent != NULL && d_rel != NULL);

  w6_clear_captures();
  g_w6.write_entered_ev = w_ent;
  g_w6.write_release_ev = w_rel;
  g_w6.drain_entered_ev = d_ent;
  g_w6.drain_release_ev = d_rel;

  w1.fops = fops;
  w1.data = "pre\n";
  w1.len = 4u;
  w1.ret = -1;
  th_w1 = CreateThread(NULL, 0u, w6_write_thread, &w1, 0u, NULL);
  TEST_CHECK(th_w1 != NULL);
  TEST_CHECK(WaitForSingleObject(w_ent, 2000u) == WAIT_OBJECT_0);

  memset(&io, 0, sizeof(io));
  io.fops = fops;
  io.cmd = TCSETSW;
  io.tc = tc_raw;
  th_io = CreateThread(NULL, 0u, w6_ioctl_thread, &io, 0u, NULL);
  TEST_CHECK(th_io != NULL);

  /* TCSETSW must block on tx_lock until w1 completes ops->write */
  TEST_CHECK(WaitForSingleObject(d_ent, 25u) == WAIT_TIMEOUT);
  TEST_CHECK(atomic_load(&g_w6.drain_calls) == 0u);

  SetEvent(w_rel);
  TEST_CHECK(WaitForSingleObject(d_ent, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_w1, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_w1);
  TEST_CHECK(w1.ret == 4);

  /* A second write started during drain must block and observe raw oflag */
  w2.fops = fops;
  w2.data = "post\n";
  w2.len = 5u;
  w2.ret = -1;
  th_w2 = CreateThread(NULL, 0u, w6_write_thread, &w2, 0u, NULL);
  TEST_CHECK(th_w2 != NULL);
  Sleep(20);
  TEST_CHECK(atomic_load(&g_w6.in_write) == 0u);

  SetEvent(d_rel);
  TEST_CHECK(WaitForSingleObject(th_io, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_w2, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_io);
  CloseHandle(th_w2);
  TEST_CHECK(io.ret == 0);
  TEST_CHECK(w2.ret == 5);
  TEST_CHECK(atomic_load(&g_w6.overlap_count) == 0u);
  TEST_CHECK(g_w6.typed_len == 10u);
  TEST_CHECK(memcmp(g_w6.typed_buf, "pre\r\npost\n", 10u) == 0);

  /* Part C: TCSETSF serializes drain under tx_lock and flushes RX */
  w6_rx_push((const uint8_t *)"stale", 5u, false);
  ResetEvent(w_ent);
  ResetEvent(w_rel);
  g_w6.write_entered_ev = w_ent;
  g_w6.write_release_ev = w_rel;
  w1.data = "x";
  w1.len = 1u;
  w1.ret = -1;
  th_w1 = CreateThread(NULL, 0u, w6_write_thread, &w1, 0u, NULL);
  TEST_CHECK(th_w1 != NULL);
  TEST_CHECK(WaitForSingleObject(w_ent, 2000u) == WAIT_OBJECT_0);

  memset(&io, 0, sizeof(io));
  io.fops = fops;
  io.cmd = TCSETSF;
  io.tc = tc_crlf;
  th_io = CreateThread(NULL, 0u, w6_ioctl_thread, &io, 0u, NULL);
  TEST_CHECK(th_io != NULL);
  Sleep(20);
  TEST_CHECK(atomic_load(&g_w6.drain_calls) == 1u);
  SetEvent(w_rel);
  TEST_CHECK(WaitForSingleObject(th_w1, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_io, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_w1);
  CloseHandle(th_io);
  TEST_CHECK(io.ret == 0);
  TEST_CHECK(atomic_load(&g_w6.drain_calls) == 2u);
  TEST_CHECK(atomic_load(&g_w6.overlap_count) == 0u);
  TEST_CHECK(fops->ioctl(&f, FIONREAD, (unsigned long)(uintptr_t)&avail) == 0);
  TEST_CHECK(avail == 0);

  /* Part D: Worker TLS -EINTR on TCSETSW tx_lock returns error & preserves tc */
  memset(&io, 0, sizeof(io));
  io.fops = fops;
  io.cmd = TCSETSW;
  io.tc = tc_raw;
  io.inject_err = -EINTR;
  io.inject_count = 1u;
  th_io = CreateThread(NULL, 0u, w6_ioctl_thread, &io, 0u, NULL);
  TEST_CHECK(th_io != NULL);
  TEST_CHECK(WaitForSingleObject(th_io, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_io);
  TEST_CHECK(io.ret == -EINTR);
  TEST_CHECK(io.worker_hits > 0u);
  memset(&tc_cur, 0, sizeof(tc_cur));
  TEST_CHECK(fops->ioctl(&f, TCGETS, (unsigned long)(uintptr_t)&tc_cur) == 0);
  TEST_CHECK(tc_cur.c_oflag == (OPOST | ONLCR));

  CloseHandle(w_ent);
  CloseHandle(w_rel);
  CloseHandle(d_ent);
  CloseHandle(d_rel);
  os_console_host_reset();
  return 0;
}

/* [T-W6-CON-2] Dual-reader echo unlock zero-drop + rx_sem wake + TLS faults */

typedef struct w6_read_arg
{
  const struct file_operations *fops;
  char                          buf[128];
  size_t                        cap;
  int                           oflags;
  ssize_t                       ret;
  uint32_t                      worker_hits;
} w6_read_arg;

static DWORD WINAPI w6_read_thread(LPVOID param)
{
  w6_read_arg *a = (w6_read_arg *)param;
  struct file f;
  memset(&f, 0, sizeof(f));
  f.f_oflags = a->oflags;
  host_fault_inject_reset();
  a->ret = a->fops->read(&f, a->buf, a->cap);
  a->worker_hits = host_fault_inject_mutex_lock_hits();
  host_fault_inject_reset();
  return 0u;
}

typedef struct w6_echo_fault_ctx
{
  int                           err_code;
  bool                          fill_peer_rx;
  bool                          only_on_bs;
  _Atomic bool                  fired;
  HANDLE                        peer_go_ev;
  HANDLE                        peer_done_ev;
} w6_echo_fault_ctx;

static void w6_on_echo_write(const uint8_t *buf, uint32_t len, void *ctx)
{
  w6_echo_fault_ctx *ec = (w6_echo_fault_ctx *)ctx;
  if (ec->only_on_bs && !(len == 3u && memcmp(buf, "\b \b", 3u) == 0))
    {
      return;
    }
  if (atomic_exchange(&ec->fired, true))
    {
      return;
    }
  if (ec->fill_peer_rx && ec->peer_go_ev != NULL && ec->peer_done_ev != NULL)
    {
      SetEvent(ec->peer_go_ev);
      WaitForSingleObject(ec->peer_done_ev, 3000u);
    }
  host_fault_inject_mutex_lock_err(ec->err_code, 1u);
}

typedef struct w6_peer_fill_arg
{
  const struct file_operations *fops;
  HANDLE                        go_ev;
  HANDLE                        done_ev;
  size_t                        read_len;
  char                          buf[64];
  ssize_t                       ret;
  int                           avail_after;
} w6_peer_fill_arg;

static DWORD WINAPI w6_peer_fill_thread(LPVOID param)
{
  w6_peer_fill_arg *p = (w6_peer_fill_arg *)param;
  struct file f;
  struct termios tc;

  memset(&f, 0, sizeof(f));
  f.f_oflags = O_NONBLOCK;
  WaitForSingleObject(p->go_ev, 3000u);

  /* Disable ECHO briefly so peer reads 63 bytes cleanly in one shot,
   * then call FIONREAD to refill g_console.rx_buf to 64/64 FULL while
   * Reader A is unlocked inside echo!
   */
  memset(&tc, 0, sizeof(tc));
  (void)p->fops->ioctl(&f, TCGETS, (unsigned long)(uintptr_t)&tc);
  tc.c_lflag &= ~(tcflag_t)(ECHO | ICANON);
  (void)p->fops->ioctl(&f, TCSETS, (unsigned long)(uintptr_t)&tc);

  p->ret = p->fops->read(&f, p->buf, p->read_len);
  p->avail_after = -1;
  (void)p->fops->ioctl(&f, FIONREAD, (unsigned long)(uintptr_t)&p->avail_after);

  SetEvent(p->done_ev);
  return 0u;
}

typedef struct w6_late_init_arg
{
  os_result res;
  uint32_t  worker_hits;
} w6_late_init_arg;

static DWORD WINAPI w6_late_init_ecanceled_thread(LPVOID param)
{
  w6_late_init_arg *a = (w6_late_init_arg *)param;
  host_fault_inject_reset();
  host_fault_inject_mutex_lock_err(-ECANCELED, 4u);
  a->res = os_console_late_initialize();
  a->worker_hits = host_fault_inject_mutex_lock_hits();
  host_fault_inject_reset();
  return 0u;
}

static int test_console_dual_reader_echo_unlock_no_drop_and_wake(void)
{
  const struct file_operations *fops;
  struct file f;
  struct termios tc;
  uint8_t line64[64];
  uint8_t stream128[128];
  char tail_buf[64];
  w6_read_arg rA;
  w6_read_arg rB;
  w6_echo_fault_ctx ec;
  w6_peer_fill_arg pf;
  w6_late_init_arg li;
  HANDLE thA;
  HANDLE thB;
  HANDLE thP;
  uint32_t i;
  int avail = -1;
  ssize_t n;

  for (i = 0u; i < 63u; i++)
    {
      line64[i] = (uint8_t)('A' + (i % 26u));
    }
  line64[2] = '\b';
  line64[63] = '\n';

  for (i = 0u; i < 127u; i++)
    {
      stream128[i] = (uint8_t)('!' + (i % 90u));
    }
  stream128[2] = '\b';
  stream128[127] = '\n';

  /* Sub-test A: Sleeping peer B must wake via rx_sem when A hits -EINTR on
   * echo relock with 63 bytes remaining in g_console.rx_buf.
   */
  TEST_CHECK(w6_boot_console(false, true) == 0);
  fops = os_console_host_fops();

  memset(&ec, 0, sizeof(ec));
  ec.err_code = -EINTR;
  ec.only_on_bs = true;
  w6_set_on_write_cb(w6_on_echo_write, &ec);

  memset(&rB, 0, sizeof(rB));
  rB.fops = fops;
  rB.cap = sizeof(rB.buf);
  thB = CreateThread(NULL, 0u, w6_read_thread, &rB, 0u, NULL);
  TEST_CHECK(thB != NULL);

  /* Iteration 1 consumes the initial late-init wake token; iteration 2 blocks */
  for (i = 0u; i < 400u && atomic_load(&g_w6.read_calls) < 2u; i++)
    {
      Sleep(1);
    }
  TEST_CHECK(atomic_load(&g_w6.read_calls) >= 2u);
  Sleep(15); /* Ensure B is blocked inside nxsem_wait(&g_console.rx_sem) */

  /* Push 64-byte line WITHOUT firing on_rx_ready so rx_sem count stays 0 */
  w6_rx_push(line64, 64u, false);

  memset(&rA, 0, sizeof(rA));
  rA.fops = fops;
  rA.cap = 64u;
  thA = CreateThread(NULL, 0u, w6_read_thread, &rA, 0u, NULL);
  TEST_CHECK(thA != NULL);

  TEST_CHECK(WaitForSingleObject(thA, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(thB, 2000u) == WAIT_OBJECT_0);
  CloseHandle(thA);
  CloseHandle(thB);
  w6_set_on_write_cb(NULL, NULL);

  TEST_CHECK(rA.worker_hits > 0u);
  TEST_CHECK(rA.ret == 1);
  TEST_CHECK((uint8_t)rA.buf[0] == line64[0]);
  TEST_CHECK(rB.ret == 61);
  TEST_CHECK(memcmp(rB.buf, line64 + 3u, 61u) == 0);

  /* Sub-test B: Blocking ops->read() (no listener) + peer refills rx_buf to
   * 64/64 FULL during A's echo unlock + worker TLS -ECANCELED -> ZERO drops.
   */
  TEST_CHECK(w6_boot_console(false, false) == 0);
  atomic_store(&g_w6.no_listener_support, true);
  g_w6.rx_avail_ev = CreateEventA(NULL, FALSE, FALSE, NULL);
  TEST_CHECK(g_w6.rx_avail_ev != NULL);
  TEST_CHECK(os_console_late_initialize().code == OS_OK);
  fops = os_console_host_fops();

  memset(&ec, 0, sizeof(ec));
  ec.err_code = -ECANCELED;
  ec.fill_peer_rx = true;
  ec.only_on_bs = true;
  ec.peer_go_ev = CreateEventA(NULL, TRUE, FALSE, NULL);
  ec.peer_done_ev = CreateEventA(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(ec.peer_go_ev != NULL && ec.peer_done_ev != NULL);
  w6_set_on_write_cb(w6_on_echo_write, &ec);

  memset(&pf, 0, sizeof(pf));
  pf.fops = fops;
  pf.go_ev = ec.peer_go_ev;
  pf.done_ev = ec.peer_done_ev;
  pf.read_len = 61u;
  thP = CreateThread(NULL, 0u, w6_peer_fill_thread, &pf, 0u, NULL);
  TEST_CHECK(thP != NULL);

  memset(&rA, 0, sizeof(rA));
  rA.fops = fops;
  rA.cap = 64u;
  thA = CreateThread(NULL, 0u, w6_read_thread, &rA, 0u, NULL);
  TEST_CHECK(thA != NULL);

  TEST_CHECK(w6_wait_blocking_read_entered(2000u));
  w6_rx_push(stream128, 128u, false);

  TEST_CHECK(WaitForSingleObject(thP, 3000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(thA, 3000u) == WAIT_OBJECT_0);
  CloseHandle(thP);
  CloseHandle(thA);
  w6_set_on_write_cb(NULL, NULL);

  TEST_CHECK(rA.worker_hits > 0u);
  TEST_CHECK(rA.ret == 1);
  TEST_CHECK((uint8_t)rA.buf[0] == stream128[0]);
  TEST_CHECK(pf.ret == 61);
  TEST_CHECK(memcmp(pf.buf, stream128 + 3u, 61u) == 0);
  TEST_CHECK(pf.avail_after == 64);

  memset(&f, 0, sizeof(f));
  memset(tail_buf, 0, sizeof(tail_buf));
  n = fops->read(&f, tail_buf, sizeof(tail_buf));
  TEST_CHECK(n == 64);
  TEST_CHECK(memcmp(tail_buf, stream128 + 64u, 64u) == 0);

  CloseHandle(ec.peer_go_ev);
  CloseHandle(ec.peer_done_ev);
  CloseHandle(g_w6.rx_avail_ev);
  g_w6.rx_avail_ev = NULL;

  /* Sub-test C: Backspace echo relock TLS -EINTR when recvd drops 1 -> 0 */
  TEST_CHECK(w6_boot_console(false, true) == 0);
  fops = os_console_host_fops();
  memset(&ec, 0, sizeof(ec));
  ec.err_code = -EINTR;
  ec.only_on_bs = true;
  w6_set_on_write_cb(w6_on_echo_write, &ec);
  w6_rx_push((const uint8_t *)"a\bXYZ\n", 6u, false);

  memset(&rA, 0, sizeof(rA));
  rA.fops = fops;
  rA.cap = 32u;
  thA = CreateThread(NULL, 0u, w6_read_thread, &rA, 0u, NULL);
  TEST_CHECK(thA != NULL);
  TEST_CHECK(WaitForSingleObject(thA, 2000u) == WAIT_OBJECT_0);
  CloseHandle(thA);
  w6_set_on_write_cb(NULL, NULL);

  TEST_CHECK(rA.worker_hits > 0u);
  TEST_CHECK(rA.ret == -EINTR);
  memset(&f, 0, sizeof(f));
  memset(tail_buf, 0, sizeof(tail_buf));
  n = fops->read(&f, tail_buf, sizeof(tail_buf));
  TEST_CHECK(n == 4);
  TEST_CHECK(memcmp(tail_buf, "XYZ\n", 4u) == 0);

  /* Sub-test D: Worker TLS -ECANCELED in late_initialize + blocking read
   * force-relock (exercises os_typed_mutex_lock_force with worker_hits > 0).
   */
  TEST_CHECK(w6_boot_console(true, false) == 0);
  atomic_store(&g_w6.no_listener_support, true);
  g_w6.rx_avail_ev = CreateEventA(NULL, FALSE, FALSE, NULL);
  TEST_CHECK(g_w6.rx_avail_ev != NULL);

  memset(&li, 0, sizeof(li));
  thA = CreateThread(NULL, 0u, w6_late_init_ecanceled_thread, &li, 0u, NULL);
  TEST_CHECK(thA != NULL);
  TEST_CHECK(WaitForSingleObject(thA, 3000u) == WAIT_OBJECT_0);
  CloseHandle(thA);
  TEST_CHECK(li.res.code == OS_OK);
  TEST_CHECK(li.worker_hits >= 4u);

  fops = os_console_host_fops();
  memset(&f, 0, sizeof(f));
  memset(&tc, 0, sizeof(tc));
  TEST_CHECK(fops->ioctl(&f, TCGETS, (unsigned long)(uintptr_t)&tc) == 0);
  tc.c_lflag &= ~(tcflag_t)ECHO;
  TEST_CHECK(fops->ioctl(&f, TCSETS, (unsigned long)(uintptr_t)&tc) == 0);

  g_w6.inject_ecanceled_on_block_read = true;
  memset(&rA, 0, sizeof(rA));
  rA.fops = fops;
  rA.cap = 32u;
  thA = CreateThread(NULL, 0u, w6_read_thread, &rA, 0u, NULL);
  TEST_CHECK(thA != NULL);
  TEST_CHECK(w6_wait_blocking_read_entered(2000u));
  w6_rx_push((const uint8_t *)"force\r", 6u, false);
  TEST_CHECK(WaitForSingleObject(thA, 3000u) == WAIT_OBJECT_0);
  CloseHandle(thA);
  TEST_CHECK(rA.worker_hits >= 4u);
  TEST_CHECK(rA.ret == 6);
  TEST_CHECK(memcmp(rA.buf, "force\n", 6u) == 0);

  w6_rx_push((const uint8_t *)"ok", 2u, false);
  TEST_CHECK(fops->ioctl(&f, FIONREAD, (unsigned long)(uintptr_t)&avail) == 0);
  TEST_CHECK(avail == 2);

  CloseHandle(g_w6.rx_avail_ev);
  g_w6.rx_avail_ev = NULL;
  os_console_host_reset();
  return 0;
}

/* [T-W6-CON-3] console_syslog_write partial TX failure never duplicates */

typedef struct w6_syslog_fault_arg
{
  const char *msg;
  size_t      len;
  ssize_t     ret;
  uint32_t    worker_hits;
} w6_syslog_fault_arg;

static DWORD WINAPI w6_syslog_eintr_thread(LPVOID param)
{
  w6_syslog_fault_arg *a = (w6_syslog_fault_arg *)param;
  host_fault_inject_reset();
  host_fault_inject_mutex_lock_err(-EINTR, 1u);
  a->ret = os_console_host_syslog_write(a->msg, a->len);
  a->worker_hits = host_fault_inject_mutex_lock_hits();
  host_fault_inject_reset();
  return 0u;
}

static int test_console_syslog_partial_tx_no_duplicate(void)
{
  char big_in[300];
  char big_exp[304];
  uint32_t exp_len = 0u;
  uint32_t i;
  w6_syslog_fault_arg sa;
  HANDLE th;

  TEST_CHECK(w6_boot_console(false, true) == 0);
  os_console_host_set_lowputc(w6_lowputc_capture);

  /* Case 1: Single batch partial TX (4 of 12 sent, then OS_TIMEOUT) */
  w6_clear_captures();
  g_w6.script_len = 1u;
  g_w6.script_sent[0] = 4u;
  g_w6.script_code[0] = OS_TIMEOUT;
  TEST_CHECK(os_console_host_syslog_write("hello\nworld", 11u) == 11);
  TEST_CHECK(g_w6.typed_len == 4u);
  TEST_CHECK(memcmp(g_w6.typed_buf, "hell", 4u) == 0);
  TEST_CHECK(g_w6.lowputc_len == 8u);
  TEST_CHECK(memcmp(g_w6.lowputc_buf, "o\r\nworld", 8u) == 0);
  TEST_CHECK(g_w6.wire_len == 12u);
  TEST_CHECK(memcmp(g_w6.wire_buf, "hello\r\nworld", 12u) == 0);

  /* Case 2: Multi-chunk partial TX (5 OK + 3 IO_ERROR -> fallback last 4) */
  w6_clear_captures();
  g_w6.script_len = 2u;
  g_w6.script_sent[0] = 5u;
  g_w6.script_code[0] = OS_OK;
  g_w6.script_sent[1] = 3u;
  g_w6.script_code[1] = OS_IO_ERROR;
  TEST_CHECK(os_console_host_syslog_write("hello\nworld", 11u) == 11);
  TEST_CHECK(g_w6.typed_len == 8u);
  TEST_CHECK(g_w6.lowputc_len == 4u);
  TEST_CHECK(memcmp(g_w6.lowputc_buf, "orld", 4u) == 0);
  TEST_CHECK(g_w6.wire_len == 12u);
  TEST_CHECK(memcmp(g_w6.wire_buf, "hello\r\nworld", 12u) == 0);

  /* Case 3: Full send (12 of 12) + error -> 0 fallback bytes */
  w6_clear_captures();
  g_w6.script_len = 1u;
  g_w6.script_sent[0] = 12u;
  g_w6.script_code[0] = OS_IO_ERROR;
  TEST_CHECK(os_console_host_syslog_write("hello\nworld", 11u) == 11);
  TEST_CHECK(g_w6.typed_len == 12u);
  TEST_CHECK(g_w6.lowputc_len == 0u);

  /* Case 4: Zero send + error -> full lowputc fallback */
  w6_clear_captures();
  g_w6.script_len = 1u;
  g_w6.script_sent[0] = 0u;
  g_w6.script_code[0] = OS_IO_ERROR;
  TEST_CHECK(os_console_host_syslog_write("hello\nworld", 11u) == 11);
  TEST_CHECK(g_w6.typed_len == 0u);
  TEST_CHECK(g_w6.lowputc_len == 12u);
  TEST_CHECK(memcmp(g_w6.lowputc_buf, "hello\r\nworld", 12u) == 0);

  /* Case 5: Bogus out_sent > chunk clamped safely (zero OOB/underflow) */
  w6_clear_captures();
  g_w6.script_len = 1u;
  g_w6.script_sent[0] = 9999u;
  g_w6.script_code[0] = OS_IO_ERROR;
  TEST_CHECK(os_console_host_syslog_write("abc", 3u) == 3);
  TEST_CHECK(g_w6.lowputc_len == 0u);

  /* Case 6: Existing CRLF is not doubled */
  w6_clear_captures();
  TEST_CHECK(os_console_host_syslog_write("a\r\nb", 4u) == 4);
  TEST_CHECK(g_w6.typed_len == 4u);
  TEST_CHECK(memcmp(g_w6.typed_buf, "a\r\nb", 4u) == 0);
  TEST_CHECK(g_w6.lowputc_len == 0u);

  /* Case 7: Multi-batch (> 256B) with '\n' at byte 255 & partial fail on both */
  for (i = 0u; i < (uint32_t)sizeof(big_in); i++)
    {
      big_in[i] = (i == 255u) ? '\n' : (char)('a' + (i % 26u));
      if (big_in[i] == '\n')
        {
          big_exp[exp_len++] = '\r';
        }
      big_exp[exp_len++] = big_in[i];
    }
  w6_clear_captures();
  g_w6.script_len = 2u;
  g_w6.script_sent[0] = 200u;
  g_w6.script_code[0] = OS_TIMEOUT;
  g_w6.script_sent[1] = 10u;
  g_w6.script_code[1] = OS_IO_ERROR;
  TEST_CHECK(os_console_host_syslog_write(big_in, sizeof(big_in)) ==
             (ssize_t)sizeof(big_in));
  TEST_CHECK(g_w6.typed_len == 210u);
  TEST_CHECK(g_w6.lowputc_len == exp_len - 210u);
  TEST_CHECK(g_w6.wire_len == exp_len);
  TEST_CHECK(memcmp(g_w6.wire_buf, big_exp, exp_len) == 0);

  /* Case 8: Worker TLS -EINTR on tx_lock falls back cleanly to lowputc_crlf */
  w6_clear_captures();
  sa.msg = "sig\n";
  sa.len = 4u;
  sa.ret = -1;
  sa.worker_hits = 0u;
  th = CreateThread(NULL, 0u, w6_syslog_eintr_thread, &sa, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  TEST_CHECK(sa.worker_hits > 0u);
  TEST_CHECK(sa.ret == 4);
  TEST_CHECK(g_w6.typed_len == 0u);
  TEST_CHECK(g_w6.lowputc_len == 5u);
  TEST_CHECK(memcmp(g_w6.lowputc_buf, "sig\r\n", 5u) == 0);

  /* Case 9: Held tx_lock (simulating TSTATE_TASK_DEBUG_FROZEN holder) times
   * out boundedly and falls back cleanly to lowputc without deadlocking.
   */
  {
    const struct file_operations *fops = os_console_host_fops();
    HANDLE w_ent = CreateEventW(NULL, TRUE, FALSE, NULL);
    HANDLE w_rel = CreateEventW(NULL, TRUE, FALSE, NULL);
    w6_write_arg wa;
    irqstate_t flags;
    uint64_t t0_ms;
    uint64_t elapsed_ms;
    ssize_t n;

    TEST_CHECK(w_ent != NULL && w_rel != NULL);
    w6_clear_captures();
    flags = spin_lock_irqsave(&g_w6.lock);
    g_w6.write_entered_ev = w_ent;
    g_w6.write_release_ev = w_rel;
    spin_unlock_irqrestore(&g_w6.lock, flags);

    wa.fops = fops;
    wa.data = "hold";
    wa.len = 4u;
    wa.ret = -1;
    th = CreateThread(NULL, 0u, w6_write_thread, &wa, 0u, NULL);
    TEST_CHECK(th != NULL);
    TEST_CHECK(WaitForSingleObject(w_ent, 2000u) == WAIT_OBJECT_0);

    t0_ms = (uint64_t)GetTickCount64();
    n = os_console_host_syslog_write("frz\n", 4u);
    elapsed_ms = (uint64_t)GetTickCount64() - t0_ms;

    TEST_CHECK(n == 4);
    TEST_CHECK(elapsed_ms < 1500u);
    TEST_CHECK(g_w6.typed_len == 0u);
    TEST_CHECK(g_w6.lowputc_len == 5u);
    TEST_CHECK(memcmp(g_w6.lowputc_buf, "frz\r\n", 5u) == 0);

    SetEvent(w_rel);
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    CloseHandle(w_ent);
    CloseHandle(w_rel);
    TEST_CHECK(wa.ret == 4);
    TEST_CHECK(g_w6.typed_len == 4u);
    TEST_CHECK(memcmp(g_w6.typed_buf, "hold", 4u) == 0);
  }

  os_console_host_reset();
  return 0;
}

/* [T-W6-CON-4] os_console_late_initialize rejects handle == 0u + clock release */

static int test_console_late_init_rejects_zero_handle(void)
{
  const struct file_operations *fops;
  struct file f;
  os_result res;
  ssize_t n;

  /* Sub-case A: open_device returns OS_OK with handle == 0u */
  TEST_CHECK(w6_boot_console(true, false) == 0);
  TEST_CHECK(g_clk_active_count == 1);
  TEST_CHECK(g_clk_dis_calls == 0u);
  atomic_store(&g_w6.return_zero_handle, true);
  os_console_host_set_lowputc(w6_lowputc_capture);

  res = os_console_late_initialize();
  TEST_CHECK(res.code == OS_IO_ERROR);
  TEST_CHECK(g_clk_active_count == 0);
  TEST_CHECK(g_clk_dis_calls == 1u);
  TEST_CHECK(atomic_load(&g_w6.close_calls) == 0u);
  TEST_CHECK(atomic_load(&g_w6.listener_set_calls) == 0u);

  /* Console remains in early mode (uses formatted lowputc, not typed write) */
  fops = os_console_host_fops();
  memset(&f, 0, sizeof(f));
  w6_clear_captures();
  n = fops->write(&f, "early\n", 6u);
  TEST_CHECK(n == 6);
  TEST_CHECK(atomic_load(&g_w6.write_calls) == 0u);
  TEST_CHECK(g_w6.lowputc_len == 7u);
  TEST_CHECK(memcmp(g_w6.lowputc_buf, "early\r\n", 7u) == 0);

  /* Subsequent valid open succeeds cleanly and does not double-release clock */
  atomic_store(&g_w6.return_zero_handle, false);
  res = os_console_late_initialize();
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(g_clk_active_count == 0);
  TEST_CHECK(g_clk_dis_calls == 1u);

  w6_clear_captures();
  n = fops->write(&f, "live\n", 5u);
  TEST_CHECK(n == 5);
  TEST_CHECK(atomic_load(&g_w6.write_calls) == 1u);
  TEST_CHECK(g_w6.typed_len == 6u);
  TEST_CHECK(memcmp(g_w6.typed_buf, "live\r\n", 6u) == 0);

  /* Sub-case B: set_rx_listener non-UNSUPPORTED failure closes handle & releases clock once */
  TEST_CHECK(w6_boot_console(true, false) == 0);
  TEST_CHECK(g_clk_active_count == 1);
  atomic_store(&g_w6.fail_listener_io, true);
  res = os_console_late_initialize();
  TEST_CHECK(res.code == OS_IO_ERROR);
  TEST_CHECK(g_clk_active_count == 0);
  TEST_CHECK(g_clk_dis_calls == 1u);
  TEST_CHECK(atomic_load(&g_w6.close_calls) == 1u);

  os_console_host_reset();
  return 0;
}

typedef struct w6_concurrent_late_init_arg
{
  os_result res;
} w6_concurrent_late_init_arg;

static DWORD WINAPI w6_concurrent_late_init_thread(LPVOID param)
{
  w6_concurrent_late_init_arg *a = (w6_concurrent_late_init_arg *)param;
  a->res = os_console_late_initialize();
  return 0u;
}

/* [D1-D P2 #1] Concurrent os_console_late_initialize() serialization */

static int test_console_concurrent_late_init_serialized(void)
{
  w6_concurrent_late_init_arg winner;
  HANDLE entered_ev;
  HANDLE release_ev;
  HANDLE th;
  os_result loser_res;
  os_result idemp_res;

  TEST_CHECK(w6_boot_console(true, false) == 0);
  TEST_CHECK(g_clk_active_count == 1);
  TEST_CHECK(g_clk_dis_calls == 0u);

  entered_ev = CreateEventA(NULL, TRUE, FALSE, NULL);
  release_ev = CreateEventA(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(entered_ev != NULL && release_ev != NULL);

  g_w6.open_entered_ev = entered_ev;
  g_w6.open_release_ev = release_ev;

  memset(&winner, 0, sizeof(winner));
  th = CreateThread(NULL, 0u, w6_concurrent_late_init_thread, &winner, 0u,
                    NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(entered_ev, 2000u) == WAIT_OBJECT_0);

  /* Winning caller is suspended inside open_device(); boot clock MUST still
   * be held and a concurrent losing caller MUST get OS_BUSY without touching
   * transport_ctx or releasing the console boot clock!
   */
  TEST_CHECK(atomic_load(&g_w6.open_calls) == 1u);
  TEST_CHECK(atomic_load(&g_clk_active_count) == 1);
  TEST_CHECK(atomic_load(&g_clk_dis_calls) == 0u);

  loser_res = os_console_late_initialize();
  TEST_CHECK(loser_res.code == OS_BUSY);
  TEST_CHECK(atomic_load(&g_w6.open_calls) == 1u);
  TEST_CHECK(atomic_load(&g_clk_active_count) == 1);
  TEST_CHECK(atomic_load(&g_clk_dis_calls) == 0u);

  SetEvent(release_ev);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  CloseHandle(entered_ev);
  CloseHandle(release_ev);

  TEST_CHECK(winner.res.code == OS_OK);
  TEST_CHECK(atomic_load(&g_w6.open_calls) == 1u);
  TEST_CHECK(atomic_load(&g_clk_active_count) == 0);
  TEST_CHECK(atomic_load(&g_clk_dis_calls) == 1u);

  /* Sequential follow-up call after completed handoff remains idempotent */
  idemp_res = os_console_late_initialize();
  TEST_CHECK(idemp_res.code == OS_OK);
  TEST_CHECK(atomic_load(&g_w6.open_calls) == 1u);
  TEST_CHECK(atomic_load(&g_clk_active_count) == 0);
  TEST_CHECK(atomic_load(&g_clk_dis_calls) == 1u);

  os_console_host_reset();
  return 0;
}

static int test_console_quiesce_symmetric_lifecycle(void)
{
  const struct file_operations *fops;
  struct file f;
  os_result res;
  ssize_t n;

  TEST_CHECK(boot_mock_uart_console("test-console-quiesce", OS_TRANSPORT_IRQ,
                                    OS_UART_RX_RAW, true) == 0);
  os_console_early_initialize();
  res = os_console_late_initialize();
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(os_console_host_syslog_registered());
  TEST_CHECK(g_clk_active_count == 1);
  TEST_CHECK(g_mock_uart.rx_started);

  fops = os_console_host_fops();
  memset(&f, 0, sizeof(f));
  n = fops->write(&f, "hi", 2u);
  TEST_CHECK(n == 2);
  TEST_CHECK(g_mock_uart.tx_len == 2u);

  /* os_platform_reset() runs teardown Step 0 -> console_quiesce(), unregistering
   * syslog and closing the active UART session cleanly before family reset.
   */
  os_platform_reset();
  TEST_CHECK(!os_console_host_syslog_registered());
  TEST_CHECK(!g_mock_uart.rx_started);
  TEST_CHECK(g_clk_active_count == 0);

  /* Re-booting and calling os_console_late_initialize() succeeds cleanly. */
  TEST_CHECK(boot_mock_uart_console("test-console-quiesce-re", OS_TRANSPORT_IRQ,
                                    OS_UART_RX_RAW, true) == 0);
  res = os_console_late_initialize();
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(os_console_host_syslog_registered());
  TEST_CHECK(g_clk_active_count == 1);
  TEST_CHECK(g_mock_uart.rx_started);

  os_platform_reset();
  TEST_CHECK(!os_console_host_syslog_registered());
  TEST_CHECK(!g_mock_uart.rx_started);
  TEST_CHECK(g_clk_active_count == 0);

  os_platform_set_console_ops(NULL);
  os_console_host_reset();
  return 0;
}

int main(void)
{
  if (test_console_over_uart_ops() != 0)
    {
      return 1;
    }
  if (test_console_over_uart_poll_modes() != 0)
    {
      return 1;
    }
  if (test_console_over_mock_non_uart_ops() != 0)
    {
      return 1;
    }
  if (test_console_over_real_usb_serial_ops() != 0)
    {
      return 1;
    }
  if (test_usb_console_offline_and_nodtr_silent_drop() != 0)
    {
      return 1;
    }
  if (test_dtb_decode_console_capability_gate() != 0)
    {
      return 1;
    }
  if (test_external_device_alias_resolution() != 0)
    {
      return 1;
    }
  if (test_console_read_eintr_s1_bug_19() != 0)
    {
      return 1;
    }
  if (test_console_late_init_eintr_s1_bug_20() != 0)
    {
      return 1;
    }
  if (test_console_oflag_atomic_and_tcsetsw_tx_lock() != 0)
    {
      return 1;
    }
  if (test_console_dual_reader_echo_unlock_no_drop_and_wake() != 0)
    {
      return 1;
    }
  if (test_console_syslog_partial_tx_no_duplicate() != 0)
    {
      return 1;
    }
  if (test_console_late_init_rejects_zero_handle() != 0)
    {
      return 1;
    }
  if (test_console_concurrent_late_init_serialized() != 0)
    {
      return 1;
    }
  if (test_console_quiesce_symmetric_lifecycle() != 0)
    {
      return 1;
    }

  printf("test_console_transport: ALL 15 TESTS PASSED\n");
  return 0;
}
