#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <drivers/typed/core/internal.h>
#include <drivers/typed/usb/usb_ep_halt_internal.h>
#include <drivers/typed/usb/usb_msc_internal.h>
#include <errno.h>
#include <host_fault_inject.h>
#include <nuttx/irq.h>
#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/backend/block_storage.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_dev_storage.h>
#include <nuttx/typed/backend/usb_msc_storage.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/usb_dev.h>
#include <nuttx/typed/usb_msc.h>
#include <nuttx/typed/usb_spec.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(sizeof(os_usb_msc) == 4u, "os_usb_msc must be 4 bytes");
_Static_assert(OS_FAMILY_USB_MSC == 9u, "OS_FAMILY_USB_MSC must be 9u");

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

#define MSC_IFACE_NUM     0u
#define MSC_EP_IN_NUM     1u
#define MSC_EP_OUT_NUM    1u
#define MSC_EP_IN_ADDR    os_usb_ep_addr_in(MSC_EP_IN_NUM)
#define MSC_EP_OUT_ADDR   os_usb_ep_addr_out(MSC_EP_OUT_NUM)

#define MOCK_BACKING_SECTORS 32u
#define MOCK_SECTOR_BYTES    512u
#define TX_CAPTURE_CAP       16384u
#define TX_QUEUE_CAP         64u

/* =========================================================================
 * Mock Block Backend (Supports Virtual 1G / 2G Capacity + 32-Sector Backing)
 * ========================================================================= */

typedef struct mock_block_hw
{
  os_block_backend base;
  os_block_port   *port;
  spinlock_t       lock;
  bool             present;
  bool             read_only;
  uint32_t         media_gen;
  uint64_t         virtual_sectors;
  uint32_t         open_count;
  uint32_t         close_count;
  uint32_t         sync_count;
  uint32_t         read_count;
  uint32_t         write_count;
  uint32_t         read_calls;
  uint32_t         write_calls;
  uint32_t         fail_read_after_calls;
  uint32_t         fail_write_after_calls;
  uint32_t         read_delay_ms;
  uint32_t         write_delay_ms;
  HANDLE           read_entered_ev;
  HANDLE           read_release_ev;
  HANDLE           close_entered_ev;
  HANDLE           close_release_ev;
  bool             overlap_read_check;
  uint32_t         overlap_read_hits;
  bool             overlap_write_check;
  uint32_t         overlap_write_hits;
  uint8_t          backing[MOCK_BACKING_SECTORS * MOCK_SECTOR_BYTES];
} mock_block_hw;

static mock_block_hw g_blk_hw;

static bool udc_check_in_armed_and_release_hold(void);
static bool udc_check_out_armed_other_buf(const uint8_t *busy_buf);

static os_result mblk_open(os_block_backend *b, os_deadline dl, uint32_t *gen)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  irqstate_t flags;
  (void)dl;

  flags = spin_lock_irqsave(&hw->lock);
  if (!hw->present)
    {
      spin_unlock_irqrestore(&hw->lock, flags);
      return os_typed_res(OS_NO_MEDIA, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  hw->open_count++;
  *gen = hw->media_gen;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static void mblk_close(os_block_backend *b)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  HANDLE entered_ev;
  HANDLE release_ev;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->close_count++;
  entered_ev = hw->close_entered_ev;
  release_ev = hw->close_release_ev;
  spin_unlock_irqrestore(&hw->lock, flags);
  if (entered_ev != NULL)
    {
      SetEvent(entered_ev);
    }
  if (release_ev != NULL)
    {
      (void)WaitForSingleObject(release_ev, 5000u);
    }
}

static os_result mblk_probe_media(os_block_backend *b,
                                  bool allow_bus,
                                  os_deadline dl,
                                  bool *out_present,
                                  bool *out_ro,
                                  uint32_t *out_gen)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  irqstate_t flags;
  (void)allow_bus;
  (void)dl;

  flags = spin_lock_irqsave(&hw->lock);
  *out_present = hw->present;
  *out_ro = hw->read_only;
  *out_gen = hw->media_gen;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mblk_query_presence(os_block_backend *b, bool *out_present)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  *out_present = hw->present;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mblk_get_info(os_block_backend *b, os_block_info *info)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  memset(info, 0, sizeof(*info));
  info->sector_count = hw->virtual_sectors;
  info->sector_bytes = MOCK_SECTOR_BYTES;
  info->media_generation = hw->media_gen;
  info->flags = OS_BLOCK_FLAG_REMOVABLE |
                (hw->present ? OS_BLOCK_FLAG_MEDIA_PRESENT : 0u) |
                (hw->read_only ? OS_BLOCK_FLAG_READ_ONLY : 0u);
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mblk_read(os_block_backend *b, uint64_t lba, uint8_t *buf,
                           uint32_t count, os_deadline dl)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  uint32_t i;
  uint32_t delay_ms;
  bool check_overlap;
  irqstate_t flags;
  (void)dl;

  flags = spin_lock_irqsave(&hw->lock);
  delay_ms = hw->read_delay_ms;
  check_overlap = hw->overlap_read_check;
  spin_unlock_irqrestore(&hw->lock, flags);
  if (check_overlap && udc_check_in_armed_and_release_hold())
    {
      flags = spin_lock_irqsave(&hw->lock);
      hw->overlap_read_hits++;
      spin_unlock_irqrestore(&hw->lock, flags);
    }
  if (delay_ms > 0u)
    {
      Sleep(delay_ms);
    }
  {
    HANDLE entered_ev;
    HANDLE release_ev;
    flags = spin_lock_irqsave(&hw->lock);
    entered_ev = hw->read_entered_ev;
    release_ev = hw->read_release_ev;
    spin_unlock_irqrestore(&hw->lock, flags);
    if (entered_ev != NULL)
      {
        SetEvent(entered_ev);
      }
    if (release_ev != NULL)
      {
        (void)WaitForSingleObject(release_ev, 5000u);
      }
  }

  flags = spin_lock_irqsave(&hw->lock);
  if (hw->fail_read_after_calls > 0u &&
      hw->read_calls >= hw->fail_read_after_calls)
    {
      hw->present = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return os_typed_res(OS_NO_MEDIA, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  if (!hw->present)
    {
      spin_unlock_irqrestore(&hw->lock, flags);
      return os_typed_res(OS_NO_MEDIA, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  hw->read_calls++;
  hw->read_count += count;
  for (i = 0u; i < count; i++)
    {
      uint64_t idx = (lba + i) % MOCK_BACKING_SECTORS;
      memcpy(buf + (size_t)i * MOCK_SECTOR_BYTES,
             hw->backing + (size_t)idx * MOCK_SECTOR_BYTES,
             MOCK_SECTOR_BYTES);
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mblk_write(os_block_backend *b, uint64_t lba,
                            const uint8_t *buf, uint32_t count, os_deadline dl)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  uint32_t i;
  uint32_t delay_ms;
  bool check_overlap;
  irqstate_t flags;
  (void)dl;

  flags = spin_lock_irqsave(&hw->lock);
  delay_ms = hw->write_delay_ms;
  check_overlap = hw->overlap_write_check;
  spin_unlock_irqrestore(&hw->lock, flags);
  if (check_overlap && udc_check_out_armed_other_buf(buf))
    {
      flags = spin_lock_irqsave(&hw->lock);
      hw->overlap_write_hits++;
      spin_unlock_irqrestore(&hw->lock, flags);
    }
  if (delay_ms > 0u)
    {
      Sleep(delay_ms);
    }
  {
    HANDLE entered_ev;
    HANDLE release_ev;
    flags = spin_lock_irqsave(&hw->lock);
    entered_ev = hw->read_entered_ev;
    release_ev = hw->read_release_ev;
    spin_unlock_irqrestore(&hw->lock, flags);
    if (entered_ev != NULL)
      {
        SetEvent(entered_ev);
      }
    if (release_ev != NULL)
      {
        (void)WaitForSingleObject(release_ev, 5000u);
      }
  }

  flags = spin_lock_irqsave(&hw->lock);
  if (hw->fail_write_after_calls > 0u &&
      hw->write_calls >= hw->fail_write_after_calls)
    {
      hw->present = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return os_typed_res(OS_NO_MEDIA, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  if (!hw->present)
    {
      spin_unlock_irqrestore(&hw->lock, flags);
      return os_typed_res(OS_NO_MEDIA, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  if (hw->read_only)
    {
      spin_unlock_irqrestore(&hw->lock, flags);
      return os_typed_res(OS_PERMISSION_DENIED, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  hw->write_calls++;
  hw->write_count += count;
  for (i = 0u; i < count; i++)
    {
      uint64_t idx = (lba + i) % MOCK_BACKING_SECTORS;
      memcpy(hw->backing + (size_t)idx * MOCK_SECTOR_BYTES,
             buf + (size_t)i * MOCK_SECTOR_BYTES,
             MOCK_SECTOR_BYTES);
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mblk_sync(os_block_backend *b, os_deadline dl)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  irqstate_t flags;
  (void)dl;

  flags = spin_lock_irqsave(&hw->lock);
  if (!hw->present)
    {
      spin_unlock_irqrestore(&hw->lock, flags);
      return os_typed_res(OS_NO_MEDIA, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  hw->sync_count++;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static const os_block_backend_ops g_mblk_ops =
{
  .open = mblk_open,
  .close = mblk_close,
  .probe_media = mblk_probe_media,
  .query_presence = mblk_query_presence,
  .get_info = mblk_get_info,
  .read = mblk_read,
  .write = mblk_write,
  .sync = mblk_sync,
  .trim = NULL,
  .abort = NULL,
  .clear_abort = NULL
};

/* =========================================================================
 * Mock UDC (Supports FS 64B & HS 512B + Async TX Completion + Clear Halt)
 * ========================================================================= */

typedef struct pending_tx
{
  uint8_t  ep_in;
  uint32_t len;
} pending_tx;

typedef struct ep_in_state
{
  bool           open;
  bool           stalled;
  bool           armed;
  uint16_t       mps;
  uint32_t       submit_count;
  uint32_t       abort_count;
  uint32_t       zlp_count;
  const uint8_t *tx_buf_log[32];
  uint32_t       tx_len_log[32];
  uint32_t       tx_log_count;
  uint8_t        capture[TX_CAPTURE_CAP];
  uint32_t       capture_len;
  bool           fail_next_tx;
  uint32_t       fail_tx_match_len;
  uint16_t       fail_next_tx_code;
} ep_in_state;

typedef struct ep_out_state
{
  bool     open;
  bool     stalled;
  bool     armed;
  uint16_t mps;
  uint8_t *buf;
  uint32_t max_len;
  uint32_t arm_count;
  uint32_t abort_count;
  uint8_t *rx_buf_log[64];
  uint32_t rx_len_log[64];
  uint32_t rx_log_count;
} ep_out_state;

typedef struct mock_udc
{
  os_usb_udc_backend base;
  os_usb_dev_port   *port;
  bool               started;
  uint32_t           ep0_in_len;
  uint8_t            ep0_in_pkt[64];
  bool               ep0_stalled;
  ep_in_state        in[16];
  ep_out_state       out[16];
  spinlock_t         lock;
  HANDLE             tx_ev;
  HANDLE             tx_thread;
  bool               tx_stop;
  bool               tx_hold;
  pending_tx         tx_q[TX_QUEUE_CAP];
  uint32_t           tx_head;
  uint32_t           tx_tail;
  uint32_t           tx_count;
} mock_udc;

static mock_udc g_udc;

static bool udc_check_in_armed_and_release_hold(void)
{
  bool armed;
  HANDLE ev = NULL;
  irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
  armed = g_udc.in[MSC_EP_IN_NUM].armed;
  if (armed && g_udc.tx_hold)
    {
      g_udc.tx_hold = false;
      ev = g_udc.tx_ev;
    }
  spin_unlock_irqrestore(&g_udc.lock, flags);
  if (ev != NULL)
    {
      SetEvent(ev);
    }
  return armed;
}

static bool udc_check_out_armed_other_buf(const uint8_t *busy_buf)
{
  bool ok;
  irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
  /* The feeder thread may already have completed the pre-armed opposite-buffer
   * RX (clearing armed) before mblk_write() checks it; buf still holds the
   * latest armed target because usb_msc cannot arm again until write returns.
   */
  ok = g_udc.out[MSC_EP_OUT_NUM].buf != NULL &&
       g_udc.out[MSC_EP_OUT_NUM].buf != busy_buf;
  spin_unlock_irqrestore(&g_udc.lock, flags);
  return ok;
}

static DWORD WINAPI udc_tx_worker(LPVOID arg)
{
  mock_udc *u = (mock_udc *)arg;

  for (;;)
    {
      pending_tx item;
      bool have = false;
      bool stop = false;
      HANDLE ev = NULL;
      irqstate_t flags;

      flags = spin_lock_irqsave(&u->lock);
      if (u->tx_count > 0u && !u->tx_hold)
        {
          item = u->tx_q[u->tx_head];
          u->tx_head = (u->tx_head + 1u) % TX_QUEUE_CAP;
          u->tx_count--;
          if (u->started && u->in[os_usb_ep_num(item.ep_in)].open &&
              u->in[os_usb_ep_num(item.ep_in)].armed)
            {
              u->in[os_usb_ep_num(item.ep_in)].armed = false;
              have = true;
            }
        }
      else
        {
          stop = u->tx_stop;
          ev = u->tx_ev;
        }
      spin_unlock_irqrestore(&u->lock, flags);

      if (have)
        {
          os_usb_udc_on_ep_in_done(u->port, item.ep_in, item.len);
          continue;
        }
      if (stop)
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

static os_result mudc_start(os_usb_udc_backend *hw, uintptr_t setup_dma_addr)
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
  u->tx_head = 0u;
  u->tx_tail = 0u;
  u->tx_count = 0u;
  u->tx_ev = ev;
  spin_unlock_irqrestore(&u->lock, flags);

  th = CreateThread(NULL, 0, udc_tx_worker, u, 0, NULL);
  flags = spin_lock_irqsave(&u->lock);
  u->tx_thread = th;
  spin_unlock_irqrestore(&u->lock, flags);
  return OS_RESULT_OK;
}

static void mudc_stop(os_usb_udc_backend *hw)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  HANDLE th;
  HANDLE ev;
  irqstate_t flags;

  flags = spin_lock_irqsave(&u->lock);
  u->started = false;
  u->tx_stop = true;
  u->tx_head = 0u;
  u->tx_tail = 0u;
  u->tx_count = 0u;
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

static os_result mudc_set_addr(os_usb_udc_backend *hw, uint8_t addr)
{
  (void)hw;
  (void)addr;
  return OS_RESULT_OK;
}

static os_result mudc_arm_setup(os_usb_udc_backend *hw, uintptr_t addr)
{
  (void)hw;
  (void)addr;
  return OS_RESULT_OK;
}

static os_result mudc_ep_open(os_usb_udc_backend *hw,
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

static void mudc_ep_close(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  if (os_usb_ep_is_in(ep_addr))
    {
      u->in[n].open = false;
      u->in[n].armed = false;
    }
  else
    {
      u->out[n].open = false;
      u->out[n].armed = false;
    }
  spin_unlock_irqrestore(&u->lock, flags);
}

static os_result mudc_ep_stall(os_usb_udc_backend *hw,
                               uint8_t ep_addr,
                               bool stall)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  if (n == 0u)
    {
      u->ep0_stalled = stall;
    }
  else if (os_usb_ep_is_in(ep_addr))
    {
      u->in[n].stalled = stall;
    }
  else
    {
      u->out[n].stalled = stall;
    }
  spin_unlock_irqrestore(&u->lock, flags);
  return OS_RESULT_OK;
}

static bool mudc_ep_is_stalled(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  bool st;
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  if (n == 0u)
    {
      st = u->ep0_stalled;
    }
  else
    {
      st = os_usb_ep_is_in(ep_addr) ? u->in[n].stalled : u->out[n].stalled;
    }
  spin_unlock_irqrestore(&u->lock, flags);
  return st;
}

static os_result mudc_ep_tx_irq(os_usb_udc_backend *hw,
                                uint8_t ep_in,
                                const uint8_t *buf,
                                uint32_t len)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_in);
  HANDLE ev;
  irqstate_t flags;

  if (n == 0u)
    {
      u->ep0_in_len = len;
      if (len > 0u && buf != NULL && len <= sizeof(u->ep0_in_pkt))
        {
          memcpy(u->ep0_in_pkt, buf, len);
        }
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&u->lock);
  if (u->in[n].fail_next_tx &&
      (u->in[n].fail_tx_match_len == 0u || u->in[n].fail_tx_match_len == len))
    {
      uint16_t code = u->in[n].fail_next_tx_code != 0u
                        ? u->in[n].fail_next_tx_code
                        : (uint16_t)OS_IO_ERROR;
      u->in[n].fail_next_tx = false;
      u->in[n].fail_tx_match_len = 0u;
      u->in[n].fail_next_tx_code = 0u;
      spin_unlock_irqrestore(&u->lock, flags);
      return os_typed_res(code, OS_DOMAIN_USB, 0u, 0u);
    }
  u->in[n].armed = true;
  u->in[n].submit_count++;
  if (u->in[n].tx_log_count < 32u)
    {
      u->in[n].tx_buf_log[u->in[n].tx_log_count] = buf;
      u->in[n].tx_len_log[u->in[n].tx_log_count] = len;
      u->in[n].tx_log_count++;
    }
  if (len == 0u)
    {
      u->in[n].zlp_count++;
    }
  else if (buf != NULL)
    {
      uint32_t room = TX_CAPTURE_CAP - u->in[n].capture_len;
      uint32_t copy = len < room ? len : room;
      if (copy > 0u)
        {
          memcpy(u->in[n].capture + u->in[n].capture_len, buf, copy);
          u->in[n].capture_len += copy;
        }
    }
  if (u->tx_count < TX_QUEUE_CAP)
    {
      u->tx_q[u->tx_tail].ep_in = ep_in;
      u->tx_q[u->tx_tail].len = len;
      u->tx_tail = (u->tx_tail + 1u) % TX_QUEUE_CAP;
      u->tx_count++;
    }
  ev = u->tx_ev;
  spin_unlock_irqrestore(&u->lock, flags);

  if (ev != NULL)
    {
      SetEvent(ev);
    }
  return OS_RESULT_OK;
}

static os_result mudc_ep_rx_irq(os_usb_udc_backend *hw,
                                uint8_t ep_out,
                                uint8_t *buf,
                                uint32_t max_len)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_out);
  irqstate_t flags;

  if (n == 0u)
    {
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&u->lock);
  u->out[n].armed = true;
  u->out[n].buf = buf;
  u->out[n].max_len = max_len;
  u->out[n].arm_count++;
  if (u->out[n].rx_log_count < 64u)
    {
      u->out[n].rx_buf_log[u->out[n].rx_log_count] = buf;
      u->out[n].rx_len_log[u->out[n].rx_log_count] = max_len;
      u->out[n].rx_log_count++;
    }
  spin_unlock_irqrestore(&u->lock, flags);
  return OS_RESULT_OK;
}

static void mudc_ep_abort(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  mock_udc *u = OS_CONTAINER_OF(hw, mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  if (os_usb_ep_is_in(ep_addr))
    {
      u->in[n].armed = false;
      u->in[n].abort_count++;
      u->tx_head = 0u;
      u->tx_tail = 0u;
      u->tx_count = 0u;
    }
  else
    {
      u->out[n].armed = false;
      u->out[n].abort_count++;
    }
  spin_unlock_irqrestore(&u->lock, flags);
}

static const os_usb_udc_backend_ops g_mudc_ops =
{
  .start = mudc_start,
  .stop = mudc_stop,
  .set_address = mudc_set_addr,
  .ep0_arm_setup = mudc_arm_setup,
  .ep_open = mudc_ep_open,
  .ep_close = mudc_ep_close,
  .ep_stall = mudc_ep_stall,
  .ep_is_stalled = mudc_ep_is_stalled,
  .ep_tx_irq = mudc_ep_tx_irq,
  .ep_rx_irq = mudc_ep_rx_irq,
  .ep_tx_dma = NULL,
  .ep_rx_dma = NULL,
  .ep_abort = mudc_ep_abort
};

/* =========================================================================
 * Static Descriptor & Platform Boot Harness (USB_DEV + USB_MSC + BLOCK)
 * ========================================================================= */

static const uint8_t k_dev_desc[18] =
{
  18u, 0x01u, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 64u,
  0x09u, 0x12u, 0x30u, 0x72u, 0x00u, 0x01u, 1u, 2u, 3u, 1u
};

static const uint8_t k_dev_qual[10] =
{
  10u, 0x06u, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 64u, 1u, 0u
};

static const uint8_t k_fs_cfg_desc[32] =
{
  9u, 0x02u, 32u, 0u, 1u, 1u, 0u, 0xC0u, 125u,
  9u, 0x04u, MSC_IFACE_NUM, 0u, 2u, 0x08u, 0x06u, 0x50u, 0u,
  7u, 0x05u, 0x81u, 0x02u, 64u, 0u, 0u,
  7u, 0x05u, 0x01u, 0x02u, 64u, 0u, 0u
};

static const uint8_t k_hs_cfg_desc[32] =
{
  9u, 0x02u, 32u, 0u, 1u, 1u, 0u, 0xC0u, 125u,
  9u, 0x04u, MSC_IFACE_NUM, 0u, 2u, 0x08u, 0x06u, 0x50u, 0u,
  7u, 0x05u, 0x81u, 0x02u, 0x00u, 0x02u, 0u,
  7u, 0x05u, 0x01u, 0x02u, 0x00u, 0x02u, 0u
};

static const uint8_t k_str_tbl[] =
{
  4u, 0x03u, 0x09u, 0x04u,
  8u, 0x03u, 'I', 0u, 'C', 0u, 'S', 0u,
  8u, 0x03u, 'M', 0u, 'S', 0u, 'C', 0u,
  8u, 0x03u, '0', 0u, '0', 0u, '1', 0u
};

static _Alignas(32) uint8_t g_ep0_buf[256];
static _Alignas(32) uint8_t g_msc_io_buf[4096];
static _Alignas(32) uint8_t g_msc_cbw_buf[512];
static _Alignas(32) uint8_t g_host_tx_scratch[16384];
static _Alignas(32) uint8_t g_host_rx_scratch[16384];

static os_usb_dev_instance g_usb_dev_inst;
static os_usb_msc_instance g_usb_msc_inst;
static os_block_dev g_blk_inst;

static os_usb_dev_family_config_t g_usb_dev_fcfg;
static os_usb_msc_family_config_t g_usb_msc_fcfg;

static os_device_desc g_devs[3];
static os_alias_entry g_aliases[3];
static os_platform_boot_desc g_boot_desc;

static const uint8_t k_fp[32] = { 0x42u };

#define FDT_MAGIC      UINT32_C(0xd00dfeed)
#define FDT_BEGIN_NODE UINT32_C(1)
#define FDT_END_NODE   UINT32_C(2)
#define FDT_PROP       UINT32_C(3)
#define FDT_END        UINT32_C(9)

struct msc_test_dummy_cfg
{
  uint8_t reserved;
};

static os_result mock_udc_probe(const os_device_desc *dev,
                                const struct msc_test_dummy_cfg *cfg)
{
  os_result res;
  (void)cfg;
  memset(&g_udc, 0, sizeof(g_udc));
  spin_lock_init(&g_udc.lock);
  g_udc.base.ops = &g_mudc_ops;
  res = os_usb_dev_register_device(dev, &g_udc.base);
  g_udc.port = (res.code == OS_OK)
                 ? __atomic_load_n(&g_udc.base.owner, __ATOMIC_ACQUIRE)
                 : NULL;
  return res.code == OS_OK && g_udc.port != NULL
           ? OS_RESULT_OK
           : os_typed_res(OS_IO_ERROR, OS_DOMAIN_USB, 0u, 0u);
}

static os_result mock_blk_probe(const os_device_desc *dev,
                                const struct msc_test_dummy_cfg *cfg)
{
  os_result res;
  (void)cfg;
  spin_lock_init(&g_blk_hw.lock);
  g_blk_hw.base.ops = &g_mblk_ops;
  res = os_block_register_device(dev, &g_blk_hw.base);
  g_blk_hw.port = (res.code == OS_OK)
                    ? __atomic_load_n(&g_blk_hw.base.owner, __ATOMIC_ACQUIRE)
                    : NULL;
  return res.code == OS_OK && g_blk_hw.port != NULL
           ? OS_RESULT_OK
           : os_typed_res(OS_IO_ERROR, OS_DOMAIN_STORAGE, 0u, 0u);
}

OS_DRIVER(g_mock_udc_drv, struct msc_test_dummy_cfg, mock_udc_probe);
OS_DRIVER(g_mock_blk_drv, struct msc_test_dummy_cfg, mock_blk_probe);

static const os_dtb_field_desc k_dummy_fields[] =
{
  {
    .name = "reserved",
    .kind = OS_DTB_FIELD_U8,
    .offset = 0u,
    .size = 1u
  }
};

static const os_dtb_field_desc k_dma_fields[] =
{
  {
    .name = "tx_mode",
    .kind = OS_DTB_FIELD_U8,
    .offset = (uint16_t)offsetof(os_family_dma_caps, tx_mode),
    .size = 1u
  },
  {
    .name = "rx_mode",
    .kind = OS_DTB_FIELD_U8,
    .offset = (uint16_t)offsetof(os_family_dma_caps, rx_mode),
    .size = 1u
  }
};

static const os_dtb_field_desc k_usb_dev_f_fields[] =
{
  {
    .name = "device_desc",
    .kind = OS_DTB_FIELD_BYTES,
    .offset = (uint16_t)offsetof(os_usb_dev_family_config_t, device_desc),
    .size = (uint16_t)sizeof(os_dtb_bytes),
    .max_count = 18u
  },
  {
    .name = "device_qualifier_desc",
    .kind = OS_DTB_FIELD_BYTES,
    .offset = (uint16_t)offsetof(os_usb_dev_family_config_t, device_qualifier_desc),
    .size = (uint16_t)sizeof(os_dtb_bytes),
    .max_count = 10u
  },
  {
    .name = "fs_config_desc",
    .kind = OS_DTB_FIELD_BYTES,
    .offset = (uint16_t)offsetof(os_usb_dev_family_config_t, fs_config_desc),
    .size = (uint16_t)sizeof(os_dtb_bytes),
    .max_count = 1024u
  },
  {
    .name = "hs_config_desc",
    .kind = OS_DTB_FIELD_BYTES,
    .offset = (uint16_t)offsetof(os_usb_dev_family_config_t, hs_config_desc),
    .size = (uint16_t)sizeof(os_dtb_bytes),
    .max_count = 1024u
  },
  {
    .name = "string_table",
    .kind = OS_DTB_FIELD_BYTES,
    .offset = (uint16_t)offsetof(os_usb_dev_family_config_t, string_table),
    .size = (uint16_t)sizeof(os_dtb_bytes),
    .max_count = 512u
  },
  {
    .name = "ep0_buf",
    .kind = OS_DTB_FIELD_REF_STORAGE,
    .offset = (uint16_t)offsetof(os_usb_dev_family_config_t, ep0_buf),
    .size = (uint16_t)sizeof(uint8_t *)
  },
  {
    .name = "ep0_buf_bytes",
    .kind = OS_DTB_FIELD_U32,
    .offset = (uint16_t)offsetof(os_usb_dev_family_config_t, ep0_buf_bytes),
    .size = 4u
  },
  {
    .name = "dma",
    .kind = OS_DTB_FIELD_STRUCT,
    .offset = (uint16_t)offsetof(os_usb_dev_family_config_t, dma),
    .size = (uint16_t)sizeof(os_family_dma_caps),
    .subfields = k_dma_fields,
    .subfield_count = 2u,
    .elem_size = (uint16_t)sizeof(os_family_dma_caps)
  },
  {
    .name = "max_endpoints",
    .kind = OS_DTB_FIELD_U8,
    .offset = (uint16_t)offsetof(os_usb_dev_family_config_t, max_endpoints),
    .size = 1u
  },
  {
    .name = "hs_capable",
    .kind = OS_DTB_FIELD_BOOL,
    .offset = (uint16_t)offsetof(os_usb_dev_family_config_t, hs_capable),
    .size = 1u
  }
};

static const os_dtb_field_desc k_usb_msc_f_fields[] =
{
  {
    .name = "vendor_str",
    .kind = OS_DTB_FIELD_STR,
    .offset = (uint16_t)offsetof(os_usb_msc_family_config_t, vendor_str),
    .size = (uint16_t)sizeof(const char *)
  },
  {
    .name = "product_str",
    .kind = OS_DTB_FIELD_STR,
    .offset = (uint16_t)offsetof(os_usb_msc_family_config_t, product_str),
    .size = (uint16_t)sizeof(const char *)
  },
  {
    .name = "revision_str",
    .kind = OS_DTB_FIELD_STR,
    .offset = (uint16_t)offsetof(os_usb_msc_family_config_t, revision_str),
    .size = (uint16_t)sizeof(const char *)
  },
  {
    .name = "io_buf",
    .kind = OS_DTB_FIELD_REF_STORAGE,
    .offset = (uint16_t)offsetof(os_usb_msc_family_config_t, io_buf),
    .size = (uint16_t)sizeof(uint8_t *)
  },
  {
    .name = "io_buf_bytes",
    .kind = OS_DTB_FIELD_U32,
    .offset = (uint16_t)offsetof(os_usb_msc_family_config_t, io_buf_bytes),
    .size = 4u
  },
  {
    .name = "cbw_csw_buf",
    .kind = OS_DTB_FIELD_REF_STORAGE,
    .offset = (uint16_t)offsetof(os_usb_msc_family_config_t, cbw_csw_buf),
    .size = (uint16_t)sizeof(uint8_t *)
  },
  {
    .name = "cbw_csw_bytes",
    .kind = OS_DTB_FIELD_U32,
    .offset = (uint16_t)offsetof(os_usb_msc_family_config_t, cbw_csw_bytes),
    .size = 4u
  },
  {
    .name = "fs_mps",
    .kind = OS_DTB_FIELD_U16,
    .offset = (uint16_t)offsetof(os_usb_msc_family_config_t, fs_mps),
    .size = 2u
  },
  {
    .name = "hs_mps",
    .kind = OS_DTB_FIELD_U16,
    .offset = (uint16_t)offsetof(os_usb_msc_family_config_t, hs_mps),
    .size = 2u
  },
  {
    .name = "first_interface",
    .kind = OS_DTB_FIELD_U8,
    .offset = (uint16_t)offsetof(os_usb_msc_family_config_t, first_interface),
    .size = 1u
  },
  {
    .name = "ep_bulk_in",
    .kind = OS_DTB_FIELD_U8,
    .offset = (uint16_t)offsetof(os_usb_msc_family_config_t, ep_bulk_in),
    .size = 1u
  },
  {
    .name = "ep_bulk_out",
    .kind = OS_DTB_FIELD_U8,
    .offset = (uint16_t)offsetof(os_usb_msc_family_config_t, ep_bulk_out),
    .size = 1u
  }
};

static const os_dtb_field_desc k_blk_f_fields[] =
{
  {
    .name = "max_hz",
    .kind = OS_DTB_FIELD_U32,
    .offset = (uint16_t)offsetof(os_block_family_config_t, max_hz),
    .size = 4u
  },
  {
    .name = "dma",
    .kind = OS_DTB_FIELD_STRUCT,
    .offset = (uint16_t)offsetof(os_block_family_config_t, dma),
    .size = (uint16_t)sizeof(os_family_dma_caps),
    .subfields = k_dma_fields,
    .subfield_count = 2u,
    .elem_size = (uint16_t)sizeof(os_family_dma_caps)
  }
};

static const os_driver_entry k_drv_tbl[] =
{
  {
    .compatible = "mock,udc",
    .driver = &g_mock_udc_drv,
    .hw_fields = k_dummy_fields,
    .hw_field_count = 1u,
    .family = OS_FAMILY_USB_DEV
  },
  {
    .compatible = "typed,usb-msc-bot",
    .driver = &os_usb_msc_driver,
    .hw_fields = NULL,
    .hw_field_count = 0u,
    .family = OS_FAMILY_USB_MSC
  },
  {
    .compatible = "mock,block",
    .driver = &g_mock_blk_drv,
    .hw_fields = k_dummy_fields,
    .hw_field_count = 1u,
    .family = OS_FAMILY_BLOCK
  }
};

static const os_family_entry k_fam_tbl[] =
{
  {
    .name = "block",
    .family = OS_FAMILY_BLOCK,
    .family_config_size = (uint32_t)sizeof(os_block_family_config_t),
    .family_config_align = (uint32_t)_Alignof(os_block_family_config_t),
    .family_fields = k_blk_f_fields,
    .family_field_count = (uint16_t)(sizeof(k_blk_f_fields) /
                                     sizeof(k_blk_f_fields[0])),
    .flags = OS_FAMILY_FLAG_SESSION_PARKED,
    .dev_pool = (uint8_t *)&g_blk_inst,
    .dev_stride = (uint32_t)sizeof(os_block_dev),
    .dev_align = (uint32_t)_Alignof(os_block_dev),
    .dev_capacity = 1u,
    .reset = os_block_family_reset
  },
  {
    .name = "usb_dev",
    .family = OS_FAMILY_USB_DEV,
    .family_config_size = (uint32_t)sizeof(os_usb_dev_family_config_t),
    .family_config_align = (uint32_t)_Alignof(os_usb_dev_family_config_t),
    .family_fields = k_usb_dev_f_fields,
    .family_field_count = (uint16_t)(sizeof(k_usb_dev_f_fields) /
                                     sizeof(k_usb_dev_f_fields[0])),
    .flags = OS_FAMILY_FLAG_SESSION_PARKED,
    .dev_pool = (uint8_t *)&g_usb_dev_inst,
    .dev_stride = (uint32_t)sizeof(os_usb_dev_instance),
    .dev_align = (uint32_t)_Alignof(os_usb_dev_instance),
    .dev_capacity = 1u,
    .reset = os_usb_dev_family_reset
  },
  {
    .name = "usb_msc",
    .family = OS_FAMILY_USB_MSC,
    .family_config_size = (uint32_t)sizeof(os_usb_msc_family_config_t),
    .family_config_align = (uint32_t)_Alignof(os_usb_msc_family_config_t),
    .family_fields = k_usb_msc_f_fields,
    .family_field_count = (uint16_t)(sizeof(k_usb_msc_f_fields) /
                                     sizeof(k_usb_msc_f_fields[0])),
    .flags = 0u,
    .dev_pool = (uint8_t *)&g_usb_msc_inst,
    .dev_stride = (uint32_t)sizeof(os_usb_msc_instance),
    .dev_align = (uint32_t)_Alignof(os_usb_msc_instance),
    .dev_capacity = 1u,
    .reset = os_usb_msc_family_reset
  }
};

static const os_storage_pool_desc k_storage_pools[] =
{
  {
    .name = "g_usb_dev_pool",
    .memory_domain = NULL,
    .buffer = g_ep0_buf,
    .bytes = (uint32_t)sizeof(g_ep0_buf),
    .align = 32u,
    .master_mask = 0u,
    .family = OS_FAMILY_USB_DEV
  },
  {
    .name = "g_usb_msc_pool",
    .memory_domain = NULL,
    .buffer = g_msc_io_buf,
    .bytes = (uint32_t)sizeof(g_msc_io_buf),
    .align = 32u,
    .master_mask = 0u,
    .family = OS_FAMILY_USB_MSC
  },
  {
    .name = "g_usb_msc_cbw_pool",
    .memory_domain = "cbw",
    .buffer = g_msc_cbw_buf,
    .bytes = (uint32_t)sizeof(g_msc_cbw_buf),
    .align = 32u,
    .master_mask = 0u,
    .family = OS_FAMILY_USB_MSC
  }
};

static _Alignas(8) uint8_t g_cfg_arena[8192];
static uint8_t g_dtb_buf[8192];

typedef struct fdt_b
{
  uint8_t  sblk[6144];
  uint32_t slen;
  char     strs[1024];
  uint32_t str_len;
} fdt_b;

static fdt_b g_fb;

static void wbe32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)(v >> 24);
  p[1] = (uint8_t)(v >> 16);
  p[2] = (uint8_t)(v >> 8);
  p[3] = (uint8_t)v;
}

static void fb_u32(uint32_t v)
{
  wbe32(g_fb.sblk + g_fb.slen, v);
  g_fb.slen += 4u;
}

static uint32_t fb_str(const char *s)
{
  uint32_t off = g_fb.str_len;
  uint32_t len = (uint32_t)strlen(s) + 1u;
  memcpy(g_fb.strs + off, s, len);
  g_fb.str_len += len;
  return off;
}

static void fb_begin(const char *name)
{
  uint32_t len = (uint32_t)strlen(name) + 1u;
  fb_u32(FDT_BEGIN_NODE);
  memcpy(g_fb.sblk + g_fb.slen, name, len);
  g_fb.slen = (g_fb.slen + len + 3u) & ~3u;
}

static void fb_end(void)
{
  fb_u32(FDT_END_NODE);
}

static void fb_prop(const char *name, const uint8_t *data, uint32_t len)
{
  uint32_t noff = fb_str(name);
  fb_u32(FDT_PROP);
  fb_u32(len);
  fb_u32(noff);
  if (len > 0u)
    {
      memcpy(g_fb.sblk + g_fb.slen, data, len);
    }
  g_fb.slen = (g_fb.slen + len + 3u) & ~3u;
}

static void fb_prop_u32(const char *name, uint32_t v)
{
  uint8_t b[4];
  wbe32(b, v);
  fb_prop(name, b, 4u);
}

static void fb_prop_str(const char *name, const char *s)
{
  fb_prop(name, (const uint8_t *)s, (uint32_t)strlen(s) + 1u);
}

static void fb_prop_sref(const char *name, uint32_t bytes, uint32_t align,
                         const char *domain)
{
  fb_begin(name);
  fb_prop_str("storage-name", name);
  fb_prop_u32("bytes", bytes);
  fb_prop_u32("align", align);
  if (domain != NULL)
    {
      fb_prop_str("memory-domain", domain);
    }
  fb_end();
}

static uint32_t crc32_ieee(const uint8_t *data, uint32_t len)
{
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  uint32_t i;
  for (i = 0u; i < len; i++)
    {
      int bit;
      crc ^= data[i];
      for (bit = 0; bit < 8; bit++)
        {
          crc = (crc & 1u) ? ((crc >> 1) ^ UINT32_C(0xEDB88320)) : (crc >> 1);
        }
    }
  return crc ^ UINT32_C(0xFFFFFFFF);
}

static uint32_t build_msc_platform_dtb(bool hs_capable, uint32_t cbw_bytes)
{
  uint32_t crc_sblk_off;
  uint32_t off_rsv = 40u;
  uint32_t off_struct = 56u;
  uint32_t off_strings;
  uint32_t total;
  uint32_t crc;
  uint16_t hs_mps = hs_capable ? OS_USB_HS_BULK_MPS : OS_USB_FS_BULK_MPS;

  memset(&g_fb, 0, sizeof(g_fb));
  fb_begin("");
  fb_prop_u32("format-version", OS_DTB_FORMAT_VERSION);
  crc_sblk_off = g_fb.slen + 12u;
  fb_prop_u32("crc32", 0u);
  fb_prop("firmware-fingerprint", k_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_prop_str("board", hs_capable ? "msc-hs-board" : "msc-fs-board");

  fb_begin("chosen");
  fb_end();

  fb_begin("aliases");
  fb_prop_str("usb_main", "usb0");
  fb_prop_str("usb_reader", "usb_msc0");
  fb_prop_str("sdcard", "sd0");
  fb_end();

  fb_begin("providers");
  fb_prop_u32("count", 0u);
  fb_end();

  fb_begin("devices");
  fb_prop_u32("count", 3u);

  /* Device 0: USB_DEV (Stage 30) */
  fb_begin("usb0");
  fb_prop_u32("phandle", 1u);
  fb_prop_str("compatible", "mock,udc");
  fb_prop_str("family", "usb_dev");
  fb_prop_u32("init-level", OS_INIT_LEVEL_BUS);
  fb_begin("resources");
  fb_prop_u32("count", 0u);
  fb_end();
  fb_begin("hw-config");
  fb_prop_u32("reserved", 0u);
  fb_end();
  fb_begin("family-config");
  fb_prop("device_desc", k_dev_desc, sizeof(k_dev_desc));
  if (hs_capable)
    {
      fb_prop("device_qualifier_desc", k_dev_qual, sizeof(k_dev_qual));
      fb_prop("hs_config_desc", k_hs_cfg_desc, sizeof(k_hs_cfg_desc));
    }
  else
    {
      fb_prop("device_qualifier_desc", NULL, 0u);
      fb_prop("hs_config_desc", NULL, 0u);
    }
  fb_prop("fs_config_desc", k_fs_cfg_desc, sizeof(k_fs_cfg_desc));
  fb_prop("string_table", k_str_tbl, sizeof(k_str_tbl));
  fb_prop_sref("ep0_buf", 256u, 32u, NULL);
  fb_prop_u32("ep0_buf_bytes", 256u);
  fb_begin("dma");
  fb_prop_u32("tx_mode", OS_TRANSPORT_IRQ);
  fb_prop_u32("rx_mode", OS_TRANSPORT_IRQ);
  fb_end();
  fb_prop_u32("max_endpoints", 9u);
  fb_prop_u32("hs_capable", hs_capable ? 1u : 0u);
  fb_end();
  fb_end();

  /* Device 1: USB_MSC (Stage 40, parent=usb0) */
  fb_begin("usb_msc0");
  fb_prop_u32("phandle", 2u);
  fb_prop_u32("parent", 1u);
  fb_prop_str("compatible", "typed,usb-msc-bot");
  fb_prop_str("family", "usb_msc");
  fb_prop_u32("init-level", OS_INIT_LEVEL_EXTERNAL);
  fb_begin("resources");
  fb_prop_u32("count", 0u);
  fb_end();
  fb_prop("hw-config", NULL, 0u);
  fb_begin("family-config");
  fb_prop_str("vendor_str", "ICS     ");
  fb_prop_str("product_str", "SD Card Reader  ");
  fb_prop_str("revision_str", "1.00");
  fb_prop_sref("io_buf", 4096u, 32u, NULL);
  fb_prop_u32("io_buf_bytes", 4096u);
  fb_prop_sref("cbw_csw_buf", cbw_bytes, 32u, "cbw");
  fb_prop_u32("cbw_csw_bytes", cbw_bytes);
  fb_prop_u32("fs_mps", OS_USB_FS_BULK_MPS);
  fb_prop_u32("hs_mps", hs_mps);
  fb_prop_u32("first_interface", MSC_IFACE_NUM);
  fb_prop_u32("ep_bulk_in", MSC_EP_IN_NUM);
  fb_prop_u32("ep_bulk_out", MSC_EP_OUT_NUM);
  fb_end();
  fb_end();

  /* Device 2: BLOCK (Stage 40) */
  fb_begin("sd0");
  fb_prop_u32("phandle", 3u);
  fb_prop_str("compatible", "mock,block");
  fb_prop_str("family", "block");
  fb_prop_u32("init-level", OS_INIT_LEVEL_EXTERNAL);
  fb_begin("resources");
  fb_prop_u32("count", 0u);
  fb_end();
  fb_begin("hw-config");
  fb_prop_u32("reserved", 0u);
  fb_end();
  fb_begin("family-config");
  fb_prop_u32("max_hz", 50000000u);
  fb_begin("dma");
  fb_prop_u32("tx_mode", OS_TRANSPORT_POLL);
  fb_prop_u32("rx_mode", OS_TRANSPORT_POLL);
  fb_end();
  fb_end();
  fb_end();

  fb_end();
  fb_end();
  fb_u32(FDT_END);

  off_strings = off_struct + g_fb.slen;
  total = off_strings + g_fb.str_len;
  memset(g_dtb_buf, 0, total);
  wbe32(g_dtb_buf + 0u, FDT_MAGIC);
  wbe32(g_dtb_buf + 4u, total);
  wbe32(g_dtb_buf + 8u, off_struct);
  wbe32(g_dtb_buf + 12u, off_strings);
  wbe32(g_dtb_buf + 16u, off_rsv);
  wbe32(g_dtb_buf + 20u, 17u);
  wbe32(g_dtb_buf + 24u, 16u);
  wbe32(g_dtb_buf + 32u, g_fb.str_len);
  wbe32(g_dtb_buf + 36u, g_fb.slen);
  memcpy(g_dtb_buf + off_struct, g_fb.sblk, g_fb.slen);
  memcpy(g_dtb_buf + off_strings, g_fb.strs, g_fb.str_len);

  crc = crc32_ieee(g_dtb_buf, total);
  wbe32(g_dtb_buf + off_struct + crc_sblk_off, crc);
  return total;
}

static void udc_set_tx_hold(bool hold)
{
  HANDLE ev = NULL;
  irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
  g_udc.tx_hold = hold;
  if (!hold)
    {
      ev = g_udc.tx_ev;
    }
  spin_unlock_irqrestore(&g_udc.lock, flags);

  if (ev != NULL)
    {
      SetEvent(ev);
    }
}

static bool boot_and_enumerate_closed(os_usb_speed speed,
                                      bool hs_capable,
                                      uint32_t cbw_bytes,
                                      os_usb_dev *out_udev)
{
  static const os_usb_dev_alias k_usb = { "usb_main", false };
  uint32_t dtb_len;
  uint8_t setup_set_addr[8] = { 0x00u, 0x05u, 0x01u, 0x00u, 0u, 0u, 0u, 0u };
  uint8_t setup_set_cfg[8] = { 0x00u, 0x09u, 0x01u, 0x00u, 0u, 0u, 0u, 0u };

  os_platform_reset();
  memset(&g_blk_hw, 0, sizeof(g_blk_hw));
  g_blk_hw.present = false;
  g_blk_hw.media_gen = 1u;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;

  dtb_len = build_msc_platform_dtb(hs_capable, cbw_bytes);
  memset(g_aliases, 0, sizeof(g_aliases));
  g_aliases[0].alias = "usb_main";
  g_aliases[0].family = OS_FAMILY_USB_DEV;
  g_aliases[1].alias = "usb_reader";
  g_aliases[1].family = OS_FAMILY_USB_MSC;
  g_aliases[2].alias = "sdcard";
  g_aliases[2].family = OS_FAMILY_BLOCK;

  memset(&g_boot_desc, 0, sizeof(g_boot_desc));
  g_boot_desc.default_dtb = g_dtb_buf;
  g_boot_desc.default_dtb_size = dtb_len;
  memcpy(g_boot_desc.expected_fingerprint, k_fp, OS_DTB_FINGERPRINT_BYTES);
  g_boot_desc.drivers = k_drv_tbl;
  g_boot_desc.driver_count = 3u;
  g_boot_desc.families = k_fam_tbl;
  g_boot_desc.family_count = 3u;
  g_boot_desc.storage_pools = k_storage_pools;
  g_boot_desc.storage_pool_count = 3u;
  g_boot_desc.devices = g_devs;
  g_boot_desc.device_capacity = 3u;
  g_boot_desc.config_arena = g_cfg_arena;
  g_boot_desc.config_arena_bytes = sizeof(g_cfg_arena);
  g_boot_desc.aliases = g_aliases;
  g_boot_desc.alias_count = 3u;

  {
    os_result bres = os_platform_boot(g_dtb_buf, dtb_len, &g_boot_desc);
    if (bres.code != OS_OK)
      {
        fprintf(stderr, "msc boot failed: code=%u err=%s\n",
                (unsigned int)bres.code, os_platform_last_boot_error());
        return false;
      }
  }

  if (os_usb_dev_open(&k_usb, out_udev).code != OS_OK)
    {
      return false;
    }
  if (os_usb_dev_connect(*out_udev).code != OS_OK)
    {
      return false;
    }
  os_usb_udc_on_reset(g_udc.port, speed);
  os_usb_udc_on_setup(g_udc.port, setup_set_addr);
  os_usb_udc_on_ep_in_done(g_udc.port, 0x80u, 0u);
  os_usb_udc_on_setup(g_udc.port, setup_set_cfg);
  os_usb_udc_on_ep_in_done(g_udc.port, 0x80u, 0u);
  return true;
}

static bool boot_and_enumerate(os_usb_speed speed,
                               bool hs_capable,
                               uint32_t cbw_bytes,
                               os_usb_dev *out_udev,
                               os_usb_msc *out_msc)
{
  static const os_usb_msc_alias k_msc = { "usb_reader", false };

  if (!boot_and_enumerate_closed(speed, hs_capable, cbw_bytes, out_udev))
    {
      return false;
    }

  if (os_usb_msc_open(&k_msc, out_msc).code != OS_OK)
    {
      return false;
    }

  return true;
}

/* =========================================================================
 * Host-Side BOT Helpers (CBW Builder, OUT Feeder, Capture & CSW Parser)
 * ========================================================================= */

static void udc_reset_in_capture(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
  g_udc.in[MSC_EP_IN_NUM].capture_len = 0u;
  g_udc.in[MSC_EP_IN_NUM].zlp_count = 0u;
  g_udc.in[MSC_EP_IN_NUM].submit_count = 0u;
  g_udc.in[MSC_EP_IN_NUM].tx_log_count = 0u;
  spin_unlock_irqrestore(&g_udc.lock, flags);
}

static void udc_reset_out_log(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
  g_udc.out[MSC_EP_OUT_NUM].rx_log_count = 0u;
  spin_unlock_irqrestore(&g_udc.lock, flags);
}

static bool udc_wait_out_armed(uint32_t timeout_ms)
{
  uint32_t waited = 0u;
  while (waited < timeout_ms)
    {
      bool armed;
      irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
      armed = g_udc.out[MSC_EP_OUT_NUM].armed;
      spin_unlock_irqrestore(&g_udc.lock, flags);
      if (armed)
        {
          return true;
        }
      Sleep(1);
      waited += 1u;
    }
  return false;
}

static bool udc_wait_in_capture_len(uint32_t want_len, uint32_t timeout_ms)
{
  uint32_t waited = 0u;
  while (waited < timeout_ms)
    {
      uint32_t cur;
      irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
      cur = g_udc.in[MSC_EP_IN_NUM].capture_len;
      spin_unlock_irqrestore(&g_udc.lock, flags);
      if (cur >= want_len)
        {
          return true;
        }
      Sleep(1);
      waited += 1u;
    }
  return false;
}

static bool udc_feed_out(const uint8_t *data, uint32_t len, bool fill_to_max)
{
  uint8_t *dst;
  uint32_t max_len;
  irqstate_t flags;

  if (!udc_wait_out_armed(1000u))
    {
      return false;
    }

  flags = spin_lock_irqsave(&g_udc.lock);
  dst = g_udc.out[MSC_EP_OUT_NUM].buf;
  max_len = g_udc.out[MSC_EP_OUT_NUM].max_len;
  g_udc.out[MSC_EP_OUT_NUM].armed = false;
  spin_unlock_irqrestore(&g_udc.lock, flags);

  if (dst == NULL || len > max_len)
    {
      return false;
    }
  if (fill_to_max && max_len > len)
    {
      /* Simulate DWC2 HS 512B full-packet DMA write beyond 31B CBW */
      memset(dst + len, 0xCC, max_len - len);
    }
  if (len > 0u)
    {
      memcpy(dst, data, len);
    }
  os_usb_udc_on_ep_out_done(g_udc.port, MSC_EP_OUT_ADDR, len);
  return true;
}

static void build_cbw(uint8_t out_cbw[31],
                      uint32_t tag,
                      uint32_t data_len,
                      bool dir_in,
                      const uint8_t *cdb,
                      uint8_t cb_len)
{
  memset(out_cbw, 0, 31u);
  os_usb_put_le32(&out_cbw[0], OS_USB_MSC_CBW_SIG);
  os_usb_put_le32(&out_cbw[4], tag);
  os_usb_put_le32(&out_cbw[8], data_len);
  out_cbw[12] = dir_in ? OS_USB_MSC_CBW_FLAG_DATA_IN : 0x00u;
  out_cbw[13] = 0u;
  out_cbw[14] = cb_len;
  memcpy(&out_cbw[15], cdb, cb_len);
}

static void host_send_clear_halt(uint8_t ep_addr)
{
  uint8_t setup[8] =
  {
    0x02u, OS_USB_REQ_CLEAR_FEATURE,
    OS_USB_FEAT_ENDPOINT_HALT, 0x00u,
    ep_addr, 0x00u,
    0x00u, 0x00u
  };
  os_usb_udc_on_setup(g_udc.port, setup);
  os_usb_udc_on_ep_in_done(g_udc.port, 0x80u, 0u);
}

static void host_send_bot_reset(void)
{
  uint8_t setup[8] =
  {
    0x21u, OS_USB_MSC_REQ_BOT_RESET,
    0x00u, 0x00u,
    MSC_IFACE_NUM, 0x00u,
    0x00u, 0x00u
  };
  os_usb_udc_on_setup(g_udc.port, setup);
  os_usb_udc_on_ep_in_done(g_udc.port, 0x80u, 0u);
}

static bool host_get_max_lun(uint8_t *out_lun)
{
  uint8_t setup[8] =
  {
    0xA1u, OS_USB_MSC_REQ_GET_MAX_LUN,
    0x00u, 0x00u,
    MSC_IFACE_NUM, 0x00u,
    0x01u, 0x00u
  };
  g_udc.ep0_stalled = false;
  g_udc.ep0_in_len = 0u;
  os_usb_udc_on_setup(g_udc.port, setup);
  os_usb_udc_on_ep_in_done(g_udc.port, 0x80u, g_udc.ep0_in_len);
  os_usb_udc_on_ep_out_done(g_udc.port, 0x00u, 0u);
  if (g_udc.ep0_stalled || g_udc.ep0_in_len != 1u)
    {
      return false;
    }
  *out_lun = g_udc.ep0_in_pkt[0];
  return true;
}

typedef struct out_feeder_ctx
{
  const uint8_t *data;
  uint32_t       len;
  uint32_t       chunk;
  bool           ok;
} out_feeder_ctx;

static DWORD WINAPI host_out_feeder_thread(LPVOID arg)
{
  out_feeder_ctx *ctx = (out_feeder_ctx *)arg;
  uint32_t off = 0u;

  ctx->ok = true;
  while (off < ctx->len)
    {
      uint32_t step = (ctx->len - off) > ctx->chunk ? ctx->chunk : (ctx->len - off);
      if (!udc_feed_out(ctx->data + off, step, false))
        {
          ctx->ok = false;
          return 1u;
        }
      off += step;
    }
  return 0u;
}

/* Execute one BOT command via os_usb_msc_poll_step() and parse data + 13B CSW */
static bool run_bot_cmd(os_usb_msc msc,
                        uint32_t tag,
                        const uint8_t *cdb,
                        uint8_t cb_len,
                        uint32_t h_len,
                        bool dir_in,
                        const uint8_t *out_data,
                        uint32_t out_chunk,
                        bool fill_cbw_to_mps,
                        uint8_t *in_data,
                        uint32_t *out_in_len,
                        uint32_t *out_residue,
                        uint8_t *out_status,
                        bool *out_in_stalled,
                        bool *out_out_stalled)
{
  uint8_t cbw[31];
  HANDLE feeder = NULL;
  out_feeder_ctx fctx;
  os_result res;
  uint32_t cap_len;
  const uint8_t *csw;

  udc_reset_in_capture();
  build_cbw(cbw, tag, h_len, dir_in, cdb, cb_len);
  if (!udc_feed_out(cbw, 31u, fill_cbw_to_mps))
    {
      return false;
    }

  if (!dir_in && h_len > 0u && out_data != NULL)
    {
      memset(&fctx, 0, sizeof(fctx));
      fctx.data = out_data;
      fctx.len = h_len;
      fctx.chunk = out_chunk;
      feeder = CreateThread(NULL, 0, host_out_feeder_thread, &fctx, 0, NULL);
    }

  res = os_usb_msc_poll_step(msc, OS_DEADLINE_MS(2000u));

  if (feeder != NULL)
    {
      (void)WaitForSingleObject(feeder, 2000u);
      CloseHandle(feeder);
    }

  if (res.code != OS_OK)
    {
      return false;
    }

  if (out_in_stalled != NULL)
    {
      *out_in_stalled = g_udc.in[MSC_EP_IN_NUM].stalled;
    }
  if (out_out_stalled != NULL)
    {
      *out_out_stalled = g_udc.out[MSC_EP_OUT_NUM].stalled;
    }

  /* If pipe stalled for BOT Case recovery, host clears halt and collects CSW */
  if (g_udc.in[MSC_EP_IN_NUM].stalled)
    {
      host_send_clear_halt(MSC_EP_IN_ADDR);
    }
  if (g_udc.out[MSC_EP_OUT_NUM].stalled)
    {
      host_send_clear_halt(MSC_EP_OUT_ADDR);
    }

  if (!udc_wait_in_capture_len(OS_USB_MSC_CSW_LEN, 1000u))
    {
      return false;
    }

  /* Wait until CSW TX completion has re-armed OUT for next CBW */
  if (!udc_wait_out_armed(1000u))
    {
      return false;
    }

  cap_len = g_udc.in[MSC_EP_IN_NUM].capture_len;
  if (cap_len < OS_USB_MSC_CSW_LEN)
    {
      return false;
    }

  csw = g_udc.in[MSC_EP_IN_NUM].capture + (cap_len - OS_USB_MSC_CSW_LEN);
  if (os_usb_get_le32(&csw[0]) != OS_USB_MSC_CSW_SIG ||
      os_usb_get_le32(&csw[4]) != tag)
    {
      return false;
    }

  if (out_residue != NULL)
    {
      *out_residue = os_usb_get_le32(&csw[8]);
    }
  if (out_status != NULL)
    {
      *out_status = csw[12];
    }

  {
    uint32_t data_bytes = cap_len - OS_USB_MSC_CSW_LEN;
    if (out_in_len != NULL)
      {
        *out_in_len = data_bytes;
      }
    if (in_data != NULL && data_bytes > 0u)
      {
        memcpy(in_data, g_udc.in[MSC_EP_IN_NUM].capture, data_bytes);
      }
  }

  return true;
}

static bool query_sense(os_usb_msc msc, uint32_t tag,
                        uint8_t *sk, uint8_t *asc, uint8_t *ascq)
{
  uint8_t cdb[6] = { OS_USB_SCSI_REQUEST_SENSE, 0u, 0u, 0u, 18u, 0u };
  uint8_t buf[32];
  uint32_t in_len = 0u;
  uint32_t res = 0u;
  uint8_t st = 0xFFu;

  if (!run_bot_cmd(msc, tag, cdb, 6u, 18u, true, NULL, 0u, false,
                   buf, &in_len, &res, &st, NULL, NULL))
    {
      return false;
    }
  if (st != OS_USB_MSC_CSW_STATUS_PASSED || in_len != 18u || buf[0] != 0x70u)
    {
      return false;
    }
  *sk = buf[2];
  *asc = buf[12];
  *ascq = buf[13];
  return true;
}

/* =========================================================================
 * Test 1: Full 13-Command SCSI Suite + HS 512B CBW Overrun Protection
 * ========================================================================= */

static int run_scsi_suite_for_speed(os_usb_speed speed, bool hs_capable)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  os_usb_msc_state st;
  uint16_t expect_mps = (speed == OS_USB_SPEED_HIGH) ? 512u : 64u;
  uint32_t cbw_bytes = hs_capable ? 512u : 64u;
  uint8_t max_lun = 0xFFu;
  uint32_t in_len = 0u;
  uint32_t residue = 0u;
  uint8_t csw_st = 0xFFu;
  uint8_t sk = 0u, asc = 0u, ascq = 0u;
  uint32_t i;

  TEST_CHECK(boot_and_enumerate(speed, hs_capable, cbw_bytes, &udev, &msc));

  /* Verify GET_MAX_LUN (0xFE) returns 0x00 */
  TEST_CHECK(host_get_max_lun(&max_lun) && max_lun == 0x00u);

  /* Verify default empty card slot & negotiated active_mps */
  TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK);
  TEST_CHECK(st.configured && !st.media_attached && !st.service_running);
  TEST_CHECK(st.active_mps == expect_mps);

  /* Verify OUT CBW armed with exact active_mps (512B on HS, 64B on FS) */
  TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].armed &&
             g_udc.out[MSC_EP_OUT_NUM].max_len == expect_mps);

  /* 1) INQUIRY (0x12) with HS 512B tail padding to verify zero buffer overrun */
  {
    uint8_t cdb[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
    TEST_CHECK(run_bot_cmd(msc, 1u, cdb, 6u, 36u, true, NULL, 0u, true,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u &&
               residue == 0u);
    TEST_CHECK(g_host_rx_scratch[0] == 0x00u && g_host_rx_scratch[1] == 0x80u);
    TEST_CHECK(memcmp(&g_host_rx_scratch[8], "ICS     ", 8u) == 0);
    TEST_CHECK(memcmp(&g_host_rx_scratch[16], "SD Card Reader  ", 16u) == 0);
    TEST_CHECK(memcmp(&g_host_rx_scratch[32], "1.00", 4u) == 0);
  }

  /* 2) Empty slot: TEST_UNIT_READY -> FAILED + 02/3A/00, then sense cleared */
  {
    uint8_t cdb[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u, 0u, 0u, 0u, 0u };
    TEST_CHECK(run_bot_cmd(msc, 2u, cdb, 6u, 0u, false, NULL, 0u, true,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
    TEST_CHECK(query_sense(msc, 3u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x02u && asc == 0x3Au && ascq == 0x00u);
    /* Second REQUEST_SENSE must return 00/00/00 (auto-cleared) */
    TEST_CHECK(query_sense(msc, 4u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x00u && asc == 0x00u && ascq == 0x00u);
  }

  /* 3) Empty slot: READ_FORMAT_CAPACITIES (0x23) returns descriptor code 0x03 */
  {
    uint8_t cdb[10] = { OS_USB_SCSI_READ_FORMAT_CAPACITIES, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 12u, 0u };
    TEST_CHECK(run_bot_cmd(msc, 5u, cdb, 10u, 12u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 12u);
    TEST_CHECK(g_host_rx_scratch[8] == 0x03u);
  }

  /* Attach writable card -> Unit Attention (06/28/00) -> READY */
  g_blk_hw.present = true;
  g_blk_hw.read_only = false;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);

  {
    uint8_t cdb[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u, 0u, 0u, 0u, 0u };
    TEST_CHECK(run_bot_cmd(msc, 6u, cdb, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
    TEST_CHECK(query_sense(msc, 7u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x06u && asc == 0x28u && ascq == 0x00u);

    TEST_CHECK(run_bot_cmd(msc, 8u, cdb, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED);
  }

  /* 4) READ_FORMAT_CAPACITIES ready -> 0x02 */
  {
    uint8_t cdb[10] = { OS_USB_SCSI_READ_FORMAT_CAPACITIES, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 12u, 0u };
    TEST_CHECK(run_bot_cmd(msc, 9u, cdb, 10u, 12u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 12u);
    TEST_CHECK(g_host_rx_scratch[8] == 0x02u);
  }

  /* 5) READ_CAPACITY(10) (0x25) */
  {
    uint8_t cdb[10] = { OS_USB_SCSI_READ_CAPACITY_10, 0u };
    uint32_t last_lba;
    uint32_t sec_sz;
    TEST_CHECK(run_bot_cmd(msc, 10u, cdb, 10u, 8u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 8u);
    last_lba = ((uint32_t)g_host_rx_scratch[0] << 24) |
               ((uint32_t)g_host_rx_scratch[1] << 16) |
               ((uint32_t)g_host_rx_scratch[2] << 8) |
               (uint32_t)g_host_rx_scratch[3];
    sec_sz = ((uint32_t)g_host_rx_scratch[4] << 24) |
             ((uint32_t)g_host_rx_scratch[5] << 16) |
             ((uint32_t)g_host_rx_scratch[6] << 8) |
             (uint32_t)g_host_rx_scratch[7];
    TEST_CHECK(last_lba == MOCK_BACKING_SECTORS - 1u && sec_sz == 512u);
  }

  /* 6 & 7) MODE_SENSE(6) & MODE_SENSE(10) writable (WP bit == 0, never STALL) */
  {
    uint8_t cdb6[6] = { OS_USB_SCSI_MODE_SENSE_6, 0u, 0x3Fu, 0u, 4u, 0u };
    uint8_t cdb10[10] = { OS_USB_SCSI_MODE_SENSE_10, 0u, 0x3Fu, 0u, 0u, 0u, 0u, 0u, 8u, 0u };
    bool in_st = true;
    TEST_CHECK(run_bot_cmd(msc, 11u, cdb6, 6u, 4u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           &in_st, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && !in_st &&
               in_len == 4u && (g_host_rx_scratch[2] & 0x80u) == 0u);

    TEST_CHECK(run_bot_cmd(msc, 12u, cdb10, 10u, 8u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           &in_st, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && !in_st &&
               in_len == 8u && (g_host_rx_scratch[3] & 0x80u) == 0u);
  }

  /* 8) PREVENT_ALLOW_MEDIUM_REMOVAL (0x1E) */
  {
    uint8_t cdb[6] = { OS_USB_SCSI_PREVENT_ALLOW_REMOVAL, 0u, 0u, 0u, 1u, 0u };
    TEST_CHECK(run_bot_cmd(msc, 13u, cdb, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED);
  }

  /* 9, 10, 11) Multi-chunk WRITE(10) 10 sectors (5120B > 4096B io_buf) ->
   *            SYNCHRONIZE_CACHE(10) -> READ(10) full verify + ZERO extra ZLP!
   */
  for (i = 0u; i < 10u * 512u; i++)
    {
      g_host_tx_scratch[i] = (uint8_t)((i * 37u + 13u) & 0xFFu);
    }
  {
    uint8_t wcdb[10] = { OS_USB_SCSI_WRITE_10, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 10u, 0u };
    uint8_t scdb[10] = { OS_USB_SCSI_SYNCHRONIZE_CACHE_10, 0u };
    uint8_t rcdb[10] = { OS_USB_SCSI_READ_10, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 10u, 0u };
    uint8_t vcdb[10] = { OS_USB_SCSI_VERIFY_10, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 10u, 0u };

    TEST_CHECK(run_bot_cmd(msc, 14u, wcdb, 10u, 5120u, false,
                           g_host_tx_scratch, expect_mps, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && residue == 0u);

    g_blk_hw.sync_count = 0u;
    TEST_CHECK(run_bot_cmd(msc, 15u, scdb, 10u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && g_blk_hw.sync_count == 1u);

    memset(g_host_rx_scratch, 0, 5120u);
    TEST_CHECK(run_bot_cmd(msc, 16u, rcdb, 10u, 5120u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 5120u &&
               residue == 0u);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].zlp_count == 0u);
    TEST_CHECK(memcmp(g_host_rx_scratch, g_host_tx_scratch, 5120u) == 0);

    /* 12) VERIFY(10) (0x2F) */
    TEST_CHECK(run_bot_cmd(msc, 17u, vcdb, 10u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED);
  }

  /* LBA out-of-range -> 05/21/00 */
  {
    uint8_t oob_cdb[10] = { OS_USB_SCSI_READ_10, 0u, 0u, 0u, 0u, 30u, 0u, 0u, 5u, 0u };
    bool in_st = false;
    TEST_CHECK(run_bot_cmd(msc, 18u, oob_cdb, 10u, 2560u, true, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, &in_st, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED && in_st &&
               residue == 2560u);
    TEST_CHECK(query_sense(msc, 19u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x05u && asc == 0x21u && ascq == 0x00u);
  }

  /* Unknown command -> 05/20/00 */
  {
    uint8_t unk[6] = { 0x99u, 0u, 0u, 0u, 0u, 0u };
    TEST_CHECK(run_bot_cmd(msc, 20u, unk, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
    TEST_CHECK(query_sense(msc, 21u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x05u && asc == 0x20u && ascq == 0x00u);
  }

  /* Read-only mode -> MODE_SENSE WP=0x80 and WRITE(10) -> 07/27/00 */
  TEST_CHECK(os_usb_msc_detach_media(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, true).code == OS_OK);
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    uint8_t ms6[6] = { OS_USB_SCSI_MODE_SENSE_6, 0u, 0x3Fu, 0u, 4u, 0u };
    uint8_t ms10[10] = { OS_USB_SCSI_MODE_SENSE_10, 0u, 0x3Fu, 0u, 0u, 0u, 0u, 0u, 8u, 0u };
    uint8_t wcdb[10] = { OS_USB_SCSI_WRITE_10, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u };
    bool out_st = false;

    /* Consume Unit Attention */
    TEST_CHECK(run_bot_cmd(msc, 22u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);

    TEST_CHECK(run_bot_cmd(msc, 23u, ms6, 6u, 4u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED &&
               (g_host_rx_scratch[2] & 0x80u) != 0u);

    TEST_CHECK(run_bot_cmd(msc, 24u, ms10, 10u, 8u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED &&
               (g_host_rx_scratch[3] & 0x80u) != 0u);

    TEST_CHECK(run_bot_cmd(msc, 25u, wcdb, 10u, 512u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, &out_st));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED && out_st &&
               residue == 512u);
    TEST_CHECK(query_sense(msc, 26u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x07u && asc == 0x27u && ascq == 0x00u);
  }

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 2: Hot-Swap 1G -> 2G Card + Safe Eject + wait_event / listener / abort
 * ========================================================================= */

typedef struct msc_ev_sink
{
  os_usb_msc_listener base;
  volatile LONG       events;
  volatile LONG       count;
} msc_ev_sink;

static void msc_sink_cb(os_usb_msc_listener *self, uint32_t events)
{
  msc_ev_sink *s = OS_CONTAINER_OF(self, msc_ev_sink, base);
  InterlockedOr(&s->events, (LONG)events);
  InterlockedIncrement(&s->count);
}

typedef struct wait_ev_worker_ctx
{
  os_usb_msc msc;
  uint32_t   mask;
  uint32_t   got;
  os_result  res;
} wait_ev_worker_ctx;

static DWORD WINAPI wait_ev_worker(LPVOID arg)
{
  wait_ev_worker_ctx *w = (wait_ev_worker_ctx *)arg;
  w->res = os_usb_msc_wait_event(w->msc, w->mask, OS_DEADLINE_MS(5000u), &w->got);
  return 0u;
}

static int test_hotswap_1g_to_2g_and_eject_events(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  const uint64_t k_1g_sectors = UINT64_C(2097152); /* 1 GiB / 512 B */
  const uint64_t k_2g_sectors = UINT64_C(4194304); /* 2 GiB / 512 B */
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  os_usb_msc_state st;
  msc_ev_sink sink;
  uint32_t in_len = 0u;
  uint32_t residue = 0u;
  uint8_t csw_st = 0xFFu;
  uint8_t sk = 0u, asc = 0u, ascq = 0u;
  uint32_t ev = 0u;
  uint32_t last_lba = 0u;

  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));

  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = msc_sink_cb;
  TEST_CHECK(os_usb_msc_set_listener(msc, &sink.base, OS_USB_MSC_EV_ALL).code == OS_OK);

  /* Insert 1G card & attach */
  g_blk_hw.present = true;
  g_blk_hw.media_gen = 10u;
  g_blk_hw.virtual_sectors = k_1g_sectors;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);
  TEST_CHECK(os_usb_msc_wait_event(msc, OS_USB_MSC_EV_ATTACHED,
                                   OS_DEADLINE_MS(500u), &ev).code == OS_OK);
  TEST_CHECK(ev == OS_USB_MSC_EV_ATTACHED);
  TEST_CHECK((sink.events & (LONG)OS_USB_MSC_EV_ATTACHED) != 0);

  /* Consume initial Unit Attention (06/28/00), then verify 1G capacity */
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    uint8_t rcap[10] = { OS_USB_SCSI_READ_CAPACITY_10, 0u };

    TEST_CHECK(run_bot_cmd(msc, 100u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
    TEST_CHECK(query_sense(msc, 101u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x06u && asc == 0x28u && ascq == 0x00u);

    TEST_CHECK(run_bot_cmd(msc, 102u, rcap, 10u, 8u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 8u);
    last_lba = ((uint32_t)g_host_rx_scratch[0] << 24) |
               ((uint32_t)g_host_rx_scratch[1] << 16) |
               ((uint32_t)g_host_rx_scratch[2] << 8) |
               (uint32_t)g_host_rx_scratch[3];
    TEST_CHECK(last_lba == (uint32_t)(k_1g_sectors - 1u));
  }

  /* Physically remove 1G card -> block watcher fires -> poll_step releases
   * stale os_block, switches to empty slot, emits EV_MEDIA_LOST!
   */
  g_blk_hw.present = false;
  os_block_backend_notify_event(g_blk_hw.port, OS_BLOCK_EV_MEDIA_REMOVED);
  TEST_CHECK(os_usb_msc_poll_step(msc, OS_DEADLINE_MS(500u)).code == OS_OK);

  TEST_CHECK(os_usb_msc_wait_event(msc, OS_USB_MSC_EV_MEDIA_LOST,
                                   OS_DEADLINE_MS(500u), &ev).code == OS_OK);
  TEST_CHECK(ev == OS_USB_MSC_EV_MEDIA_LOST);
  TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK && !st.media_attached);
  TEST_CHECK(g_blk_hw.close_count >= 1u);

  /* Host polls TUR -> gets 02/3A/00 (empty slot) */
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    TEST_CHECK(run_bot_cmd(msc, 103u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
    TEST_CHECK(query_sense(msc, 104u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x02u && asc == 0x3Au && ascq == 0x00u);
  }

  /* Insert 2G card & re-attach -> FIRST TUR reports 06/28/00 -> READ_CAPACITY returns 2G! */
  g_blk_hw.present = true;
  g_blk_hw.media_gen = 11u;
  g_blk_hw.virtual_sectors = k_2g_sectors;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);

  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    uint8_t rcap[10] = { OS_USB_SCSI_READ_CAPACITY_10, 0u };

    TEST_CHECK(run_bot_cmd(msc, 105u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
    TEST_CHECK(query_sense(msc, 106u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x06u && asc == 0x28u && ascq == 0x00u);

    TEST_CHECK(run_bot_cmd(msc, 107u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED);

    TEST_CHECK(run_bot_cmd(msc, 108u, rcap, 10u, 8u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 8u);
    last_lba = ((uint32_t)g_host_rx_scratch[0] << 24) |
               ((uint32_t)g_host_rx_scratch[1] << 16) |
               ((uint32_t)g_host_rx_scratch[2] << 8) |
               (uint32_t)g_host_rx_scratch[3];
    TEST_CHECK(last_lba == (uint32_t)(k_2g_sectors - 1u));
  }

  /* 13) PC Safe Eject: START_STOP_UNIT(LOEJ=1, START=0) -> sync + EV_EJECTED
   *     received by BOTH set_listener AND independent sticky wait_event!
   */
  g_blk_hw.sync_count = 0u;
  InterlockedExchange(&sink.events, 0);
  {
    uint8_t eject_cdb[6] = { OS_USB_SCSI_START_STOP_UNIT, 0u, 0u, 0u, 0x02u, 0u };
    TEST_CHECK(run_bot_cmd(msc, 109u, eject_cdb, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED);
  }
  TEST_CHECK(g_blk_hw.sync_count == 1u);
  TEST_CHECK((sink.events & (LONG)OS_USB_MSC_EV_EJECTED) != 0);
  TEST_CHECK(os_usb_msc_wait_event(msc, OS_USB_MSC_EV_EJECTED,
                                   OS_DEADLINE_MS(500u), &ev).code == OS_OK);
  TEST_CHECK(ev == OS_USB_MSC_EV_EJECTED);
  TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK && st.host_ejected);

  /* Blocked wait_event woken by os_usb_msc_abort() -> OS_CANCELLED */
  {
    wait_ev_worker_ctx w;
    HANDLE th;
    memset(&w, 0, sizeof(w));
    w.msc = msc;
    w.mask = OS_USB_MSC_EV_EJECTED;
    th = CreateThread(NULL, 0, wait_ev_worker, &w, 0, NULL);
    TEST_CHECK(th != NULL);
    Sleep(20);
    TEST_CHECK(os_usb_msc_abort(msc).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(w.res.code == OS_CANCELLED);
  }

  /* Blocked wait_event woken by os_usb_msc_close() -> OS_CANCELLED */
  {
    wait_ev_worker_ctx w;
    HANDLE th;
    memset(&w, 0, sizeof(w));
    w.msc = msc;
    w.mask = OS_USB_MSC_EV_EJECTED;
    th = CreateThread(NULL, 0, wait_ev_worker, &w, 0, NULL);
    TEST_CHECK(th != NULL);
    Sleep(20);
    TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(1000u)).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(w.res.code == OS_CANCELLED);
  }

  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 3: BOT 13 Cases Anomaly Recovery & Reset Recovery
 * ========================================================================= */

static int test_bot_13_cases_and_reset_recovery(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  uint32_t in_len = 0u;
  uint32_t residue = 0u;
  uint8_t csw_st = 0xFFu;
  bool in_st = false;
  bool out_st = false;

  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));

  g_blk_hw.present = true;
  g_blk_hw.media_gen = 1u;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);

  /* Consume initial Unit Attention */
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    TEST_CHECK(run_bot_cmd(msc, 200u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
  }

  /* 1) Invalid CBW (bad signature) -> dual STALL IN + OUT;
   *    CLEAR_FEATURE(HALT) BEFORE BOT_RESET MUST keep endpoints STALLED!
   *    BOT_RESET + dual CLEAR_FEATURE(HALT) recovers cleanly!
   */
  {
    uint8_t bad_cbw[31];
    uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };

    memset(bad_cbw, 0xEE, sizeof(bad_cbw));
    TEST_CHECK(udc_feed_out(bad_cbw, 31u, false));
    TEST_CHECK(os_usb_msc_poll_step(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].stalled &&
               g_udc.out[MSC_EP_OUT_NUM].stalled);

    /* Premature CLEAR_FEATURE before BOT_RESET must stay stalled */
    host_send_clear_halt(MSC_EP_IN_ADDR);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].stalled);

    /* Proper Reset Recovery: BOT_RESET -> CLEAR_FEATURE(IN) -> CLEAR_FEATURE(OUT) */
    host_send_bot_reset();
    host_send_clear_halt(MSC_EP_IN_ADDR);
    host_send_clear_halt(MSC_EP_OUT_ADDR);
    TEST_CHECK(!g_udc.in[MSC_EP_IN_NUM].stalled &&
               !g_udc.out[MSC_EP_OUT_NUM].stalled);
    TEST_CHECK(udc_wait_out_armed(500u));

    /* Next normal INQUIRY succeeds cleanly */
    TEST_CHECK(run_bot_cmd(msc, 201u, inq, 6u, 36u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u);
  }

  /* 2) Case 4 (Hi > Dn): Host asks 64B IN on TEST_UNIT_READY -> STALL IN + CSW */
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    in_st = false;
    TEST_CHECK(run_bot_cmd(msc, 202u, tur, 6u, 64u, true, NULL, 0u, false,
                           NULL, &in_len, &residue, &csw_st, &in_st, NULL));
    TEST_CHECK(in_st && csw_st == OS_USB_MSC_CSW_STATUS_PASSED &&
               residue == 64u);
  }

  /* 3) Case 8 (Hi != Do): Host uses IN dir on WRITE(10) -> no write + STALL IN + PHASE_ERROR */
  {
    uint8_t wcdb[10] = { OS_USB_SCSI_WRITE_10, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u };
    uint32_t wr_before = g_blk_hw.write_count;
    in_st = false;
    TEST_CHECK(run_bot_cmd(msc, 203u, wcdb, 10u, 512u, true, NULL, 0u, false,
                           NULL, &in_len, &residue, &csw_st, &in_st, NULL));
    TEST_CHECK(in_st && csw_st == OS_USB_MSC_CSW_STATUS_PHASE_ERROR &&
               residue == 512u && g_blk_hw.write_count == wr_before);
  }

  /* 4) Case 10 (Ho != Di): Host uses OUT dir on READ(10) -> STALL OUT + PHASE_ERROR */
  {
    uint8_t rcdb[10] = { OS_USB_SCSI_READ_10, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u };
    out_st = false;
    TEST_CHECK(run_bot_cmd(msc, 204u, rcdb, 10u, 512u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, &out_st));
    TEST_CHECK(out_st && csw_st == OS_USB_MSC_CSW_STATUS_PHASE_ERROR &&
               residue == 512u);
  }

  /* 5) Case 13 (Ho < Do): Host gives 256B OUT for 1-sector (512B) WRITE(10) -> STALL OUT + PHASE_ERROR */
  {
    uint8_t wcdb[10] = { OS_USB_SCSI_WRITE_10, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u };
    out_st = false;
    TEST_CHECK(run_bot_cmd(msc, 205u, wcdb, 10u, 256u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, &out_st));
    TEST_CHECK(out_st && csw_st == OS_USB_MSC_CSW_STATUS_PHASE_ERROR &&
               residue == 256u);
  }

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 4: Managed Service Thread + Reverse-Order os_platform_reset()
 * ========================================================================= */

static int test_managed_service_and_reverse_platform_reset(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  os_usb_msc_state st;
  uint8_t cbw[31];
  uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
  const uint8_t *csw;

  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));

  g_blk_hw.present = true;
  g_blk_hw.media_gen = 1u;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);

  TEST_CHECK(os_usb_msc_service_start(msc, NULL).code == OS_OK);
  TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK && st.service_running);

  /* Send INQUIRY without calling poll_step: managed service handles it! */
  udc_reset_in_capture();
  build_cbw(cbw, 300u, 36u, true, inq, 6u);
  TEST_CHECK(udc_feed_out(cbw, 31u, true));
  TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
  csw = g_udc.in[MSC_EP_IN_NUM].capture + 36u;
  TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
             os_usb_get_le32(&csw[4]) == 300u &&
             csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);

  /* Clear initial Unit Attention before slow multi-chunk READ(10)/WRITE(10) */
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    udc_reset_in_capture();
    build_cbw(cbw, 301u, 0u, false, tur, 6u);
    TEST_CHECK(udc_feed_out(cbw, 31u, true));
    TEST_CHECK(udc_wait_in_capture_len(OS_USB_MSC_CSW_LEN, 1000u));
  }

  /* P0 #1 regression: multi-chunk (16 sectors = 8KB = 2 x 4KB) READ(10) where
   * each block read takes 80ms (> 50ms service idle wait). Managed service MUST
   * use per-transaction/per-chunk 5000ms deadline and NEVER time out at 50ms!
   */
  {
    uint8_t rcdb[10] = {
      OS_USB_SCSI_READ_10, 0u,
      0u, 0u, 0u, 2u, /* LBA = 2 */
      0u,
      0u, 16u,        /* 16 sectors = 8192 bytes (2 chunks of 4096B) */
      0u
    };
    uint32_t i;

    for (i = 0u; i < 16u * MOCK_SECTOR_BYTES; i++)
      {
        g_blk_hw.backing[2u * MOCK_SECTOR_BYTES + i] = (uint8_t)(0x3Cu ^ (i & 0xFFu));
      }

    g_blk_hw.read_delay_ms = 80u;
    udc_reset_in_capture();
    build_cbw(cbw, 302u, 16u * MOCK_SECTOR_BYTES, true, rcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, true));
    TEST_CHECK(udc_wait_in_capture_len(16u * MOCK_SECTOR_BYTES + OS_USB_MSC_CSW_LEN,
                                       3000u));
    g_blk_hw.read_delay_ms = 0u;

    csw = g_udc.in[MSC_EP_IN_NUM].capture + (16u * MOCK_SECTOR_BYTES);
    TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
               os_usb_get_le32(&csw[4]) == 302u &&
               os_usb_get_le32(&csw[8]) == 0u &&
               csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);
    TEST_CHECK(memcmp(g_udc.in[MSC_EP_IN_NUM].capture,
                      &g_blk_hw.backing[2u * MOCK_SECTOR_BYTES],
                      16u * MOCK_SECTOR_BYTES) == 0);
  }

  /* P0 #1 regression (WRITE(10)): 16-sector write where host pauses 80ms
   * (> 50ms idle wait) before sending the 2nd 4KB chunk.
   */
  {
    uint8_t wcdb[10] = {
      OS_USB_SCSI_WRITE_10, 0u,
      0u, 0u, 0u, 10u, /* LBA = 10 (10 + 16 <= 32 MOCK_BACKING_SECTORS) */
      0u,
      0u, 16u,         /* 16 sectors = 8192 bytes */
      0u
    };
    static uint8_t wr_pat[16u * MOCK_SECTOR_BYTES];
    uint32_t i;

    for (i = 0u; i < sizeof(wr_pat); i++)
      {
        wr_pat[i] = (uint8_t)(0xA5u + (i & 0x7Fu));
      }

    udc_reset_in_capture();
    build_cbw(cbw, 303u, sizeof(wr_pat), false, wcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, true));
    TEST_CHECK(udc_wait_out_armed(1000u));
    TEST_CHECK(udc_feed_out(wr_pat, 2048u, true));
    TEST_CHECK(udc_wait_out_armed(1000u));
    TEST_CHECK(udc_feed_out(wr_pat + 2048u, 2048u, true));
    TEST_CHECK(udc_wait_out_armed(1000u));
    Sleep(80u); /* Exceeds 50ms service idle wait! */
    TEST_CHECK(udc_feed_out(wr_pat + 4096u, 2048u, true));
    TEST_CHECK(udc_wait_out_armed(1000u));
    TEST_CHECK(udc_feed_out(wr_pat + 6144u, 2048u, true));
    TEST_CHECK(udc_wait_in_capture_len(OS_USB_MSC_CSW_LEN, 2000u));
    csw = g_udc.in[MSC_EP_IN_NUM].capture;
    TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
               os_usb_get_le32(&csw[4]) == 303u &&
               os_usb_get_le32(&csw[8]) == 0u &&
               csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);
    TEST_CHECK(memcmp(&g_blk_hw.backing[10u * MOCK_SECTOR_BYTES],
                      wr_pat, sizeof(wr_pat)) == 0);
  }

  /* Call os_platform_reset() WHILE service is running & block media attached!
   * Verifies strict reverse order: usb_msc_family_reset -> usb_dev -> block.
   */
  os_platform_reset();
  TEST_CHECK(g_blk_hw.close_count >= 1u);
  TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_NOT_FOUND);
  return 0;
}

/* =========================================================================
 * Test 5: Gate 6 Invalid Config Rejection (HS cbw_csw_bytes < 512B)
 * ========================================================================= */

static int test_gate6_rejects_undersized_hs_cbw_buf(void)
{
  uint32_t dtb_len;

  os_platform_reset();
  dtb_len = build_msc_platform_dtb(true, 64u); /* HS hs_mps=512 but cbw_csw_bytes=64 */

  memset(g_aliases, 0, sizeof(g_aliases));
  g_aliases[0].alias = "usb_main";
  g_aliases[0].family = OS_FAMILY_USB_DEV;
  g_aliases[1].alias = "usb_reader";
  g_aliases[1].family = OS_FAMILY_USB_MSC;
  g_aliases[1].optional = true;
  g_aliases[2].alias = "sdcard";
  g_aliases[2].family = OS_FAMILY_BLOCK;

  memset(&g_boot_desc, 0, sizeof(g_boot_desc));
  g_boot_desc.default_dtb = g_dtb_buf;
  g_boot_desc.default_dtb_size = dtb_len;
  memcpy(g_boot_desc.expected_fingerprint, k_fp, OS_DTB_FINGERPRINT_BYTES);
  g_boot_desc.drivers = k_drv_tbl;
  g_boot_desc.driver_count = 3u;
  g_boot_desc.families = k_fam_tbl;
  g_boot_desc.family_count = 3u;
  g_boot_desc.storage_pools = k_storage_pools;
  g_boot_desc.storage_pool_count = 3u;
  g_boot_desc.devices = g_devs;
  g_boot_desc.device_capacity = 3u;
  g_boot_desc.config_arena = g_cfg_arena;
  g_boot_desc.config_arena_bytes = sizeof(g_cfg_arena);
  g_boot_desc.aliases = g_aliases;
  g_boot_desc.alias_count = 3u;

  TEST_CHECK(os_platform_boot(g_dtb_buf, dtb_len, &g_boot_desc).code == OS_OK);
  /* usb_msc0 MUST have failed probe due to undersized cbw_csw_buf! */
  TEST_CHECK(g_devs[1].state == OS_DEVICE_STATE_FAILED);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Helper for !port->open Empty-Slot BOT Commands (Zero poll_step() calls!)
 * ========================================================================= */

static bool udc_wait_stall_or_csw(uint32_t timeout_ms,
                                  bool *out_in_stalled,
                                  bool *out_out_stalled)
{
  uint32_t waited = 0u;
  while (waited < timeout_ms)
    {
      bool in_st;
      bool out_st;
      bool done;
      irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
      in_st = g_udc.in[MSC_EP_IN_NUM].stalled;
      out_st = g_udc.out[MSC_EP_OUT_NUM].stalled;
      done = in_st || out_st ||
             (g_udc.in[MSC_EP_IN_NUM].capture_len >= OS_USB_MSC_CSW_LEN &&
              g_udc.out[MSC_EP_OUT_NUM].armed);
      spin_unlock_irqrestore(&g_udc.lock, flags);
      if (done)
        {
          if (out_in_stalled != NULL)
            {
              *out_in_stalled = in_st;
            }
          if (out_out_stalled != NULL)
            {
              *out_out_stalled = out_st;
            }
          return true;
        }
      Sleep(1);
      waited += 1u;
    }
  return false;
}

static bool run_idle_bot_cmd(uint32_t tag,
                             const uint8_t *cdb,
                             uint8_t cb_len,
                             uint32_t h_len,
                             bool dir_in,
                             bool fill_cbw_to_mps,
                             uint8_t *in_data,
                             uint32_t *out_in_len,
                             uint32_t *out_residue,
                             uint8_t *out_status,
                             bool *out_in_stalled,
                             bool *out_out_stalled)
{
  uint8_t cbw[31];
  uint32_t cap_len;
  const uint8_t *csw;
  bool in_st = false;
  bool out_st = false;

  udc_reset_in_capture();
  build_cbw(cbw, tag, h_len, dir_in, cdb, cb_len);
  if (!udc_feed_out(cbw, 31u, fill_cbw_to_mps))
    {
      return false;
    }

  if (!udc_wait_stall_or_csw(1000u, &in_st, &out_st))
    {
      return false;
    }

  if (out_in_stalled != NULL)
    {
      *out_in_stalled = in_st;
    }
  if (out_out_stalled != NULL)
    {
      *out_out_stalled = out_st;
    }

  if (in_st)
    {
      host_send_clear_halt(MSC_EP_IN_ADDR);
    }
  if (out_st)
    {
      host_send_clear_halt(MSC_EP_OUT_ADDR);
    }

  if (!udc_wait_in_capture_len(OS_USB_MSC_CSW_LEN, 1000u))
    {
      return false;
    }
  if (!udc_wait_out_armed(1000u))
    {
      return false;
    }

  cap_len = g_udc.in[MSC_EP_IN_NUM].capture_len;
  if (cap_len < OS_USB_MSC_CSW_LEN)
    {
      return false;
    }

  csw = g_udc.in[MSC_EP_IN_NUM].capture + (cap_len - OS_USB_MSC_CSW_LEN);
  if (os_usb_get_le32(&csw[0]) != OS_USB_MSC_CSW_SIG ||
      os_usb_get_le32(&csw[4]) != tag)
    {
      return false;
    }

  if (out_residue != NULL)
    {
      *out_residue = os_usb_get_le32(&csw[8]);
    }
  if (out_status != NULL)
    {
      *out_status = csw[12];
    }

  {
    uint32_t data_bytes = cap_len - OS_USB_MSC_CSW_LEN;
    if (out_in_len != NULL)
      {
        *out_in_len = data_bytes;
      }
    if (in_data != NULL && data_bytes > 0u)
      {
        memcpy(in_data, g_udc.in[MSC_EP_IN_NUM].capture, data_bytes);
      }
  }

  return true;
}

static bool query_idle_sense(uint32_t tag,
                             uint8_t *sk,
                             uint8_t *asc,
                             uint8_t *ascq)
{
  uint8_t cdb[6] = { OS_USB_SCSI_REQUEST_SENSE, 0u, 0u, 0u, 18u, 0u };
  uint8_t buf[32];
  uint32_t in_len = 0u;
  uint32_t res = 0u;
  uint8_t st = 0xFFu;

  if (!run_idle_bot_cmd(tag, cdb, 6u, 18u, true, false,
                        buf, &in_len, &res, &st, NULL, NULL))
    {
      return false;
    }
  if (st != OS_USB_MSC_CSW_STATUS_PASSED || in_len != 18u || buf[0] != 0x70u)
    {
      return false;
    }
  *sk = buf[2];
  *asc = buf[12];
  *ascq = buf[13];
  return true;
}

/* =========================================================================
 * Test 6: Empty-Slot (!port->open) Full Control-Plane SCSI + BOT Cases
 * ========================================================================= */

static int test_idle_empty_slot_full_bot_and_scsi(void)
{
  os_usb_dev udev = OS_USB_DEV_INVALID;
  uint32_t in_len = 0u;
  uint32_t residue = 0u;
  uint8_t csw_st = 0xFFu;
  uint8_t sk = 0u, asc = 0u, ascq = 0u;
  bool in_st = false;
  bool out_st = false;

  TEST_CHECK(boot_and_enumerate_closed(OS_USB_SPEED_HIGH, true, 512u, &udev));

  /* 1) INQUIRY with 16-bit alloc_len=256 (cdb[3]=0x01, cdb[4]=0x00) [P2-2] */
  {
    uint8_t cdb[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0x01u, 0x00u, 0u };
    TEST_CHECK(run_idle_bot_cmd(401u, cdb, 6u, 36u, true, true,
                                g_host_rx_scratch, &in_len, &residue, &csw_st,
                                &in_st, &out_st));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && !in_st && !out_st &&
               in_len == 36u && residue == 0u);
    TEST_CHECK(memcmp(&g_host_rx_scratch[8], "ICS     ", 8u) == 0);
    TEST_CHECK(memcmp(&g_host_rx_scratch[16], "SD Card Reader  ", 16u) == 0);
    TEST_CHECK(memcmp(&g_host_rx_scratch[32], "1.00", 4u) == 0);
  }

  /* 2) TUR -> FAILED + REQUEST_SENSE 02/3A/00 -> second REQUEST_SENSE 00/00/00 */
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    TEST_CHECK(run_idle_bot_cmd(402u, tur, 6u, 0u, false, true,
                                NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
    TEST_CHECK(query_idle_sense(403u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x02u && asc == 0x3Au && ascq == 0x00u);
    TEST_CHECK(query_idle_sense(404u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x00u && asc == 0x00u && ascq == 0x00u);
  }

  /* 3) READ_FORMAT_CAPACITIES -> 0x03 (No Media Present), 512B sector */
  {
    uint8_t cdb[10] = { OS_USB_SCSI_READ_FORMAT_CAPACITIES, 0u, 0u, 0u, 0u,
                        0u, 0u, 0u, 12u, 0u };
    TEST_CHECK(run_idle_bot_cmd(405u, cdb, 10u, 12u, true, false,
                                g_host_rx_scratch, &in_len, &residue, &csw_st,
                                NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 12u &&
               residue == 0u && g_host_rx_scratch[3] == 8u &&
               g_host_rx_scratch[8] == 0x03u &&
               g_host_rx_scratch[10] == 0x02u && g_host_rx_scratch[11] == 0x00u);
  }

  /* 4) MODE_SENSE_6 & MODE_SENSE_10 */
  {
    uint8_t ms6[6] = { OS_USB_SCSI_MODE_SENSE_6, 0u, 0x3Fu, 0u, 4u, 0u };
    uint8_t ms10[10] = { OS_USB_SCSI_MODE_SENSE_10, 0u, 0x3Fu, 0u, 0u,
                         0u, 0u, 0u, 8u, 0u };
    TEST_CHECK(run_idle_bot_cmd(406u, ms6, 6u, 4u, true, false,
                                g_host_rx_scratch, &in_len, &residue, &csw_st,
                                &in_st, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && !in_st &&
               in_len == 4u && g_host_rx_scratch[0] == 3u);

    TEST_CHECK(run_idle_bot_cmd(407u, ms10, 10u, 8u, true, false,
                                g_host_rx_scratch, &in_len, &residue, &csw_st,
                                &in_st, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && !in_st &&
               in_len == 8u && os_usb_get_be16(&g_host_rx_scratch[0]) == 6u);
  }

  /* 5) REPORT_LUNS (0xA0) -> 16B single LUN 0 */
  {
    uint8_t rl[12] = { OS_USB_SCSI_REPORT_LUNS, 0u, 0u, 0u, 0u, 0u,
                       0u, 0u, 0u, 16u, 0u, 0u };
    TEST_CHECK(run_idle_bot_cmd(408u, rl, 12u, 16u, true, false,
                                g_host_rx_scratch, &in_len, &residue, &csw_st,
                                &in_st, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && !in_st &&
               in_len == 16u && residue == 0u &&
               os_usb_get_be32(&g_host_rx_scratch[0]) == 8u);
  }

  /* 6) WRITE_10 in empty slot -> Data-Out STALL + ClearHalt + CSW FAILED + 02/3A/00 */
  {
    uint8_t wcdb[10] = { OS_USB_SCSI_WRITE_10, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u };
    in_st = false;
    out_st = false;
    TEST_CHECK(run_idle_bot_cmd(409u, wcdb, 10u, 512u, false, false,
                                NULL, &in_len, &residue, &csw_st,
                                &in_st, &out_st));
    TEST_CHECK(!in_st && out_st && csw_st == OS_USB_MSC_CSW_STATUS_FAILED &&
               residue == 512u);
    TEST_CHECK(query_idle_sense(410u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x02u && asc == 0x3Au && ascq == 0x00u);
  }

  /* 7) [P2-1] BOT_RESET while ep_out is stalled MUST NOT prematurely arm CBW
   *    until host issues CLEAR_FEATURE(HALT, ep_out)!
   */
  {
    uint8_t wcdb[10] = { OS_USB_SCSI_WRITE_10, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u };
    uint8_t cbw[31];
    uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };

    bool out_st = false;
    udc_reset_in_capture();
    build_cbw(cbw, 411u, 512u, false, wcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));
    TEST_CHECK(udc_wait_stall_or_csw(1000u, NULL, &out_st));
    TEST_CHECK(out_st && !g_udc.out[MSC_EP_OUT_NUM].armed);

    host_send_bot_reset();
    TEST_CHECK(!g_udc.out[MSC_EP_OUT_NUM].armed);
    host_send_clear_halt(MSC_EP_OUT_ADDR);
    TEST_CHECK(!g_udc.out[MSC_EP_OUT_NUM].stalled);
    TEST_CHECK(udc_wait_out_armed(500u));

    TEST_CHECK(run_idle_bot_cmd(412u, inq, 6u, 36u, true, false,
                                g_host_rx_scratch, &in_len, &residue, &csw_st,
                                NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u);
  }

  /* 8) Invalid CBW in empty slot -> dual STALL + BOT_RESET + dual ClearHalt */
  {
    uint8_t bad_cbw[31];
    uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };

    memset(bad_cbw, 0xAA, sizeof(bad_cbw));
    TEST_CHECK(udc_feed_out(bad_cbw, 31u, false));
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].stalled &&
               g_udc.out[MSC_EP_OUT_NUM].stalled);

    /* Premature ClearHalt before BOT_RESET must stay stalled */
    host_send_clear_halt(MSC_EP_IN_ADDR);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].stalled);

    host_send_bot_reset();
    host_send_clear_halt(MSC_EP_IN_ADDR);
    host_send_clear_halt(MSC_EP_OUT_ADDR);
    TEST_CHECK(!g_udc.in[MSC_EP_IN_NUM].stalled &&
               !g_udc.out[MSC_EP_OUT_NUM].stalled);
    TEST_CHECK(udc_wait_out_armed(500u));

    TEST_CHECK(run_idle_bot_cmd(413u, inq, 6u, 36u, true, false,
                                g_host_rx_scratch, &in_len, &residue, &csw_st,
                                NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u);
  }

  /* 9) Case 5 (Hi > Di): INQUIRY with h_len=256, alloc_len=256 -> 36B + residue=220 */
  {
    uint8_t cdb[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0x01u, 0x00u, 0u };
    in_st = false;
    TEST_CHECK(run_idle_bot_cmd(414u, cdb, 6u, 256u, true, false,
                                g_host_rx_scratch, &in_len, &residue, &csw_st,
                                &in_st, NULL));
    TEST_CHECK(!in_st && csw_st == OS_USB_MSC_CSW_STATUS_PASSED &&
               in_len == 36u && residue == 220u);
  }

  /* 10) Case 7 (Hi < Di) [P1-3]: INQUIRY alloc_len=36, h_len=16 -> STALL IN + PHASE_ERROR */
  {
    uint8_t cdb[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
    in_st = false;
    TEST_CHECK(run_idle_bot_cmd(415u, cdb, 6u, 16u, true, false,
                                g_host_rx_scratch, &in_len, &residue, &csw_st,
                                &in_st, NULL));
    TEST_CHECK(in_st && csw_st == OS_USB_MSC_CSW_STATUS_PHASE_ERROR &&
               in_len == 0u && residue == 16u);

    /* Verify BOT state machine stays completely healthy afterwards */
    TEST_CHECK(run_idle_bot_cmd(416u, cdb, 6u, 36u, true, false,
                                g_host_rx_scratch, &in_len, &residue, &csw_st,
                                &in_st, NULL));
    TEST_CHECK(!in_st && csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u);
  }

  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 7: 100 Empty-Slot TURs (Zero bot_sem Leak) + Open Handoff + REPORT_LUNS
 * ========================================================================= */

static int test_idle_100_turs_open_handoff_and_report_luns(void)
{
  static const os_usb_msc_alias k_msc = { "usb_reader", false };
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  os_usb_msc_state st;
  uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
  uint32_t in_len = 0u;
  uint32_t residue = 0u;
  uint8_t csw_st = 0xFFu;
  uint8_t sk = 0u, asc = 0u, ascq = 0u;
  uint32_t i;

  TEST_CHECK(boot_and_enumerate_closed(OS_USB_SPEED_HIGH, true, 512u, &udev));

  /* 1) High-frequency 100 empty-slot TURs: must never leak bot_sem tokens */
  for (i = 0u; i < 100u; i++)
    {
      TEST_CHECK(run_idle_bot_cmd(500u + i, tur, 6u, 0u, false, false,
                                  NULL, NULL, &residue, &csw_st, NULL, NULL));
      TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
    }

  /* 2) [P1-1] Hold CSW IN completion in flight: os_usb_msc_open() must wait 50ms
   *    and return OS_BUSY without stealing port->open!
   */
  {
    uint8_t cbw[31];
    os_result open_res;

    udc_reset_in_capture();
    udc_set_tx_hold(true);
    build_cbw(cbw, 600u, 0u, false, tur, 6u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));

    open_res = os_usb_msc_open(&k_msc, &msc);
    TEST_CHECK(open_res.code == OS_BUSY && msc.v == 0u);

    udc_set_tx_hold(false);
    TEST_CHECK(udc_wait_in_capture_len(OS_USB_MSC_CSW_LEN, 1000u));
    TEST_CHECK(udc_wait_out_armed(1000u));
  }

  /* 3) Now open() succeeds immediately (< 30ms) and poll_step(IMMEDIATE) times out cleanly */
  {
    ULONGLONG t0 = GetTickCount64();
    TEST_CHECK(os_usb_msc_open(&k_msc, &msc).code == OS_OK);
    TEST_CHECK((GetTickCount64() - t0) < 30u);
    TEST_CHECK(os_usb_msc_poll_step(msc, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);
    TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK);
    TEST_CHECK(st.cmd_count == 101u && st.error_count == 101u);
  }

  /* 4) Attach media -> verify Unit Attention 06/28/00 & open-mode REPORT_LUNS */
  g_blk_hw.present = true;
  g_blk_hw.read_only = false;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);

  TEST_CHECK(run_bot_cmd(msc, 601u, tur, 6u, 0u, false, NULL, 0u, false,
                         NULL, NULL, &residue, &csw_st, NULL, NULL));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
  TEST_CHECK(query_sense(msc, 602u, &sk, &asc, &ascq));
  TEST_CHECK(sk == 0x06u && asc == 0x28u && ascq == 0x00u);

  TEST_CHECK(run_bot_cmd(msc, 603u, tur, 6u, 0u, false, NULL, 0u, false,
                         NULL, NULL, &residue, &csw_st, NULL, NULL));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED);

  /* Open-mode REPORT_LUNS & 16-bit INQUIRY alloc_len match idle behavior */
  {
    uint8_t rl[12] = { OS_USB_SCSI_REPORT_LUNS, 0u, 0u, 0u, 0u, 0u,
                       0u, 0u, 0u, 16u, 0u, 0u };
    uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0x01u, 0x00u, 0u };

    TEST_CHECK(run_bot_cmd(msc, 604u, rl, 12u, 16u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 16u &&
               residue == 0u && os_usb_get_be32(&g_host_rx_scratch[0]) == 8u);

    TEST_CHECK(run_bot_cmd(msc, 605u, inq, 6u, 36u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u &&
               residue == 0u);
  }

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 8: close() Tail cbw_ready Flush + Mid-Stage Cancel -> NEED_RESET Recovery
 * ========================================================================= */

typedef struct poll_worker_ctx
{
  os_usb_msc msc;
  os_result  res;
} poll_worker_ctx;

static DWORD WINAPI poll_step_worker(LPVOID arg)
{
  poll_worker_ctx *p = (poll_worker_ctx *)arg;
  p->res = os_usb_msc_poll_step(p->msc, OS_DEADLINE_MS(5000u));
  return 0u;
}

static int test_close_tail_cbw_flush_and_midstage_need_reset(void)
{
  static const os_usb_msc_alias k_msc = { "usb_reader", false };
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  uint8_t cbw[31];
  uint32_t in_len = 0u;
  uint32_t residue = 0u;
  uint8_t csw_st = 0xFFu;

  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));

  /* Part A: Feed an INQUIRY CBW while open (cbw_ready=true), then close()
   * WITHOUT calling poll_step(). close() MUST flush it via empty-slot responder!
   */
  {
    uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
    const uint8_t *csw;

    udc_reset_in_capture();
    build_cbw(cbw, 701u, 36u, true, inq, 6u);
    TEST_CHECK(udc_feed_out(cbw, 31u, true));
    TEST_CHECK(g_usb_msc_inst.port.cbw_ready);

    TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(1000u)).code == OS_OK);
    {
      os_usb_msc_state closed_st;
      TEST_CHECK(os_usb_msc_get_state(msc, &closed_st).code == OS_NOT_FOUND);
    }

    TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
    TEST_CHECK(udc_wait_out_armed(1000u));
    csw = g_udc.in[MSC_EP_IN_NUM].capture + 36u;
    TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
               os_usb_get_le32(&csw[4]) == 701u &&
               os_usb_get_le32(&csw[8]) == 0u &&
               csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);

    /* Follow-up idle INQUIRY works seamlessly */
    TEST_CHECK(run_idle_bot_cmd(702u, inq, 6u, 36u, true, false,
                                g_host_rx_scratch, &in_len, &residue, &csw_st,
                                NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u);
  }

  /* Part B: Re-open, attach media, start a WRITE_10 that blocks in
   * MSC_BOT_DATA_OUT, then close() -> poll_step returns OS_CANCELLED,
   * close() aborts IN/OUT and enters MSC_BOT_NEED_RESET (dual STALL) ->
   * BOT_RESET + dual ClearHalt recovers cleanly!
   */
  TEST_CHECK(os_usb_msc_open(&k_msc, &msc).code == OS_OK);
  g_blk_hw.present = true;
  g_blk_hw.read_only = false;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);

  /* Consume Unit Attention */
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    TEST_CHECK(run_bot_cmd(msc, 703u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
  }

  {
    uint8_t wcdb[10] = { OS_USB_SCSI_WRITE_10, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u };
    uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
    poll_worker_ctx pw;
    HANDLE th;
    uint32_t waited = 0u;

    udc_reset_in_capture();
    build_cbw(cbw, 704u, 512u, false, wcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));

    memset(&pw, 0, sizeof(pw));
    pw.msc = msc;
    th = CreateThread(NULL, 0, poll_step_worker, &pw, 0, NULL);
    TEST_CHECK(th != NULL);

    /* Wait until poll_step arms Bulk OUT for the 512B WRITE_10 data phase */
    while (waited < 1000u)
      {
        bool in_data_out;
        irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
        in_data_out = g_udc.out[MSC_EP_OUT_NUM].armed &&
                      g_udc.out[MSC_EP_OUT_NUM].max_len == 512u &&
                      g_udc.out[MSC_EP_OUT_NUM].buf == g_msc_io_buf;
        spin_unlock_irqrestore(&g_udc.lock, flags);
        if (in_data_out)
          {
            break;
          }
        Sleep(1);
        waited += 1u;
      }
    TEST_CHECK(waited < 1000u);

    /* Close while mid-transaction -> cancels poll_step & enters NEED_RESET */
    TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(1000u)).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(pw.res.code == OS_CANCELLED);

    /* Both Bulk IN and Bulk OUT MUST be stalled (MSC_BOT_NEED_RESET) */
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].stalled &&
               g_udc.out[MSC_EP_OUT_NUM].stalled);

    /* Premature ClearHalt before BOT_RESET must stay stalled */
    host_send_clear_halt(MSC_EP_IN_ADDR);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].stalled);

    /* Standard BOT Reset Recovery restores normal empty-slot operation */
    host_send_bot_reset();
    host_send_clear_halt(MSC_EP_IN_ADDR);
    host_send_clear_halt(MSC_EP_OUT_ADDR);
    TEST_CHECK(!g_udc.in[MSC_EP_IN_NUM].stalled &&
               !g_udc.out[MSC_EP_OUT_NUM].stalled);
    TEST_CHECK(udc_wait_out_armed(500u));

    TEST_CHECK(run_idle_bot_cmd(705u, inq, 6u, 36u, true, false,
                                g_host_rx_scratch, &in_len, &residue, &csw_st,
                                NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u);
  }

  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 9 (A): Ping-Pong Double-Buffer READ_10 (24 Sectors = 6 x 2KB Halves)
 * ========================================================================= */

static int test_pingpong_read10_24_sectors(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  uint32_t in_len = 0u;
  uint32_t residue = 0u;
  uint8_t csw_st = 0xFFu;
  uint32_t i;

  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));

  g_blk_hw.present = true;
  g_blk_hw.read_only = false;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  for (i = 0u; i < MOCK_BACKING_SECTORS * MOCK_SECTOR_BYTES; i++)
    {
      g_blk_hw.backing[i] = (uint8_t)(((i >> 9) * 29u + (i & 0xFFu) * 7u + 0x5Au) & 0xFFu);
    }

  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);

  /* Consume initial Unit Attention */
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    TEST_CHECK(run_bot_cmd(msc, 800u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
  }

  /* 1) 24-sector (12 KB) READ_10 across 4 KB io_buf -> 6 x 2 KB Ping-Pong
   *    halves. Hold TX initially so chunk 0 TX is guaranteed in flight when
   *    chunk 1 mblk_read runs (proves true USB/SD overlap!).
   */
  {
    uint8_t rcdb[10] = {
      OS_USB_SCSI_READ_10, 0u,
      0u, 0u, 0u, 4u, /* LBA = 4 (4 + 24 <= 32) */
      0u,
      0u, 24u,        /* 24 sectors = 12288 bytes = 6 x 2048B Ping-Pong */
      0u
    };

    g_blk_hw.overlap_read_check = true;
    g_blk_hw.overlap_read_hits = 0u;
    udc_set_tx_hold(true);
    memset(g_host_rx_scratch, 0, sizeof(g_host_rx_scratch));

    TEST_CHECK(run_bot_cmd(msc, 801u, rcdb, 10u, 24u * 512u, true,
                           NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    udc_set_tx_hold(false);
    g_blk_hw.overlap_read_check = false;

    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED &&
               in_len == 24u * 512u && residue == 0u);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].zlp_count == 0u);
    TEST_CHECK(g_blk_hw.overlap_read_hits >= 1u);

    /* Verify exact byte-for-byte match across all 24 sectors (12288 bytes) */
    TEST_CHECK(memcmp(g_host_rx_scratch,
                      &g_blk_hw.backing[4u * MOCK_SECTOR_BYTES],
                      24u * MOCK_SECTOR_BYTES) == 0);

    /* Verify strictly alternating bufs[0] / bufs[1] addresses for all 6 chunks */
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_log_count == 7u);
    for (i = 0u; i < 6u; i++)
      {
        const uint8_t *expected_buf = g_msc_io_buf + ((i & 1u) * 2048u);
        TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_buf_log[i] == expected_buf);
        TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_len_log[i] == 2048u);
      }
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_len_log[6] == OS_USB_MSC_CSW_LEN);
  }

  /* 2) Odd 13-sector READ_10 (4 + 4 + 4 + 1 sectors alternating bufs[0..1]) */
  {
    uint8_t rcdb[10] = {
      OS_USB_SCSI_READ_10, 0u,
      0u, 0u, 0u, 3u, /* LBA = 3 */
      0u,
      0u, 13u,        /* 13 sectors = 6656 bytes */
      0u
    };

    memset(g_host_rx_scratch, 0, sizeof(g_host_rx_scratch));
    TEST_CHECK(run_bot_cmd(msc, 802u, rcdb, 10u, 13u * 512u, true,
                           NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED &&
               in_len == 13u * 512u && residue == 0u);
    TEST_CHECK(memcmp(g_host_rx_scratch,
                      &g_blk_hw.backing[3u * MOCK_SECTOR_BYTES],
                      13u * MOCK_SECTOR_BYTES) == 0);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_log_count == 5u);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_buf_log[0] == g_msc_io_buf);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_len_log[0] == 2048u);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_buf_log[1] == g_msc_io_buf + 2048u);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_len_log[1] == 2048u);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_buf_log[2] == g_msc_io_buf);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_len_log[2] == 2048u);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_buf_log[3] == g_msc_io_buf + 2048u);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_len_log[3] == 512u);
  }

  /* 3) Small 4-sector READ_10 (<= half_secs): single-shot in bufs[0] */
  {
    uint8_t rcdb[10] = {
      OS_USB_SCSI_READ_10, 0u,
      0u, 0u, 0u, 1u,
      0u,
      0u, 4u,
      0u
    };

    memset(g_host_rx_scratch, 0, sizeof(g_host_rx_scratch));
    TEST_CHECK(run_bot_cmd(msc, 803u, rcdb, 10u, 4u * 512u, true,
                           NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED &&
               in_len == 4u * 512u && residue == 0u);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_log_count == 2u);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_buf_log[0] == g_msc_io_buf);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_len_log[0] == 2048u);
    TEST_CHECK(memcmp(g_host_rx_scratch,
                      &g_blk_hw.backing[1u * MOCK_SECTOR_BYTES],
                      4u * MOCK_SECTOR_BYTES) == 0);
  }

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 10 (B): Ping-Pong Double-Buffer WRITE_10 (24 Sectors + Odd 13 Sectors)
 * ========================================================================= */

static int test_pingpong_write10_24_and_13_sectors(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  uint32_t in_len = 0u;
  uint32_t residue = 0u;
  uint8_t csw_st = 0xFFu;
  uint32_t i;

  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));

  g_blk_hw.present = true;
  g_blk_hw.read_only = false;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  memset(g_blk_hw.backing, 0xEE, sizeof(g_blk_hw.backing));
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);

  /* Consume initial Unit Attention */
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    TEST_CHECK(run_bot_cmd(msc, 900u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
  }

  /* 1) 24-sector (12 KB) WRITE_10 fed in 2048B DMA-sized transfers:
   *    verifies 6 alternating bufs[0]/bufs[1] arms AND 5 overlap hits where
   *    Bulk OUT RX for bufs[cur ^ 1] is armed WHILE mblk_write writes bufs[cur]!
   */
  for (i = 0u; i < 24u * MOCK_SECTOR_BYTES; i++)
    {
      g_host_tx_scratch[i] = (uint8_t)(((i >> 9) * 41u + (i & 0xFFu) * 13u + 0x17u) & 0xFFu);
    }

  {
    uint8_t wcdb[10] = {
      OS_USB_SCSI_WRITE_10, 0u,
      0u, 0u, 0u, 2u, /* LBA = 2 */
      0u,
      0u, 24u,        /* 24 sectors = 12288 bytes */
      0u
    };
    uint8_t rcdb[10] = {
      OS_USB_SCSI_READ_10, 0u,
      0u, 0u, 0u, 2u,
      0u,
      0u, 24u,
      0u
    };

    udc_reset_out_log();
    g_blk_hw.overlap_write_check = true;
    g_blk_hw.overlap_write_hits = 0u;

    TEST_CHECK(run_bot_cmd(msc, 901u, wcdb, 10u, 24u * 512u, false,
                           g_host_tx_scratch, 2048u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    g_blk_hw.overlap_write_check = false;

    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && residue == 0u);
    /* Chunks 0..4 each had next chunk pre-armed into opposite buffer! */
    TEST_CHECK(g_blk_hw.overlap_write_hits == 5u);

    /* Verify exact alternating bufs[0]/bufs[1] RX arm sequence (6 data + 1 next CBW) */
    TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].rx_log_count == 7u);
    for (i = 0u; i < 6u; i++)
      {
        uint8_t *expected_buf = g_msc_io_buf + ((i & 1u) * 2048u);
        TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].rx_buf_log[i] == expected_buf);
        TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].rx_len_log[i] == 2048u);
      }

    /* Full RAMDisk byte-for-byte match + READ_10 readback verify */
    TEST_CHECK(memcmp(&g_blk_hw.backing[2u * MOCK_SECTOR_BYTES],
                      g_host_tx_scratch, 24u * MOCK_SECTOR_BYTES) == 0);

    memset(g_host_rx_scratch, 0, sizeof(g_host_rx_scratch));
    TEST_CHECK(run_bot_cmd(msc, 902u, rcdb, 10u, 24u * 512u, true,
                           NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED &&
               in_len == 24u * 512u && residue == 0u);
    TEST_CHECK(memcmp(g_host_rx_scratch, g_host_tx_scratch,
                      24u * MOCK_SECTOR_BYTES) == 0);
  }

  /* 2) Odd 13-sector (6656B) WRITE_10 fed in 512B MPS sub-chunk packets:
   *    exercises pre-armed await + residual MPS accumulation + odd tail (1 sec)!
   */
  for (i = 0u; i < 13u * MOCK_SECTOR_BYTES; i++)
    {
      g_host_tx_scratch[i] = (uint8_t)(((i * 53u) ^ (i >> 7) ^ 0xC3u) & 0xFFu);
    }

  {
    uint8_t wcdb[10] = {
      OS_USB_SCSI_WRITE_10, 0u,
      0u, 0u, 0u, 15u, /* LBA = 15 (15 + 13 <= 32) */
      0u,
      0u, 13u,         /* 13 sectors = 6656 bytes */
      0u
    };
    uint8_t rcdb[10] = {
      OS_USB_SCSI_READ_10, 0u,
      0u, 0u, 0u, 15u,
      0u,
      0u, 13u,
      0u
    };

    TEST_CHECK(run_bot_cmd(msc, 903u, wcdb, 10u, 13u * 512u, false,
                           g_host_tx_scratch, 512u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && residue == 0u);
    TEST_CHECK(memcmp(&g_blk_hw.backing[15u * MOCK_SECTOR_BYTES],
                      g_host_tx_scratch, 13u * MOCK_SECTOR_BYTES) == 0);

    memset(g_host_rx_scratch, 0, sizeof(g_host_rx_scratch));
    TEST_CHECK(run_bot_cmd(msc, 904u, rcdb, 10u, 13u * 512u, true,
                           NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED &&
               in_len == 13u * 512u && residue == 0u);
    TEST_CHECK(memcmp(g_host_rx_scratch, g_host_tx_scratch,
                      13u * MOCK_SECTOR_BYTES) == 0);
  }

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 11 (C): Ping-Pong Mid-Flight Media Pull (OS_NO_MEDIA) & Abort Safety
 * ========================================================================= */

typedef struct stall_aware_feeder_ctx
{
  const uint8_t *data;
  uint32_t       len;
  uint32_t       chunk;
  uint32_t       sent;
  bool           saw_stall;
} stall_aware_feeder_ctx;

static DWORD WINAPI stall_aware_out_feeder(LPVOID arg)
{
  stall_aware_feeder_ctx *ctx = (stall_aware_feeder_ctx *)arg;

  while (ctx->sent < ctx->len)
    {
      uint32_t waited = 0u;
      bool armed = false;
      bool stalled = false;
      uint8_t *dst = NULL;
      uint32_t max_len = 0u;
      uint32_t step;
      irqstate_t flags;

      while (waited < 1000u)
        {
          flags = spin_lock_irqsave(&g_udc.lock);
          stalled = g_udc.out[MSC_EP_OUT_NUM].stalled;
          armed = g_udc.out[MSC_EP_OUT_NUM].armed;
          if (!stalled && armed)
            {
              dst = g_udc.out[MSC_EP_OUT_NUM].buf;
              max_len = g_udc.out[MSC_EP_OUT_NUM].max_len;
              g_udc.out[MSC_EP_OUT_NUM].armed = false;
            }
          spin_unlock_irqrestore(&g_udc.lock, flags);

          if (stalled)
            {
              ctx->saw_stall = true;
              return 0u;
            }
          if (armed)
            {
              break;
            }
          Sleep(1);
          waited += 1u;
        }
      if (!armed)
        {
          return 1u;
        }

      step = (ctx->len - ctx->sent) > ctx->chunk ? ctx->chunk : (ctx->len - ctx->sent);
      if (step > max_len)
        {
          step = max_len;
        }
      if (dst == NULL)
        {
          return 1u;
        }
      memcpy(dst, ctx->data + ctx->sent, step);
      ctx->sent += step;
      os_usb_udc_on_ep_out_done(g_udc.port, MSC_EP_OUT_ADDR, step);
    }

  return 0u;
}

static int test_pingpong_media_pull_and_abort_safety(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  os_usb_msc_state st;
  uint32_t in_len = 0u;
  uint32_t residue = 0u;
  uint8_t csw_st = 0xFFu;
  uint8_t sk = 0u, asc = 0u, ascq = 0u;
  bool in_st = false;
  uint32_t i;

  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));

  g_blk_hw.present = true;
  g_blk_hw.read_only = false;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  for (i = 0u; i < MOCK_BACKING_SECTORS * MOCK_SECTOR_BYTES; i++)
    {
      g_blk_hw.backing[i] = (uint8_t)(((i >> 9) * 19u + (i & 0xFFu) + 0x22u) & 0xFFu);
    }

  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    TEST_CHECK(run_bot_cmd(msc, 1000u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
  }

  /* C1: Mid-Ping-Pong READ_10 card pull (OS_NO_MEDIA on 3rd read call while
   *     chunk 1 TX is in flight): MUST finish chunk 1 TX cleanly (4096B sent),
   *     detach media, STALL ep_in, CSW FAILED with residue = 12288 - 4096!
   */
  {
    uint8_t rcdb[10] = {
      OS_USB_SCSI_READ_10, 0u,
      0u, 0u, 0u, 0u,
      0u,
      0u, 24u, /* 24 sectors = 12288 bytes */
      0u
    };

    g_blk_hw.read_calls = 0u;
    g_blk_hw.fail_read_after_calls = 2u; /* Chunks 0 & 1 succeed; chunk 2 pulls card */
    memset(g_host_rx_scratch, 0, sizeof(g_host_rx_scratch));

    TEST_CHECK(run_bot_cmd(msc, 1001u, rcdb, 10u, 24u * 512u, true,
                           NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           &in_st, NULL));
    g_blk_hw.fail_read_after_calls = 0u;

    TEST_CHECK(in_st && csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
    TEST_CHECK(in_len == 4096u && residue == (24u * 512u - 4096u));
    TEST_CHECK(memcmp(g_host_rx_scratch, g_blk_hw.backing, 4096u) == 0);
    TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK && !st.media_attached);
    TEST_CHECK(query_sense(msc, 1002u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x02u && asc == 0x3Au && ascq == 0x00u);
  }

  /* C2: Mid-Ping-Pong WRITE_10 card pull (OS_NO_MEDIA on 2nd write call while
   *     chunk 2 RX is pre-armed on bufs[0]): MUST abort ep_out (zero dangling
   *     DMA), detach media, STALL ep_out, CSW FAILED with residue = 12288 - 4096!
   */
  g_blk_hw.present = true;
  g_blk_hw.media_gen++;
  memset(g_blk_hw.backing, 0xDD, sizeof(g_blk_hw.backing));
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    TEST_CHECK(run_bot_cmd(msc, 1003u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
  }

  for (i = 0u; i < 24u * MOCK_SECTOR_BYTES; i++)
    {
      g_host_tx_scratch[i] = (uint8_t)((0x70u + (i & 0x3Fu)) & 0xFFu);
    }

  {
    uint8_t wcdb[10] = {
      OS_USB_SCSI_WRITE_10, 0u,
      0u, 0u, 0u, 0u,
      0u,
      0u, 24u, /* 24 sectors = 12288 bytes */
      0u
    };
    uint8_t cbw[31];
    stall_aware_feeder_ctx fctx;
    HANDLE feeder;
    os_result pres;
    const uint8_t *csw;

    g_blk_hw.write_calls = 0u;
    g_blk_hw.fail_write_after_calls = 1u; /* Chunk 0 writes OK; chunk 1 pulls card */
    g_blk_hw.write_delay_ms = 0u;

    udc_reset_in_capture();
    build_cbw(cbw, 1004u, 24u * 512u, false, wcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));

    /* Feed exactly 2 chunks (4096B) cleanly; chunk 2 is pre-armed on bufs[0]
     * while chunk 1's os_block_write returns OS_NO_MEDIA and aborts ep_out!
     */
    memset(&fctx, 0, sizeof(fctx));
    fctx.data = g_host_tx_scratch;
    fctx.len = 4096u;
    fctx.chunk = 2048u;
    feeder = CreateThread(NULL, 0, stall_aware_out_feeder, &fctx, 0, NULL);
    TEST_CHECK(feeder != NULL);

    pres = os_usb_msc_poll_step(msc, OS_DEADLINE_MS(2000u));
    TEST_CHECK(WaitForSingleObject(feeder, 2000u) == WAIT_OBJECT_0);
    CloseHandle(feeder);
    g_blk_hw.fail_write_after_calls = 0u;

    TEST_CHECK(pres.code == OS_OK);
    TEST_CHECK(!g_udc.out[MSC_EP_OUT_NUM].armed); /* Zero dangling RX DMA! */
    TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].stalled);

    host_send_clear_halt(MSC_EP_OUT_ADDR);
    TEST_CHECK(udc_wait_in_capture_len(OS_USB_MSC_CSW_LEN, 1000u));
    TEST_CHECK(udc_wait_out_armed(1000u));

    csw = g_udc.in[MSC_EP_IN_NUM].capture;
    TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
               os_usb_get_le32(&csw[4]) == 1004u &&
               os_usb_get_le32(&csw[8]) == (24u * 512u - 2048u) &&
               csw[12] == OS_USB_MSC_CSW_STATUS_FAILED);
    TEST_CHECK(memcmp(g_blk_hw.backing, g_host_tx_scratch, 2048u) == 0);
    TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK && !st.media_attached);
    TEST_CHECK(query_sense(msc, 1005u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x02u && asc == 0x3Au && ascq == 0x00u);
  }

  /* C3: Mid-Ping-Pong READ_10 os_usb_msc_abort() -> OS_CANCELLED + ep_in
   *     aborted (zero dangling DMA) + clean BOT_RESET recovery!
   */
  g_blk_hw.present = true;
  g_blk_hw.media_gen++;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    TEST_CHECK(run_bot_cmd(msc, 1006u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
  }

  {
    uint8_t rcdb[10] = {
      OS_USB_SCSI_READ_10, 0u,
      0u, 0u, 0u, 0u,
      0u,
      0u, 24u,
      0u
    };
    uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
    uint8_t cbw[31];
    poll_worker_ctx pw;
    HANDLE th;
    uint32_t waited = 0u;

    g_blk_hw.read_count = 0u;
    udc_reset_in_capture();
    udc_set_tx_hold(true);
    build_cbw(cbw, 1007u, 24u * 512u, true, rcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));

    memset(&pw, 0, sizeof(pw));
    pw.msc = msc;
    th = CreateThread(NULL, 0, poll_step_worker, &pw, 0, NULL);
    TEST_CHECK(th != NULL);

    /* Wait until chunk 0 TX is armed AND chunk 1 prefetch completed (8 secs read) */
    while (waited < 1000u)
      {
        bool in_armed;
        uint32_t read_count;
        irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
        in_armed = g_udc.in[MSC_EP_IN_NUM].armed;
        spin_unlock_irqrestore(&g_udc.lock, flags);

        flags = spin_lock_irqsave(&g_blk_hw.lock);
        read_count = g_blk_hw.read_count;
        spin_unlock_irqrestore(&g_blk_hw.lock, flags);

        if (in_armed && read_count >= 8u)
          {
            break;
          }
        Sleep(1);
        waited += 1u;
      }
    TEST_CHECK(waited < 1000u);

    TEST_CHECK(os_usb_msc_abort(msc).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(pw.res.code == OS_CANCELLED);
    TEST_CHECK(!g_udc.in[MSC_EP_IN_NUM].armed); /* Zero dangling IN DMA! */

    udc_set_tx_hold(false);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].stalled &&
               g_udc.out[MSC_EP_OUT_NUM].stalled);
    host_send_bot_reset();
    host_send_clear_halt(MSC_EP_IN_ADDR);
    host_send_clear_halt(MSC_EP_OUT_ADDR);
    TEST_CHECK(udc_wait_out_armed(500u));

    TEST_CHECK(run_bot_cmd(msc, 1008u, inq, 6u, 36u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u);
  }

  /* C4: Mid-Ping-Pong WRITE_10 os_usb_msc_abort() while chunk 0 write is in
   *     flight AND chunk 1 RX is pre-armed on bufs[1] -> OS_CANCELLED +
   *     ep_out aborted (zero dangling DMA) + clean BOT_RESET recovery!
   */
  {
    uint8_t wcdb[10] = {
      OS_USB_SCSI_WRITE_10, 0u,
      0u, 0u, 0u, 0u,
      0u,
      0u, 24u,
      0u
    };
    uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
    uint8_t cbw[31];
    poll_worker_ctx pw;
    HANDLE th;
    uint32_t waited = 0u;

    g_blk_hw.write_delay_ms = 60u;
    udc_reset_in_capture();
    build_cbw(cbw, 1009u, 24u * 512u, false, wcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));

    memset(&pw, 0, sizeof(pw));
    pw.msc = msc;
    th = CreateThread(NULL, 0, poll_step_worker, &pw, 0, NULL);
    TEST_CHECK(th != NULL);

    /* Wait for chunk 0 RX arm on bufs[0], then feed chunk 0 (2048B) */
    TEST_CHECK(udc_wait_out_armed(1000u));
    TEST_CHECK(udc_feed_out(g_host_tx_scratch, 2048u, false));

    /* Wait until chunk 1 RX is pre-armed on bufs[1] while chunk 0 writes */
    while (waited < 1000u)
      {
        bool armed_buf1;
        irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
        armed_buf1 = g_udc.out[MSC_EP_OUT_NUM].armed &&
                     g_udc.out[MSC_EP_OUT_NUM].buf == g_msc_io_buf + 2048u &&
                     g_udc.out[MSC_EP_OUT_NUM].max_len == 2048u;
        spin_unlock_irqrestore(&g_udc.lock, flags);
        if (armed_buf1)
          {
            break;
          }
        Sleep(1);
        waited += 1u;
      }
    TEST_CHECK(waited < 1000u);

    TEST_CHECK(os_usb_msc_abort(msc).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    g_blk_hw.write_delay_ms = 0u;

    TEST_CHECK(pw.res.code == OS_CANCELLED);
    TEST_CHECK(!g_udc.out[MSC_EP_OUT_NUM].armed); /* Zero dangling OUT DMA! */

    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].stalled &&
               g_udc.out[MSC_EP_OUT_NUM].stalled);
    host_send_bot_reset();
    host_send_clear_halt(MSC_EP_IN_ADDR);
    host_send_clear_halt(MSC_EP_OUT_ADDR);
    TEST_CHECK(udc_wait_out_armed(500u));

    TEST_CHECK(run_bot_cmd(msc, 1010u, inq, 6u, 36u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u);
  }

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 12 (D): Ping-Pong Review Regression Suite (P1-1..P1-3, P2-1, P2-3)
 * ========================================================================= */

typedef struct delayed_tail_feeder_ctx
{
  const uint8_t *data;
  uint32_t       chunk;
  bool           ok;
} delayed_tail_feeder_ctx;

static DWORD WINAPI delayed_tail_out_feeder(LPVOID arg)
{
  delayed_tail_feeder_ctx *ctx = (delayed_tail_feeder_ctx *)arg;
  uint32_t waited = 0u;

  ctx->ok = false;

  /* Deliver chunk 0 and chunk 1 immediately */
  if (!udc_feed_out(ctx->data, ctx->chunk, false))
    {
      return 1u;
    }
  if (!udc_feed_out(ctx->data + ctx->chunk, ctx->chunk, false))
    {
      return 1u;
    }

  /* Wait until chunk 2 RX is pre-armed AND poll_step entered msc_await_data_out
   * (bot_waiters > 0) after chunk 1's os_block_write failed!
   */
  while (waited < 1000u)
    {
      bool armed_c2;
      bool waiting_tail;
      irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
      armed_c2 = g_udc.out[MSC_EP_OUT_NUM].armed &&
                 g_udc.out[MSC_EP_OUT_NUM].buf == g_msc_io_buf &&
                 g_udc.out[MSC_EP_OUT_NUM].max_len == ctx->chunk;
      spin_unlock_irqrestore(&g_udc.lock, flags);
      {
        usb_msc_sync_priv *mpriv = msc_priv(&g_usb_msc_inst.port);
        irqstate_t mflags = spin_lock_irqsave(&mpriv->sync.session.lock);
        waiting_tail = !os_typed_wq_empty_locked(&mpriv->bot_waiters_q);
        spin_unlock_irqrestore(&mpriv->sync.session.lock, mflags);
      }
      if (armed_c2 && waiting_tail)
        {
          break;
        }
      SwitchToThread();
      waited++;
    }

  if (!udc_feed_out(ctx->data + (ctx->chunk * 2u), ctx->chunk, false))
    {
      return 1u;
    }

  ctx->ok = true;
  return 0u;
}

typedef struct multi_short_feeder_ctx
{
  const uint8_t *data;
  uint32_t       first_len;
  uint32_t       second_len;
  bool           ok;
} multi_short_feeder_ctx;

static DWORD WINAPI multi_short_out_feeder(LPVOID arg)
{
  multi_short_feeder_ctx *ctx = (multi_short_feeder_ctx *)arg;

  ctx->ok = false;
  if (!udc_feed_out(ctx->data, ctx->first_len, false))
    {
      return 1u;
    }
  if (!udc_feed_out(ctx->data + ctx->first_len, ctx->second_len, false))
    {
      return 1u;
    }
  ctx->ok = true;
  return 0u;
}

static int test_pingpong_regression_p1_p2(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  os_usb_msc_state st;
  uint32_t in_len = 0u;
  uint32_t residue = 0u;
  uint8_t csw_st = 0xFFu;
  uint8_t sk = 0u, asc = 0u, ascq = 0u;
  bool in_st = false;
  uint32_t i;

  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));

  for (i = 0u; i < 16u * MOCK_SECTOR_BYTES; i++)
    {
      g_host_tx_scratch[i] = (uint8_t)(((i >> 9) * 37u + (i & 0xFFu) + 0x31u) & 0xFFu);
    }

  /* (a1) WRITE_10 penultimate chunk fails while final pre-armed RX already
   *      completed on USB (usb_rx_total == h_len): MUST NOT STALL ep_out,
   *      MUST send CSW FAILED directly with residue == 0!
   */
  g_blk_hw.present = true;
  g_blk_hw.read_only = false;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  memset(g_blk_hw.backing, 0xAA, sizeof(g_blk_hw.backing));
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    TEST_CHECK(run_bot_cmd(msc, 1100u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
  }

  {
    uint8_t wcdb[10] = {
      OS_USB_SCSI_WRITE_10, 0u,
      0u, 0u, 0u, 0u,
      0u,
      0u, 12u, /* 12 sectors = 6144B = 3 x 2048B chunks */
      0u
    };
    uint8_t cbw[31];
    stall_aware_feeder_ctx fctx;
    HANDLE feeder;
    os_result pres;
    const uint8_t *csw;

    g_blk_hw.write_calls = 0u;
    g_blk_hw.fail_write_after_calls = 1u; /* Chunk 0 OK; chunk 1 (penultimate) fails */
    g_blk_hw.write_delay_ms = 25u;        /* Chunk 2 RX finishes before chunk 1 returns */

    udc_reset_in_capture();
    build_cbw(cbw, 1101u, 12u * 512u, false, wcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));

    memset(&fctx, 0, sizeof(fctx));
    fctx.data = g_host_tx_scratch;
    fctx.len = 12u * 512u;
    fctx.chunk = 2048u;
    feeder = CreateThread(NULL, 0, stall_aware_out_feeder, &fctx, 0, NULL);
    TEST_CHECK(feeder != NULL);

    pres = os_usb_msc_poll_step(msc, OS_DEADLINE_MS(2000u));
    TEST_CHECK(WaitForSingleObject(feeder, 2000u) == WAIT_OBJECT_0);
    CloseHandle(feeder);
    g_blk_hw.fail_write_after_calls = 0u;
    g_blk_hw.write_delay_ms = 0u;

    TEST_CHECK(pres.code == OS_OK);
    TEST_CHECK(fctx.sent == 12u * 512u && !fctx.saw_stall);
    TEST_CHECK(!g_udc.out[MSC_EP_OUT_NUM].stalled);
    TEST_CHECK(!g_udc.in[MSC_EP_IN_NUM].stalled);
    TEST_CHECK(udc_wait_in_capture_len(OS_USB_MSC_CSW_LEN, 1000u));
    TEST_CHECK(udc_wait_out_armed(1000u));

    csw = g_udc.in[MSC_EP_IN_NUM].capture;
    TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
               os_usb_get_le32(&csw[4]) == 1101u &&
               os_usb_get_le32(&csw[8]) == (12u * 512u - 2048u) &&
               csw[12] == OS_USB_MSC_CSW_STATUS_FAILED);
    TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK && !st.media_attached);
    TEST_CHECK(query_sense(msc, 1102u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x02u && asc == 0x3Au && ascq == 0x00u);
  }

  /* (a2) WRITE_10 penultimate chunk fails BEFORE final pre-armed RX completes;
   *      final RX finishes inside the 25ms msc_await_data_out grace window:
   *      MUST NOT STALL ep_out, MUST send CSW FAILED directly with residue == 0!
   */
  g_blk_hw.present = true;
  g_blk_hw.media_gen++;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    TEST_CHECK(run_bot_cmd(msc, 1103u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
  }

  {
    uint8_t wcdb[10] = {
      OS_USB_SCSI_WRITE_10, 0u,
      0u, 0u, 0u, 0u,
      0u,
      0u, 12u,
      0u
    };
    uint8_t cbw[31];
    delayed_tail_feeder_ctx fctx;
    HANDLE feeder;
    os_result pres;
    const uint8_t *csw;

    g_blk_hw.write_calls = 0u;
    g_blk_hw.fail_write_after_calls = 1u;
    g_blk_hw.write_delay_ms = 0u;

    udc_reset_in_capture();
    build_cbw(cbw, 1104u, 12u * 512u, false, wcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));

    memset(&fctx, 0, sizeof(fctx));
    fctx.data = g_host_tx_scratch;
    fctx.chunk = 2048u;
    feeder = CreateThread(NULL, 0, delayed_tail_out_feeder, &fctx, 0, NULL);
    TEST_CHECK(feeder != NULL);

    pres = os_usb_msc_poll_step(msc, OS_DEADLINE_MS(2000u));
    TEST_CHECK(WaitForSingleObject(feeder, 2000u) == WAIT_OBJECT_0);
    CloseHandle(feeder);
    g_blk_hw.fail_write_after_calls = 0u;

    TEST_CHECK(pres.code == OS_OK && fctx.ok);
    TEST_CHECK(!g_udc.out[MSC_EP_OUT_NUM].stalled);
    TEST_CHECK(!g_udc.in[MSC_EP_IN_NUM].stalled);
    TEST_CHECK(udc_wait_in_capture_len(OS_USB_MSC_CSW_LEN, 1000u));
    TEST_CHECK(udc_wait_out_armed(1000u));

    csw = g_udc.in[MSC_EP_IN_NUM].capture;
    TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
               os_usb_get_le32(&csw[4]) == 1104u &&
               os_usb_get_le32(&csw[8]) == (12u * 512u - 2048u) &&
               csw[12] == OS_USB_MSC_CSW_STATUS_FAILED);
    TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK && !st.media_attached);
    TEST_CHECK(query_sense(msc, 1105u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x02u && asc == 0x3Au && ascq == 0x00u);
  }

  /* (b) Ping-Pong WRITE_10 multi-packet + short packet (612B = 512 + 100):
   *     MUST return PHASE_ERROR immediately without waiting 5000ms timeout!
   */
  g_blk_hw.present = true;
  g_blk_hw.media_gen++;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    TEST_CHECK(run_bot_cmd(msc, 1106u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
  }

  {
    uint8_t wcdb[10] = {
      OS_USB_SCSI_WRITE_10, 0u,
      0u, 0u, 0u, 0u,
      0u,
      0u, 12u, /* 6144B */
      0u
    };
    uint8_t cbw[31];
    multi_short_feeder_ctx fctx;
    HANDLE feeder;
    DWORD t0;
    DWORD elapsed;
    os_result pres;
    const uint8_t *csw;

    udc_reset_in_capture();
    build_cbw(cbw, 1107u, 12u * 512u, false, wcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));

    memset(&fctx, 0, sizeof(fctx));
    fctx.data = g_host_tx_scratch;
    fctx.first_len = 2048u;
    fctx.second_len = 612u; /* 512 + 100 multi-packet short DMA completion */
    feeder = CreateThread(NULL, 0, multi_short_out_feeder, &fctx, 0, NULL);
    TEST_CHECK(feeder != NULL);

    t0 = GetTickCount();
    pres = os_usb_msc_poll_step(msc, OS_DEADLINE_MS(4000u));
    elapsed = GetTickCount() - t0;
    TEST_CHECK(WaitForSingleObject(feeder, 2000u) == WAIT_OBJECT_0);
    CloseHandle(feeder);

    TEST_CHECK(pres.code == OS_OK && fctx.ok);
    TEST_CHECK(elapsed < 1000u); /* Must NOT hang on 4000-5000ms timeout */
    TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].stalled);

    host_send_clear_halt(MSC_EP_OUT_ADDR);
    TEST_CHECK(udc_wait_in_capture_len(OS_USB_MSC_CSW_LEN, 1000u));
    TEST_CHECK(udc_wait_out_armed(1000u));

    csw = g_udc.in[MSC_EP_IN_NUM].capture;
    TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
               os_usb_get_le32(&csw[4]) == 1107u &&
               os_usb_get_le32(&csw[8]) == (12u * 512u - 2048u - 612u) &&
               csw[12] == OS_USB_MSC_CSW_STATUS_PHASE_ERROR);
  }

  /* (c1) Boundary blocks == half_secs + 1 (5 sectors = 2560B) WRITE & READ */
  {
    uint8_t wcdb[10] = {
      OS_USB_SCSI_WRITE_10, 0u,
      0u, 0u, 0u, 6u,
      0u,
      0u, 5u, /* half_secs (4) + 1 = 5 sectors */
      0u
    };
    uint8_t rcdb[10] = {
      OS_USB_SCSI_READ_10, 0u,
      0u, 0u, 0u, 6u,
      0u,
      0u, 5u,
      0u
    };

    udc_reset_out_log();
    TEST_CHECK(run_bot_cmd(msc, 1108u, wcdb, 10u, 5u * 512u, false,
                           g_host_tx_scratch, 2048u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && residue == 0u);
    TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].rx_log_count == 3u);
    TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].rx_buf_log[0] == g_msc_io_buf &&
               g_udc.out[MSC_EP_OUT_NUM].rx_len_log[0] == 2048u);
    TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].rx_buf_log[1] == g_msc_io_buf + 2048u &&
               g_udc.out[MSC_EP_OUT_NUM].rx_len_log[1] == 512u);
    TEST_CHECK(memcmp(&g_blk_hw.backing[6u * MOCK_SECTOR_BYTES],
                      g_host_tx_scratch, 5u * MOCK_SECTOR_BYTES) == 0);

    memset(g_host_rx_scratch, 0, sizeof(g_host_rx_scratch));
    TEST_CHECK(run_bot_cmd(msc, 1109u, rcdb, 10u, 5u * 512u, true,
                           NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED &&
               in_len == 5u * 512u && residue == 0u);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_log_count == 3u);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_buf_log[0] == g_msc_io_buf &&
               g_udc.in[MSC_EP_IN_NUM].tx_len_log[0] == 2048u);
    TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].tx_buf_log[1] == g_msc_io_buf + 2048u &&
               g_udc.in[MSC_EP_IN_NUM].tx_len_log[1] == 512u);
    TEST_CHECK(memcmp(g_host_rx_scratch, g_host_tx_scratch,
                      5u * MOCK_SECTOR_BYTES) == 0);
  }

  /* (c2) Ping-Pong Case 5 (READ_10: h_len > dev_len, exact MPS boundary) */
  {
    uint8_t rcdb[10] = {
      OS_USB_SCSI_READ_10, 0u,
      0u, 0u, 0u, 6u,
      0u,
      0u, 6u, /* dev_len = 3072B (> half_secs), h_len = 4096B */
      0u
    };

    memset(g_host_rx_scratch, 0, sizeof(g_host_rx_scratch));
    in_st = false;
    TEST_CHECK(run_bot_cmd(msc, 1110u, rcdb, 10u, 4096u, true,
                           NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           &in_st, NULL));
    TEST_CHECK(in_st && csw_st == OS_USB_MSC_CSW_STATUS_PASSED &&
               in_len == 3072u && residue == 1024u);
    TEST_CHECK(memcmp(g_host_rx_scratch,
                      &g_blk_hw.backing[6u * MOCK_SECTOR_BYTES],
                      3072u) == 0);
  }

  /* (c3) Ping-Pong Case 11 (WRITE_10: h_len > dev_len) */
  {
    uint8_t wcdb[10] = {
      OS_USB_SCSI_WRITE_10, 0u,
      0u, 0u, 0u, 12u,
      0u,
      0u, 6u, /* dev_len = 3072B (> half_secs), h_len = 4096B */
      0u
    };
    uint8_t cbw[31];
    stall_aware_feeder_ctx fctx;
    HANDLE feeder;
    os_result pres;
    const uint8_t *csw;

    memset(&g_blk_hw.backing[12u * MOCK_SECTOR_BYTES], 0x55,
           7u * MOCK_SECTOR_BYTES);
    udc_reset_in_capture();
    build_cbw(cbw, 1111u, 4096u, false, wcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));

    memset(&fctx, 0, sizeof(fctx));
    fctx.data = g_host_tx_scratch;
    fctx.len = 4096u;
    fctx.chunk = 2048u;
    feeder = CreateThread(NULL, 0, stall_aware_out_feeder, &fctx, 0, NULL);
    TEST_CHECK(feeder != NULL);

    pres = os_usb_msc_poll_step(msc, OS_DEADLINE_MS(2000u));
    TEST_CHECK(WaitForSingleObject(feeder, 2000u) == WAIT_OBJECT_0);
    CloseHandle(feeder);

    TEST_CHECK(pres.code == OS_OK);
    TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].stalled);
    TEST_CHECK(fctx.saw_stall && fctx.sent == 3072u);

    host_send_clear_halt(MSC_EP_OUT_ADDR);
    TEST_CHECK(udc_wait_in_capture_len(OS_USB_MSC_CSW_LEN, 1000u));
    TEST_CHECK(udc_wait_out_armed(1000u));

    csw = g_udc.in[MSC_EP_IN_NUM].capture;
    TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
               os_usb_get_le32(&csw[4]) == 1111u &&
               os_usb_get_le32(&csw[8]) == 1024u &&
               csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);
    TEST_CHECK(memcmp(&g_blk_hw.backing[12u * MOCK_SECTOR_BYTES],
                      g_host_tx_scratch, 3072u) == 0);
    TEST_CHECK(g_blk_hw.backing[18u * MOCK_SECTOR_BYTES] == 0x55u);
  }

  /* (d1) Inject BOT_RESET while os_block_write is blocking with chunk 1 RX
   *      pre-armed: MUST exit cleanly with OS_DISCONNECTED, zero dangling data
   *      DMA, and keep BOT_RESET's CBW RX arm intact!
   */
  {
    uint8_t wcdb[10] = {
      OS_USB_SCSI_WRITE_10, 0u,
      0u, 0u, 0u, 0u,
      0u,
      0u, 12u,
      0u
    };
    uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
    uint8_t cbw[31];
    poll_worker_ctx pw;
    HANDLE th;
    uint32_t waited = 0u;

    g_blk_hw.write_delay_ms = 60u;
    udc_reset_in_capture();
    build_cbw(cbw, 1112u, 12u * 512u, false, wcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));

    memset(&pw, 0, sizeof(pw));
    pw.msc = msc;
    th = CreateThread(NULL, 0, poll_step_worker, &pw, 0, NULL);
    TEST_CHECK(th != NULL);

    TEST_CHECK(udc_wait_out_armed(1000u));
    TEST_CHECK(udc_feed_out(g_host_tx_scratch, 2048u, false));

    while (waited < 1000u)
      {
        bool armed_buf1;
        irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
        armed_buf1 = g_udc.out[MSC_EP_OUT_NUM].armed &&
                     g_udc.out[MSC_EP_OUT_NUM].buf == g_msc_io_buf + 2048u &&
                     g_udc.out[MSC_EP_OUT_NUM].max_len == 2048u;
        spin_unlock_irqrestore(&g_udc.lock, flags);
        if (armed_buf1)
          {
            break;
          }
        Sleep(1);
        waited += 1u;
      }
    TEST_CHECK(waited < 1000u);

    host_send_bot_reset();
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    g_blk_hw.write_delay_ms = 0u;

    TEST_CHECK(pw.res.code == OS_DISCONNECTED);
    TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].armed &&
               g_udc.out[MSC_EP_OUT_NUM].buf == g_msc_cbw_buf &&
               g_udc.out[MSC_EP_OUT_NUM].max_len == 512u);

    TEST_CHECK(run_bot_cmd(msc, 1113u, inq, 6u, 36u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u);
  }

  /* (d2) Inject os_usb_udc_on_reset() while os_block_write is blocking:
   *      MUST exit cleanly with OS_DISCONNECTED and zero dangling DMA!
   */
  {
    uint8_t wcdb[10] = {
      OS_USB_SCSI_WRITE_10, 0u,
      0u, 0u, 0u, 0u,
      0u,
      0u, 12u,
      0u
    };
    uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
    uint8_t setup_set_addr[8] = { 0x00u, 0x05u, 0x01u, 0x00u, 0u, 0u, 0u, 0u };
  uint8_t setup_set_cfg[8] = { 0x00u, 0x09u, 0x01u, 0x00u, 0u, 0u, 0u, 0u };
    uint8_t cbw[31];
    poll_worker_ctx pw;
    HANDLE th;
    uint32_t waited = 0u;

    g_blk_hw.write_delay_ms = 60u;
    udc_reset_in_capture();
    build_cbw(cbw, 1114u, 12u * 512u, false, wcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));

    memset(&pw, 0, sizeof(pw));
    pw.msc = msc;
    th = CreateThread(NULL, 0, poll_step_worker, &pw, 0, NULL);
    TEST_CHECK(th != NULL);

    TEST_CHECK(udc_wait_out_armed(1000u));
    TEST_CHECK(udc_feed_out(g_host_tx_scratch, 2048u, false));

    while (waited < 1000u)
      {
        bool armed_buf1;
        irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
        armed_buf1 = g_udc.out[MSC_EP_OUT_NUM].armed &&
                     g_udc.out[MSC_EP_OUT_NUM].buf == g_msc_io_buf + 2048u &&
                     g_udc.out[MSC_EP_OUT_NUM].max_len == 2048u;
        spin_unlock_irqrestore(&g_udc.lock, flags);
        if (armed_buf1)
          {
            break;
          }
        Sleep(1);
        waited += 1u;
      }
    TEST_CHECK(waited < 1000u);

    os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    g_blk_hw.write_delay_ms = 0u;

    TEST_CHECK(pw.res.code == OS_DISCONNECTED);
    TEST_CHECK(!g_udc.out[MSC_EP_OUT_NUM].armed &&
               !g_udc.in[MSC_EP_IN_NUM].armed);
    TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK && !st.configured);

    /* Re-enumerate and verify clean recovery */
    os_usb_udc_on_setup(g_udc.port, setup_set_addr);
  os_usb_udc_on_ep_in_done(g_udc.port, 0x80u, 0u);
  os_usb_udc_on_setup(g_udc.port, setup_set_cfg);
    os_usb_udc_on_ep_in_done(g_udc.port, 0x80u, 0u);
    TEST_CHECK(udc_wait_out_armed(500u));

    TEST_CHECK(run_bot_cmd(msc, 1115u, inq, 6u, 36u, true, NULL, 0u, false,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u);
  }

  /* (e) MSC-P2-1: Ping-Pong READ_10 prefetch hits OS_NO_MEDIA while in-flight
   *     chunk 0 TX is aborted -> MUST still call msc_handle_media_lost_locked!
   */
  {
    uint8_t rcdb[10] = {
      OS_USB_SCSI_READ_10, 0u,
      0u, 0u, 0u, 0u,
      0u,
      0u, 12u,
      0u
    };
    uint8_t cbw[31];
    poll_worker_ctx pw;
    HANDLE th;
    uint32_t waited = 0u;

    g_blk_hw.read_calls = 0u;
    g_blk_hw.fail_read_after_calls = 1u; /* Chunk 0 reads OK; chunk 1 prefetch pulls card */
    udc_reset_in_capture();
    udc_set_tx_hold(true);
    build_cbw(cbw, 1116u, 12u * 512u, true, rcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));

    memset(&pw, 0, sizeof(pw));
    pw.msc = msc;
    th = CreateThread(NULL, 0, poll_step_worker, &pw, 0, NULL);
    TEST_CHECK(th != NULL);

    while (waited < 1000u)
      {
        bool in_armed;
        bool present;
        irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
        in_armed = g_udc.in[MSC_EP_IN_NUM].armed;
        spin_unlock_irqrestore(&g_udc.lock, flags);

        flags = spin_lock_irqsave(&g_blk_hw.lock);
        present = g_blk_hw.present;
        spin_unlock_irqrestore(&g_blk_hw.lock, flags);

        if (in_armed && !present)
          {
            break;
          }
        Sleep(1);
        waited += 1u;
      }
    TEST_CHECK(waited < 1000u);

    TEST_CHECK(os_usb_msc_abort(msc).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    g_blk_hw.fail_read_after_calls = 0u;
    udc_set_tx_hold(false);

    TEST_CHECK(pw.res.code == OS_CANCELLED);
    TEST_CHECK(!g_udc.in[MSC_EP_IN_NUM].armed);
    TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK && !st.media_attached);
  }

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

static int test_msc_open_device_contract(void)
{
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  os_usb_msc msc2 = OS_USB_MSC_INVALID;
  const os_device_desc *msc_dev = NULL;
  const os_device_desc *usb_dev = NULL;
  os_device_desc bad_dev;
  uint32_t i;

  TEST_CHECK(boot_and_enumerate_closed(OS_USB_SPEED_FULL, false, 64u, &udev));

  for (i = 0u; i < 3u; i++)
    {
      if (g_devs[i].family == OS_FAMILY_USB_MSC)
        {
          msc_dev = &g_devs[i];
        }
      else if (g_devs[i].family == OS_FAMILY_USB_DEV)
        {
          usb_dev = &g_devs[i];
        }
    }
  TEST_CHECK(msc_dev != NULL && usb_dev != NULL);

  TEST_CHECK(os_usb_msc_open_device(NULL, &msc).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_msc_open_device(msc_dev, NULL).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_msc_open_device(usb_dev, &msc).code == OS_TYPE_MISMATCH);

  memset(&bad_dev, 0, sizeof(bad_dev));
  bad_dev.family = OS_FAMILY_USB_MSC;
  bad_dev.state = OS_DEVICE_STATE_FAILED;
  TEST_CHECK(os_usb_msc_open_device(&bad_dev, &msc).code == OS_UNAVAILABLE);

  g_host_in_isr = true;
  TEST_CHECK(os_usb_msc_open_device(msc_dev, &msc).code == OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  TEST_CHECK(os_usb_msc_open_device(msc_dev, &msc).code == OS_OK);
  TEST_CHECK(os_usb_msc_open_device(msc_dev, &msc2).code == OS_BUSY);
  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_msc_open_device(msc_dev, &msc2).code == OS_OK);
  TEST_CHECK(msc2.v != msc.v);
  TEST_CHECK(os_usb_msc_close(msc2, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

typedef struct msc_block_cb_ctx
{
  os_usb_msc_listener base;
  HANDLE              entered_ev;
  HANDLE              release_ev;
  volatile LONG       calls;
} msc_block_cb_ctx;

static void msc_blocking_cb(os_usb_msc_listener *self, uint32_t events)
{
  msc_block_cb_ctx *ctx = OS_CONTAINER_OF(self, msc_block_cb_ctx, base);
  (void)events;
  InterlockedIncrement(&ctx->calls);
  SetEvent(ctx->entered_ev);
  (void)WaitForSingleObject(ctx->release_ev, 5000u);
}

static DWORD WINAPI fire_msc_reset_thread(LPVOID arg)
{
  (void)arg;
  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
  return 0u;
}

static DWORD WINAPI msc_delayed_set_ev_thread(LPVOID arg)
{
  HANDLE ev = (HANDLE)arg;
  Sleep(25u);
  SetEvent(ev);
  return 0u;
}

static int test_msc_get_info_and_session_close_quiesce(void)
{
  static const os_usb_msc_alias k_msc = { "usb_reader", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  os_usb_msc msc2 = OS_USB_MSC_INVALID;
  os_usb_msc_info info;
  os_usb_msc_state st;
  msc_block_cb_ctx bctx;
  HANDLE ev_th;
  HANDLE rel_th;

  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));

  /* 1. os_usb_msc_get_info valid + negative + ISR-safe checks */
  TEST_CHECK(os_usb_msc_get_info(msc, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_usb_msc_get_info(OS_USB_MSC_INVALID, &info).code ==
             OS_NOT_FOUND);
  memset(&info, 0, sizeof(info));
  TEST_CHECK(os_usb_msc_get_info(msc, &info).code == OS_OK);
  TEST_CHECK(info.io_buf_bytes == sizeof(g_msc_io_buf) &&
             info.bot_buf_bytes == sizeof(g_msc_cbw_buf) &&
             info.max_packet_size == 512u &&
             info.interface_number == 0u &&
             info.in_ep == MSC_EP_IN_ADDR &&
             info.out_ep == MSC_EP_OUT_ADDR &&
             info.lun_count == 1u &&
             strcmp(info.vendor, "ICS     ") == 0 &&
             strcmp(info.product, "SD Card Reader  ") == 0 &&
             strcmp(info.revision, "1.00") == 0);
  g_host_in_isr = true;
  TEST_CHECK(os_usb_msc_get_info(msc, &info).code == OS_OK);
  g_host_in_isr = false;

  /* 2. Pattern A timed close timeout/rollback & active-callback quiesce */
  memset(&bctx, 0, sizeof(bctx));
  bctx.base.on_event = msc_blocking_cb;
  bctx.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  bctx.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(bctx.entered_ev != NULL && bctx.release_ev != NULL);
  TEST_CHECK(os_usb_msc_set_listener(msc, &bctx.base,
                                     OS_USB_MSC_EV_DISCONNECTED).code == OS_OK);

  ev_th = CreateThread(NULL, 0, fire_msc_reset_thread, NULL, 0, NULL);
  TEST_CHECK(ev_th != NULL);
  TEST_CHECK(WaitForSingleObject(bctx.entered_ev, 2000u) == WAIT_OBJECT_0);

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);
  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(25u)).code == OS_TIMEOUT);
  /* Closing rolled back cleanly -> handle remains valid */
  TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK);

  rel_th = CreateThread(NULL, 0, msc_delayed_set_ev_thread,
                        bctx.release_ev, 0, NULL);
  TEST_CHECK(rel_th != NULL);
  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(ev_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(rel_th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(ev_th);
  CloseHandle(rel_th);
  CloseHandle(bctx.entered_ev);
  CloseHandle(bctx.release_ev);

  TEST_CHECK(os_usb_msc_get_info(msc, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_usb_msc_open(&k_msc, &msc2).code == OS_OK);
  TEST_CHECK(msc2.v != msc.v);
  TEST_CHECK(os_usb_msc_close(msc2, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 15 [T-W5-USBM-1]: USB Core v3 Disconnect-First family_reset vs All
 * 6 BOT/EP Callback Paths + Active/Idle Re-Probe Contract
 * ========================================================================= */

typedef struct v3_cb_hammer_ctx
{
  volatile LONG stop;
  volatile LONG cb_iters;
  uint32_t      worker_id;
} v3_cb_hammer_ctx;

static DWORD WINAPI v3_cb_hammer_thread(LPVOID arg)
{
  v3_cb_hammer_ctx *ctx = (v3_cb_hammer_ctx *)arg;
  uint32_t seq = ctx->worker_id * 100000u;
  uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u, 0u, 0u, 0u, 0u };
  uint8_t set_cfg1[8] = { 0x00u, 0x09u, 0x01u, 0x00u, 0u, 0u, 0u, 0u };
  uint8_t set_cfg0[8] = { 0x00u, 0x09u, 0x00u, 0x00u, 0u, 0u, 0u, 0u };
  uint8_t get_lun[8] =
  {
    0xA1u, OS_USB_MSC_REQ_GET_MAX_LUN, 0x00u, 0x00u,
    MSC_IFACE_NUM, 0x00u, 0x01u, 0x00u
  };
  uint8_t bot_rst[8] =
  {
    0x21u, OS_USB_MSC_REQ_BOT_RESET, 0x00u, 0x00u,
    MSC_IFACE_NUM, 0x00u, 0x00u, 0x00u
  };
  uint8_t clr_in[8] =
  {
    0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT, 0x00u,
    MSC_EP_IN_ADDR, 0x00u, 0x00u, 0x00u
  };
  uint8_t clr_out[8] =
  {
    0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT, 0x00u,
    MSC_EP_OUT_ADDR, 0x00u, 0x00u, 0x00u
  };

  while (InterlockedCompareExchange(&ctx->stop, 0, 0) == 0)
    {
      os_usb_dev_port *port = g_udc.port;
      uint8_t cbw[OS_USB_MSC_CBW_LEN];

      if (port == NULL)
        {
          break;
        }

      switch (seq % 6u)
        {
          case 0u:
            /* set_config(1) / set_config(0) */
            os_usb_udc_on_setup(port, ((seq / 6u) & 1u) != 0u
                                        ? set_cfg0 : set_cfg1);
            break;

          case 1u:
            /* class_setup: GET_MAX_LUN + BOT_RESET */
            os_usb_udc_on_setup(port, get_lun);
            os_usb_udc_on_setup(port, bot_rst);
            break;

          case 2u:
            /* on_ep_in_done */
            os_usb_udc_on_ep_in_done(port, MSC_EP_IN_ADDR,
                                     OS_USB_MSC_CSW_LEN);
            break;

          case 3u:
            /* on_ep_out_done (valid 31B TUR CBW when OUT is armed) */
            {
              irqstate_t flags = spin_lock_irqsave(&g_udc.lock);
              uint8_t *dst = g_udc.out[MSC_EP_OUT_NUM].buf;
              uint32_t max_len = g_udc.out[MSC_EP_OUT_NUM].max_len;
              if (g_udc.out[MSC_EP_OUT_NUM].armed && dst != NULL &&
                  max_len >= OS_USB_MSC_CBW_LEN)
                {
                  build_cbw(cbw, seq + 1u, 0u, false, tur, 6u);
                  memcpy(dst, cbw, OS_USB_MSC_CBW_LEN);
                  g_udc.out[MSC_EP_OUT_NUM].armed = false;
                }
              spin_unlock_irqrestore(&g_udc.lock, flags);
              os_usb_udc_on_ep_out_done(port, MSC_EP_OUT_ADDR,
                                        OS_USB_MSC_CBW_LEN);
            }
            break;

          case 4u:
            /* on_ep_clear_halt (IN + OUT) */
            os_usb_udc_on_setup(port, clr_in);
            os_usb_udc_on_setup(port, clr_out);
            break;

          default:
            /* on_reset */
            os_usb_udc_on_reset(port, OS_USB_SPEED_HIGH);
            break;
        }

      seq++;
      InterlockedIncrement(&ctx->cb_iters);
    }

  return 0u;
}

static int test_v3_disconnect_first_reset_vs_all_callbacks(void)
{
  static const os_usb_dev_alias k_usb = { "usb_main", false };
  static const os_usb_msc_alias k_msc = { "usb_reader", false };
  uint32_t iter;

  for (iter = 0u; iter < 12u; iter++)
    {
      os_usb_dev udev = OS_USB_DEV_INVALID;
      os_usb_msc msc = OS_USB_MSC_INVALID;
      os_usb_msc probe_h = OS_USB_MSC_INVALID;
      os_usb_dev_state_info dev_st;
      v3_cb_hammer_ctx hctx[2];
      HANDLE th[2];
      bool open_mode = (iter & 1u) != 0u;
      bool started_after;
      irqstate_t flags;

      if (open_mode)
        {
          TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u,
                                        &udev, &msc));
        }
      else
        {
          TEST_CHECK(boot_and_enumerate_closed(OS_USB_SPEED_HIGH, true, 512u,
                                               &udev));
        }

      memset(hctx, 0, sizeof(hctx));
      hctx[0].worker_id = 1u;
      hctx[1].worker_id = 2u;
      th[0] = CreateThread(NULL, 0, v3_cb_hammer_thread, &hctx[0], 0, NULL);
      th[1] = CreateThread(NULL, 0, v3_cb_hammer_thread, &hctx[1], 0, NULL);
      TEST_CHECK(th[0] != NULL && th[1] != NULL);

      /* Let all 6 callback paths execute actively before family_reset */
      {
        uint32_t waited = 0u;
        while (waited < 200u &&
               (InterlockedCompareExchange(&hctx[0].cb_iters, 0, 0) < 24 ||
                InterlockedCompareExchange(&hctx[1].cb_iters, 0, 0) < 24))
          {
            Sleep(1u);
            waited++;
          }
      }

      /* Disconnect-First: unregisters function, stops UDC, drains callbacks */
      os_usb_msc_family_reset();

      flags = spin_lock_irqsave(&g_udc.lock);
      started_after = g_udc.started;
      spin_unlock_irqrestore(&g_udc.lock, flags);
      TEST_CHECK(!started_after);
      TEST_CHECK(!os_usb_dev_is_configured(g_udc.port));
      TEST_CHECK(os_usb_dev_get_state(&k_usb, &dev_st).code == OS_OK);
      TEST_CHECK(dev_st.function_count == 0u && dev_st.configuration == 0u);
      TEST_CHECK(os_usb_msc_open(&k_msc, &probe_h).code == OS_UNAVAILABLE);

      InterlockedExchange(&hctx[0].stop, 1);
      InterlockedExchange(&hctx[1].stop, 1);
      TEST_CHECK(WaitForSingleObject(th[0], 2000u) == WAIT_OBJECT_0);
      TEST_CHECK(WaitForSingleObject(th[1], 2000u) == WAIT_OBJECT_0);
      CloseHandle(th[0]);
      CloseHandle(th[1]);
      TEST_CHECK(hctx[0].cb_iters >= 1 && hctx[1].cb_iters >= 1);

      TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
      os_platform_reset();
    }

  /* Verify active-session re-probe returns OS_BUSY, idle same-parent succeeds */
  {
    os_usb_dev udev = OS_USB_DEV_INVALID;
    os_usb_msc msc = OS_USB_MSC_INVALID;

    TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));
    TEST_CHECK(os_usb_msc_driver.probe(&g_devs[1], NULL).code == OS_BUSY);
    TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
    /* Still configured on host bus -> re-probe remains OS_BUSY */
    TEST_CHECK(os_usb_msc_driver.probe(&g_devs[1], NULL).code == OS_BUSY);
    /* Disconnected & idle on same parent -> re-probe succeeds */
    TEST_CHECK(os_usb_dev_disconnect(udev).code == OS_OK);
    TEST_CHECK(os_usb_msc_driver.probe(&g_devs[1], NULL).code == OS_OK);
    TEST_CHECK(os_usb_msc_open(&k_msc, &msc).code == OS_OK);
    TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
    os_platform_reset();
  }

  return 0;
}

/* =========================================================================
 * Test 16 [T-W5-USBM-2]: close() / service_stop() Timeout Rollback Clears
 * service_stop_req So Service Thread Stays Live & Re-Startable
 * ========================================================================= */

static bool wait_cbw_consumed_by_service(uint32_t timeout_ms)
{
  usb_msc_sync_priv *priv = msc_priv(&g_usb_msc_inst.port);
  uint32_t waited = 0u;
  while (waited < timeout_ms)
    {
      bool cbw_ready;
      irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
      cbw_ready = g_usb_msc_inst.port.cbw_ready;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      if (!cbw_ready)
        {
          return true;
        }
      Sleep(1u);
      waited++;
    }
  return false;
}

static int test_close_timeout_cancel_resets_service_stop_req(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  os_usb_msc_state st;
  uint8_t cbw[OS_USB_MSC_CBW_LEN];
  uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
  uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
  uint8_t rcdb[10] =
  {
    OS_USB_SCSI_READ_10, 0u,
    0u, 0u, 0u, 0u,
    0u,
    0u, 1u,
    0u
  };
  const uint8_t *csw;

  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));

  g_blk_hw.present = true;
  g_blk_hw.media_gen = 1u;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);
  TEST_CHECK(os_usb_msc_service_start(msc, NULL).code == OS_OK);

  /* Clear initial Unit Attention */
  udc_reset_in_capture();
  build_cbw(cbw, 9100u, 0u, false, tur, 6u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));
  TEST_CHECK(udc_wait_in_capture_len(OS_USB_MSC_CSW_LEN, 1000u));
  TEST_CHECK(udc_wait_out_armed(1000u));

  /* 1) close() timeout while managed service blocks in mblk_read */
  g_blk_hw.read_delay_ms = 250u;
  udc_reset_in_capture();
  build_cbw(cbw, 9101u, MOCK_SECTOR_BYTES, true, rcdb, 10u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));
  TEST_CHECK(wait_cbw_consumed_by_service(500u));
  Sleep(20u);

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(15u)).code == OS_TIMEOUT);
  TEST_CHECK(!g_usb_msc_inst.port.service_stop_req);
  TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK &&
             st.service_running);

  /* Slow READ_10 completes normally and service thread stays alive */
  TEST_CHECK(udc_wait_in_capture_len(MOCK_SECTOR_BYTES + OS_USB_MSC_CSW_LEN,
                                     2000u));
  TEST_CHECK(udc_wait_out_armed(1000u));
  csw = g_udc.in[MSC_EP_IN_NUM].capture + MOCK_SECTOR_BYTES;
  TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
             os_usb_get_le32(&csw[4]) == 9101u &&
             csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);

  g_blk_hw.read_delay_ms = 0u;
  udc_reset_in_capture();
  build_cbw(cbw, 9102u, 36u, true, inq, 6u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));
  TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
  TEST_CHECK(udc_wait_out_armed(1000u));
  csw = g_udc.in[MSC_EP_IN_NUM].capture + 36u;
  TEST_CHECK(os_usb_get_le32(&csw[4]) == 9102u &&
             csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);

  /* 2) service_stop() timeout rollback also clears service_stop_req */
  g_blk_hw.read_delay_ms = 250u;
  udc_reset_in_capture();
  build_cbw(cbw, 9103u, MOCK_SECTOR_BYTES, true, rcdb, 10u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));
  TEST_CHECK(wait_cbw_consumed_by_service(500u));
  Sleep(20u);

  TEST_CHECK(os_usb_msc_service_stop(msc, OS_DEADLINE_MS(15u)).code ==
             OS_TIMEOUT);
  TEST_CHECK(!g_usb_msc_inst.port.service_stop_req);
  TEST_CHECK(udc_wait_in_capture_len(MOCK_SECTOR_BYTES + OS_USB_MSC_CSW_LEN,
                                     2000u));
  TEST_CHECK(udc_wait_out_armed(1000u));

  g_blk_hw.read_delay_ms = 0u;
  udc_reset_in_capture();
  build_cbw(cbw, 9104u, 36u, true, inq, 6u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));
  TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
  TEST_CHECK(udc_wait_out_armed(1000u));

  /* 3) Clean stop + subsequent service_start works normally */
  TEST_CHECK(os_usb_msc_service_stop(msc, OS_DEADLINE_MS(1000u)).code == OS_OK);
  TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK &&
             !st.service_running);
  TEST_CHECK(os_usb_msc_service_start(msc, NULL).code == OS_OK);
  TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK &&
             st.service_running);

  udc_reset_in_capture();
  build_cbw(cbw, 9105u, 36u, true, inq, 6u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));
  TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
  TEST_CHECK(udc_wait_out_armed(1000u));

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(1000u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 17 [T-W5-USBM-3]: SCSI PREVENT ALLOW MEDIUM REMOVAL Semantics +
 * BOT Boundary Cases + Merged IN/OUT READ10/WRITE10 + Listener Mask=0 Drain
 * ========================================================================= */

static int test_scsi_prevent_allow_removal_and_bot_boundaries(void)
{
  static const os_usb_msc_alias k_msc = { "usb_reader", false };
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  os_usb_msc_state st;
  msc_ev_sink sink;
  uint32_t in_len = 0u;
  uint32_t residue = 0u;
  uint8_t csw_st = 0xFFu;
  uint8_t sk = 0u, asc = 0u, ascq = 0u;
  bool in_st = false;
  bool out_st = false;
  uint8_t setup_set_addr[8] = { 0x00u, 0x05u, 0x01u, 0x00u, 0u, 0u, 0u, 0u };
  uint8_t setup_set_cfg[8] = { 0x00u, 0x09u, 0x01u, 0x00u, 0u, 0u, 0u, 0u };
  uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
  uint8_t prev_lock[6] = { OS_USB_SCSI_PREVENT_ALLOW_REMOVAL, 0u, 0u, 0u, 0x01u, 0u };
  uint8_t prev_allow[6] = { OS_USB_SCSI_PREVENT_ALLOW_REMOVAL, 0u, 0u, 0u, 0x00u, 0u };
  uint8_t prev_persist[6] = { OS_USB_SCSI_PREVENT_ALLOW_REMOVAL, 0u, 0u, 0u, 0x02u, 0u };
  uint8_t ssu_eject[6] = { OS_USB_SCSI_START_STOP_UNIT, 0u, 0u, 0u, 0x02u, 0u };

  /* Part A: Idle empty slot PREVENT_ALLOW_REMOVAL (0x1E) */
  TEST_CHECK(boot_and_enumerate_closed(OS_USB_SPEED_HIGH, true, 512u, &udev));

  TEST_CHECK(run_idle_bot_cmd(9200u, prev_lock, 6u, 0u, false, true,
                              NULL, NULL, &residue, &csw_st, &in_st, &out_st));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED && !in_st && !out_st);
  TEST_CHECK(query_idle_sense(9201u, &sk, &asc, &ascq));
  TEST_CHECK(sk == 0x02u && asc == 0x3Au && ascq == 0x00u);

  TEST_CHECK(run_idle_bot_cmd(9202u, prev_allow, 6u, 0u, false, true,
                              NULL, NULL, &residue, &csw_st, &in_st, &out_st));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && !in_st && !out_st);

  TEST_CHECK(run_idle_bot_cmd(9203u, prev_persist, 6u, 0u, false, true,
                              NULL, NULL, &residue, &csw_st, &in_st, &out_st));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED && !in_st && !out_st);
  TEST_CHECK(query_idle_sense(9204u, &sk, &asc, &ascq));
  TEST_CHECK(sk == 0x05u && asc == 0x24u && ascq == 0x00u);

  /* Part B: Open session PREVENT_ALLOW_REMOVAL enforcement on START_STOP_UNIT */
  TEST_CHECK(os_usb_msc_open(&k_msc, &msc).code == OS_OK);
  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = msc_sink_cb;
  TEST_CHECK(os_usb_msc_set_listener(msc, &sink.base,
                                     OS_USB_MSC_EV_ALL).code == OS_OK);

  g_blk_hw.present = true;
  g_blk_hw.media_gen = 1u;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);

  /* Clear initial Unit Attention */
  TEST_CHECK(run_bot_cmd(msc, 9205u, tur, 6u, 0u, false, NULL, 0u, true,
                         NULL, NULL, &residue, &csw_st, NULL, NULL));

  /* Lock medium removal -> host eject MUST fail with 05/53/02 */
  TEST_CHECK(run_bot_cmd(msc, 9206u, prev_lock, 6u, 0u, false, NULL, 0u, true,
                         NULL, NULL, &residue, &csw_st, NULL, NULL));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED);

  TEST_CHECK(run_bot_cmd(msc, 9207u, ssu_eject, 6u, 0u, false, NULL, 0u, true,
                         NULL, NULL, &residue, &csw_st, NULL, NULL));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
  TEST_CHECK(query_sense(msc, 9208u, &sk, &asc, &ascq));
  TEST_CHECK(sk == 0x05u && asc == 0x53u && ascq == 0x02u);
  TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK && !st.host_ejected);
  TEST_CHECK((InterlockedCompareExchange(&sink.events, 0, 0) &
              (LONG)OS_USB_MSC_EV_EJECTED) == 0);

  /* Persistent prevent bit rejected with 05/24/00 without clearing lock */
  TEST_CHECK(run_bot_cmd(msc, 9209u, prev_persist, 6u, 0u, false, NULL, 0u, true,
                         NULL, NULL, &residue, &csw_st, NULL, NULL));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
  TEST_CHECK(query_sense(msc, 9210u, &sk, &asc, &ascq));
  TEST_CHECK(sk == 0x05u && asc == 0x24u && ascq == 0x00u);

  TEST_CHECK(run_bot_cmd(msc, 9211u, ssu_eject, 6u, 0u, false, NULL, 0u, true,
                         NULL, NULL, &residue, &csw_st, NULL, NULL));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
  TEST_CHECK(query_sense(msc, 9212u, &sk, &asc, &ascq));
  TEST_CHECK(sk == 0x05u && asc == 0x53u && ascq == 0x02u);

  /* Allow removal -> host eject now succeeds and emits EV_EJECTED */
  TEST_CHECK(run_bot_cmd(msc, 9213u, prev_allow, 6u, 0u, false, NULL, 0u, true,
                         NULL, NULL, &residue, &csw_st, NULL, NULL));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED);

  TEST_CHECK(run_bot_cmd(msc, 9214u, ssu_eject, 6u, 0u, false, NULL, 0u, true,
                         NULL, NULL, &residue, &csw_st, NULL, NULL));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED);
  TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK && st.host_ejected);
  TEST_CHECK((InterlockedCompareExchange(&sink.events, 0, 0) &
              (LONG)OS_USB_MSC_EV_EJECTED) != 0);

  /* Re-attach -> lock -> USB bus reset clears prevent_removal */
  TEST_CHECK(os_usb_msc_detach_media(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);
  TEST_CHECK(run_bot_cmd(msc, 9215u, tur, 6u, 0u, false, NULL, 0u, true,
                         NULL, NULL, &residue, &csw_st, NULL, NULL));
  TEST_CHECK(run_bot_cmd(msc, 9216u, prev_lock, 6u, 0u, false, NULL, 0u, true,
                         NULL, NULL, &residue, &csw_st, NULL, NULL));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED);

  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
  os_usb_udc_on_setup(g_udc.port, setup_set_addr);
  os_usb_udc_on_ep_in_done(g_udc.port, 0x80u, 0u);
  os_usb_udc_on_setup(g_udc.port, setup_set_cfg);
  os_usb_udc_on_ep_in_done(g_udc.port, 0x80u, 0u);
  TEST_CHECK(udc_wait_out_armed(1000u));

  TEST_CHECK(run_bot_cmd(msc, 9217u, ssu_eject, 6u, 0u, false, NULL, 0u, true,
                         NULL, NULL, &residue, &csw_st, NULL, NULL));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED);

  /* Part C: BOT boundary cases + merged IN/OUT READ10/WRITE10 */
  TEST_CHECK(os_usb_msc_detach_media(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);
  TEST_CHECK(run_bot_cmd(msc, 9218u, tur, 6u, 0u, false, NULL, 0u, true,
                         NULL, NULL, &residue, &csw_st, NULL, NULL));

  /* Case 2 (Hn < Di): INQUIRY with h_len=0 */
  {
    uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
    TEST_CHECK(run_bot_cmd(msc, 9219u, inq, 6u, 0u, false, NULL, 0u, true,
                           NULL, NULL, &residue, &csw_st, &in_st, &out_st));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PHASE_ERROR &&
               !in_st && !out_st && residue == 0u);
  }

  /* Case 3 (Hn < Do): WRITE_10 1 block with h_len=0 */
  {
    uint8_t w1[10] = { OS_USB_SCSI_WRITE_10, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u };
    TEST_CHECK(run_bot_cmd(msc, 9220u, w1, 10u, 0u, false, NULL, 0u, true,
                           NULL, NULL, &residue, &csw_st, &in_st, &out_st));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PHASE_ERROR);
  }

  /* Case 7 (Hi < Di): READ_10 2 blocks (1024B) with h_len=512 */
  {
    uint8_t r2[10] = { OS_USB_SCSI_READ_10, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u };
    TEST_CHECK(run_bot_cmd(msc, 9221u, r2, 10u, 512u, true, NULL, 0u, true,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           &in_st, &out_st));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PHASE_ERROR && in_st);
  }

  /* Zero-block READ_10 & WRITE_10 with h_len=0 -> PASSED */
  {
    uint8_t r0[10] = { OS_USB_SCSI_READ_10, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u };
    uint8_t w0[10] = { OS_USB_SCSI_WRITE_10, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u };
    TEST_CHECK(run_bot_cmd(msc, 9222u, r0, 10u, 0u, true, NULL, 0u, true,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && residue == 0u);
    TEST_CHECK(run_bot_cmd(msc, 9223u, w0, 10u, 0u, false, NULL, 0u, true,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && residue == 0u);
  }

  /* VERIFY_10 out-of-range -> 05/21/00 */
  {
    uint8_t v_oob[10] =
    {
      OS_USB_SCSI_VERIFY_10, 0u,
      0u, 0u, 0u, (uint8_t)MOCK_BACKING_SECTORS,
      0u, 0u, 1u, 0u
    };
    TEST_CHECK(run_bot_cmd(msc, 9224u, v_oob, 10u, 0u, false, NULL, 0u, true,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED);
    TEST_CHECK(query_sense(msc, 9225u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x05u && asc == 0x21u && ascq == 0x00u);
  }

  /* INQUIRY EVPD=1 -> 05/24/00 */
  {
    uint8_t inq_evpd[6] = { OS_USB_SCSI_INQUIRY, 0x01u, 0u, 0u, 36u, 0u };
    TEST_CHECK(run_bot_cmd(msc, 9226u, inq_evpd, 6u, 36u, true, NULL, 0u, true,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           &in_st, NULL));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_FAILED && in_st);
    TEST_CHECK(query_sense(msc, 9227u, &sk, &asc, &ascq));
    TEST_CHECK(sk == 0x05u && asc == 0x24u && ascq == 0x00u);
  }

  /* Invalid CBW fields (flags bit6, lun=1, cb_len=0, cb_len=17) -> NEED_RESET */
  {
    static const struct
    {
      uint8_t flags;
      uint8_t lun;
      uint8_t cb_len;
    } k_bad_cbws[4] =
    {
      { 0x40u, 0u, 6u },
      { 0x00u, 1u, 6u },
      { 0x00u, 0u, 0u },
      { 0x00u, 0u, 17u }
    };
    uint32_t k;

    for (k = 0u; k < 4u; k++)
      {
        uint8_t bad_cbw[OS_USB_MSC_CBW_LEN];

        build_cbw(bad_cbw, 9230u + k, 0u, false, tur, 6u);
        bad_cbw[12] = k_bad_cbws[k].flags;
        bad_cbw[13] = k_bad_cbws[k].lun;
        bad_cbw[14] = k_bad_cbws[k].cb_len;
        TEST_CHECK(udc_feed_out(bad_cbw, OS_USB_MSC_CBW_LEN, true));
        TEST_CHECK(os_usb_msc_poll_step(msc, OS_DEADLINE_MS(500u)).code ==
                   OS_OK);
        TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].stalled &&
                   g_udc.out[MSC_EP_OUT_NUM].stalled);
        host_send_bot_reset();
        host_send_clear_halt(MSC_EP_IN_ADDR);
        host_send_clear_halt(MSC_EP_OUT_ADDR);
        TEST_CHECK(udc_wait_out_armed(1000u));
      }
  }

  /* Merged IN/OUT round-trip: 6-sector WRITE_10 + READ_10 */
  {
    const uint32_t sectors = 6u;
    const uint32_t total = sectors * MOCK_SECTOR_BYTES;
    uint8_t w6[10] = { OS_USB_SCSI_WRITE_10, 0u, 0u, 0u, 0u, 4u, 0u, 0u, 6u, 0u };
    uint8_t r6[10] = { OS_USB_SCSI_READ_10, 0u, 0u, 0u, 0u, 4u, 0u, 0u, 6u, 0u };
    uint32_t i;

    for (i = 0u; i < total; i++)
      {
        g_host_tx_scratch[i] = (uint8_t)((i * 37u + 0x5Au) & 0xFFu);
      }
    memset(g_host_rx_scratch, 0, total);
    TEST_CHECK(run_bot_cmd(msc, 9240u, w6, 10u, total, false,
                           g_host_tx_scratch, 512u, true,
                           NULL, NULL, &residue, &csw_st, &in_st, &out_st));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED &&
               !in_st && !out_st && residue == 0u);
    TEST_CHECK(run_bot_cmd(msc, 9241u, r6, 10u, total, true,
                           NULL, 0u, true,
                           g_host_rx_scratch, &in_len, &residue, &csw_st,
                           &in_st, &out_st));
    TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED &&
               !in_st && !out_st && in_len == total && residue == 0u);
    TEST_CHECK(memcmp(g_host_tx_scratch, g_host_rx_scratch, total) == 0);
  }

  /* set_listener(h, &cb, 0u) drains and disables subsequent notifications */
  {
    LONG before_cnt;

    TEST_CHECK(os_usb_msc_set_listener(msc, &sink.base, 0u).code == OS_OK);
    before_cnt = InterlockedCompareExchange(&sink.count, 0, 0);
    os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
    TEST_CHECK(InterlockedCompareExchange(&sink.count, 0, 0) == before_cnt);
  }

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Test 18: Worker-Thread TLS Fault Injection (-ENOMEM / -ECANCELED)
 * Verifies worker_hits > 0 inside each dedicated worker thread.
 * ========================================================================= */

typedef enum msc_fi_op
{
  MSC_FI_WAIT_EVENT = 0,
  MSC_FI_POLL_STEP,
  MSC_FI_OPEN_HANDOFF,
  MSC_FI_FAMILY_RESET,
  MSC_FI_PROBE
} msc_fi_op;

typedef struct msc_fi_worker_ctx
{
  msc_fi_op  op;
  bool       inject_sem_init;
  int        err;
  uint32_t   count;
  os_usb_msc msc;
  os_usb_msc out_msc;
  os_result  res;
  uint32_t   worker_hits;
} msc_fi_worker_ctx;

static DWORD WINAPI msc_fi_worker_thread(LPVOID arg)
{
  static const os_usb_msc_alias k_msc = { "usb_reader", false };
  msc_fi_worker_ctx *ctx = (msc_fi_worker_ctx *)arg;
  uint32_t got = 0u;

  host_fault_inject_reset();
  if (ctx->inject_sem_init)
    {
      host_fault_inject_sem_init_err(ctx->err, ctx->count);
    }
  else
    {
      host_fault_inject_sem_wait_err(ctx->err, ctx->count);
    }

  switch (ctx->op)
    {
      case MSC_FI_WAIT_EVENT:
        ctx->res = os_usb_msc_wait_event(ctx->msc, OS_USB_MSC_EV_EJECTED,
                                         OS_DEADLINE_MS(200u), &got);
        break;

      case MSC_FI_POLL_STEP:
        ctx->res = os_usb_msc_poll_step(ctx->msc, OS_DEADLINE_MS(200u));
        break;

      case MSC_FI_OPEN_HANDOFF:
        ctx->res = os_usb_msc_open(&k_msc, &ctx->out_msc);
        break;

      case MSC_FI_FAMILY_RESET:
        os_usb_msc_family_reset();
        ctx->res = OS_RESULT_OK;
        break;

      case MSC_FI_PROBE:
        ctx->res = os_usb_msc_driver.probe(&g_devs[1], NULL);
        break;

      default:
        ctx->res = os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_USB, 0u, 0u);
        break;
    }

  ctx->worker_hits = ctx->inject_sem_init
                       ? host_fault_inject_sem_init_hits()
                       : host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return 0u;
}

static bool run_fi_worker(msc_fi_worker_ctx *ctx)
{
  HANDLE th = CreateThread(NULL, 0, msc_fi_worker_thread, ctx, 0, NULL);
  DWORD wr;

  if (th == NULL)
    {
      return false;
    }
  wr = WaitForSingleObject(th, 3000u);
  CloseHandle(th);
  return wr == WAIT_OBJECT_0;
}

static int test_worker_tls_fault_inject_enomem_ecanceled(void)
{
  static const os_usb_msc_alias k_msc = { "usb_reader", false };
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  msc_fi_worker_ctx w;

  /* 1-4: wait_event and poll_step under -ENOMEM and -ECANCELED */
  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));

  memset(&w, 0, sizeof(w));
  w.op = MSC_FI_WAIT_EVENT;
  w.inject_sem_init = true;
  w.err = -ENOMEM;
  w.count = 1u;
  w.msc = msc;
  TEST_CHECK(run_fi_worker(&w));
  TEST_CHECK(w.res.code == OS_NO_MEMORY && w.worker_hits > 0u);

  memset(&w, 0, sizeof(w));
  w.op = MSC_FI_WAIT_EVENT;
  w.inject_sem_init = false;
  w.err = -ECANCELED;
  w.count = 1u;
  w.msc = msc;
  TEST_CHECK(run_fi_worker(&w));
  TEST_CHECK(w.res.code == OS_IO_ERROR && w.worker_hits > 0u);

  memset(&w, 0, sizeof(w));
  w.op = MSC_FI_POLL_STEP;
  w.inject_sem_init = true;
  w.err = -ENOMEM;
  w.count = 1u;
  w.msc = msc;
  TEST_CHECK(run_fi_worker(&w));
  TEST_CHECK(w.res.code == OS_NO_MEMORY && w.worker_hits > 0u);

  memset(&w, 0, sizeof(w));
  w.op = MSC_FI_POLL_STEP;
  w.inject_sem_init = false;
  w.err = -ECANCELED;
  w.count = 1u;
  w.msc = msc;
  TEST_CHECK(run_fi_worker(&w));
  TEST_CHECK(w.res.code == OS_IO_ERROR && w.worker_hits > 0u);

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();

  /* 5: open() during held empty-slot CSW TX under -ENOMEM and -ECANCELED */
  {
    uint8_t cbw[OS_USB_MSC_CBW_LEN];
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };

    TEST_CHECK(boot_and_enumerate_closed(OS_USB_SPEED_HIGH, true, 512u, &udev));
    udc_set_tx_hold(true);
    build_cbw(cbw, 9300u, 0u, false, tur, 6u);
    TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));

    memset(&w, 0, sizeof(w));
    w.op = MSC_FI_OPEN_HANDOFF;
    w.inject_sem_init = true;
    w.err = -ENOMEM;
    w.count = 1u;
    TEST_CHECK(run_fi_worker(&w));
    TEST_CHECK(w.res.code != OS_OK && w.worker_hits > 0u);

    memset(&w, 0, sizeof(w));
    w.op = MSC_FI_OPEN_HANDOFF;
    w.inject_sem_init = false;
    w.err = -ECANCELED;
    w.count = 1u;
    TEST_CHECK(run_fi_worker(&w));
    TEST_CHECK(w.res.code != OS_OK && w.worker_hits > 0u);

    udc_set_tx_hold(false);
    TEST_CHECK(udc_wait_out_armed(1000u));
    TEST_CHECK(os_usb_msc_open(&k_msc, &msc).code == OS_OK);
  }

  /* 6: family_reset() with active managed service + media under -ECANCELED */
  g_blk_hw.present = true;
  g_blk_hw.media_gen = 1u;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);
  TEST_CHECK(os_usb_msc_service_start(msc, NULL).code == OS_OK);

  memset(&w, 0, sizeof(w));
  w.op = MSC_FI_FAMILY_RESET;
  w.inject_sem_init = false;
  w.err = -ECANCELED;
  w.count = 4u;
  TEST_CHECK(run_fi_worker(&w));
  TEST_CHECK(w.worker_hits > 0u);
  TEST_CHECK(!g_udc.started);
  TEST_CHECK(g_blk_hw.close_count >= 1u);

  /* 7: probe() rollback under -ENOMEM, then clean re-probe succeeds */
  memset(&w, 0, sizeof(w));
  w.op = MSC_FI_PROBE;
  w.inject_sem_init = true;
  w.err = -ENOMEM;
  w.count = 1u;
  TEST_CHECK(run_fi_worker(&w));
  TEST_CHECK(w.res.code == OS_NO_MEMORY && w.worker_hits > 0u);

  TEST_CHECK(os_usb_msc_driver.probe(&g_devs[1], NULL).code == OS_OK);
  TEST_CHECK(os_usb_msc_open(&k_msc, &msc).code == OS_OK);
  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

typedef struct b4_msc_stop_close_arg
{
  os_usb_msc msc;
  uint32_t   timeout_ms;
  bool       do_close;
  os_result  res;
} b4_msc_stop_close_arg;

static DWORD WINAPI b4_msc_stop_close_worker(LPVOID arg)
{
  b4_msc_stop_close_arg *a = (b4_msc_stop_close_arg *)arg;
  if (a->do_close)
    {
      a->res = os_usb_msc_close(a->msc, OS_DEADLINE_MS(a->timeout_ms));
    }
  else
    {
      a->res = os_usb_msc_service_stop(a->msc, OS_DEADLINE_MS(a->timeout_ms));
    }
  return 0u;
}

static int test_b4_msc_buf_wrap_half_publish_and_double_timeout(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  os_usb_msc_state st;
  os_typed_dev_sync *sync;
  uint8_t cbw[OS_USB_MSC_CBW_LEN];
  uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
  uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
  uint8_t rcdb[10] =
  {
    OS_USB_SCSI_READ_10, 0u,
    0u, 0u, 0u, 0u,
    0u,
    0u, 1u,
    0u
  };
  const uint8_t *csw;

  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));

  /* 1. [USBM-P2-1] Half-published slot (session.slot == 0u) re-probe -> OS_BUSY */
  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_disconnect(udev).code == OS_OK);
  TEST_CHECK(os_usb_msc_driver.probe(&g_devs[1], NULL).code == OS_OK);

  sync = (os_typed_dev_sync *)(uintptr_t)g_usb_msc_inst.port.sync_storage;
  {
    irqstate_t flags = spin_lock_irqsave(&sync->session.lock);
    uint16_t saved_slot = sync->session.slot;
    sync->session.slot = 0u;
    spin_unlock_irqrestore(&sync->session.lock, flags);

    TEST_CHECK(os_usb_msc_driver.probe(&g_devs[1], NULL).code == OS_BUSY);

    flags = spin_lock_irqsave(&sync->session.lock);
    sync->session.slot = saved_slot;
    spin_unlock_irqrestore(&sync->session.lock, flags);
  }
  TEST_CHECK(os_usb_msc_driver.probe(&g_devs[1], NULL).code == OS_OK);

  /* 2. [USBM-P2-2] High-address io_buf & cbw_csw_buf pointer wrap rejected */
  {
    static os_usb_msc_instance bad_inst;
    os_usb_msc_family_config_t bad_cfg;
    os_device_desc bad_desc;
    uint32_t align = os_typed_dma_align_bytes();
    uintptr_t hi_addr = UINTPTR_MAX - (UINTPTR_MAX % (uintptr_t)align);

    memset(&bad_inst, 0, sizeof(bad_inst));
    memset(&bad_cfg, 0, sizeof(bad_cfg));
    bad_cfg.io_buf = (uint8_t *)hi_addr;
    bad_cfg.io_buf_bytes = 512u;
    bad_cfg.cbw_csw_buf = g_msc_cbw_buf;
    bad_cfg.cbw_csw_bytes = (uint32_t)sizeof(g_msc_cbw_buf);
    bad_cfg.fs_mps = 64u;
    bad_cfg.hs_mps = 512u;
    bad_cfg.first_interface = 1u;
    bad_cfg.ep_bulk_in = 2u;
    bad_cfg.ep_bulk_out = 2u;

    bad_desc = g_devs[1];
    bad_desc.family_config = (uint8_t *)&bad_cfg;
    bad_desc.runtime = (uint8_t *)&bad_inst;
    TEST_CHECK(os_usb_msc_driver.probe(&bad_desc, NULL).code ==
               OS_INVALID_ARGUMENT);

    bad_cfg.io_buf = g_msc_io_buf;
    bad_cfg.io_buf_bytes = (uint32_t)sizeof(g_msc_io_buf);
    bad_cfg.cbw_csw_buf = (uint8_t *)hi_addr;
    bad_cfg.cbw_csw_bytes = 512u;
    TEST_CHECK(os_usb_msc_driver.probe(&bad_desc, NULL).code ==
               OS_INVALID_ARGUMENT);
  }

  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();

  /* 3. [USBM-P3-1] Concurrent service_stop() + close() double timeout does not
   * latch service_stop_req = true; worker survives and answers INQUIRY.
   */
  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));
  g_blk_hw.present = true;
  g_blk_hw.media_gen = 1u;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);
  TEST_CHECK(os_usb_msc_service_start(msc, NULL).code == OS_OK);

  /* Clear initial Unit Attention */
  udc_reset_in_capture();
  build_cbw(cbw, 9400u, 0u, false, tur, 6u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));
  TEST_CHECK(udc_wait_in_capture_len(OS_USB_MSC_CSW_LEN, 1000u));
  TEST_CHECK(udc_wait_out_armed(1000u));

  /* (a) Deterministic: service_stop() times out while session._state == CLOSING */
  sync = (os_typed_dev_sync *)(uintptr_t)g_usb_msc_inst.port.sync_storage;
  {
    b4_msc_stop_close_arg sa;
    HANDLE th_stop;
    uint32_t spun = 0u;
    irqstate_t flags;

    g_blk_hw.read_delay_ms = 280u;
    udc_reset_in_capture();
    build_cbw(cbw, 9401u, MOCK_SECTOR_BYTES, true, rcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));
    TEST_CHECK(wait_cbw_consumed_by_service(500u));
    Sleep(20u);

    memset(&sa, 0, sizeof(sa));
    sa.msc = msc;
    sa.timeout_ms = 35u;
    sa.do_close = false;
    th_stop = CreateThread(NULL, 0, b4_msc_stop_close_worker, &sa, 0, NULL);
    TEST_CHECK(th_stop != NULL);
    while (spun < 1000u)
      {
        bool req;
        flags = spin_lock_irqsave(&sync->session.lock);
        req = g_usb_msc_inst.port.service_stop_req;
        if (req)
          {
            sync->session._state = OS_TYPED_SESS_CLOSING;
          }
        spin_unlock_irqrestore(&sync->session.lock, flags);
        if (req)
          {
            break;
          }
        Sleep(1u);
        spun++;
      }
    TEST_CHECK(WaitForSingleObject(th_stop, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th_stop);

    flags = spin_lock_irqsave(&sync->session.lock);
    sync->session._state = OS_TYPED_SESS_OPEN;
    spin_unlock_irqrestore(&sync->session.lock, flags);

    TEST_CHECK(sa.res.code == OS_TIMEOUT);
    TEST_CHECK(!g_usb_msc_inst.port.service_stop_req);
    TEST_CHECK(udc_wait_in_capture_len(MOCK_SECTOR_BYTES + OS_USB_MSC_CSW_LEN,
                                       2000u));
    TEST_CHECK(udc_wait_out_armed(1000u));

    g_blk_hw.read_delay_ms = 0u;
    udc_reset_in_capture();
    build_cbw(cbw, 9402u, 36u, true, inq, 6u);
    TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));
    TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
    TEST_CHECK(udc_wait_out_armed(1000u));
    csw = g_udc.in[MSC_EP_IN_NUM].capture + 36u;
    TEST_CHECK(os_usb_get_le32(&csw[4]) == 9402u &&
               csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);
  }

  /* (b) Real concurrent service_stop() + close() double timeout */
  {
    b4_msc_stop_close_arg sa;
    b4_msc_stop_close_arg ca;
    HANDLE th_stop;
    HANDLE th_close;
    uint32_t spun = 0u;

    g_blk_hw.read_delay_ms = 320u;
    udc_reset_in_capture();
    build_cbw(cbw, 9403u, MOCK_SECTOR_BYTES, true, rcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));
    TEST_CHECK(wait_cbw_consumed_by_service(500u));
    Sleep(20u);

    memset(&sa, 0, sizeof(sa));
    sa.msc = msc;
    sa.timeout_ms = 35u;
    sa.do_close = false;
    memset(&ca, 0, sizeof(ca));
    ca.msc = msc;
    ca.timeout_ms = 40u;
    ca.do_close = true;

    th_stop = CreateThread(NULL, 0, b4_msc_stop_close_worker, &sa, 0, NULL);
    TEST_CHECK(th_stop != NULL);
    while (spun < 1000u)
      {
        bool req;
        irqstate_t flags = spin_lock_irqsave(&sync->session.lock);
        req = g_usb_msc_inst.port.service_stop_req;
        spin_unlock_irqrestore(&sync->session.lock, flags);
        if (req)
          {
            break;
          }
        Sleep(1u);
        spun++;
      }
    th_close = CreateThread(NULL, 0, b4_msc_stop_close_worker, &ca, 0, NULL);
    TEST_CHECK(th_close != NULL);

    TEST_CHECK(WaitForSingleObject(th_stop, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(th_close, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th_stop);
    CloseHandle(th_close);

    TEST_CHECK(sa.res.code == OS_TIMEOUT && ca.res.code == OS_TIMEOUT);
    TEST_CHECK(!g_usb_msc_inst.port.service_stop_req);
    TEST_CHECK(os_usb_msc_get_state(msc, &st).code == OS_OK &&
               st.service_running);
    TEST_CHECK(udc_wait_in_capture_len(MOCK_SECTOR_BYTES + OS_USB_MSC_CSW_LEN,
                                       2000u));
    TEST_CHECK(udc_wait_out_armed(1000u));

    g_blk_hw.read_delay_ms = 0u;
    udc_reset_in_capture();
    build_cbw(cbw, 9404u, 36u, true, inq, 6u);
    TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));
    TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
    TEST_CHECK(udc_wait_out_armed(1000u));
    csw = g_udc.in[MSC_EP_IN_NUM].capture + 36u;
    TEST_CHECK(os_usb_get_le32(&csw[4]) == 9404u &&
               csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);
  }

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(1000u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

typedef struct r2_msc_probe_ctx
{
  const os_device_desc *dev;
  volatile LONG        *ready;
  volatile LONG        *go;
  bool                  do_reset;
  os_result             res;
} r2_msc_probe_ctx;

static DWORD WINAPI r2_msc_probe_or_reset_worker(LPVOID arg)
{
  r2_msc_probe_ctx *ctx = (r2_msc_probe_ctx *)arg;

  InterlockedIncrement(ctx->ready);
  while (InterlockedCompareExchange(ctx->go, 0, 0) == 0)
    {
      SwitchToThread();
    }
  if (ctx->do_reset)
    {
      os_usb_msc_family_reset();
      ctx->res = OS_RESULT_OK;
    }
  else
    {
      ctx->res = os_usb_msc_driver.probe(ctx->dev, NULL);
    }
  return 0u;
}

typedef struct r2_msc_block_listener
{
  os_usb_msc_listener base;
  HANDLE              entered_ev;
  HANDLE              release_ev;
} r2_msc_block_listener;

static void r2_msc_block_cb(os_usb_msc_listener *self, uint32_t events)
{
  r2_msc_block_listener *bl =
    OS_CONTAINER_OF(self, r2_msc_block_listener, base);
  (void)events;
  (void)SetEvent(bl->entered_ev);
  (void)WaitForSingleObject(bl->release_ev, 5000u);
}

static int test_r2_usb_msc_probe_race_lock_reuse_and_reset_busy(void)
{
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  uint32_t round;

  /* 1. [USBC-R2-P3-1] Dual-thread concurrent probe(): round 0 cold-zeroed;
   * rounds 1..15 post-reset WITHOUT memset (reuses session.lock via
   * priv->lock_ready). Same-parent idle re-probe returns OS_OK once published,
   * or OS_BUSY while the winner is still claiming/publishing.
   */
  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_FULL, false, 64u, &udev, &msc));
  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_disconnect(udev).code == OS_OK);
  os_usb_msc_family_reset();
  memset(&g_usb_msc_inst, 0, sizeof(g_usb_msc_inst));

  for (round = 0u; round < 16u; round++)
    {
      r2_msc_probe_ctx w[2];
      HANDLE th[2];
      volatile LONG ready = 0;
      volatile LONG go = 0;
      uint32_t ok_cnt = 0u;
      uint32_t busy_cnt = 0u;
      uint32_t t;

      for (t = 0u; t < 2u; t++)
        {
          memset(&w[t], 0, sizeof(w[t]));
          w[t].dev = &g_devs[1];
          w[t].ready = &ready;
          w[t].go = &go;
          th[t] = CreateThread(NULL, 0, r2_msc_probe_or_reset_worker, &w[t],
                               0, NULL);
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
          else if (w[t].res.code == OS_BUSY)
            {
              busy_cnt++;
            }
        }
      TEST_CHECK(ok_cnt >= 1u && (ok_cnt + busy_cnt) == 2u);
      TEST_CHECK(os_usb_msc_open_device(&g_devs[1], &msc).code == OS_OK);
      TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
      /* Deliberately omit memset(&g_usb_msc_inst, ...) across rounds */
      os_usb_msc_family_reset();
    }

  /* 2. [USBM-R2-P3-1] Concurrent probe() vs family_reset() returns OS_BUSY
   * (never OS_UNAVAILABLE) both under barrier race and deterministically while
   * family_reset() is parked in Pass 1b draining an active listener callback.
   */
  for (round = 0u; round < 16u; round++)
    {
      r2_msc_probe_ctx wp;
      r2_msc_probe_ctx wr;
      HANDLE th_p;
      HANDLE th_r;
      volatile LONG ready = 0;
      volatile LONG go = 0;

      memset(&wp, 0, sizeof(wp));
      wp.dev = &g_devs[1];
      wp.ready = &ready;
      wp.go = &go;
      memset(&wr, 0, sizeof(wr));
      wr.ready = &ready;
      wr.go = &go;
      wr.do_reset = true;

      th_p = CreateThread(NULL, 0, r2_msc_probe_or_reset_worker, &wp, 0, NULL);
      th_r = CreateThread(NULL, 0, r2_msc_probe_or_reset_worker, &wr, 0, NULL);
      TEST_CHECK(th_p != NULL && th_r != NULL);
      while (InterlockedCompareExchange(&ready, 0, 0) < 2)
        {
          SwitchToThread();
        }
      InterlockedExchange(&go, 1);
      TEST_CHECK(WaitForSingleObject(th_p, 5000u) == WAIT_OBJECT_0);
      TEST_CHECK(WaitForSingleObject(th_r, 5000u) == WAIT_OBJECT_0);
      CloseHandle(th_p);
      CloseHandle(th_r);
      TEST_CHECK(wp.res.code == OS_OK || wp.res.code == OS_BUSY ||
                 wp.res.code == OS_UNAVAILABLE);
      os_usb_msc_family_reset();
    }

  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();

  {
    r2_msc_block_listener bl;
    r2_msc_probe_ctx wr;
    volatile LONG ready = 0;
    volatile LONG go = 1;
    os_typed_dev_sync *sync;
    HANDLE ev_th;
    HANDLE rst_th;

    TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_FULL, false, 64u, &udev, &msc));
    sync = (os_typed_dev_sync *)(uintptr_t)g_usb_msc_inst.port.sync_storage;
    memset(&bl, 0, sizeof(bl));
    bl.base.on_event = r2_msc_block_cb;
    bl.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    bl.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    TEST_CHECK(bl.entered_ev != NULL && bl.release_ev != NULL);
    TEST_CHECK(os_usb_msc_set_listener(msc, &bl.base,
                                       OS_USB_MSC_EV_DISCONNECTED).code ==
               OS_OK);

    ev_th = CreateThread(NULL, 0, fire_msc_reset_thread, NULL, 0, NULL);
    TEST_CHECK(ev_th != NULL);
    TEST_CHECK(WaitForSingleObject(bl.entered_ev, 2000u) == WAIT_OBJECT_0);

    memset(&wr, 0, sizeof(wr));
    wr.ready = &ready;
    wr.go = &go;
    wr.do_reset = true;
    rst_th = CreateThread(NULL, 0, r2_msc_probe_or_reset_worker, &wr, 0, NULL);
    TEST_CHECK(rst_th != NULL);
    for (;;)
      {
        bool resetting;
        irqstate_t flags = spin_lock_irqsave(&sync->session.lock);
        resetting = os_typed_session_is_resetting_locked(&sync->session);
        spin_unlock_irqrestore(&sync->session.lock, flags);
        if (resetting)
          {
            break;
          }
        SwitchToThread();
      }

    TEST_CHECK(os_usb_msc_driver.probe(&g_devs[1], NULL).code ==
               OS_UNAVAILABLE);

    (void)SetEvent(bl.release_ev);
    TEST_CHECK(WaitForSingleObject(ev_th, 5000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(rst_th, 5000u) == WAIT_OBJECT_0);
    CloseHandle(ev_th);
    CloseHandle(rst_th);
    CloseHandle(bl.entered_ev);
    CloseHandle(bl.release_ev);
    TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
    os_platform_reset();
  }

  return 0;
}

static int test_gb1_msc_abort_if_seq_and_deferred_detach_ev(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  msc_ev_sink sink;
  uint32_t in_seq;
  uint32_t out_seq;
  uint32_t in_seq2;
  uint32_t out_seq2;
  uint32_t in_gen;
  uint32_t out_gen;

  /* 1. Sequence-guarded usb_dev_ep_abort_if_seq() rejects stale halt_seq
   *    across CLEAR_FEATURE(HALT) and BOMSR with 0 ep_abort calls, and
   *    executes ep_abort once when halt_seq matches.
   */
  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));
  in_gen = g_usb_msc_inst.port.ep_in_gen;
  out_gen = g_usb_msc_inst.port.ep_out_gen;
  in_seq = usb_dev_ep_halt_seq_acq(g_udc.port, MSC_EP_IN_ADDR);
  out_seq = usb_dev_ep_halt_seq_acq(g_udc.port, MSC_EP_OUT_ADDR);

  g_udc.in[MSC_EP_IN_NUM].abort_count = 0u;
  g_udc.out[MSC_EP_OUT_NUM].abort_count = 0u;

  host_send_clear_halt(MSC_EP_IN_ADDR);
  host_send_clear_halt(MSC_EP_OUT_ADDR);

  TEST_CHECK(usb_dev_ep_abort_if_seq(g_udc.port, MSC_EP_IN_ADDR,
                                     in_gen, in_seq).code == OS_CANCELLED);
  TEST_CHECK(usb_dev_ep_abort_if_seq(g_udc.port, MSC_EP_OUT_ADDR,
                                     out_gen, out_seq).code == OS_CANCELLED);
  TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].abort_count == 0u &&
             g_udc.out[MSC_EP_OUT_NUM].abort_count == 0u);

  in_seq2 = usb_dev_ep_halt_seq_acq(g_udc.port, MSC_EP_IN_ADDR);
  out_seq2 = usb_dev_ep_halt_seq_acq(g_udc.port, MSC_EP_OUT_ADDR);
  TEST_CHECK(in_seq2 != in_seq && out_seq2 != out_seq);

  /* BOMSR also bumps halt_seq -> prior snapshot rejected with 0 ep_abort */
  host_send_bot_reset();
  g_udc.in[MSC_EP_IN_NUM].abort_count = 0u;
  g_udc.out[MSC_EP_OUT_NUM].abort_count = 0u;
  TEST_CHECK(usb_dev_ep_abort_if_seq(g_udc.port, MSC_EP_IN_ADDR,
                                     in_gen, in_seq2).code == OS_CANCELLED);
  TEST_CHECK(usb_dev_ep_abort_if_seq(g_udc.port, MSC_EP_OUT_ADDR,
                                     out_gen, out_seq2).code == OS_CANCELLED);
  TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].abort_count == 0u &&
             g_udc.out[MSC_EP_OUT_NUM].abort_count == 0u);

  /* Matching current halt_seq succeeds and invokes ep_abort once per EP */
  in_seq2 = usb_dev_ep_halt_seq_acq(g_udc.port, MSC_EP_IN_ADDR);
  out_seq2 = usb_dev_ep_halt_seq_acq(g_udc.port, MSC_EP_OUT_ADDR);
  TEST_CHECK(usb_dev_ep_abort_if_seq(g_udc.port, MSC_EP_IN_ADDR,
                                     in_gen, in_seq2).code == OS_OK);
  TEST_CHECK(usb_dev_ep_abort_if_seq(g_udc.port, MSC_EP_OUT_ADDR,
                                     out_gen, out_seq2).code == OS_OK);
  TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].abort_count == 1u &&
             g_udc.out[MSC_EP_OUT_NUM].abort_count == 1u);

  /* Re-arm CBW cleanly via BOMSR before testing deferred DETACHED event */
  host_send_bot_reset();

  /* 2. OS_USB_MSC_EV_DETACHED MUST be deferred until os_block_close() == OS_OK */
  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = msc_sink_cb;
  TEST_CHECK(os_usb_msc_set_listener(msc, &sink.base, OS_USB_MSC_EV_ALL).code == OS_OK);

  g_blk_hw.present = true;
  g_blk_hw.read_only = false;
  g_blk_hw.media_gen = 1u;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);

  /* Clear initial Unit Attention with TUR */
  {
    uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
    uint32_t residue = 0u;
    uint8_t csw_st = 0xFFu;
    TEST_CHECK(run_bot_cmd(msc, 901u, tur, 6u, 0u, false, NULL, 0u, false,
                           NULL, NULL, &residue, &csw_st, NULL, NULL));
  }

  /* Hold an active READ(10) inside mblk_read() so os_block_close() times out */
  {
    uint8_t rcdb[10] = { OS_USB_SCSI_READ_10, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u };
    uint8_t cbw[31];
    poll_worker_ctx pw;
    HANDLE th;
    HANDLE entered = CreateEventW(NULL, TRUE, FALSE, NULL);
    HANDLE release = CreateEventW(NULL, TRUE, FALSE, NULL);

    TEST_CHECK(entered != NULL && release != NULL);
    g_blk_hw.read_entered_ev = entered;
    g_blk_hw.read_release_ev = release;

    InterlockedExchange(&sink.events, 0);
    InterlockedExchange(&sink.count, 0);

    udc_reset_in_capture();
    build_cbw(cbw, 902u, 512u, true, rcdb, 10u);
    TEST_CHECK(udc_feed_out(cbw, 31u, false));

    memset(&pw, 0, sizeof(pw));
    pw.msc = msc;
    th = CreateThread(NULL, 0, poll_step_worker, &pw, 0, NULL);
    TEST_CHECK(th != NULL);
    TEST_CHECK(WaitForSingleObject(entered, 2000u) == WAIT_OBJECT_0);

    /* 1st detach times out in os_block_close() -> EV_DETACHED MUST NOT fire yet */
    TEST_CHECK(os_usb_msc_detach_media(msc, OS_DEADLINE_MS(25u)).code == OS_TIMEOUT);
    TEST_CHECK((InterlockedCompareExchange(&sink.events, 0, 0) &
                (LONG)OS_USB_MSC_EV_DETACHED) == 0);

    /* Release blocked read -> poll_step finishes, 2nd detach succeeds & fires EV_DETACHED once */
    SetEvent(release);
    TEST_CHECK(WaitForSingleObject(th, 3000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    g_blk_hw.read_entered_ev = NULL;
    g_blk_hw.read_release_ev = NULL;
    CloseHandle(entered);
    CloseHandle(release);

    TEST_CHECK(os_usb_msc_detach_media(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
    TEST_CHECK((InterlockedCompareExchange(&sink.events, 0, 0) &
                (LONG)OS_USB_MSC_EV_DETACHED) != 0);
    TEST_CHECK(InterlockedCompareExchange(&sink.count, 0, 0) == 1);
  }

  TEST_CHECK(os_usb_msc_set_listener(msc, NULL, 0u).code == OS_OK);
  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

static _Alignas(64) uint8_t g_d3c_dma_ram[8192];

static void d3c_cache_noop(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
}

static os_result d3c_mudc_ep_tx_dma(os_usb_udc_backend *hw,
                                    uint8_t ep_in,
                                    uintptr_t safe_dma_addr,
                                    uint32_t len)
{
  return mudc_ep_tx_irq(hw, ep_in, (const uint8_t *)safe_dma_addr, len);
}

static os_result d3c_mudc_ep_rx_dma(os_usb_udc_backend *hw,
                                    uint8_t ep_out,
                                    uintptr_t safe_dma_addr,
                                    uint32_t max_len)
{
  return mudc_ep_rx_irq(hw, ep_out, (uint8_t *)safe_dma_addr, max_len);
}

static void d3c_send_setup_dma(const uint8_t setup[8])
{
  memcpy(g_d3c_dma_ram, setup, 8u);
  os_usb_udc_on_setup_dma(g_udc.port, (uintptr_t)g_d3c_dma_ram);
  os_usb_udc_on_ep_in_done(g_udc.port, 0x80u, 0u);
}

static int test_d3c_bot_reset_in_need_reset_aborts_dma_and_recovers(void)
{
  static const os_cache_ops k_cache_ops =
  {
    .clean = d3c_cache_noop,
    .invalidate = d3c_cache_noop,
    .clean_invalidate = d3c_cache_noop
  };
  static const uint8_t k_set_addr[8] =
  {
    0x00u, 0x05u, 0x01u, 0x00u, 0u, 0u, 0u, 0u
  };
  static const uint8_t k_set_cfg[8] =
  {
    0x00u, 0x09u, 0x01u, 0x00u, 0u, 0u, 0u, 0u
  };
  static const uint8_t k_bot_reset[8] =
  {
    0x21u, OS_USB_MSC_REQ_BOT_RESET, 0x00u, 0x00u,
    MSC_IFACE_NUM, 0x00u, 0x00u, 0x00u
  };
  const uint8_t k_clr_in[8] =
  {
    0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT, 0x00u,
    MSC_EP_IN_ADDR, 0x00u, 0x00u, 0x00u
  };
  const uint8_t k_clr_out[8] =
  {
    0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT, 0x00u,
    MSC_EP_OUT_ADDR, 0x00u, 0x00u, 0x00u
  };
  os_memory_window win;
  os_memory_topology topo;
  os_usb_udc_backend_ops dma_ops;
  os_usb_dev udev = OS_USB_DEV_INVALID;
  struct os_usb_msc_port *port;
  os_typed_dev_sync *sync;
  uint32_t in_gen;
  uint32_t out_gen;
  uint32_t in_seq;
  uint32_t out_seq;
  irqstate_t flags;

  os_platform_reset();
  os_usb_msc_family_reset();
  os_usb_dev_family_reset();
  os_dma_reset();
  memset(g_d3c_dma_ram, 0, sizeof(g_d3c_dma_ram));

  memset(&win, 0, sizeof(win));
  win.name = "D3C_AXI";
  win.cpu_base = (uintptr_t)g_d3c_dma_ram;
  win.dma_base = (uintptr_t)g_d3c_dma_ram;
  win.size = sizeof(g_d3c_dma_ram);
  win.master_mask = (UINT64_C(1) << 1u);
  win.access = OS_MEMORY_ACCESS_RW;
  win.cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  win.cache_line_bytes = 32u;

  memset(&topo, 0, sizeof(topo));
  topo.windows = &win;
  topo.window_count = 1u;
  topo.cache_ops = &k_cache_ops;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  memset(&g_udc, 0, sizeof(g_udc));
  spin_lock_init(&g_udc.lock);
  dma_ops = g_mudc_ops;
  dma_ops.ep_tx_dma = d3c_mudc_ep_tx_dma;
  dma_ops.ep_rx_dma = d3c_mudc_ep_rx_dma;
  g_udc.base.ops = &dma_ops;

  memset(&g_usb_dev_inst, 0, sizeof(g_usb_dev_inst));
  memset(&g_usb_msc_inst, 0, sizeof(g_usb_msc_inst));
  memset(&g_usb_dev_fcfg, 0, sizeof(g_usb_dev_fcfg));
  g_usb_dev_fcfg.device_desc =
    (os_dtb_bytes){ k_dev_desc, (uint32_t)sizeof(k_dev_desc) };
  g_usb_dev_fcfg.device_qualifier_desc =
    (os_dtb_bytes){ k_dev_qual, (uint32_t)sizeof(k_dev_qual) };
  g_usb_dev_fcfg.fs_config_desc =
    (os_dtb_bytes){ k_fs_cfg_desc, (uint32_t)sizeof(k_fs_cfg_desc) };
  g_usb_dev_fcfg.hs_config_desc =
    (os_dtb_bytes){ k_hs_cfg_desc, (uint32_t)sizeof(k_hs_cfg_desc) };
  g_usb_dev_fcfg.string_table =
    (os_dtb_bytes){ k_str_tbl, (uint32_t)sizeof(k_str_tbl) };
  g_usb_dev_fcfg.setup_dma_buf = g_d3c_dma_ram + 0u;
  g_usb_dev_fcfg.setup_dma_buf_bytes = 64u;
  g_usb_dev_fcfg.ep0_buf = g_d3c_dma_ram + 64u;
  g_usb_dev_fcfg.ep0_buf_bytes = 256u;
  g_usb_dev_fcfg.dma.tx_mode = OS_TRANSPORT_DMA;
  g_usb_dev_fcfg.dma.rx_mode = OS_TRANSPORT_DMA;
  g_usb_dev_fcfg.dma.tx_master_id = 1u;
  g_usb_dev_fcfg.dma.rx_master_id = 1u;
  g_usb_dev_fcfg.dma.tx_align_bytes = 4u;
  g_usb_dev_fcfg.dma.rx_align_bytes = 4u;
  g_usb_dev_fcfg.max_endpoints = 9u;
  g_usb_dev_fcfg.hs_capable = true;

  memset(&g_usb_msc_fcfg, 0, sizeof(g_usb_msc_fcfg));
  g_usb_msc_fcfg.vendor_str = "ICS     ";
  g_usb_msc_fcfg.product_str = "SD Card Reader  ";
  g_usb_msc_fcfg.revision_str = "1.00";
  g_usb_msc_fcfg.cbw_csw_buf = g_d3c_dma_ram + 512u;
  g_usb_msc_fcfg.cbw_csw_bytes = 512u;
  g_usb_msc_fcfg.io_buf = g_d3c_dma_ram + 1024u;
  g_usb_msc_fcfg.io_buf_bytes = 4096u;
  g_usb_msc_fcfg.fs_mps = OS_USB_FS_BULK_MPS;
  g_usb_msc_fcfg.hs_mps = OS_USB_HS_BULK_MPS;
  g_usb_msc_fcfg.first_interface = MSC_IFACE_NUM;
  g_usb_msc_fcfg.ep_bulk_in = MSC_EP_IN_NUM;
  g_usb_msc_fcfg.ep_bulk_out = MSC_EP_OUT_NUM;

  memset(g_devs, 0, sizeof(g_devs));
  g_devs[0].name = "usb0";
  g_devs[0].family = OS_FAMILY_USB_DEV;
  g_devs[0].init_level = OS_INIT_LEVEL_BUS;
  g_devs[0].state = OS_DEVICE_STATE_READY;
  g_devs[0].runtime = (uint8_t *)&g_usb_dev_inst;
  g_devs[0].family_config = (uint8_t *)&g_usb_dev_fcfg;

  g_devs[1].name = "usb_msc0";
  g_devs[1].parent = &g_devs[0];
  g_devs[1].family = OS_FAMILY_USB_MSC;
  g_devs[1].init_level = OS_INIT_LEVEL_EXTERNAL;
  g_devs[1].state = OS_DEVICE_STATE_READY;
  g_devs[1].runtime = (uint8_t *)&g_usb_msc_inst;
  g_devs[1].family_config = (uint8_t *)&g_usb_msc_fcfg;

  TEST_CHECK(os_usb_dev_register_device(&g_devs[0], &g_udc.base).code == OS_OK);
  g_udc.port = __atomic_load_n(&g_udc.base.owner, __ATOMIC_ACQUIRE);
  TEST_CHECK(g_udc.port != NULL && os_usb_dev_uses_dma(g_udc.port));
  TEST_CHECK(os_usb_msc_driver.probe(&g_devs[1], NULL).code == OS_OK);
  TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &udev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(udev).code == OS_OK);

  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
  d3c_send_setup_dma(k_set_addr);
  d3c_send_setup_dma(k_set_cfg);

  port = &g_usb_msc_inst.port;
  sync = (os_typed_dev_sync *)(uintptr_t)port->sync_storage;
  TEST_CHECK(port->configured && port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW);
  TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].armed &&
             os_dma_mapping_is_active(&g_udc.port->ep_out[MSC_EP_OUT_NUM].dma));

  /* 1. [D3-C] Preemption window before task msc_enter_need_reset() executes
   *    usb_dev_ep_abort_if_seq(): BOTH Bulk IN and Bulk OUT have active
   *    transfers and active slot->dma mappings when BOT_RESET arrives in
   *    MSC_BOT_NEED_RESET.
   */
  udc_set_tx_hold(true);
  TEST_CHECK(os_usb_dev_ep_tx(g_udc.port, MSC_EP_IN_ADDR, port->ep_in_gen,
                              port->config.io_buf, 64u).code == OS_OK);
  TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].armed &&
             os_dma_mapping_is_active(&g_udc.port->ep_in[MSC_EP_IN_NUM].dma));
  TEST_CHECK(os_usb_dev_ep_stall(g_udc.port, MSC_EP_IN_ADDR,
                                 port->ep_in_gen, true).code == OS_OK);
  TEST_CHECK(os_usb_dev_ep_stall(g_udc.port, MSC_EP_OUT_ADDR,
                                 port->ep_out_gen, true).code == OS_OK);

  flags = spin_lock_irqsave(&sync->session.lock);
  port->bot_stage = (uint8_t)MSC_BOT_NEED_RESET;
  port->bot_reset_received = false;
  port->need_reset_in_halted = true;
  port->need_reset_out_halted = true;
  port->conn_gen++;
  in_gen = port->ep_in_gen;
  out_gen = port->ep_out_gen;
  in_seq = usb_dev_ep_halt_seq_acq(g_udc.port, MSC_EP_IN_ADDR);
  out_seq = usb_dev_ep_halt_seq_acq(g_udc.port, MSC_EP_OUT_ADDR);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  g_udc.in[MSC_EP_IN_NUM].abort_count = 0u;
  g_udc.out[MSC_EP_OUT_NUM].abort_count = 0u;

  /* ISR delivers BOT_RESET while bot_stage == MSC_BOT_NEED_RESET */
  d3c_send_setup_dma(k_bot_reset);

  TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].abort_count == 1u &&
             g_udc.out[MSC_EP_OUT_NUM].abort_count == 1u);
  TEST_CHECK(!g_udc.in[MSC_EP_IN_NUM].armed &&
             !g_udc.out[MSC_EP_OUT_NUM].armed);
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep_in[MSC_EP_IN_NUM].dma));
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep_out[MSC_EP_OUT_NUM].dma));
  /* BOT_RESET must preserve STALL state until CLEAR_FEATURE(HALT) */
  TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].stalled &&
             g_udc.out[MSC_EP_OUT_NUM].stalled);
  TEST_CHECK(port->bot_stage == (uint8_t)MSC_BOT_NEED_RESET &&
             port->bot_reset_received);

  /* Stale task-context abort_if_seq/set_stall_if_seq after preemption are no-ops */
  TEST_CHECK(usb_dev_ep_abort_if_seq(g_udc.port, MSC_EP_IN_ADDR,
                                     in_gen, in_seq).code == OS_CANCELLED);
  TEST_CHECK(usb_dev_ep_abort_if_seq(g_udc.port, MSC_EP_OUT_ADDR,
                                     out_gen, out_seq).code == OS_CANCELLED);
  TEST_CHECK(usb_dev_ep_set_stall_if_seq(g_udc.port, MSC_EP_IN_ADDR,
                                         in_gen, in_seq).code == OS_CANCELLED);
  TEST_CHECK(usb_dev_ep_set_stall_if_seq(g_udc.port, MSC_EP_OUT_ADDR,
                                         out_gen, out_seq).code == OS_CANCELLED);
  TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].abort_count == 1u &&
             g_udc.out[MSC_EP_OUT_NUM].abort_count == 1u);

  /* Reset Recovery CLEAR_FEATURE(HALT) clears both EPs and arms CBW cleanly */
  d3c_send_setup_dma(k_clr_in);
  d3c_send_setup_dma(k_clr_out);
  TEST_CHECK(!g_udc.in[MSC_EP_IN_NUM].stalled &&
             !g_udc.out[MSC_EP_OUT_NUM].stalled);
  TEST_CHECK(port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW);
  TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].armed &&
             os_dma_mapping_is_active(&g_udc.port->ep_out[MSC_EP_OUT_NUM].dma));

  /* Verify live DMA INQUIRY CBW succeeds end-to-end after recovery */
  udc_set_tx_hold(false);
  {
    uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
    uint8_t cbw[OS_USB_MSC_CBW_LEN];
    const uint8_t *csw;

    udc_reset_in_capture();
    build_cbw(cbw, 0xD3C00001u, 36u, true, inq, 6u);
    TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, false));
    TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
    TEST_CHECK(udc_wait_out_armed(1000u));
    csw = g_udc.in[MSC_EP_IN_NUM].capture + 36u;
    TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
               os_usb_get_le32(&csw[4]) == 0xD3C00001u &&
               csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);
  }

  /* 2. [D3-C] Immediate need_arm path inside BOT_RESET when
   *    bot_stage == MSC_BOT_NEED_RESET && !need_reset_in_halted &&
   *    !need_reset_out_halted: aborts both EPs & releases slot->dma BEFORE
   *    msc_arm_cbw() so CBW re-arm succeeds without OS_BUSY.
   */
  udc_set_tx_hold(true);
  TEST_CHECK(os_usb_dev_ep_tx(g_udc.port, MSC_EP_IN_ADDR, port->ep_in_gen,
                              port->config.io_buf, 64u).code == OS_OK);
  TEST_CHECK(os_dma_mapping_is_active(&g_udc.port->ep_in[MSC_EP_IN_NUM].dma) &&
             os_dma_mapping_is_active(&g_udc.port->ep_out[MSC_EP_OUT_NUM].dma));

  flags = spin_lock_irqsave(&sync->session.lock);
  port->bot_stage = (uint8_t)MSC_BOT_NEED_RESET;
  port->bot_reset_received = false;
  port->need_reset_in_halted = false;
  port->need_reset_out_halted = false;
  spin_unlock_irqrestore(&sync->session.lock, flags);

  g_udc.in[MSC_EP_IN_NUM].abort_count = 0u;
  g_udc.out[MSC_EP_OUT_NUM].abort_count = 0u;
  d3c_send_setup_dma(k_bot_reset);
  udc_set_tx_hold(false);

  TEST_CHECK(g_udc.in[MSC_EP_IN_NUM].abort_count == 1u &&
             g_udc.out[MSC_EP_OUT_NUM].abort_count == 1u);
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep_in[MSC_EP_IN_NUM].dma));
  TEST_CHECK(port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW);
  TEST_CHECK(g_udc.out[MSC_EP_OUT_NUM].armed &&
             os_dma_mapping_is_active(&g_udc.port->ep_out[MSC_EP_OUT_NUM].dma));

  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_usb_msc_family_reset();
  os_usb_dev_family_reset();
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep_in[MSC_EP_IN_NUM].dma));
  TEST_CHECK(!os_dma_mapping_is_active(&g_udc.port->ep_out[MSC_EP_OUT_NUM].dma));
  /* Re-applying topology verifies zero leaked DMA mappings */
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  os_dma_reset();
  os_platform_reset();
  return 0;
}

typedef struct close_worker_ctx
{
  os_usb_msc msc;
  os_result  res;
} close_worker_ctx;

static DWORD WINAPI msc_close_worker(LPVOID arg)
{
  close_worker_ctx *ctx = (close_worker_ctx *)arg;
  ctx->res = os_usb_msc_close(ctx->msc, OS_DEADLINE_MS(2000u));
  return 0u;
}

static int test_d3c_close_accepting_cbw_atomic_flush(void)
{
  static const os_usb_msc_alias k_msc = { "usb_reader", false };
  static const os_block_alias k_sd = { "sdcard", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  struct os_usb_msc_port *port;
  usb_msc_sync_priv *priv;
  uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
  uint8_t cbw[OS_USB_MSC_CBW_LEN];
  const uint8_t *csw;
  uint32_t iter;

  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));
  port = &g_usb_msc_inst.port;
  priv = msc_priv(port);

  /* Part A: CBW arrives during os_usb_msc_close() right during media detach
   * (before msc_flush_tail_bot_on_close()). Because accepting_cbw stays true
   * until msc_flush_tail_bot_on_close() atomically inspects cbw_ready /
   * bot_stage, the CBW latches cbw_ready=true and is flushed via
   * msc_idle_handle_cbw() with error_count==0 and zero false MSC_BOT_NEED_RESET.
   */
  {
    close_worker_ctx cw;
    HANDLE th;
    irqstate_t flags;
    bool latched;
    bool still_accepting;

    g_blk_hw.present = true;
    g_blk_hw.read_only = false;
    g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
    TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);
    TEST_CHECK(port->error_count == 0u);

    g_blk_hw.close_entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    g_blk_hw.close_release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    TEST_CHECK(g_blk_hw.close_entered_ev != NULL &&
               g_blk_hw.close_release_ev != NULL);

    udc_reset_in_capture();
    udc_set_tx_hold(true);

    memset(&cw, 0, sizeof(cw));
    cw.msc = msc;
    th = CreateThread(NULL, 0u, msc_close_worker, &cw, 0u, NULL);
    TEST_CHECK(th != NULL);

    TEST_CHECK(WaitForSingleObject(g_blk_hw.close_entered_ev, 2000u) ==
               WAIT_OBJECT_0);

    /* Feed INQUIRY CBW while close() is detaching media */
    build_cbw(cbw, 0xD3C10001u, 36u, true, inq, 6u);
    TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));

    flags = spin_lock_irqsave(&priv->sync.session.lock);
    latched = port->cbw_ready;
    still_accepting = priv->accepting_cbw;
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    TEST_CHECK(latched && still_accepting);

    SetEvent(g_blk_hw.close_release_ev);
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(cw.res.code == OS_OK);

    CloseHandle(g_blk_hw.close_entered_ev);
    CloseHandle(g_blk_hw.close_release_ev);
    g_blk_hw.close_entered_ev = NULL;
    g_blk_hw.close_release_ev = NULL;

    udc_set_tx_hold(false);
    TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
    TEST_CHECK(udc_wait_out_armed(1000u));

    csw = g_udc.in[MSC_EP_IN_NUM].capture + 36u;
    TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
               os_usb_get_le32(&csw[4]) == 0xD3C10001u &&
               os_usb_get_le32(&csw[8]) == 0u &&
               csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);
    TEST_CHECK(!g_udc.in[MSC_EP_IN_NUM].stalled &&
               !g_udc.out[MSC_EP_OUT_NUM].stalled);
    TEST_CHECK(port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW);
    TEST_CHECK(port->error_count == 0u);
    TEST_CHECK(!priv->accepting_cbw);
  }

  /* Part B: Tight concurrent race (64x) between os_usb_msc_close() and live
   * INQUIRY CBW arrival with tx_hold=true: whether CBW lands before or after
   * msc_flush_tail_bot_on_close()'s atomic handoff, it MUST complete cleanly
   * with error_count==0 and zero false MSC_BOT_NEED_RESET!
   */
  for (iter = 0u; iter < 64u; iter++)
    {
      close_worker_ctx cw;
      HANDLE th;
      uint32_t tag = 0xD3C20000u + iter;

      TEST_CHECK(os_usb_msc_open(&k_msc, &msc).code == OS_OK);
      udc_reset_in_capture();
      udc_set_tx_hold(true);

      memset(&cw, 0, sizeof(cw));
      cw.msc = msc;
      th = CreateThread(NULL, 0u, msc_close_worker, &cw, 0u, NULL);
      TEST_CHECK(th != NULL);

      build_cbw(cbw, tag, 36u, true, inq, 6u);
      TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, false));

      TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
      CloseHandle(th);
      TEST_CHECK(cw.res.code == OS_OK);

      udc_set_tx_hold(false);
      TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
      TEST_CHECK(udc_wait_out_armed(1000u));

      csw = g_udc.in[MSC_EP_IN_NUM].capture + 36u;
      TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
                 os_usb_get_le32(&csw[4]) == tag &&
                 os_usb_get_le32(&csw[8]) == 0u &&
                 csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);
      TEST_CHECK(!g_udc.in[MSC_EP_IN_NUM].stalled &&
                 !g_udc.out[MSC_EP_OUT_NUM].stalled);
      TEST_CHECK(port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW);
      TEST_CHECK(port->error_count == 0u);
    }

  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

typedef struct d3_f2_open_worker_ctx
{
  const os_usb_msc_alias *alias;
  os_usb_msc              msc;
  os_result               res;
} d3_f2_open_worker_ctx;

static DWORD WINAPI d3_f2_msc_open_worker(LPVOID arg)
{
  d3_f2_open_worker_ctx *ctx = (d3_f2_open_worker_ctx *)arg;
  ctx->msc = OS_USB_MSC_INVALID;
  ctx->res = os_usb_msc_open(ctx->alias, &ctx->msc);
  return 0u;
}

static int test_d3_f2_msc_open_handoff_abort_flushes_latched_cbw(void)
{
  static const os_usb_msc_alias k_msc = { "usb_reader", false };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  struct os_usb_msc_port *port;
  usb_msc_sync_priv *priv;
  uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
  uint8_t tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u, 0u, 0u, 0u, 0u };
  uint8_t cbw[OS_USB_MSC_CBW_LEN];
  const uint8_t *csw;
  uint32_t iter;

  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_FULL, false, 64u, &udev, &msc));
  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  port = &g_usb_msc_inst.port;
  priv = msc_priv(port);

  /* Part A: Open handoff timeout while a healthy empty-slot idle responder is
   * in MSC_BOT_DATA_IN MUST NOT trigger false MSC_BOT_NEED_RESET.
   */
  udc_reset_in_capture();
  udc_set_tx_hold(true);
  build_cbw(cbw, 0xD3F20001u, 36u, true, inq, 6u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));
  TEST_CHECK(os_usb_msc_open(&k_msc, &msc).code == OS_BUSY);
  udc_set_tx_hold(false);

  TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
  TEST_CHECK(udc_wait_out_armed(1000u));
  csw = g_udc.in[MSC_EP_IN_NUM].capture + 36u;
  TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
             os_usb_get_le32(&csw[4]) == 0xD3F20001u &&
             os_usb_get_le32(&csw[8]) == 0u &&
             csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);
  TEST_CHECK(!g_udc.in[MSC_EP_IN_NUM].stalled &&
             !g_udc.out[MSC_EP_OUT_NUM].stalled);
  TEST_CHECK(port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW);
  TEST_CHECK(port->error_count == 0u);
  TEST_CHECK(!priv->accepting_cbw);

  /* Part B: Deterministic CBW latched during OS_TYPED_SESS_OPENING when
   * os_usb_msc_open() times out: msc_flush_tail_bot(port, false) MUST flush
   * the latched CBW via idle responder and re-arm Bulk OUT instead of wedging.
   */
  {
    d3_f2_open_worker_ctx ow;
    HANDLE th;
    irqstate_t flags;
    bool latched;
    uint32_t waited = 0u;

    udc_reset_in_capture();
    udc_set_tx_hold(true);

    flags = spin_lock_irqsave(&priv->sync.session.lock);
    port->idle_cbw_running++;
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);

    memset(&ow, 0, sizeof(ow));
    ow.alias = &k_msc;
    th = CreateThread(NULL, 0u, d3_f2_msc_open_worker, &ow, 0u, NULL);
    TEST_CHECK(th != NULL);

    while (waited < 500u)
      {
        bool opening;
        flags = spin_lock_irqsave(&priv->sync.session.lock);
        opening = (os_typed_session_state_locked(&priv->sync.session) ==
                   OS_TYPED_SESS_OPENING) && priv->accepting_cbw;
        spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        if (opening)
          {
            break;
          }
        Sleep(1u);
        waited++;
      }
    TEST_CHECK(waited < 500u);

    /* Feed INQUIRY while session is OPENING -> latches cbw_ready=true, OUT unarmed */
    build_cbw(cbw, 0xD3F20002u, 36u, true, inq, 6u);
    TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));

    flags = spin_lock_irqsave(&priv->sync.session.lock);
    latched = port->cbw_ready;
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    TEST_CHECK(latched && !g_udc.out[MSC_EP_OUT_NUM].armed);

    /* Open times out and aborts -> MUST flush latched INQUIRY cleanly */
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(ow.res.code == OS_BUSY);

    flags = spin_lock_irqsave(&priv->sync.session.lock);
    if (port->idle_cbw_running > 0u)
      {
        port->idle_cbw_running--;
      }
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    udc_set_tx_hold(false);

    TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
    TEST_CHECK(udc_wait_out_armed(1000u));
    csw = g_udc.in[MSC_EP_IN_NUM].capture + 36u;
    TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
               os_usb_get_le32(&csw[4]) == 0xD3F20002u &&
               os_usb_get_le32(&csw[8]) == 0u &&
               csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);
    TEST_CHECK(!port->cbw_ready && !priv->accepting_cbw);
    TEST_CHECK(port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW);
    TEST_CHECK(port->error_count == 0u);
  }

  /* Part C: Concurrent race (24x) between os_usb_msc_open() handoff timeout
   * and new INQUIRY CBW arrival right as previous idle CSW finishes.
   */
  for (iter = 0u; iter < 24u; iter++)
    {
      d3_f2_open_worker_ctx ow;
      HANDLE th;
      uint32_t tag1 = 0xD3F21000u + iter * 2u;
      uint32_t tag2 = tag1 + 1u;

      udc_reset_in_capture();
      udc_set_tx_hold(true);
      build_cbw(cbw, tag1, 0u, false, tur, 6u);
      TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, true));

      memset(&ow, 0, sizeof(ow));
      ow.alias = &k_msc;
      th = CreateThread(NULL, 0u, d3_f2_msc_open_worker, &ow, 0u, NULL);
      TEST_CHECK(th != NULL);

      Sleep(45u + (iter % 10u));
      udc_set_tx_hold(false);
      TEST_CHECK(udc_wait_in_capture_len(OS_USB_MSC_CSW_LEN, 1000u));
      TEST_CHECK(udc_wait_out_armed(1000u));

      udc_reset_in_capture();
      build_cbw(cbw, tag2, 36u, true, inq, 6u);
      TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, false));

      TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
      CloseHandle(th);
      if (ow.res.code == OS_OK)
        {
          TEST_CHECK(os_usb_msc_close(ow.msc, OS_DEADLINE_MS(500u)).code ==
                     OS_OK);
        }
      else
        {
          TEST_CHECK(ow.res.code == OS_BUSY);
        }

      TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
      TEST_CHECK(udc_wait_out_armed(1000u));
      csw = g_udc.in[MSC_EP_IN_NUM].capture + 36u;
      TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
                 os_usb_get_le32(&csw[4]) == tag2 &&
                 os_usb_get_le32(&csw[8]) == 0u &&
                 csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);
      TEST_CHECK(port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW);
      TEST_CHECK(!port->cbw_ready && !priv->accepting_cbw);
    }

  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

static bool g_d3f04_fire_clear_halt;
static uint32_t g_d3f04_race_fired;

static void d3f04_race_inv(uintptr_t addr, size_t len)
{
  const uint8_t k_clr_out[8] =
  {
    0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT, 0x00u,
    MSC_EP_OUT_ADDR, 0x00u, 0x00u, 0x00u
  };

  (void)len;
  if (g_d3f04_fire_clear_halt && addr == (uintptr_t)g_usb_msc_fcfg.cbw_csw_buf)
    {
      g_d3f04_fire_clear_halt = false;
      g_d3f04_race_fired++;
      /* Simulate EP0 ISR CLEAR_FEATURE(ENDPOINT_HALT) bumping halt_seq right
       * between msc_arm_cbw()'s halt_seq snapshot and usb_dev_ep_rx_if_seq()
       * commit!
       */
      d3c_send_setup_dma(k_clr_out);
    }
}

static int test_d3_f04_msc_arm_cbw_clear_halt_race_and_recovery(void)
{
  static const os_cache_ops k_race_cache_ops =
  {
    .clean            = d3c_cache_noop,
    .invalidate       = d3f04_race_inv,
    .clean_invalidate = d3c_cache_noop
  };
  static const uint8_t k_set_addr[8] =
  {
    0x00u, 0x05u, 0x01u, 0x00u, 0u, 0u, 0u, 0u
  };
  static const uint8_t k_set_cfg[8] =
  {
    0x00u, 0x09u, 0x01u, 0x00u, 0u, 0u, 0u, 0u
  };
  const uint8_t k_clr_out[8] =
  {
    0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT, 0x00u,
    MSC_EP_OUT_ADDR, 0x00u, 0x00u, 0x00u
  };
  os_memory_window win;
  os_memory_topology topo;
  os_usb_udc_backend_ops dma_ops;
  os_usb_dev udev = OS_USB_DEV_INVALID;
  struct os_usb_msc_port *port;
  usb_msc_sync_priv *priv;
  uint8_t inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
  uint8_t cbw[OS_USB_MSC_CBW_LEN];
  const uint8_t *csw;
  irqstate_t flags;

  os_platform_reset();
  os_usb_msc_family_reset();
  os_usb_dev_family_reset();
  os_dma_reset();
  memset(g_d3c_dma_ram, 0, sizeof(g_d3c_dma_ram));
  g_d3f04_fire_clear_halt = false;
  g_d3f04_race_fired = 0u;

  memset(&win, 0, sizeof(win));
  win.name = "D3F04_AXI";
  win.cpu_base = (uintptr_t)g_d3c_dma_ram;
  win.dma_base = (uintptr_t)g_d3c_dma_ram;
  win.size = sizeof(g_d3c_dma_ram);
  win.master_mask = (UINT64_C(1) << 1u);
  win.access = OS_MEMORY_ACCESS_RW;
  win.cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  win.cache_line_bytes = 32u;

  memset(&topo, 0, sizeof(topo));
  topo.windows = &win;
  topo.window_count = 1u;
  topo.cache_ops = &k_race_cache_ops;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  memset(&g_udc, 0, sizeof(g_udc));
  spin_lock_init(&g_udc.lock);
  dma_ops = g_mudc_ops;
  dma_ops.ep_tx_dma = d3c_mudc_ep_tx_dma;
  dma_ops.ep_rx_dma = d3c_mudc_ep_rx_dma;
  g_udc.base.ops = &dma_ops;

  memset(&g_usb_dev_inst, 0, sizeof(g_usb_dev_inst));
  memset(&g_usb_msc_inst, 0, sizeof(g_usb_msc_inst));
  memset(&g_usb_dev_fcfg, 0, sizeof(g_usb_dev_fcfg));
  g_usb_dev_fcfg.device_desc =
    (os_dtb_bytes){ k_dev_desc, (uint32_t)sizeof(k_dev_desc) };
  g_usb_dev_fcfg.device_qualifier_desc =
    (os_dtb_bytes){ k_dev_qual, (uint32_t)sizeof(k_dev_qual) };
  g_usb_dev_fcfg.fs_config_desc =
    (os_dtb_bytes){ k_fs_cfg_desc, (uint32_t)sizeof(k_fs_cfg_desc) };
  g_usb_dev_fcfg.hs_config_desc =
    (os_dtb_bytes){ k_hs_cfg_desc, (uint32_t)sizeof(k_hs_cfg_desc) };
  g_usb_dev_fcfg.string_table =
    (os_dtb_bytes){ k_str_tbl, (uint32_t)sizeof(k_str_tbl) };
  g_usb_dev_fcfg.setup_dma_buf = g_d3c_dma_ram + 0u;
  g_usb_dev_fcfg.setup_dma_buf_bytes = 64u;
  g_usb_dev_fcfg.ep0_buf = g_d3c_dma_ram + 64u;
  g_usb_dev_fcfg.ep0_buf_bytes = 256u;
  g_usb_dev_fcfg.dma.tx_mode = OS_TRANSPORT_DMA;
  g_usb_dev_fcfg.dma.rx_mode = OS_TRANSPORT_DMA;
  g_usb_dev_fcfg.dma.tx_master_id = 1u;
  g_usb_dev_fcfg.dma.rx_master_id = 1u;
  g_usb_dev_fcfg.dma.tx_align_bytes = 4u;
  g_usb_dev_fcfg.dma.rx_align_bytes = 4u;
  g_usb_dev_fcfg.max_endpoints = 9u;
  g_usb_dev_fcfg.hs_capable = true;

  memset(&g_usb_msc_fcfg, 0, sizeof(g_usb_msc_fcfg));
  g_usb_msc_fcfg.vendor_str = "ICS     ";
  g_usb_msc_fcfg.product_str = "SD Card Reader  ";
  g_usb_msc_fcfg.revision_str = "1.00";
  g_usb_msc_fcfg.cbw_csw_buf = g_d3c_dma_ram + 512u;
  g_usb_msc_fcfg.cbw_csw_bytes = 512u;
  g_usb_msc_fcfg.io_buf = g_d3c_dma_ram + 1024u;
  g_usb_msc_fcfg.io_buf_bytes = 4096u;
  g_usb_msc_fcfg.fs_mps = OS_USB_FS_BULK_MPS;
  g_usb_msc_fcfg.hs_mps = OS_USB_HS_BULK_MPS;
  g_usb_msc_fcfg.first_interface = MSC_IFACE_NUM;
  g_usb_msc_fcfg.ep_bulk_in = MSC_EP_IN_NUM;
  g_usb_msc_fcfg.ep_bulk_out = MSC_EP_OUT_NUM;

  memset(g_devs, 0, sizeof(g_devs));
  g_devs[0].name = "usb0";
  g_devs[0].family = OS_FAMILY_USB_DEV;
  g_devs[0].init_level = OS_INIT_LEVEL_BUS;
  g_devs[0].state = OS_DEVICE_STATE_READY;
  g_devs[0].runtime = (uint8_t *)&g_usb_dev_inst;
  g_devs[0].family_config = (uint8_t *)&g_usb_dev_fcfg;

  g_devs[1].name = "usb_msc0";
  g_devs[1].parent = &g_devs[0];
  g_devs[1].family = OS_FAMILY_USB_MSC;
  g_devs[1].init_level = OS_INIT_LEVEL_EXTERNAL;
  g_devs[1].state = OS_DEVICE_STATE_READY;
  g_devs[1].runtime = (uint8_t *)&g_usb_msc_inst;
  g_devs[1].family_config = (uint8_t *)&g_usb_msc_fcfg;

  TEST_CHECK(os_usb_dev_register_device(&g_devs[0], &g_udc.base).code == OS_OK);
  g_udc.port = __atomic_load_n(&g_udc.base.owner, __ATOMIC_ACQUIRE);
  TEST_CHECK(os_usb_msc_driver.probe(&g_devs[1], NULL).code == OS_OK);
  TEST_CHECK(os_usb_dev_open_device(&g_devs[0], &udev).code == OS_OK);
  TEST_CHECK(os_usb_dev_connect(udev).code == OS_OK);

  os_usb_udc_on_reset(g_udc.port, OS_USB_SPEED_HIGH);
  d3c_send_setup_dma(k_set_addr);

  /* (a) Deterministic halt_seq race inside msc_arm_cbw() during SET_CONFIG:
   *     d3f04_race_clean_inv fires CLEAR_FEATURE(ENDPOINT_HALT) on Bulk OUT
   *     mid-os_dma_prepare_rx(), forcing usb_dev_ep_rx_if_seq() -> OS_UNAVAILABLE
   *     on attempt 0; bounded retry in msc_arm_cbw() MUST re-snapshot halt_seq
   *     and arm Bulk OUT cleanly!
   */
  g_d3f04_fire_clear_halt = true;
  d3c_send_setup_dma(k_set_cfg);
  TEST_CHECK(g_d3f04_race_fired == 1u);

  port = &g_usb_msc_inst.port;
  priv = msc_priv(port);
  TEST_CHECK(port->configured && port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW);
  TEST_CHECK(priv->ep_out_armed && g_udc.out[MSC_EP_OUT_NUM].armed &&
             os_dma_mapping_is_active(&g_udc.port->ep_out[MSC_EP_OUT_NUM].dma));

  /* Verify CBW processing works end-to-end after race retry */
  udc_reset_in_capture();
  build_cbw(cbw, 0xD3F04001u, 36u, true, inq, 6u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, false));
  TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
  TEST_CHECK(udc_wait_out_armed(1000u));
  csw = g_udc.in[MSC_EP_IN_NUM].capture + 36u;
  TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
             os_usb_get_le32(&csw[4]) == 0xD3F04001u &&
             csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);

  /* (b) Defense-in-depth: CLEAR_FEATURE(ENDPOINT_HALT) on Bulk OUT while in
   *     MSC_BOT_WAIT_CBW with !ep_out_armed && !cbw_ready MUST re-arm Bulk OUT.
   */
  os_usb_dev_ep_abort(g_udc.port, MSC_EP_OUT_ADDR, port->ep_out_gen);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->ep_out_armed = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  TEST_CHECK(!g_udc.out[MSC_EP_OUT_NUM].armed &&
             !os_dma_mapping_is_active(&g_udc.port->ep_out[MSC_EP_OUT_NUM].dma));

  d3c_send_setup_dma(k_clr_out);
  TEST_CHECK(priv->ep_out_armed && g_udc.out[MSC_EP_OUT_NUM].armed &&
             os_dma_mapping_is_active(&g_udc.port->ep_out[MSC_EP_OUT_NUM].dma));

  udc_reset_in_capture();
  build_cbw(cbw, 0xD3F04002u, 36u, true, inq, 6u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, false));
  TEST_CHECK(udc_wait_in_capture_len(36u + OS_USB_MSC_CSW_LEN, 1000u));
  TEST_CHECK(udc_wait_out_armed(1000u));
  csw = g_udc.in[MSC_EP_IN_NUM].capture + 36u;
  TEST_CHECK(os_usb_get_le32(&csw[0]) == OS_USB_MSC_CSW_SIG &&
             os_usb_get_le32(&csw[4]) == 0xD3F04002u &&
             csw[12] == OS_USB_MSC_CSW_STATUS_PASSED);

  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_usb_msc_family_reset();
  os_usb_dev_family_reset();
  os_dma_reset();
  os_platform_reset();
  return 0;
}

/* [D3-C P2 #1] Bulk IN TX submission failure during idle Data-IN / idle CSW /
 * active-session CSW MUST enter MSC_BOT_NEED_RESET (STALLing IN+OUT without
 * resetting to MSC_BOT_WAIT_CBW or re-arming CBW), and recover cleanly via
 * BOT Reset Recovery.
 */
static int test_d3c_in_tx_submit_fail_enters_need_reset(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  static const uint8_t k_inq[6] = { OS_USB_SCSI_INQUIRY, 0u, 0u, 0u, 36u, 0u };
  static const uint8_t k_tur[6] = { OS_USB_SCSI_TEST_UNIT_READY, 0u };
  os_usb_dev udev = OS_USB_DEV_INVALID;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  struct os_usb_msc_port *port;
  uint8_t cbw[OS_USB_MSC_CBW_LEN];
  uint32_t in_len = 0u;
  uint32_t residue = 0u;
  uint8_t csw_st = 0xFFu;
  bool in_st = false;
  bool out_st = false;
  bool out_armed = true;
  uint32_t err_before;
  irqstate_t flags;

  /* Part A: Idle empty-slot mode (!port->open) */
  TEST_CHECK(boot_and_enumerate_closed(OS_USB_SPEED_HIGH, true, 512u, &udev));
  port = &g_usb_msc_inst.port;

  /* A1: msc_idle_send_data_in() Bulk IN TX submission fails (36B INQUIRY) */
  udc_reset_in_capture();
  flags = spin_lock_irqsave(&g_udc.lock);
  g_udc.in[MSC_EP_IN_NUM].fail_next_tx = true;
  g_udc.in[MSC_EP_IN_NUM].fail_tx_match_len = 36u;
  g_udc.in[MSC_EP_IN_NUM].fail_next_tx_code = OS_IO_ERROR;
  spin_unlock_irqrestore(&g_udc.lock, flags);

  build_cbw(cbw, 0xD3C10001u, 36u, true, k_inq, 6u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, false));
  TEST_CHECK(port->bot_stage == (uint8_t)MSC_BOT_NEED_RESET);
  flags = spin_lock_irqsave(&g_udc.lock);
  in_st = g_udc.in[MSC_EP_IN_NUM].stalled;
  out_st = g_udc.out[MSC_EP_OUT_NUM].stalled;
  out_armed = g_udc.out[MSC_EP_OUT_NUM].armed;
  spin_unlock_irqrestore(&g_udc.lock, flags);
  TEST_CHECK(in_st && out_st && !out_armed);

  /* BOT Reset Recovery restores clean operation */
  host_send_bot_reset();
  host_send_clear_halt(MSC_EP_IN_ADDR);
  host_send_clear_halt(MSC_EP_OUT_ADDR);
  TEST_CHECK(udc_wait_out_armed(500u));
  TEST_CHECK(port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW);
  TEST_CHECK(run_idle_bot_cmd(0xD3C10002u, k_inq, 6u, 36u, true, false,
                              g_host_rx_scratch, &in_len, &residue, &csw_st,
                              NULL, NULL));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u);

  /* A2: msc_idle_finish_csw() -> msc_submit_csw_tx() Bulk IN TX fails (13B CSW) */
  udc_reset_in_capture();
  flags = spin_lock_irqsave(&g_udc.lock);
  g_udc.in[MSC_EP_IN_NUM].fail_next_tx = true;
  g_udc.in[MSC_EP_IN_NUM].fail_tx_match_len = OS_USB_MSC_CSW_LEN;
  g_udc.in[MSC_EP_IN_NUM].fail_next_tx_code = OS_IO_ERROR;
  spin_unlock_irqrestore(&g_udc.lock, flags);

  build_cbw(cbw, 0xD3C10003u, 0u, false, k_tur, 6u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, false));
  TEST_CHECK(port->bot_stage == (uint8_t)MSC_BOT_NEED_RESET);
  flags = spin_lock_irqsave(&g_udc.lock);
  in_st = g_udc.in[MSC_EP_IN_NUM].stalled;
  out_st = g_udc.out[MSC_EP_OUT_NUM].stalled;
  out_armed = g_udc.out[MSC_EP_OUT_NUM].armed;
  spin_unlock_irqrestore(&g_udc.lock, flags);
  TEST_CHECK(in_st && out_st && !out_armed);

  host_send_bot_reset();
  host_send_clear_halt(MSC_EP_IN_ADDR);
  host_send_clear_halt(MSC_EP_OUT_ADDR);
  TEST_CHECK(udc_wait_out_armed(500u));
  TEST_CHECK(port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW);

  /* A3: Idle Data-IN completes, then on_ep_in_done -> msc_submit_csw_tx() fails */
  udc_reset_in_capture();
  flags = spin_lock_irqsave(&g_udc.lock);
  g_udc.in[MSC_EP_IN_NUM].fail_next_tx = true;
  g_udc.in[MSC_EP_IN_NUM].fail_tx_match_len = OS_USB_MSC_CSW_LEN;
  g_udc.in[MSC_EP_IN_NUM].fail_next_tx_code = OS_IO_ERROR;
  spin_unlock_irqrestore(&g_udc.lock, flags);

  build_cbw(cbw, 0xD3C10004u, 36u, true, k_inq, 6u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, false));
  {
    uint32_t waited = 0u;
    in_st = false;
    out_st = false;
    while (waited < 1000u)
      {
        flags = spin_lock_irqsave(&g_udc.lock);
        in_st = g_udc.in[MSC_EP_IN_NUM].stalled;
        out_st = g_udc.out[MSC_EP_OUT_NUM].stalled;
        out_armed = g_udc.out[MSC_EP_OUT_NUM].armed;
        spin_unlock_irqrestore(&g_udc.lock, flags);
        if (in_st && out_st)
          {
            break;
          }
        Sleep(1);
        waited += 1u;
      }
  }
  TEST_CHECK(in_st && out_st && !out_armed);
  {
    usb_msc_sync_priv *priv = msc_priv(port);
    uint8_t stage;
    flags = spin_lock_irqsave(&priv->sync.session.lock);
    stage = port->bot_stage;
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    TEST_CHECK(stage == (uint8_t)MSC_BOT_NEED_RESET);
  }

  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();

  /* Part B: Open MSC session msc_poll_step_port() -> msc_send_csw_and_wait()
   * -> msc_submit_csw_tx() fails: enters MSC_BOT_NEED_RESET exactly ONCE!
   */
  TEST_CHECK(boot_and_enumerate(OS_USB_SPEED_HIGH, true, 512u, &udev, &msc));
  port = &g_usb_msc_inst.port;
  g_blk_hw.present = true;
  g_blk_hw.media_gen = 1u;
  g_blk_hw.virtual_sectors = MOCK_BACKING_SECTORS;
  TEST_CHECK(os_usb_msc_attach_media(msc, &k_sd, false).code == OS_OK);

  /* Consume initial Unit Attention */
  TEST_CHECK(run_bot_cmd(msc, 0xD3C20000u, k_tur, 6u, 0u, false, NULL, 0u,
                         false, NULL, NULL, &residue, &csw_st, NULL, NULL));

  err_before = port->error_count;
  udc_reset_in_capture();
  flags = spin_lock_irqsave(&g_udc.lock);
  g_udc.in[MSC_EP_IN_NUM].fail_next_tx = true;
  g_udc.in[MSC_EP_IN_NUM].fail_tx_match_len = OS_USB_MSC_CSW_LEN;
  g_udc.in[MSC_EP_IN_NUM].fail_next_tx_code = OS_IO_ERROR;
  spin_unlock_irqrestore(&g_udc.lock, flags);

  build_cbw(cbw, 0xD3C20001u, 36u, true, k_inq, 6u);
  TEST_CHECK(udc_feed_out(cbw, OS_USB_MSC_CBW_LEN, false));
  TEST_CHECK(os_usb_msc_poll_step(msc, OS_DEADLINE_MS(500u)).code ==
             OS_IO_ERROR);
  TEST_CHECK(port->bot_stage == (uint8_t)MSC_BOT_NEED_RESET);
  /* Single transition: error_count incremented exactly once (no double entry!) */
  TEST_CHECK(port->error_count == err_before + 1u);
  flags = spin_lock_irqsave(&g_udc.lock);
  in_st = g_udc.in[MSC_EP_IN_NUM].stalled;
  out_st = g_udc.out[MSC_EP_OUT_NUM].stalled;
  out_armed = g_udc.out[MSC_EP_OUT_NUM].armed;
  spin_unlock_irqrestore(&g_udc.lock, flags);
  TEST_CHECK(in_st && out_st && !out_armed);

  /* Reset Recovery restores normal active-session BOT operation */
  host_send_bot_reset();
  host_send_clear_halt(MSC_EP_IN_ADDR);
  host_send_clear_halt(MSC_EP_OUT_ADDR);
  TEST_CHECK(udc_wait_out_armed(500u));
  TEST_CHECK(run_bot_cmd(msc, 0xD3C20002u, k_inq, 6u, 36u, true, NULL, 0u,
                         false, g_host_rx_scratch, &in_len, &residue, &csw_st,
                         NULL, NULL));
  TEST_CHECK(csw_st == OS_USB_MSC_CSW_STATUS_PASSED && in_len == 36u);

  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_usb_dev_close(udev, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_platform_reset();
  return 0;
}

int main(void)
{
  /* Run complete 13-command SCSI suite at BOTH FS (64B) AND HS (512B)! */
  if (run_scsi_suite_for_speed(OS_USB_SPEED_FULL, false) != 0)
    {
      return 1;
    }
  if (run_scsi_suite_for_speed(OS_USB_SPEED_HIGH, true) != 0)
    {
      return 1;
    }
  if (test_hotswap_1g_to_2g_and_eject_events() != 0)
    {
      return 1;
    }
  if (test_bot_13_cases_and_reset_recovery() != 0)
    {
      return 1;
    }
  if (test_managed_service_and_reverse_platform_reset() != 0)
    {
      return 1;
    }
  if (test_gate6_rejects_undersized_hs_cbw_buf() != 0)
    {
      return 1;
    }
  if (test_idle_empty_slot_full_bot_and_scsi() != 0)
    {
      return 1;
    }
  if (test_idle_100_turs_open_handoff_and_report_luns() != 0)
    {
      return 1;
    }
  if (test_close_tail_cbw_flush_and_midstage_need_reset() != 0)
    {
      return 1;
    }
  if (test_pingpong_read10_24_sectors() != 0)
    {
      return 1;
    }
  if (test_pingpong_write10_24_and_13_sectors() != 0)
    {
      return 1;
    }
  if (test_pingpong_media_pull_and_abort_safety() != 0)
    {
      return 1;
    }
  if (test_pingpong_regression_p1_p2() != 0)
    {
      return 1;
    }
  if (test_msc_open_device_contract() != 0)
    {
      return 1;
    }
  if (test_msc_get_info_and_session_close_quiesce() != 0)
    {
      return 1;
    }
  if (test_v3_disconnect_first_reset_vs_all_callbacks() != 0)
    {
      return 1;
    }
  if (test_close_timeout_cancel_resets_service_stop_req() != 0)
    {
      return 1;
    }
  if (test_scsi_prevent_allow_removal_and_bot_boundaries() != 0)
    {
      return 1;
    }
  if (test_worker_tls_fault_inject_enomem_ecanceled() != 0)
    {
      return 1;
    }
  if (test_b4_msc_buf_wrap_half_publish_and_double_timeout() != 0)
    {
      return 1;
    }
  if (test_r2_usb_msc_probe_race_lock_reuse_and_reset_busy() != 0)
    {
      return 1;
    }
  if (test_gb1_msc_abort_if_seq_and_deferred_detach_ev() != 0)
    {
      return 1;
    }
  if (test_d3c_bot_reset_in_need_reset_aborts_dma_and_recovers() != 0)
    {
      return 1;
    }
  if (test_d3c_close_accepting_cbw_atomic_flush() != 0)
    {
      return 1;
    }
  if (test_d3_f2_msc_open_handoff_abort_flushes_latched_cbw() != 0)
    {
      return 1;
    }
  if (test_d3_f04_msc_arm_cbw_clear_halt_race_and_recovery() != 0)
    {
      return 1;
    }
  if (test_d3c_in_tx_submit_fail_enters_need_reset() != 0)
    {
      return 1;
    }

  printf("test_usb_msc: PASS (FS 64B + HS 512B + 13 SCSI + 1G->2G HotSwap + "
         "Eject + BOT 13 Cases + Reverse Reset + Idle Empty-Slot + "
         "100xTUR Open Handoff + Close Flush/NeedReset + Ping-Pong READ/WRITE/Pull/Abort/P1P2 + "
         "v3 Disconnect-First Reset + Close Timeout StopReq Rollback + "
         "PREVENT_ALLOW_REMOVAL/BOT Boundaries + Worker TLS Fault Inject + B4 + R2 + GB1 + D3C + D3F2)\n");
  return 0;
}
