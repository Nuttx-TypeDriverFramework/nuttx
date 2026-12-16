#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <drivers/typed/block/block_internal.h>
#include <drivers/typed/core/internal.h>
#include <errno.h>
#include <host_fault_inject.h>
#include <nuttx/fs/fs.h>
#include <nuttx/fs/ioctl.h>
#include <nuttx/irq.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/backend/block_storage.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

_Static_assert(sizeof(os_block) == 4u, "os_block must be 4 bytes");
_Static_assert(sizeof(os_result) == 8u, "os_result must be 8 bytes");
_Static_assert(sizeof(blksize_t) == 2u, "blksize_t must be exact 2 bytes");
_Static_assert(sizeof(blkcnt_t) == 4u, "blkcnt_t must be exact 4 bytes");
_Static_assert((blkcnt_t)-1 > (blkcnt_t)0, "blkcnt_t must be unsigned");
_Static_assert(OS_FAMILY_BLOCK == 5u, "OS_FAMILY_BLOCK must equal 5u");
_Static_assert(OS_NO_MEDIA == 20u, "OS_NO_MEDIA must equal 20u");
_Static_assert(OS_MEDIA_CHANGED == 21u, "OS_MEDIA_CHANGED must equal 21u");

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

#define MOCK_SECTOR_BYTES  512u
#define MOCK_MAX_SECTORS   64u
#define MOCK_DISK_BYTES    (MOCK_SECTOR_BYTES * MOCK_MAX_SECTORS)

/* Static .bss buffers to strictly obey zero >=128B stack locals rule */
static _Alignas(64) uint8_t g_mock_disk[MOCK_DISK_BYTES];
static _Alignas(64) uint8_t g_tx_buf[MOCK_SECTOR_BYTES * 4u];
static _Alignas(64) uint8_t g_rx_buf[MOCK_SECTOR_BYTES * 4u];
static _Alignas(64) uint8_t g_worker_buf[MOCK_SECTOR_BYTES * 2u];
static _Alignas(64) uint8_t g_bounce_pool[2048];
static uint8_t              g_dtb_blob[8192];
static uint8_t              g_dtb_blob_b[8192];
static struct geometry      g_geo;
static os_block_dev         g_block_devs[2];
static os_platform_boot_desc g_boot_desc;

struct mock_clk_cfg
{
  uint32_t id;
};

struct mock_block_drv_cfg
{
  uint32_t slot_id;
};

static int32_t g_clk_active_count;
static uint32_t g_clk_enable_calls;
static uint32_t g_clk_disable_calls;

static os_result mock_clk_enable(const struct mock_clk_cfg *cfg)
{
  (void)cfg;
  g_clk_enable_calls++;
  g_clk_active_count++;
  return OS_RESULT_OK;
}

static os_result mock_clk_disable(const struct mock_clk_cfg *cfg)
{
  (void)cfg;
  g_clk_disable_calls++;
  g_clk_active_count--;
  return OS_RESULT_OK;
}

static os_result mock_clk_rate(const struct mock_clk_cfg *cfg, uint64_t *out)
{
  (void)cfg;
  *out = UINT64_C(200000000);
  return OS_RESULT_OK;
}

OS_CLOCK_PROVIDER(g_mock_clk_prov,
                  struct mock_clk_cfg,
                  mock_clk_enable,
                  mock_clk_disable,
                  mock_clk_rate);

typedef struct mock_block_hw
{
  os_block_backend base;
  const os_device_desc *dev;
  os_block_port *port;
  spinlock_t lock;
  uint64_t reported_sectors;
  uint32_t sector_bytes;
  uint32_t media_gen;
  bool card_present;
  bool read_only;
  bool supports_trim;
  bool removable;
  bool override_info_media_gen;
  uint32_t forced_info_media_gen;
  bool force_info_not_present;
  bool fail_next_get_info;
  uint32_t notify_during_open_events;
  volatile bool stall_read;
  volatile bool stall_bus_probe;
  volatile bool bus_probe_ignore_abort_status;
  bool          abort_called;
  volatile bool hold_abort;
  volatile bool abort_returns_io_error;
  volatile bool set_abort_called_at_abort_exit;
  volatile bool check_residual_abort_on_read;
  volatile bool clear_geometry_on_bus_probe;
  volatile bool in_write;
  volatile bool aborted_innocent_write;
  volatile int32_t clk_active_at_abort_exit;
  HANDLE read_entered_event;
  HANDLE abort_wake_event;
  HANDLE abort_entered_event;
  HANDLE abort_release_event;
  uint32_t open_calls;
  uint32_t close_calls;
  uint32_t abort_calls;
  uint32_t clear_abort_calls;
  uint32_t probe_calls;
  uint32_t probe_bus_xfer_calls;
  uint32_t probe_no_bus_calls;
  bool last_probe_allow_bus_xfer;
  os_deadline last_probe_deadline;
  uint32_t read_calls;
  uint32_t write_calls;
  uint32_t sync_calls;
  uint32_t trim_calls;
  uint64_t last_trim_start;
  uint64_t last_trim_count;
  volatile LONG active_bus_io;
  volatile LONG max_bus_io;
  volatile LONG bus_collision;
  volatile bool stress_yield;
} mock_block_hw;

static mock_block_hw g_mock_hw;

static inline bool mock_hw_abort_get(const mock_block_hw *hw)
{
  return __atomic_load_n(&hw->abort_called, __ATOMIC_ACQUIRE);
}

static inline void mock_hw_abort_set(mock_block_hw *hw, bool val)
{
  __atomic_store_n(&hw->abort_called, val, __ATOMIC_RELEASE);
}

static void mock_bus_enter(mock_block_hw *hw)
{
  LONG cur = InterlockedIncrement(&hw->active_bus_io);
  LONG prev_max;

  if (cur > 1)
    {
      InterlockedExchange(&hw->bus_collision, 1);
    }

  for (;;)
    {
      prev_max = InterlockedCompareExchange(&hw->max_bus_io, 0, 0);
      if (cur <= prev_max ||
          InterlockedCompareExchange(&hw->max_bus_io, cur, prev_max) == prev_max)
        {
          break;
        }
    }

  if (hw->stress_yield)
    {
      (void)SwitchToThread();
    }
}

static void mock_bus_leave(mock_block_hw *hw)
{
  InterlockedDecrement(&hw->active_bus_io);
}

static os_result mock_hw_open(os_block_backend *b,
                              os_deadline deadline,
                              uint32_t *out_media_gen)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  uint32_t pending_open_ev = 0u;
  irqstate_t flags;
  (void)deadline;

  if (hw->dev != NULL)
    {
      OS_TRY(os_device_clock_enable(hw->dev));
    }

  mock_bus_enter(hw);
  flags = spin_lock_irqsave(&hw->lock);
  hw->open_calls++;
  mock_hw_abort_set(hw, false);
  if (!hw->card_present)
    {
      spin_unlock_irqrestore(&hw->lock, flags);
      mock_bus_leave(hw);
      if (hw->dev != NULL)
        {
          os_device_clock_disable(hw->dev);
        }
      return os_typed_res(OS_NO_MEDIA, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  if (out_media_gen != NULL)
    {
      *out_media_gen = hw->media_gen;
    }
  pending_open_ev = hw->notify_during_open_events;
  spin_unlock_irqrestore(&hw->lock, flags);
  mock_bus_leave(hw);

  if (pending_open_ev != 0u && hw->port != NULL)
    {
      os_block_backend_notify_event(hw->port, pending_open_ev);
    }

  return OS_RESULT_OK;
}

static void mock_hw_close(os_block_backend *b)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  irqstate_t flags;

  mock_bus_enter(hw);
  flags = spin_lock_irqsave(&hw->lock);
  hw->close_calls++;
  spin_unlock_irqrestore(&hw->lock, flags);
  mock_bus_leave(hw);

  if (hw->dev != NULL)
    {
      os_device_clock_disable(hw->dev);
    }
}

static void mock_hw_abort(os_block_backend *b)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->abort_calls++;
  mock_hw_abort_set(hw, true);
  spin_unlock_irqrestore(&hw->lock, flags);

  if (hw->abort_wake_event != NULL)
    {
      SetEvent(hw->abort_wake_event);
    }

  if (hw->hold_abort)
    {
      if (hw->abort_entered_event != NULL)
        {
          SetEvent(hw->abort_entered_event);
        }
      if (hw->abort_release_event != NULL)
        {
          (void)WaitForSingleObject(hw->abort_release_event, 2000u);
        }
      hw->clk_active_at_abort_exit = g_clk_active_count;
    }

  flags = spin_lock_irqsave(&hw->lock);
  if (hw->set_abort_called_at_abort_exit)
    {
      mock_hw_abort_set(hw, true);
    }
  if (hw->in_write)
    {
      hw->aborted_innocent_write = true;
    }
  spin_unlock_irqrestore(&hw->lock, flags);
}

static void mock_hw_clear_abort(os_block_backend *b)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->clear_abort_calls++;
  mock_hw_abort_set(hw, false);
  spin_unlock_irqrestore(&hw->lock, flags);
}

static os_result mock_hw_probe_media(os_block_backend *b,
                                     bool allow_bus_xfer,
                                     os_deadline deadline,
                                     bool *out_present,
                                     bool *out_read_only,
                                     uint32_t *out_media_gen)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  irqstate_t flags;

  if (allow_bus_xfer && hw->stall_bus_probe)
    {
      if (hw->read_entered_event != NULL)
        {
          SetEvent(hw->read_entered_event);
        }
      while (hw->stall_bus_probe && !mock_hw_abort_get(hw))
        {
          if (deadline.monotonic_ns == 0u ||
              (deadline.monotonic_ns != UINT64_MAX &&
               os_typed_now_ns() >= deadline.monotonic_ns))
            {
              return os_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
            }
          if (hw->abort_wake_event != NULL)
            {
              (void)WaitForSingleObject(hw->abort_wake_event, 2u);
            }
          else
            {
              Sleep(1);
            }
        }
      if (mock_hw_abort_get(hw) && !hw->bus_probe_ignore_abort_status)
        {
          mock_hw_abort_set(hw, false);
          return os_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
        }
    }

  mock_bus_enter(hw);
  flags = spin_lock_irqsave(&hw->lock);

  hw->probe_calls++;
  hw->last_probe_allow_bus_xfer = allow_bus_xfer;
  hw->last_probe_deadline = deadline;
  if (allow_bus_xfer)
    {
      hw->probe_bus_xfer_calls++;
      if (hw->clear_geometry_on_bus_probe)
        {
          hw->clear_geometry_on_bus_probe = false;
          hw->card_present = false;
          hw->reported_sectors = 0u;
          hw->media_gen = 0u;
        }
    }
  else
    {
      hw->probe_no_bus_calls++;
    }
  if (out_present != NULL)
    {
      *out_present = hw->force_info_not_present ? false : hw->card_present;
    }
  if (out_read_only != NULL)
    {
      *out_read_only = hw->read_only;
    }
  if (out_media_gen != NULL)
    {
      *out_media_gen = hw->override_info_media_gen
                         ? hw->forced_info_media_gen
                         : hw->media_gen;
    }

  spin_unlock_irqrestore(&hw->lock, flags);
  mock_bus_leave(hw);
  return OS_RESULT_OK;
}

static os_result mock_hw_get_info(os_block_backend *b, os_block_info *out)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  irqstate_t flags;

  mock_bus_enter(hw);
  flags = spin_lock_irqsave(&hw->lock);

  if (hw->fail_next_get_info)
    {
      hw->fail_next_get_info = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      mock_bus_leave(hw);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_STORAGE, 0u, 0u };
    }

  memset(out, 0, sizeof(*out));
  out->sector_count = hw->reported_sectors;
  out->sector_bytes = hw->sector_bytes;
  out->optimal_io_sectors = 8u;
  out->bus_hz = 50000000u;
  out->media_generation = hw->override_info_media_gen
                            ? hw->forced_info_media_gen
                            : hw->media_gen;
  out->flags = OS_BLOCK_FLAG_NONE;
  if (hw->removable)
    {
      out->flags |= OS_BLOCK_FLAG_REMOVABLE;
    }
  if (hw->card_present && !hw->force_info_not_present)
    {
      out->flags |= OS_BLOCK_FLAG_MEDIA_PRESENT;
    }
  if (hw->read_only)
    {
      out->flags |= OS_BLOCK_FLAG_READ_ONLY;
    }
  if (hw->supports_trim)
    {
      out->flags |= OS_BLOCK_FLAG_SUPPORTS_TRIM;
    }
  out->media_kind = OS_BLOCK_MEDIA_SDHC;
  out->bus_width = 4u;
  out->manufacturer_id = 0x03u;
  memcpy(out->product_name, "MOCKSD", 7u);

  spin_unlock_irqrestore(&hw->lock, flags);
  mock_bus_leave(hw);
  return OS_RESULT_OK;
}

static os_result mock_hw_read(os_block_backend *b,
                              uint64_t start_lba,
                              uint8_t *buf,
                              uint32_t sector_count,
                              os_deadline deadline)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  bool was_stalled = hw->stall_read;
  irqstate_t flags;

  if (hw->read_entered_event != NULL)
    {
      SetEvent(hw->read_entered_event);
    }

  while (hw->stall_read)
    {
      if (mock_hw_abort_get(hw))
        {
          uint16_t err_code = hw->abort_returns_io_error
                                ? (uint16_t)OS_IO_ERROR
                                : (uint16_t)OS_CANCELLED;
          mock_hw_abort_set(hw, false);
          return os_typed_res(err_code, OS_DOMAIN_STORAGE, 0u, 0xDEADu);
        }
      if (deadline.monotonic_ns == 0u ||
          (deadline.monotonic_ns != UINT64_MAX &&
           os_typed_now_ns() >= deadline.monotonic_ns))
        {
          return os_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
        }
      if (hw->abort_wake_event != NULL)
        {
          (void)WaitForSingleObject(hw->abort_wake_event, 2u);
        }
      else
        {
          Sleep(1);
        }
    }

  if (was_stalled && mock_hw_abort_get(hw))
    {
      uint16_t err_code = hw->abort_returns_io_error
                            ? (uint16_t)OS_IO_ERROR
                            : (uint16_t)OS_CANCELLED;
      mock_hw_abort_set(hw, false);
      return os_typed_res(err_code, OS_DOMAIN_STORAGE, 0u, 0xDEADu);
    }

  if (hw->check_residual_abort_on_read && mock_hw_abort_get(hw))
    {
      return os_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0xBEEFu);
    }

  mock_bus_enter(hw);
  flags = spin_lock_irqsave(&hw->lock);
  hw->read_calls++;
  if (!hw->card_present)
    {
      spin_unlock_irqrestore(&hw->lock, flags);
      mock_bus_leave(hw);
      return os_typed_res(OS_MEDIA_CHANGED, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  if (start_lba + sector_count <= MOCK_MAX_SECTORS)
    {
      memcpy(buf,
             &g_mock_disk[(size_t)start_lba * MOCK_SECTOR_BYTES],
             (size_t)sector_count * MOCK_SECTOR_BYTES);
    }
  else
    {
      memset(buf, 0xCC, (size_t)sector_count * MOCK_SECTOR_BYTES);
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  mock_bus_leave(hw);
  return OS_RESULT_OK;
}

static os_result mock_hw_write(os_block_backend *b,
                               uint64_t start_lba,
                               const uint8_t *buf,
                               uint32_t sector_count,
                               os_deadline deadline)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  irqstate_t flags;
  (void)deadline;

  mock_bus_enter(hw);
  flags = spin_lock_irqsave(&hw->lock);
  hw->in_write = true;
  hw->write_calls++;
  if (!hw->card_present)
    {
      hw->in_write = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      mock_bus_leave(hw);
      return os_typed_res(OS_MEDIA_CHANGED, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  if (hw->read_only)
    {
      hw->in_write = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      mock_bus_leave(hw);
      return os_typed_res(OS_PERMISSION_DENIED, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  if (start_lba + sector_count <= MOCK_MAX_SECTORS)
    {
      memcpy(&g_mock_disk[(size_t)start_lba * MOCK_SECTOR_BYTES],
             buf,
             (size_t)sector_count * MOCK_SECTOR_BYTES);
    }
  hw->in_write = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  mock_bus_leave(hw);
  return OS_RESULT_OK;
}

static os_result mock_hw_sync(os_block_backend *b, os_deadline deadline)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  irqstate_t flags;
  (void)deadline;

  mock_bus_enter(hw);
  flags = spin_lock_irqsave(&hw->lock);
  hw->sync_calls++;
  if (!hw->card_present)
    {
      spin_unlock_irqrestore(&hw->lock, flags);
      mock_bus_leave(hw);
      return os_typed_res(OS_MEDIA_CHANGED, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  mock_bus_leave(hw);
  return OS_RESULT_OK;
}

static os_result mock_hw_trim(os_block_backend *b,
                              uint64_t start_lba,
                              uint64_t sector_count,
                              os_deadline deadline)
{
  mock_block_hw *hw = OS_CONTAINER_OF(b, mock_block_hw, base);
  irqstate_t flags;
  (void)deadline;

  mock_bus_enter(hw);
  flags = spin_lock_irqsave(&hw->lock);
  hw->trim_calls++;
  hw->last_trim_start = start_lba;
  hw->last_trim_count = sector_count;
  if (start_lba < MOCK_MAX_SECTORS)
    {
      uint64_t clamp_cnt = sector_count;
      if (clamp_cnt > MOCK_MAX_SECTORS - start_lba)
        {
          clamp_cnt = MOCK_MAX_SECTORS - start_lba;
        }
      memset(&g_mock_disk[(size_t)start_lba * MOCK_SECTOR_BYTES],
             0x00,
             (size_t)clamp_cnt * MOCK_SECTOR_BYTES);
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  mock_bus_leave(hw);
  return OS_RESULT_OK;
}

static const os_block_backend_ops k_mock_block_ops =
{
  .open        = mock_hw_open,
  .close       = mock_hw_close,
  .abort       = mock_hw_abort,
  .clear_abort = mock_hw_clear_abort,
  .probe_media = mock_hw_probe_media,
  .get_info    = mock_hw_get_info,
  .read        = mock_hw_read,
  .write       = mock_hw_write,
  .sync        = mock_hw_sync,
  .trim        = mock_hw_trim
};

static const os_block_backend_ops k_mock_block_ops_no_sync =
{
  .open        = mock_hw_open,
  .close       = mock_hw_close,
  .abort       = mock_hw_abort,
  .clear_abort = mock_hw_clear_abort,
  .probe_media = mock_hw_probe_media,
  .get_info    = mock_hw_get_info,
  .read        = mock_hw_read,
  .write       = mock_hw_write,
  .sync        = NULL,
  .trim        = mock_hw_trim
};

static void mock_hw_reset(bool card_present)
{
  HANDLE enter_ev = g_mock_hw.read_entered_event;
  HANDLE wake_ev = g_mock_hw.abort_wake_event;
  HANDLE ab_enter_ev = g_mock_hw.abort_entered_event;
  HANDLE ab_rel_ev = g_mock_hw.abort_release_event;

  memset(&g_mock_hw, 0, sizeof(g_mock_hw));
  memset(g_mock_disk, 0xFF, sizeof(g_mock_disk));
  spin_lock_init(&g_mock_hw.lock);
  g_mock_hw.base.ops = &k_mock_block_ops;
  g_mock_hw.reported_sectors = MOCK_MAX_SECTORS;
  g_mock_hw.sector_bytes = MOCK_SECTOR_BYTES;
  g_mock_hw.media_gen = card_present ? 1u : 0u;
  g_mock_hw.card_present = card_present;
  g_mock_hw.read_only = false;
  g_mock_hw.supports_trim = true;
  g_mock_hw.removable = true;
  g_mock_hw.read_entered_event = enter_ev;
  g_mock_hw.abort_wake_event = wake_ev;
  g_mock_hw.abort_entered_event = ab_enter_ev;
  g_mock_hw.abort_release_event = ab_rel_ev;
  if (enter_ev != NULL)
    {
      ResetEvent(enter_ev);
    }
  if (wake_ev != NULL)
    {
      ResetEvent(wake_ev);
    }
  if (ab_enter_ev != NULL)
    {
      ResetEvent(ab_enter_ev);
    }
  if (ab_rel_ev != NULL)
    {
      ResetEvent(ab_rel_ev);
    }
}

static void mock_simulate_card_remove(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_mock_hw.lock);
  g_mock_hw.card_present = false;
  g_mock_hw.media_gen++;
  if (g_mock_hw.media_gen == 0u)
    {
      g_mock_hw.media_gen = 1u;
    }
  spin_unlock_irqrestore(&g_mock_hw.lock, flags);

  if (g_mock_hw.port != NULL)
    {
      os_block_backend_notify_event(g_mock_hw.port, OS_BLOCK_EV_MEDIA_REMOVED);
    }
}

static void mock_simulate_card_insert(uint64_t sectors, bool read_only)
{
  irqstate_t flags = spin_lock_irqsave(&g_mock_hw.lock);
  g_mock_hw.card_present = true;
  g_mock_hw.reported_sectors = sectors;
  g_mock_hw.read_only = read_only;
  g_mock_hw.media_gen++;
  if (g_mock_hw.media_gen == 0u)
    {
      g_mock_hw.media_gen = 1u;
    }
  spin_unlock_irqrestore(&g_mock_hw.lock, flags);

  if (g_mock_hw.port != NULL)
    {
      os_block_backend_notify_event(g_mock_hw.port, OS_BLOCK_EV_MEDIA_INSERTED);
    }
}

static os_block_port *test_block_reg(const os_device_desc *dev,
                                     os_block_backend *hw)
{
  if (os_block_register_device(dev, hw).code != OS_OK)
    {
      return NULL;
    }

  return __atomic_load_n(&hw->owner, __ATOMIC_ACQUIRE);
}

typedef struct test_am_collect
{
  os_typed_cb_ctx base;
  os_block_port  *first;
  uint32_t        count;
} test_am_collect;

static bool test_am_collect_cb(os_block_port *port,
                               uint32_t reg_epoch,
                               os_typed_cb_ctx *ctx)
{
  test_am_collect *c = OS_CONTAINER_OF(ctx, test_am_collect, base);
  (void)reg_epoch;
  if (c->count == 0u)
    {
      c->first = port;
    }
  c->count++;
  return true;
}

static uint32_t test_count_am_ports(os_block_port **out_first)
{
  test_am_collect c;

  memset(&c, 0, sizeof(c));
  os_block_foreach_automount_port(test_am_collect_cb, &c.base);
  if (out_first != NULL)
    {
      *out_first = c.first;
    }
  return c.count;
}

static os_result mock_block_drv_probe(const os_device_desc *dev,
                                      const struct mock_block_drv_cfg *cfg)
{
  (void)cfg;
  g_mock_hw.dev = dev;
  g_mock_hw.port = test_block_reg(dev, &g_mock_hw.base);
  if (g_mock_hw.port == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  /* Empty card slot still returns OS_RESULT_OK at probe time! */
  return OS_RESULT_OK;
}

OS_DRIVER(g_mock_block_driver, struct mock_block_drv_cfg, mock_block_drv_probe);

/* Minimal standard FDT builder in .bss (zero large stack frames) */
typedef struct fdt_buf
{
  uint8_t sblk[4096];
  size_t slen;
  uint8_t str[1024];
  size_t str_len;
} fdt_buf;

static fdt_buf g_fb;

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

static void fb_prop_bytes(fdt_buf *fb,
                          const char *name,
                          const uint8_t *data,
                          size_t len)
{
  uint32_t noff = fb_str_off(fb, name);
  fb_w32(fb, FDT_PROP);
  fb_w32(fb, (uint32_t)len);
  fb_w32(fb, noff);
  if (len > 0u && data != NULL)
    {
      memcpy(fb->sblk + fb->slen, data, len);
      fb->slen += len;
      while ((fb->slen & 3u) != 0u)
        {
          fb->sblk[fb->slen++] = 0u;
        }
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
          crc = (crc & 1u) != 0u
                  ? ((crc >> 1) ^ UINT32_C(0xEDB88320))
                  : (crc >> 1);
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
  { "id", OS_DTB_FIELD_U32, offsetof(struct mock_clk_cfg, id), 4u, NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_block_hw_fields[] =
{
  { "slot_id", OS_DTB_FIELD_U32, offsetof(struct mock_block_drv_cfg, slot_id), 4u, NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_dma_caps_fields[] =
{
  { "tx_mode", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, tx_mode), 1u, NULL, 0u, 0u, 0u, 0u },
  { "tx_master_id", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, tx_master_id), 1u, NULL, 0u, 0u, 0u, 0u },
  { "tx_align_bytes", OS_DTB_FIELD_U16, offsetof(os_family_dma_caps, tx_align_bytes), 2u, NULL, 0u, 0u, 0u, 0u },
  { "tx_max_step_bytes", OS_DTB_FIELD_U32, offsetof(os_family_dma_caps, tx_max_step_bytes), 4u, NULL, 0u, 0u, 0u, 0u },
  { "rx_mode", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, rx_mode), 1u, NULL, 0u, 0u, 0u, 0u },
  { "rx_master_id", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, rx_master_id), 1u, NULL, 0u, 0u, 0u, 0u },
  { "rx_align_bytes", OS_DTB_FIELD_U16, offsetof(os_family_dma_caps, rx_align_bytes), 2u, NULL, 0u, 0u, 0u, 0u },
  { "rx_max_step_bytes", OS_DTB_FIELD_U32, offsetof(os_family_dma_caps, rx_max_step_bytes), 4u, NULL, 0u, 0u, 0u, 0u },
  { "allow_bounce", OS_DTB_FIELD_BOOL, offsetof(os_family_dma_caps, allow_bounce), 1u, NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_block_fam_fields[] =
{
  { "vfs_path", OS_DTB_FIELD_STR, offsetof(os_block_family_config_t, vfs_path), sizeof(const char *), NULL, 0u, 0u, 0u, 0u },
  { "bounce_buf", OS_DTB_FIELD_REF_STORAGE, offsetof(os_block_family_config_t, bounce_buf), sizeof(uint8_t *), NULL, 0u, 0u, 0u, 0u },
  { "bounce_bytes", OS_DTB_FIELD_U32, offsetof(os_block_family_config_t, bounce_bytes), 4u, NULL, 0u, 0u, 0u, 0u },
  { "max_hz", OS_DTB_FIELD_U32, offsetof(os_block_family_config_t, max_hz), 4u, NULL, 0u, 0u, 0u, 0u },
  { "dma", OS_DTB_FIELD_STRUCT, offsetof(os_block_family_config_t, dma), sizeof(os_family_dma_caps),
    g_dma_caps_fields, 9u, sizeof(os_family_dma_caps), 0u, 0u }
};

static const uint8_t k_block_test_fp[OS_DTB_FINGERPRINT_BYTES] =
{
  0xB1u, 0xB2u, 0xB3u, 0xB4u, 0xB5u, 0xB6u, 0xB7u, 0xB8u,
  0xB9u, 0xBAu, 0xBBu, 0xBCu, 0xBDu, 0xBEu, 0xBFu, 0xC0u,
  0xC1u, 0xC2u, 0xC3u, 0xC4u, 0xC5u, 0xC6u, 0xC7u, 0xC8u,
  0xC9u, 0xCAu, 0xCBu, 0xCCu, 0xCDu, 0xCEu, 0xCFu, 0xD0u
};

static const os_provider_entry g_test_providers[] =
{
  { "g_mock_clk_prov", &g_mock_clk_prov.base, g_clk_fields, 1u }
};

static const os_driver_entry g_test_drivers[] =
{
  {
    .compatible = "test,mock-block",
    .driver = &g_mock_block_driver,
    .hw_fields = g_block_hw_fields,
    .hw_field_count = 1u,
    .family = OS_FAMILY_BLOCK
  }
};

static const os_family_entry g_test_families[] =
{
  {
    .name                = "block",
    .family              = OS_FAMILY_BLOCK,
    .family_config_size  = sizeof(os_block_family_config_t),
    .family_config_align = _Alignof(os_block_family_config_t),
    .family_fields       = g_block_fam_fields,
    .family_field_count  = 5u,
    .flags               = OS_FAMILY_FLAG_SESSION_PARKED,
    .dev_stride          = sizeof(os_block_dev),
    .dev_align           = _Alignof(os_block_dev),
    .reset               = os_block_family_reset
  }
};

static os_alias_entry g_test_aliases[] =
{
  { .alias = "sdcard", .family = OS_FAMILY_BLOCK, .optional = false, .target = NULL, .compatible = NULL }
};

static const os_block_alias k_alias_sdcard = { "sdcard", false };

static uint32_t build_block_dtb(const char *vfs_path,
                                uint32_t bounce_bytes,
                                uint8_t *out,
                                size_t out_cap)
{
  uint32_t crc_sblk_off;
  memset(&g_fb, 0, sizeof(g_fb));

  fb_begin(&g_fb, "");
  fb_prop_u32(&g_fb, "format-version", OS_DTB_FORMAT_VERSION);
  crc_sblk_off = (uint32_t)(g_fb.slen + 12u);
  fb_prop_u32(&g_fb, "crc32", 0u);
  fb_prop_bytes(&g_fb, "firmware-fingerprint", k_block_test_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_prop_str(&g_fb, "board", "ics-stm32h723zg-block-test");

  fb_begin(&g_fb, "chosen");
  fb_end(&g_fb);

  fb_begin(&g_fb, "aliases");
  fb_prop_str(&g_fb, "sdcard", "sd0");
  fb_end(&g_fb);

  fb_begin(&g_fb, "providers");
  fb_prop_u32(&g_fb, "count", 1u);
  fb_begin(&g_fb, "g_mock_clk_prov");
  fb_prop_u32(&g_fb, "phandle", 1u);
  fb_prop_str(&g_fb, "symbol", "g_mock_clk_prov");
  fb_prop_u32(&g_fb, "kind", OS_RESOURCE_CLOCK);
  fb_end(&g_fb);
  fb_end(&g_fb);

  fb_begin(&g_fb, "devices");
  fb_prop_u32(&g_fb, "count", 1u);

  fb_begin(&g_fb, "sd0");
  fb_prop_u32(&g_fb, "phandle", 10u);
  fb_prop_str(&g_fb, "compatible", "test,mock-block");
  fb_prop_str(&g_fb, "family", "block");
  fb_prop_u32(&g_fb, "init-level", OS_INIT_LEVEL_BUS);

  fb_begin(&g_fb, "resources");
  fb_prop_u32(&g_fb, "count", 1u);
  fb_begin(&g_fb, "item-0");
  fb_prop_u32(&g_fb, "provider", 1u);
  fb_prop_u32(&g_fb, "kind", OS_RESOURCE_CLOCK);
  fb_begin(&g_fb, "config");
  fb_prop_u32(&g_fb, "id", 2u);
  fb_end(&g_fb);
  fb_end(&g_fb);
  fb_end(&g_fb);

  fb_begin(&g_fb, "family-config");
  fb_prop_str(&g_fb, "vfs_path", vfs_path);
  if (bounce_bytes > 0u)
    {
      fb_begin(&g_fb, "bounce_buf");
      fb_prop_str(&g_fb, "storage-name", "g_os_block_bounce_pool");
      fb_prop_u32(&g_fb, "bytes", bounce_bytes);
      fb_prop_u32(&g_fb, "align", 64u);
      fb_prop_str(&g_fb, "memory-domain", "AXI_SRAM");
      fb_end(&g_fb);
    }
  else
    {
      fb_prop_bytes(&g_fb, "bounce_buf", NULL, 0u);
    }
  fb_prop_u32(&g_fb, "bounce_bytes", bounce_bytes);
  fb_prop_u32(&g_fb, "max_hz", 50000000u);
  fb_begin(&g_fb, "dma");
  fb_prop_u32(&g_fb, "tx_mode", OS_TRANSPORT_DMA);
  fb_prop_u32(&g_fb, "tx_master_id", 7u);
  fb_prop_u32(&g_fb, "tx_align_bytes", 4u);
  fb_prop_u32(&g_fb, "tx_max_step_bytes", 0x01FFFF00u);
  fb_prop_u32(&g_fb, "rx_mode", OS_TRANSPORT_DMA);
  fb_prop_u32(&g_fb, "rx_master_id", 7u);
  fb_prop_u32(&g_fb, "rx_align_bytes", 4u);
  fb_prop_u32(&g_fb, "rx_max_step_bytes", 0x01FFFF00u);
  fb_prop_u32(&g_fb, "allow_bounce", 1u);
  fb_end(&g_fb);
  fb_end(&g_fb);

  fb_begin(&g_fb, "hw-config");
  fb_prop_u32(&g_fb, "slot_id", 2u);
  fb_end(&g_fb);
  fb_end(&g_fb);

  fb_end(&g_fb);
  fb_end(&g_fb);
  fb_w32(&g_fb, FDT_END);

  return finalize_fdt(&g_fb, crc_sblk_off, out, out_cap);
}

static void init_boot_desc(const uint8_t *default_dtb, uint32_t default_sz)
{
  memset(&g_boot_desc, 0, sizeof(g_boot_desc));
  g_boot_desc.drivers = g_test_drivers;
  g_boot_desc.driver_count = 1u;
  g_boot_desc.providers = g_test_providers;
  g_boot_desc.provider_count = 1u;
  g_boot_desc.families = g_test_families;
  g_boot_desc.family_count = 1u;
  g_boot_desc.aliases = g_test_aliases;
  g_boot_desc.alias_count = 1u;
  g_boot_desc.system_clock_hz = UINT64_C(550000000);
  g_boot_desc.default_dtb = default_dtb;
  g_boot_desc.default_dtb_size = default_sz;
  memcpy(g_boot_desc.expected_fingerprint, k_block_test_fp, OS_DTB_FINGERPRINT_BYTES);
  if (os_dma_get_memory_topology() == NULL)
    {
      static os_memory_window s_win;
      static os_dma_heap_desc s_heap;
      static os_memory_topology s_topo;
      memset(&s_win, 0, sizeof(s_win));
      memset(&s_heap, 0, sizeof(s_heap));
      memset(&s_topo, 0, sizeof(s_topo));
      s_win.name = "AXI_SRAM";
      s_win.cpu_base = (uintptr_t)g_bounce_pool;
      s_win.dma_base = (uintptr_t)g_bounce_pool;
      s_win.size = sizeof(g_bounce_pool);
      s_win.master_mask = (UINT64_C(1) << OS_DMA_MASTER_CPU) | (UINT64_C(1) << 7u);
      s_win.access = OS_MEMORY_ACCESS_RW;
      s_win.cache_policy = OS_CACHE_POLICY_NONE;
      s_heap.name = "axi_block_heap";
      s_heap.cpu_base = (uintptr_t)g_bounce_pool;
      s_heap.size = sizeof(g_bounce_pool);
      s_heap.master_mask = (UINT64_C(1) << OS_DMA_MASTER_CPU) | (UINT64_C(1) << 7u);
      s_heap.preference = OS_DMA_HEAP_ONCHIP_FAST;
      s_heap.use_krn_heap = false;
      s_topo.windows = &s_win;
      s_topo.window_count = 1u;
      s_topo.heaps = &s_heap;
      s_topo.heap_count = 1u;
      (void)os_dma_set_memory_topology(&s_topo);
    }
}

static int test_dtb_decode_boot_and_empty_slot(void)
{
  uint32_t dtb_len;
  const os_device_desc *sd_dev;
  const os_block_family_config_t *fcfg;
  struct inode *vfs_node;
  os_block blk;
  int rc;

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  g_clk_active_count = 0;
  g_clk_enable_calls = 0u;
  g_clk_disable_calls = 0u;
  mock_hw_reset(false); /* Boot with EMPTY card slot! */

  dtb_len = build_block_dtb("/dev/sd0", 1024u, g_dtb_blob, sizeof(g_dtb_blob));
  TEST_CHECK(dtb_len > 0u);
  init_boot_desc(g_dtb_blob, dtb_len);

  TEST_CHECK(os_platform_boot(g_dtb_blob, dtb_len, &g_boot_desc).code == OS_OK);

  /* 1. Verify family = "block" decoded to OS_FAMILY_BLOCK and clock parked */
  sd_dev = os_platform_find_by_name("sd0");
  TEST_CHECK(sd_dev != NULL);
  TEST_CHECK(sd_dev->family == OS_FAMILY_BLOCK);
  TEST_CHECK(sd_dev->state == OS_DEVICE_STATE_READY);
  TEST_CHECK(g_clk_enable_calls == 1u && g_clk_disable_calls == 1u);
  TEST_CHECK(g_clk_active_count == 0);

  fcfg = (const os_block_family_config_t *)(uintptr_t)sd_dev->family_config;
  TEST_CHECK(fcfg != NULL);
  TEST_CHECK(fcfg->vfs_path != NULL && strcmp(fcfg->vfs_path, "/dev/sd0") == 0);
  TEST_CHECK(fcfg->bounce_buf != NULL);
  TEST_CHECK((((uintptr_t)fcfg->bounce_buf) & 63u) == 0u);
  TEST_CHECK((uintptr_t)fcfg->bounce_buf >= (uintptr_t)g_bounce_pool &&
             (uintptr_t)fcfg->bounce_buf + 1024u <=
             (uintptr_t)g_bounce_pool + sizeof(g_bounce_pool));
  TEST_CHECK(fcfg->bounce_bytes == 1024u);
  TEST_CHECK(fcfg->max_hz == 50000000u);
  TEST_CHECK(fcfg->dma.tx_master_id == 7u && fcfg->dma.rx_master_id == 7u);

  /* 2. Verify /dev/sd0 lazily registered in VFS without probing card at boot */
  TEST_CHECK(g_mock_hw.open_calls == 0u);
  vfs_node = host_fs_find_blockdriver("/dev/sd0");
  TEST_CHECK(vfs_node != NULL && vfs_node->u.i_bops != NULL);
  TEST_CHECK(host_fs_blockdriver_count() == 1u);

  /* 3. Empty card slot returns OS_NO_MEDIA on raw open & -ENOMEDIUM on VFS open */
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_NO_MEDIA);
  TEST_CHECK(blk.v == 0u);
  TEST_CHECK(g_clk_active_count == 0);

  rc = vfs_node->u.i_bops->open(vfs_node);
  TEST_CHECK(rc == -ENOMEDIUM);
  TEST_CHECK(g_clk_active_count == 0);

  /* 4. Parked geometry() on empty slot returns OK with geo_sectorsize = 512 ([D-3]) */
  memset(&g_geo, 0xAA, sizeof(g_geo));
  rc = vfs_node->u.i_bops->geometry(vfs_node, &g_geo);
  TEST_CHECK(rc == OK);
  TEST_CHECK(!g_geo.geo_available);
  TEST_CHECK(!g_geo.geo_mediachanged);
  TEST_CHECK(!g_geo.geo_writeenabled);
  TEST_CHECK(g_geo.geo_nsectors == 0u);
  TEST_CHECK(g_geo.geo_sectorsize == 512);
  TEST_CHECK(g_clk_active_count == 0);

  /* 5. Insert card and call parked geometry() BEFORE any open ([D-3]) */
  {
    uint32_t open_before_probe = g_mock_hw.open_calls;
    uint32_t close_before_probe = g_mock_hw.close_calls;

    mock_simulate_card_insert(MOCK_MAX_SECTORS, false);
    memset(&g_geo, 0, sizeof(g_geo));
    rc = vfs_node->u.i_bops->geometry(vfs_node, &g_geo);
    TEST_CHECK(rc == OK);
    TEST_CHECK(g_geo.geo_available);
    TEST_CHECK(!g_geo.geo_mediachanged);
    TEST_CHECK(g_geo.geo_writeenabled);
    TEST_CHECK(g_geo.geo_nsectors == MOCK_MAX_SECTORS);
    TEST_CHECK(g_geo.geo_sectorsize == 512);
    TEST_CHECK(strcmp(g_geo.geo_model, "MOCKSD") == 0);
    TEST_CHECK(g_mock_hw.open_calls == open_before_probe + 1u);
    TEST_CHECK(g_mock_hw.close_calls == close_before_probe + 1u);
    TEST_CHECK(g_clk_active_count == 0);
  }

  return 0;
}

static int test_handle_generation_and_io_bounds(void)
{
  os_block blk1 = { 0u };
  os_block blk2 = { 0u };
  os_block dup  = { 0u };
  os_block_info info;
  uint32_t i;

  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk1).code == OS_OK);
  TEST_CHECK(blk1.v != 0u);
  TEST_CHECK(g_clk_active_count == 1);

  /* Duplicate raw open rejected with OS_BUSY */
  TEST_CHECK(os_block_open(&k_alias_sdcard, &dup).code == OS_BUSY);
  TEST_CHECK(os_block_open_path("/dev/typed/sdcard", &dup).code == OS_BUSY);
  TEST_CHECK(os_block_open_path("/dev/typed/sd0", &dup).code == OS_BUSY);

  TEST_CHECK(os_block_get_info(blk1, &info).code == OS_OK);
  TEST_CHECK(info.sector_count == MOCK_MAX_SECTORS);
  TEST_CHECK(info.sector_bytes == MOCK_SECTOR_BYTES);
  TEST_CHECK((info.flags & OS_BLOCK_FLAG_MEDIA_PRESENT) != 0u);
  TEST_CHECK((info.flags & OS_BLOCK_FLAG_VFS_MOUNTED) == 0u);

  /* Write + Read + Sync + Trim happy path */
  for (i = 0u; i < MOCK_SECTOR_BYTES * 2u; i++)
    {
      g_tx_buf[i] = (uint8_t)((i * 37u + 11u) & 0xFFu);
    }
  memset(g_rx_buf, 0, sizeof(g_rx_buf));

  TEST_CHECK(os_block_write(blk1, 4u, g_tx_buf, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_block_sync(blk1, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_block_read(blk1, 4u, g_rx_buf, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(g_tx_buf, g_rx_buf, MOCK_SECTOR_BYTES * 2u) == 0);

  TEST_CHECK(os_block_trim(blk1, 4u, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_mock_hw.last_trim_start == 4u && g_mock_hw.last_trim_count == 2u);
  TEST_CHECK(os_block_read(blk1, 4u, g_rx_buf, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_rx_buf[0] == 0u && g_rx_buf[MOCK_SECTOR_BYTES] == 0u);

  /* Bounds, zero count, NULL buffer, and 64-bit LBA addition overflow checks */
  TEST_CHECK(os_block_read(blk1, 0u, NULL, 1u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_read(blk1, 0u, g_rx_buf, 0u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_read(blk1, MOCK_MAX_SECTORS, g_rx_buf, 1u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_read(blk1, MOCK_MAX_SECTORS - 1u, g_rx_buf, 2u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_read(blk1, UINT64_MAX, g_rx_buf, 2u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  TEST_CHECK(os_block_write(blk1, 0u, NULL, 1u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_write(blk1, 0u, g_tx_buf, 0u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_write(blk1, UINT64_MAX - 1u, g_tx_buf, 4u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  TEST_CHECK(os_block_trim(blk1, 0u, 0u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_trim(blk1, 10u, UINT64_MAX, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  /* Read-only & unsupported trim checks */
  g_mock_hw.supports_trim = false;
  TEST_CHECK(os_block_trim(blk1, 0u, 1u, OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);
  g_mock_hw.supports_trim = true;

  g_mock_hw.read_only = true;
  TEST_CHECK(os_block_write(blk1, 0u, g_tx_buf, 1u, OS_DEADLINE_MS(100)).code == OS_PERMISSION_DENIED);
  TEST_CHECK(os_block_trim(blk1, 0u, 1u, OS_DEADLINE_MS(100)).code == OS_PERMISSION_DENIED);
  g_mock_hw.read_only = false;

  /* Close parks clock and increments handle generation */
  TEST_CHECK(os_block_close(blk1, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_clk_active_count == 0);

  TEST_CHECK(os_block_open_path("/dev/typed/sdcard", &blk2).code == OS_OK);
  TEST_CHECK(blk2.v != 0u && blk2.v != blk1.v);

  /* Old generation handle blk1 is deterministically rejected while blk2 stays alive */
  TEST_CHECK(os_block_get_info(blk1, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_block_read(blk1, 0u, g_rx_buf, 1u, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_block_write(blk1, 0u, g_tx_buf, 1u, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_block_sync(blk1, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_block_trim(blk1, 0u, 1u, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_block_abort(blk1).code == OS_NOT_FOUND);
  TEST_CHECK(os_block_close(blk1, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);

  TEST_CHECK(os_block_read(blk2, 0u, g_rx_buf, 1u, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_block_close(blk2, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_clk_active_count == 0);
  return 0;
}

typedef struct test_block_ev_sink
{
  os_block_listener base;
  volatile LONG events_mask;
  volatile LONG call_count;
  HANDLE hold_enter_event;
  HANDLE hold_release_event;
} test_block_ev_sink;

static void on_block_event_cb(os_block_listener *self, uint32_t events)
{
  test_block_ev_sink *sink = OS_CONTAINER_OF(self, test_block_ev_sink, base);
  InterlockedOr(&sink->events_mask, (LONG)events);
  InterlockedIncrement(&sink->call_count);

  if (sink->hold_enter_event != NULL)
    {
      SetEvent(sink->hold_enter_event);
    }
  if (sink->hold_release_event != NULL)
    {
      (void)WaitForSingleObject(sink->hold_release_event, 2000u);
    }
}

static int test_media_generation_hot_swap_protection(void)
{
  os_block blk = { 0u };
  os_block blk_reopened = { 0u };
  test_block_ev_sink sink;
  uint32_t writes_before_swap;

  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = on_block_event_cb;

  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_set_listener(blk,
                                   &sink.base,
                                   OS_BLOCK_EV_MEDIA_INSERTED |
                                   OS_BLOCK_EV_MEDIA_REMOVED |
                                   OS_BLOCK_EV_IO_ERROR).code == OS_OK);

  writes_before_swap = g_mock_hw.write_calls;

  /* Pull card out and immediately insert another card (media_gen increments) */
  mock_simulate_card_remove();
  mock_simulate_card_insert(MOCK_MAX_SECTORS, false);

  TEST_CHECK(((uint32_t)sink.events_mask & OS_BLOCK_EV_MEDIA_REMOVED) != 0u);
  TEST_CHECK(((uint32_t)sink.events_mask & OS_BLOCK_EV_MEDIA_INSERTED) != 0u);
  TEST_CHECK(sink.call_count == 2);

  /* Even though a card IS present, old session MUST fail with OS_MEDIA_CHANGED
   * and NEVER touch the new card!
   */
  TEST_CHECK(os_block_read(blk, 0u, g_rx_buf, 1u, OS_DEADLINE_MS(200)).code == OS_MEDIA_CHANGED);
  TEST_CHECK(os_block_write(blk, 0u, g_tx_buf, 1u, OS_DEADLINE_MS(200)).code == OS_MEDIA_CHANGED);
  TEST_CHECK(os_block_sync(blk, OS_DEADLINE_MS(200)).code == OS_MEDIA_CHANGED);
  TEST_CHECK(os_block_trim(blk, 0u, 1u, OS_DEADLINE_MS(200)).code == OS_MEDIA_CHANGED);
  TEST_CHECK(g_mock_hw.write_calls == writes_before_swap);

  /* Close stale handle and reopen to bind new media_generation */
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk_reopened).code == OS_OK);
  TEST_CHECK(os_block_write(blk_reopened, 0u, g_tx_buf, 1u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock_hw.write_calls == writes_before_swap + 1u);
  TEST_CHECK(os_block_close(blk_reopened, OS_DEADLINE_MS(500)).code == OS_OK);
  return 0;
}

typedef struct worker_io_ctx
{
  os_block blk;
  bool is_write;
  HANDLE started_event;
  os_result result;
} worker_io_ctx;

static DWORD WINAPI block_io_worker_proc(LPVOID param)
{
  worker_io_ctx *ctx = (worker_io_ctx *)param;
  if (ctx->started_event != NULL)
    {
      SetEvent(ctx->started_event);
    }
  if (ctx->is_write)
    {
      ctx->result = os_block_write(ctx->blk,
                                   1u,
                                   g_worker_buf,
                                   1u,
                                   OS_DEADLINE_MS(5000));
    }
  else
    {
      ctx->result = os_block_read(ctx->blk,
                                  0u,
                                  g_worker_buf,
                                  1u,
                                  OS_DEADLINE_MS(5000));
    }
  return 0;
}

typedef struct notify_worker_ctx
{
  os_block_port *port;
  volatile LONG finished;
} notify_worker_ctx;

static DWORD WINAPI notify_worker_proc(LPVOID param)
{
  notify_worker_ctx *ctx = (notify_worker_ctx *)param;
  os_block_backend_notify_event(ctx->port, OS_BLOCK_EV_IO_ERROR);
  InterlockedExchange(&ctx->finished, 1);
  return 0;
}

typedef struct close_worker_ctx
{
  os_block blk;
  volatile LONG close_done;
  os_result result;
} close_worker_ctx;

static DWORD WINAPI close_worker_proc(LPVOID param)
{
  close_worker_ctx *ctx = (close_worker_ctx *)param;
  ctx->result = os_block_close(ctx->blk, OS_DEADLINE_MS(3000));
  InterlockedExchange(&ctx->close_done, 1);
  return 0;
}

typedef struct abort_worker_ctx
{
  os_block blk;
  os_result result;
} abort_worker_ctx;

static DWORD WINAPI abort_worker_proc(LPVOID param)
{
  abort_worker_ctx *ctx = (abort_worker_ctx *)param;
  ctx->result = os_block_abort(ctx->blk);
  return 0;
}

static void test_block_inspect_port(const os_block_port *port,
                                    uint32_t *out_active_ops,
                                    bool *out_closing,
                                    bool *out_waiting_abort)
{
  uint32_t active_ops = 0u;
  bool closing = false;
  bool waiting_abort = false;

  if (os_block_port_is_ready_acq(port))
    {
      block_sync_priv *priv = (block_sync_priv *)(uintptr_t)port->sync_storage;
      irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_block_port_is_ready_acq(port))
        {
          active_ops = priv->sync.session.active_ops;
          closing = os_typed_session_is_teardown_locked(&priv->sync.session);
          waiting_abort =
            !os_typed_wq_empty_locked(&priv->abort_ref.waiters);
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  if (out_active_ops != NULL)
    {
      *out_active_ops = active_ops;
    }
  if (out_closing != NULL)
    {
      *out_closing = closing;
    }
  if (out_waiting_abort != NULL)
    {
      *out_waiting_abort = waiting_abort;
    }
}

static bool wait_for_active_ops_at_least(const os_block_port *port,
                                         uint32_t target_ops,
                                         uint32_t timeout_ms)
{
  uint64_t deadline_ns =
    os_typed_now_ns() + (uint64_t)timeout_ms * UINT64_C(1000000);
  uint32_t active_ops = 0u;

  for (;;)
    {
      test_block_inspect_port(port, &active_ops, NULL, NULL);
      if (active_ops >= target_ops)
        {
          break;
        }
      if (os_typed_now_ns() >= deadline_ns)
        {
          return false;
        }
      if (!SwitchToThread())
        {
          Sleep(1);
        }
    }

  (void)SwitchToThread();
  return true;
}

static bool wait_for_port_closing(const os_block_port *port,
                                  uint32_t timeout_ms)
{
  uint64_t deadline_ns =
    os_typed_now_ns() + (uint64_t)timeout_ms * UINT64_C(1000000);
  bool closing = false;

  for (;;)
    {
      test_block_inspect_port(port, NULL, &closing, NULL);
      if (closing)
        {
          break;
        }
      if (os_typed_now_ns() >= deadline_ns)
        {
          return false;
        }
      if (!SwitchToThread())
        {
          Sleep(1);
        }
    }

  (void)SwitchToThread();
  return true;
}

static bool wait_for_io_waiting_abort_done(const os_block_port *port,
                                           uint32_t timeout_ms)
{
  uint64_t deadline_ns =
    os_typed_now_ns() + (uint64_t)timeout_ms * UINT64_C(1000000);
  bool waiting_abort = false;

  for (;;)
    {
      test_block_inspect_port(port, NULL, NULL, &waiting_abort);
      if (waiting_abort)
        {
          break;
        }
      if (os_typed_now_ns() >= deadline_ns)
        {
          return false;
        }
      if (!SwitchToThread())
        {
          Sleep(1);
        }
    }

  return true;
}

static int test_cross_thread_abort_and_close_quiesce(void)
{
  os_block blk = { 0u };
  worker_io_ctx r_ctx;
  worker_io_ctx w_ctx;
  test_block_ev_sink hold_sink;
  notify_worker_ctx n_ctx;
  close_worker_ctx c_ctx;
  HANDLE w_started;
  HANDLE th_r;
  HANDLE th_w;
  HANDLE th_n;
  HANDLE th_c;

  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

  /* Part A: os_block_abort wakes both active backend reader & queued waiter */
  ResetEvent(g_mock_hw.read_entered_event);
  ResetEvent(g_mock_hw.abort_wake_event);
  g_mock_hw.stall_read = true;
  mock_hw_abort_set(&g_mock_hw, false);

  memset(&r_ctx, 0, sizeof(r_ctx));
  r_ctx.blk = blk;
  r_ctx.is_write = false;

  w_started = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(w_started != NULL);
  memset(&w_ctx, 0, sizeof(w_ctx));
  w_ctx.blk = blk;
  w_ctx.is_write = true;
  w_ctx.started_event = w_started;

  th_r = CreateThread(NULL, 0, block_io_worker_proc, &r_ctx, 0, NULL);
  TEST_CHECK(th_r != NULL);
  TEST_CHECK(WaitForSingleObject(g_mock_hw.read_entered_event, 2000u) == WAIT_OBJECT_0);

  th_w = CreateThread(NULL, 0, block_io_worker_proc, &w_ctx, 0, NULL);
  TEST_CHECK(th_w != NULL);
  TEST_CHECK(WaitForSingleObject(w_started, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(wait_for_active_ops_at_least(g_mock_hw.port, 2u, 2000u));

  TEST_CHECK(os_block_abort(blk).code == OS_OK);

  TEST_CHECK(WaitForSingleObject(th_r, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_w, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_r);
  CloseHandle(th_w);
  CloseHandle(w_started);

  TEST_CHECK(r_ctx.result.code == OS_CANCELLED);
  TEST_CHECK(w_ctx.result.code == OS_CANCELLED);

  /* Session stays usable after os_block_abort! */
  g_mock_hw.stall_read = false;
  TEST_CHECK(os_block_read(blk, 0u, g_rx_buf, 1u, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Part B: os_block_close drains BOTH active I/O AND callback_running */
  memset(&hold_sink, 0, sizeof(hold_sink));
  hold_sink.base.on_event = on_block_event_cb;
  hold_sink.hold_enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  hold_sink.hold_release_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(hold_sink.hold_enter_event != NULL && hold_sink.hold_release_event != NULL);

  TEST_CHECK(os_block_set_listener(blk, &hold_sink.base, OS_BLOCK_EV_IO_ERROR).code == OS_OK);

  ResetEvent(g_mock_hw.read_entered_event);
  ResetEvent(g_mock_hw.abort_wake_event);
  g_mock_hw.stall_read = true;
  mock_hw_abort_set(&g_mock_hw, false);

  memset(&r_ctx, 0, sizeof(r_ctx));
  r_ctx.blk = blk;
  th_r = CreateThread(NULL, 0, block_io_worker_proc, &r_ctx, 0, NULL);
  TEST_CHECK(th_r != NULL);
  TEST_CHECK(WaitForSingleObject(g_mock_hw.read_entered_event, 2000u) == WAIT_OBJECT_0);

  memset(&n_ctx, 0, sizeof(n_ctx));
  n_ctx.port = g_mock_hw.port;
  th_n = CreateThread(NULL, 0, notify_worker_proc, &n_ctx, 0, NULL);
  TEST_CHECK(th_n != NULL);
  TEST_CHECK(WaitForSingleObject(hold_sink.hold_enter_event, 2000u) == WAIT_OBJECT_0);

  memset(&c_ctx, 0, sizeof(c_ctx));
  c_ctx.blk = blk;
  th_c = CreateThread(NULL, 0, close_worker_proc, &c_ctx, 0, NULL);
  TEST_CHECK(th_c != NULL);

  /* Active read gets aborted immediately, while close MUST still wait for listener callback! */
  TEST_CHECK(WaitForSingleObject(th_r, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_r);
  TEST_CHECK(r_ctx.result.code == OS_CANCELLED);
  TEST_CHECK(wait_for_port_closing(g_mock_hw.port, 2000u));
  TEST_CHECK(WaitForSingleObject(th_c, 0u) == WAIT_TIMEOUT);
  TEST_CHECK(InterlockedCompareExchange(&c_ctx.close_done, 0, 0) == 0);

  /* Release listener callback -> close completes and parks clock */
  SetEvent(hold_sink.hold_release_event);
  TEST_CHECK(WaitForSingleObject(th_n, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_c, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_n);
  CloseHandle(th_c);
  CloseHandle(hold_sink.hold_enter_event);
  CloseHandle(hold_sink.hold_release_event);

  g_mock_hw.stall_read = false;
  TEST_CHECK(c_ctx.result.code == OS_OK);
  TEST_CHECK(g_clk_active_count == 0);
  return 0;
}

#if defined(__GNUC__) || defined(__clang__)
#  define PACKED_CANARY __attribute__((packed))
#else
#  define PACKED_CANARY
#endif

struct PACKED_CANARY ssz_canary_frame
{
  uint8_t pre[4];
  blksize_t ssz;
  uint8_t post[4];
};

struct PACKED_CANARY cnt_canary_frame
{
  uint8_t pre[4];
  blkcnt_t cnt;
  uint8_t post[4];
};

static int test_vfs_mutex_partitions_and_ioctl_widths(void)
{
  struct inode *vfs_node;
  const struct block_operations *bops;
  os_block blk = { 0u };
  os_block_info live_info;
  struct ssz_canary_frame ssz_frame;
  struct cnt_canary_frame cnt_frame;
  uint32_t open_before;
  uint32_t sync_before;
  uint32_t close_before;

  vfs_node = host_fs_find_blockdriver("/dev/sd0");
  TEST_CHECK(vfs_node != NULL && vfs_node->u.i_bops != NULL);
  bops = vfs_node->u.i_bops;

  /* 1. Raw open active -> VFS open & VFS geometry rejected with -EBUSY */
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(bops->open(vfs_node) == -EBUSY);
  TEST_CHECK(bops->geometry(vfs_node, &g_geo) == -EBUSY);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 2. VFS multi-partition open refs: 0 -> 1 -> 2 -> 1 -> 0 */
  open_before = g_mock_hw.open_calls;
  close_before = g_mock_hw.close_calls;
  sync_before = g_mock_hw.sync_calls;

  TEST_CHECK(bops->open(vfs_node) == OK); /* 0 -> 1 */
  TEST_CHECK(g_mock_hw.port->vfs_open_refs == 1u);
  TEST_CHECK(g_mock_hw.open_calls == open_before + 1u);
  TEST_CHECK(g_clk_active_count == 1);

  /* Raw open blocked with OS_BUSY while VFS mounted, and VFS_MOUNTED flag reflected */
  {
    bool avail = false;
    bool changed = false;
    bool writable = false;
    TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_BUSY);
    TEST_CHECK(os_block_open_path("/dev/typed/sd0", &blk).code == OS_BUSY);
    TEST_CHECK(os_block_vfs_probe_geometry(g_mock_hw.port,
                                           &live_info,
                                           &avail,
                                           &changed,
                                           &writable,
                                           0u).code == OS_OK);
    TEST_CHECK(avail && !changed && writable);
    TEST_CHECK((live_info.flags & OS_BLOCK_FLAG_VFS_MOUNTED) != 0u);
  }

  /* Second partition mounts -> 1 -> 2 without re-opening hardware */
  TEST_CHECK(bops->open(vfs_node) == OK); /* 1 -> 2 */
  TEST_CHECK(g_mock_hw.port->vfs_open_refs == 2u);
  TEST_CHECK(g_mock_hw.open_calls == open_before + 1u);

  /* VFS read / write across sectors */
  memset(g_tx_buf, 0x5Au, MOCK_SECTOR_BYTES * 2u);
  memset(g_rx_buf, 0x00u, MOCK_SECTOR_BYTES * 2u);
  TEST_CHECK(bops->write(vfs_node, g_tx_buf, 8u, 2u) == 2);
  TEST_CHECK(bops->read(vfs_node, g_rx_buf, 8u, 2u) == 2);
  TEST_CHECK(memcmp(g_tx_buf, g_rx_buf, MOCK_SECTOR_BYTES * 2u) == 0);

  /* Read-only enforcement returns -EROFS */
  g_mock_hw.read_only = true;
  TEST_CHECK(bops->write(vfs_node, g_tx_buf, 8u, 1u) == -EROFS);
  g_mock_hw.read_only = false;

  /* 3. BIOC_BLKSSZGET exact 2-byte write canary ([D-4]) */
  memset(&ssz_frame, 0xA5, sizeof(ssz_frame));
  ssz_frame.ssz = -1;
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_BLKSSZGET, 0UL) == -EINVAL);
  TEST_CHECK(bops->ioctl(vfs_node,
                         BIOC_BLKSSZGET,
                         (unsigned long)(uintptr_t)&ssz_frame.ssz) == OK);
  TEST_CHECK(ssz_frame.ssz == 512);
  TEST_CHECK(ssz_frame.pre[0] == 0xA5u && ssz_frame.pre[1] == 0xA5u &&
             ssz_frame.pre[2] == 0xA5u && ssz_frame.pre[3] == 0xA5u);
  TEST_CHECK(ssz_frame.post[0] == 0xA5u && ssz_frame.post[1] == 0xA5u &&
             ssz_frame.post[2] == 0xA5u && ssz_frame.post[3] == 0xA5u);

  /* 4. BIOC_BLKGETSIZE exact 4-byte write + >UINT32_MAX -EOVERFLOW check ([D-4]) */
  memset(&cnt_frame, 0x5A, sizeof(cnt_frame));
  cnt_frame.cnt = 0u;
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_BLKGETSIZE, 0UL) == -EINVAL);
  TEST_CHECK(bops->ioctl(vfs_node,
                         BIOC_BLKGETSIZE,
                         (unsigned long)(uintptr_t)&cnt_frame.cnt) == OK);
  TEST_CHECK(cnt_frame.cnt == MOCK_MAX_SECTORS);
  TEST_CHECK(cnt_frame.pre[0] == 0x5Au && cnt_frame.pre[3] == 0x5Au);
  TEST_CHECK(cnt_frame.post[0] == 0x5Au && cnt_frame.post[3] == 0x5Au);

  g_mock_hw.reported_sectors = UINT64_C(0x100000000); /* > 32-bit blkcnt_t */
  memset(&cnt_frame, 0x3C, sizeof(cnt_frame));
  TEST_CHECK(bops->geometry(vfs_node, &g_geo) == -EOVERFLOW);
  TEST_CHECK(bops->ioctl(vfs_node,
                         BIOC_BLKGETSIZE,
                         (unsigned long)(uintptr_t)&cnt_frame.cnt) == -EOVERFLOW);
  TEST_CHECK(cnt_frame.cnt == 0x3C3C3C3Cu);
  g_mock_hw.reported_sectors = MOCK_MAX_SECTORS;

  /* 5. BIOC_FLUSH, BIOC_PROBE, BIOC_DISCARD, and MTDIOC_GEOMETRY -> -ENOTTY */
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_FLUSH, 0UL) == OK);
  TEST_CHECK(g_mock_hw.sync_calls == sync_before + 1u);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_PROBE, 0UL) == OK);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_DISCARD, 0UL) == OK);
  TEST_CHECK(bops->ioctl(vfs_node, MTDIOC_GEOMETRY, (unsigned long)(uintptr_t)&g_geo) == -ENOTTY);
  TEST_CHECK(bops->ioctl(vfs_node, 0x7FFF, 0UL) == -ENOTTY);

  /* 6. Close partition 1 (2 -> 1): stays open, raw open still OS_BUSY */
  TEST_CHECK(bops->close(vfs_node) == OK);
  TEST_CHECK(g_mock_hw.port->vfs_open_refs == 1u);
  TEST_CHECK(g_mock_hw.close_calls == close_before);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_BUSY);

  /* 7. Close partition 2 (1 -> 0): syncs + closes hardware, raw open allowed again */
  TEST_CHECK(bops->close(vfs_node) == OK);
  TEST_CHECK(g_mock_hw.port->vfs_open_refs == 0u);
  TEST_CHECK(g_mock_hw.sync_calls == sync_before + 2u);
  TEST_CHECK(g_mock_hw.close_calls == close_before + 1u);
  TEST_CHECK(g_clk_active_count == 0);

  /* Parked >32-bit sector overflow check */
  g_mock_hw.reported_sectors = UINT64_C(0x100000000);
  TEST_CHECK(bops->geometry(vfs_node, &g_geo) == -EOVERFLOW);
  g_mock_hw.reported_sectors = MOCK_MAX_SECTORS;

  /* 8. VFS mounted media swap sets geo_mediachanged=true and returns -ENODEV */
  TEST_CHECK(bops->open(vfs_node) == OK);
  mock_simulate_card_remove();
  mock_simulate_card_insert(MOCK_MAX_SECTORS, false);

  TEST_CHECK(bops->geometry(vfs_node, &g_geo) == OK);
  TEST_CHECK(g_geo.geo_mediachanged);
  TEST_CHECK(bops->read(vfs_node, g_rx_buf, 0u, 1u) == -ENODEV);
  TEST_CHECK(bops->write(vfs_node, g_tx_buf, 0u, 1u) == -ENODEV);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_FLUSH, 0UL) == -ENODEV);
  TEST_CHECK(bops->close(vfs_node) == OK);
  TEST_CHECK(g_clk_active_count == 0);

  /* 9. Unready device state (dev->state != OS_DEVICE_STATE_READY) rejected with -ENODEV ([A1-2]) */
  {
    os_device_desc *sd0_mut = (os_device_desc *)(uintptr_t)os_platform_device_at(0u);
    TEST_CHECK(sd0_mut != NULL);
    sd0_mut->state = OS_DEVICE_STATE_FAILED;
    TEST_CHECK(bops->open(vfs_node) == -ENODEV);
    TEST_CHECK(bops->geometry(vfs_node, &g_geo) == -ENODEV);
    TEST_CHECK(bops->read(vfs_node, g_rx_buf, 0u, 1u) == -ENODEV);
    TEST_CHECK(bops->write(vfs_node, g_tx_buf, 0u, 1u) == -ENODEV);
    TEST_CHECK(bops->ioctl(vfs_node, BIOC_PROBE, 0UL) == -ENODEV);
    TEST_CHECK(bops->ioctl(vfs_node, BIOC_DISCARD, 0UL) == -ENODEV);
    sd0_mut->state = OS_DEVICE_STATE_READY;
  }

  return 0;
}

#define STRESS_ITERS 80u

typedef struct vfs_stress_rw_ctx
{
  struct inode *node;
  HANDLE start_gate;
  uint32_t worker_idx;
  blkcnt_t base_lba;
  volatile LONG failed;
} vfs_stress_rw_ctx;

typedef struct vfs_stress_geo_ctx
{
  struct inode *node;
  HANDLE start_gate;
  uint32_t geo_idx;
  volatile LONG failed;
} vfs_stress_geo_ctx;

static _Alignas(64) uint8_t g_stress_tx[4][MOCK_SECTOR_BYTES * 2u];
static _Alignas(64) uint8_t g_stress_rx[4][MOCK_SECTOR_BYTES * 2u];
static struct geometry      g_stress_geo[2];
static vfs_stress_rw_ctx    g_stress_rw_ctx[4];
static vfs_stress_geo_ctx   g_stress_geo_ctx[2];

static uint8_t stress_pattern_byte(uint32_t worker_idx, uint32_t iter, uint32_t off)
{
  return (uint8_t)(((worker_idx + 1u) * 53u + iter * 17u + (off & 0xFFu) * 7u) ^ 0xA5u);
}

static DWORD WINAPI vfs_stress_rw_proc(LPVOID param)
{
  vfs_stress_rw_ctx *ctx = (vfs_stress_rw_ctx *)param;
  const struct block_operations *bops = ctx->node->u.i_bops;
  uint8_t *tx = g_stress_tx[ctx->worker_idx];
  uint8_t *rx = g_stress_rx[ctx->worker_idx];
  uint32_t iter;
  uint32_t k;

  (void)WaitForSingleObject(ctx->start_gate, 2000u);

  for (iter = 0u; iter < STRESS_ITERS; iter++)
    {
      blkcnt_t lba = ctx->base_lba + (blkcnt_t)((iter & 1u) * 2u);

      for (k = 0u; k < MOCK_SECTOR_BYTES * 2u; k++)
        {
          tx[k] = stress_pattern_byte(ctx->worker_idx, iter, k);
        }

      if (bops->write(ctx->node, tx, lba, 2u) != 2)
        {
          InterlockedExchange(&ctx->failed, 1);
          return 1;
        }

      if ((iter % 4u) == 3u)
        {
          if (bops->ioctl(ctx->node, BIOC_FLUSH, 0UL) != OK)
            {
              InterlockedExchange(&ctx->failed, 1);
              return 1;
            }
        }

      memset(rx, 0, MOCK_SECTOR_BYTES * 2u);
      if (bops->read(ctx->node, rx, lba, 2u) != 2)
        {
          InterlockedExchange(&ctx->failed, 1);
          return 1;
        }

      if (memcmp(tx, rx, MOCK_SECTOR_BYTES * 2u) != 0)
        {
          InterlockedExchange(&ctx->failed, 1);
          return 1;
        }
    }

  return 0;
}

static DWORD WINAPI vfs_stress_geo_proc(LPVOID param)
{
  vfs_stress_geo_ctx *ctx = (vfs_stress_geo_ctx *)param;
  const struct block_operations *bops = ctx->node->u.i_bops;
  struct geometry *geo = &g_stress_geo[ctx->geo_idx];
  blksize_t ssz = 0;
  blkcnt_t nblk = 0u;
  uint32_t iter;

  (void)WaitForSingleObject(ctx->start_gate, 2000u);

  for (iter = 0u; iter < STRESS_ITERS; iter++)
    {
      if (bops->geometry(ctx->node, geo) != OK ||
          !geo->geo_available ||
          geo->geo_mediachanged ||
          geo->geo_nsectors != MOCK_MAX_SECTORS ||
          geo->geo_sectorsize != MOCK_SECTOR_BYTES)
        {
          InterlockedExchange(&ctx->failed, 1);
          return 1;
        }

      if (bops->ioctl(ctx->node, BIOC_BLKSSZGET, (unsigned long)(uintptr_t)&ssz) != OK ||
          ssz != MOCK_SECTOR_BYTES)
        {
          InterlockedExchange(&ctx->failed, 1);
          return 1;
        }

      if (bops->ioctl(ctx->node, BIOC_BLKGETSIZE, (unsigned long)(uintptr_t)&nblk) != OK ||
          nblk != MOCK_MAX_SECTORS)
        {
          InterlockedExchange(&ctx->failed, 1);
          return 1;
        }
    }

  return 0;
}

typedef struct raw_stress_rw_ctx
{
  os_block blk;
  HANDLE start_gate;
  uint32_t worker_idx;
  uint64_t base_lba;
  volatile LONG failed;
} raw_stress_rw_ctx;

typedef struct raw_stress_info_ctx
{
  os_block blk;
  HANDLE start_gate;
  uint32_t info_idx;
  volatile LONG failed;
} raw_stress_info_ctx;

static os_block_info       g_stress_raw_info[2];
static raw_stress_rw_ctx   g_stress_raw_rw_ctx[4];
static raw_stress_info_ctx g_stress_raw_info_ctx[2];
static os_block_family_config_t g_bad_fcfg;
static os_device_desc           g_temp_dev;

static DWORD WINAPI raw_stress_rw_proc(LPVOID param)
{
  raw_stress_rw_ctx *ctx = (raw_stress_rw_ctx *)param;
  uint8_t *tx = g_stress_tx[ctx->worker_idx];
  uint8_t *rx = g_stress_rx[ctx->worker_idx];
  uint32_t iter;
  uint32_t k;

  (void)WaitForSingleObject(ctx->start_gate, 2000u);

  for (iter = 0u; iter < STRESS_ITERS; iter++)
    {
      uint64_t lba = ctx->base_lba + (uint64_t)((iter & 1u) * 2u);

      for (k = 0u; k < MOCK_SECTOR_BYTES * 2u; k++)
        {
          tx[k] = stress_pattern_byte(ctx->worker_idx + 4u, iter, k);
        }

      if (os_block_write(ctx->blk, lba, tx, 2u, OS_DEADLINE_MS(5000)).code != OS_OK)
        {
          InterlockedExchange(&ctx->failed, 1);
          return 1;
        }

      if ((iter % 4u) == 3u &&
          os_block_sync(ctx->blk, OS_DEADLINE_MS(5000)).code != OS_OK)
        {
          InterlockedExchange(&ctx->failed, 1);
          return 1;
        }

      memset(rx, 0, MOCK_SECTOR_BYTES * 2u);
      if (os_block_read(ctx->blk, lba, rx, 2u, OS_DEADLINE_MS(5000)).code != OS_OK ||
          memcmp(tx, rx, MOCK_SECTOR_BYTES * 2u) != 0)
        {
          InterlockedExchange(&ctx->failed, 1);
          return 1;
        }
    }

  return 0;
}

static DWORD WINAPI raw_stress_info_proc(LPVOID param)
{
  raw_stress_info_ctx *ctx = (raw_stress_info_ctx *)param;
  os_block_info *inf = &g_stress_raw_info[ctx->info_idx];
  uint32_t iter;

  (void)WaitForSingleObject(ctx->start_gate, 2000u);

  for (iter = 0u; iter < STRESS_ITERS; iter++)
    {
      if (os_block_get_info(ctx->blk, inf).code != OS_OK ||
          inf->sector_count != MOCK_MAX_SECTORS ||
          inf->sector_bytes != MOCK_SECTOR_BYTES ||
          (inf->flags & OS_BLOCK_FLAG_MEDIA_PRESENT) == 0u)
        {
          InterlockedExchange(&ctx->failed, 1);
          return 1;
        }
    }

  return 0;
}

static int test_vfs_multithreaded_concurrent_stress(void)
{
  struct inode *vfs_node;
  const struct block_operations *bops;
  os_block blk = { 0u };
  HANDLE start_gate;
  HANDLE threads[6];
  uint32_t i;
  uint32_t k;

  vfs_node = host_fs_find_blockdriver("/dev/sd0");
  TEST_CHECK(vfs_node != NULL && vfs_node->u.i_bops != NULL);
  bops = vfs_node->u.i_bops;

  /* Phase 1: Simulate two mounted partitions sharing /dev/sd0 (vfs_open_refs == 2) */
  TEST_CHECK(bops->open(vfs_node) == OK);
  TEST_CHECK(bops->open(vfs_node) == OK);
  TEST_CHECK(g_mock_hw.port->vfs_open_refs == 2u);

  InterlockedExchange(&g_mock_hw.active_bus_io, 0);
  InterlockedExchange(&g_mock_hw.max_bus_io, 0);
  InterlockedExchange(&g_mock_hw.bus_collision, 0);
  g_mock_hw.stress_yield = true;

  start_gate = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(start_gate != NULL);

  for (i = 0u; i < 4u; i++)
    {
      memset(&g_stress_rw_ctx[i], 0, sizeof(g_stress_rw_ctx[i]));
      g_stress_rw_ctx[i].node = vfs_node;
      g_stress_rw_ctx[i].start_gate = start_gate;
      g_stress_rw_ctx[i].worker_idx = i;
      g_stress_rw_ctx[i].base_lba = (blkcnt_t)(i * 8u);
      threads[i] = CreateThread(NULL, 0, vfs_stress_rw_proc, &g_stress_rw_ctx[i], 0, NULL);
      TEST_CHECK(threads[i] != NULL);
    }

  for (i = 0u; i < 2u; i++)
    {
      memset(&g_stress_geo_ctx[i], 0, sizeof(g_stress_geo_ctx[i]));
      g_stress_geo_ctx[i].node = vfs_node;
      g_stress_geo_ctx[i].start_gate = start_gate;
      g_stress_geo_ctx[i].geo_idx = i;
      threads[4u + i] = CreateThread(NULL, 0, vfs_stress_geo_proc, &g_stress_geo_ctx[i], 0, NULL);
      TEST_CHECK(threads[4u + i] != NULL);
    }

  /* Release all 6 VFS threads simultaneously */
  SetEvent(start_gate);
  TEST_CHECK(WaitForMultipleObjects(6u, threads, TRUE, 10000u) == WAIT_OBJECT_0);

  for (i = 0u; i < 6u; i++)
    {
      CloseHandle(threads[i]);
    }
  CloseHandle(start_gate);
  g_mock_hw.stress_yield = false;

  /* Verify zero worker failures and strict <=1 in-flight bus I/O serialization */
  for (i = 0u; i < 4u; i++)
    {
      TEST_CHECK(g_stress_rw_ctx[i].failed == 0);
    }
  for (i = 0u; i < 2u; i++)
    {
      TEST_CHECK(g_stress_geo_ctx[i].failed == 0);
    }
  TEST_CHECK(g_mock_hw.bus_collision == 0);
  TEST_CHECK(g_mock_hw.max_bus_io == 1);
  TEST_CHECK(g_mock_hw.active_bus_io == 0);

  /* Verify final persisted sector contents across all 4 partition slices */
  for (i = 0u; i < 4u; i++)
    {
      uint32_t last_even = STRESS_ITERS - 2u;
      uint32_t last_odd  = STRESS_ITERS - 1u;
      blkcnt_t base_lba  = (blkcnt_t)(i * 8u);

      TEST_CHECK(bops->read(vfs_node, g_rx_buf, base_lba, 4u) == 4);
      for (k = 0u; k < MOCK_SECTOR_BYTES * 2u; k++)
        {
          TEST_CHECK(g_rx_buf[k] == stress_pattern_byte(i, last_even, k));
          TEST_CHECK(g_rx_buf[MOCK_SECTOR_BYTES * 2u + k] ==
                     stress_pattern_byte(i, last_odd, k));
        }
    }

  TEST_CHECK(bops->close(vfs_node) == OK);
  TEST_CHECK(bops->close(vfs_node) == OK);
  TEST_CHECK(g_mock_hw.port->vfs_open_refs == 0u);
  TEST_CHECK(g_clk_active_count == 0);

  /* Phase 2: Raw session concurrent read/write/sync + os_block_get_info ([B1-3] / [B1-7]) */
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

  InterlockedExchange(&g_mock_hw.active_bus_io, 0);
  InterlockedExchange(&g_mock_hw.max_bus_io, 0);
  InterlockedExchange(&g_mock_hw.bus_collision, 0);
  g_mock_hw.stress_yield = true;

  start_gate = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(start_gate != NULL);

  for (i = 0u; i < 4u; i++)
    {
      memset(&g_stress_raw_rw_ctx[i], 0, sizeof(g_stress_raw_rw_ctx[i]));
      g_stress_raw_rw_ctx[i].blk = blk;
      g_stress_raw_rw_ctx[i].start_gate = start_gate;
      g_stress_raw_rw_ctx[i].worker_idx = i;
      g_stress_raw_rw_ctx[i].base_lba = (uint64_t)(i * 8u);
      threads[i] = CreateThread(NULL, 0, raw_stress_rw_proc, &g_stress_raw_rw_ctx[i], 0, NULL);
      TEST_CHECK(threads[i] != NULL);
    }

  for (i = 0u; i < 2u; i++)
    {
      memset(&g_stress_raw_info_ctx[i], 0, sizeof(g_stress_raw_info_ctx[i]));
      g_stress_raw_info_ctx[i].blk = blk;
      g_stress_raw_info_ctx[i].start_gate = start_gate;
      g_stress_raw_info_ctx[i].info_idx = i;
      threads[4u + i] = CreateThread(NULL, 0, raw_stress_info_proc, &g_stress_raw_info_ctx[i], 0, NULL);
      TEST_CHECK(threads[4u + i] != NULL);
    }

  SetEvent(start_gate);
  TEST_CHECK(WaitForMultipleObjects(6u, threads, TRUE, 10000u) == WAIT_OBJECT_0);

  for (i = 0u; i < 6u; i++)
    {
      CloseHandle(threads[i]);
    }
  CloseHandle(start_gate);
  g_mock_hw.stress_yield = false;

  for (i = 0u; i < 4u; i++)
    {
      TEST_CHECK(g_stress_raw_rw_ctx[i].failed == 0);
    }
  for (i = 0u; i < 2u; i++)
    {
      TEST_CHECK(g_stress_raw_info_ctx[i].failed == 0);
    }
  TEST_CHECK(g_mock_hw.bus_collision == 0);
  TEST_CHECK(g_mock_hw.max_bus_io == 1);
  TEST_CHECK(g_mock_hw.active_bus_io == 0);

  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_clk_active_count == 0);
  return 0;
}

static int test_b1_red_probes(void)
{
  struct inode *vfs_node;
  const struct block_operations *bops;
  os_block blk = { 0u };
  os_block tmp_blk = { 0u };
  os_block_info info;
  struct ssz_canary_frame ssz_frame;
  struct cnt_canary_frame cnt_frame;
  blksize_t ssz = 0;
  blkcnt_t cnt = 0u;
  worker_io_ctx r_ctx;
  worker_io_ctx w_ctx;
  abort_worker_ctx a_ctx;
  close_worker_ctx c_ctx;
  HANDLE th_r;
  HANDLE th_w;
  HANDLE th_a;
  HANDLE th_c;
  uint32_t writes_before;
  uint32_t closes_before;

  vfs_node = host_fs_find_blockdriver("/dev/sd0");
  TEST_CHECK(vfs_node != NULL && vfs_node->u.i_bops != NULL);
  bops = vfs_node->u.i_bops;

  /* -----------------------------------------------------------------------
   * Probe A ([B1-2]): Held mock_hw_abort barrier + OS_IO_ERROR -> OS_CANCELLED
   *   1) In-flight abort MUST NOT clobber subsequent new os_block_write
   *   2) Aborted read returning OS_IO_ERROR from backend converges to OS_CANCELLED
   *   3) os_block_close waits for in-flight os_block_abort before disabling clock
   * ----------------------------------------------------------------------- */
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

  ResetEvent(g_mock_hw.read_entered_event);
  ResetEvent(g_mock_hw.abort_wake_event);
  ResetEvent(g_mock_hw.abort_entered_event);
  ResetEvent(g_mock_hw.abort_release_event);
  g_mock_hw.stall_read = true;
  mock_hw_abort_set(&g_mock_hw, false);
  g_mock_hw.hold_abort = true;
  g_mock_hw.abort_returns_io_error = true;
  g_mock_hw.aborted_innocent_write = false;
  writes_before = g_mock_hw.write_calls;

  memset(g_worker_buf, 0x3Eu, MOCK_SECTOR_BYTES);
  memset(&r_ctx, 0, sizeof(r_ctx));
  r_ctx.blk = blk;
  r_ctx.is_write = false;

  th_r = CreateThread(NULL, 0, block_io_worker_proc, &r_ctx, 0, NULL);
  TEST_CHECK(th_r != NULL);
  TEST_CHECK(WaitForSingleObject(g_mock_hw.read_entered_event, 2000u) == WAIT_OBJECT_0);

  memset(&a_ctx, 0, sizeof(a_ctx));
  a_ctx.blk = blk;
  th_a = CreateThread(NULL, 0, abort_worker_proc, &a_ctx, 0, NULL);
  TEST_CHECK(th_a != NULL);
  TEST_CHECK(WaitForSingleObject(g_mock_hw.abort_entered_event, 2000u) == WAIT_OBJECT_0);

  /* Confirm reader has exited mock_hw_read (with OS_IO_ERROR) and is now
   * holding io_locked while blocked on abort_done_sem!
   */
  TEST_CHECK(wait_for_io_waiting_abort_done(g_mock_hw.port, 2000u));
  g_mock_hw.stall_read = false;

  memset(&w_ctx, 0, sizeof(w_ctx));
  w_ctx.blk = blk;
  w_ctx.is_write = true;
  th_w = CreateThread(NULL, 0, block_io_worker_proc, &w_ctx, 0, NULL);
  TEST_CHECK(th_w != NULL);
  TEST_CHECK(wait_for_active_ops_at_least(g_mock_hw.port, 3u, 2000u));
  TEST_CHECK(g_mock_hw.write_calls == writes_before);

  SetEvent(g_mock_hw.abort_release_event);
  TEST_CHECK(WaitForSingleObject(th_a, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_r, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_w, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_a);
  CloseHandle(th_r);
  CloseHandle(th_w);

  TEST_CHECK(a_ctx.result.code == OS_OK);
  TEST_CHECK(r_ctx.result.code == OS_CANCELLED);
  TEST_CHECK(w_ctx.result.code == OS_OK);
  TEST_CHECK(!g_mock_hw.aborted_innocent_write);
  TEST_CHECK(g_mock_hw.write_calls == writes_before + 1u);

  /* Sub-probe: os_block_close waits for in-flight os_block_abort before hw->close */
  ResetEvent(g_mock_hw.read_entered_event);
  ResetEvent(g_mock_hw.abort_wake_event);
  ResetEvent(g_mock_hw.abort_entered_event);
  ResetEvent(g_mock_hw.abort_release_event);
  g_mock_hw.stall_read = true;
  mock_hw_abort_set(&g_mock_hw, false);
  g_mock_hw.hold_abort = true;
  g_mock_hw.clk_active_at_abort_exit = -1;
  closes_before = g_mock_hw.close_calls;

  memset(&r_ctx, 0, sizeof(r_ctx));
  r_ctx.blk = blk;
  th_r = CreateThread(NULL, 0, block_io_worker_proc, &r_ctx, 0, NULL);
  TEST_CHECK(th_r != NULL);
  TEST_CHECK(WaitForSingleObject(g_mock_hw.read_entered_event, 2000u) == WAIT_OBJECT_0);

  memset(&a_ctx, 0, sizeof(a_ctx));
  a_ctx.blk = blk;
  th_a = CreateThread(NULL, 0, abort_worker_proc, &a_ctx, 0, NULL);
  TEST_CHECK(th_a != NULL);
  TEST_CHECK(WaitForSingleObject(g_mock_hw.abort_entered_event, 2000u) == WAIT_OBJECT_0);

  memset(&c_ctx, 0, sizeof(c_ctx));
  c_ctx.blk = blk;
  th_c = CreateThread(NULL, 0, close_worker_proc, &c_ctx, 0, NULL);
  TEST_CHECK(th_c != NULL);
  TEST_CHECK(wait_for_port_closing(g_mock_hw.port, 2000u));

  TEST_CHECK(g_mock_hw.close_calls == closes_before);
  TEST_CHECK(g_clk_active_count == 1);
  TEST_CHECK(InterlockedCompareExchange(&c_ctx.close_done, 0, 0) == 0);

  SetEvent(g_mock_hw.abort_release_event);
  TEST_CHECK(WaitForSingleObject(th_a, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_r, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_c, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_a);
  CloseHandle(th_r);
  CloseHandle(th_c);

  g_mock_hw.stall_read = false;
  g_mock_hw.hold_abort = false;
  g_mock_hw.abort_returns_io_error = false;
  TEST_CHECK(g_mock_hw.clk_active_at_abort_exit == 1);
  TEST_CHECK(r_ctx.result.code == OS_CANCELLED);
  TEST_CHECK(c_ctx.result.code == OS_OK);
  TEST_CHECK(g_clk_active_count == 0);

  /* -----------------------------------------------------------------------
   * Probe B ([B1-3]): ISR context (g_host_in_isr) rejected across ALL entrypoints
   * ----------------------------------------------------------------------- */
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

  g_host_in_isr = true;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &tmp_blk).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_block_open(NULL, NULL).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_block_open_path("/dev/typed/sdcard", &tmp_blk).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_block_open_path(NULL, NULL).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_block_get_info(blk, &info).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_block_get_info(blk, NULL).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_block_read(blk, 0u, g_rx_buf, 1u, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_block_write(blk, 0u, g_tx_buf, 1u, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_block_sync(blk, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_block_trim(blk, 0u, 1u, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(bops->open(vfs_node) == OK);

  g_host_in_isr = true;
  TEST_CHECK(bops->open(vfs_node) == -EPERM);
  TEST_CHECK(bops->read(vfs_node, g_rx_buf, 0u, 1u) == -EPERM);
  TEST_CHECK(bops->read(vfs_node, g_rx_buf, 0u, 0u) == -EPERM);
  TEST_CHECK(bops->write(vfs_node, g_tx_buf, 0u, 1u) == -EPERM);
  TEST_CHECK(bops->write(vfs_node, g_tx_buf, 0u, 0u) == -EPERM);
  TEST_CHECK(bops->geometry(vfs_node, &g_geo) == -EPERM);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_GEOMETRY, (unsigned long)(uintptr_t)&g_geo) == -EPERM);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_BLKSSZGET, (unsigned long)(uintptr_t)&ssz) == -EPERM);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_BLKGETSIZE, (unsigned long)(uintptr_t)&cnt) == -EPERM);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_FLUSH, 0UL) == -EPERM);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_PROBE, 0UL) == -EPERM);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_DISCARD, 0UL) == -EPERM);
  TEST_CHECK(bops->close(vfs_node) == -EPERM);
  g_host_in_isr = false;

  TEST_CHECK(bops->close(vfs_node) == OK);
  TEST_CHECK(g_clk_active_count == 0);

  /* -----------------------------------------------------------------------
   * Probe C ([B1-4] & [B1-7]):
   *   1) Unopened / swapped / read-only bops->read/write(..., nsectors=0)
   *   2) Multi-partition bops->open 1->2 rejects silent or notified swap (-ENODEV)
   *   3) Swapped card rejects ALL BIOC_* with -ENODEV (preserving stack canaries)
   * ----------------------------------------------------------------------- */
  TEST_CHECK(bops->read(vfs_node, g_rx_buf, 0u, 0u) == -ENODEV);
  TEST_CHECK(bops->write(vfs_node, g_tx_buf, 0u, 0u) == -ENODEV);

  TEST_CHECK(bops->open(vfs_node) == OK);
  TEST_CHECK(bops->read(vfs_node, g_rx_buf, 0u, 0u) == 0);
  TEST_CHECK(bops->write(vfs_node, g_tx_buf, 0u, 0u) == 0);

  /* Dynamic read-only toggle (Stage 2) on nsectors=0 + BIOC_DISCARD ([R3-02]) */
  g_mock_hw.read_only = true;
  TEST_CHECK(bops->read(vfs_node, g_rx_buf, 0u, 0u) == 0);
  TEST_CHECK(bops->write(vfs_node, g_tx_buf, 0u, 0u) == -EROFS);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_DISCARD, 0UL) == OK);
  TEST_CHECK(bops->close(vfs_node) == OK);

  /* Open-time read-only card (Stage 1 cached session_read_only) on nsectors=0 + BIOC_DISCARD ([R3-02]) */
  TEST_CHECK(bops->open(vfs_node) == OK);
  TEST_CHECK(bops->read(vfs_node, g_rx_buf, 0u, 0u) == 0);
  TEST_CHECK(bops->write(vfs_node, g_tx_buf, 0u, 0u) == -EROFS);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_DISCARD, 0UL) == OK);
  TEST_CHECK(bops->close(vfs_node) == OK);

  /* Parked read-only card succeeds BIOC_DISCARD (OK); parked empty slot returns -ENOMEDIUM */
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_DISCARD, 0UL) == OK);
  g_mock_hw.read_only = false;
  g_mock_hw.card_present = false;
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_PROBE, 0UL) == -ENOMEDIUM);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_DISCARD, 0UL) == -ENOMEDIUM);
  g_mock_hw.card_present = true;

  /* Silent poll-detected media swap before 2nd partition open (1 -> 2) */
  TEST_CHECK(bops->open(vfs_node) == OK);
  g_mock_hw.media_gen++;
  TEST_CHECK(bops->open(vfs_node) == -ENODEV);
  TEST_CHECK(g_mock_hw.port->vfs_open_refs == 1u);
  TEST_CHECK(bops->close(vfs_node) == OK);

  /* Notified hot-swap before 2nd partition open + nsectors=0 + BIOC_* -> -ENODEV */
  TEST_CHECK(bops->open(vfs_node) == OK);
  mock_simulate_card_remove();
  mock_simulate_card_insert(MOCK_MAX_SECTORS, false);

  TEST_CHECK(bops->open(vfs_node) == -ENODEV);
  TEST_CHECK(g_mock_hw.port->vfs_open_refs == 1u);
  TEST_CHECK(bops->read(vfs_node, g_rx_buf, 0u, 0u) == -ENODEV);
  TEST_CHECK(bops->write(vfs_node, g_tx_buf, 0u, 0u) == -ENODEV);

  memset(&ssz_frame, 0xA5, sizeof(ssz_frame));
  memset(&cnt_frame, 0x5A, sizeof(cnt_frame));
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_BLKSSZGET, (unsigned long)(uintptr_t)&ssz_frame.ssz) == -ENODEV);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_BLKGETSIZE, (unsigned long)(uintptr_t)&cnt_frame.cnt) == -ENODEV);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_FLUSH, 0UL) == -ENODEV);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_PROBE, 0UL) == -ENODEV);
  TEST_CHECK(bops->ioctl(vfs_node, BIOC_DISCARD, 0UL) == -ENODEV);
  TEST_CHECK(ssz_frame.ssz == (blksize_t)0xA5A5);
  TEST_CHECK(cnt_frame.cnt == 0x5A5A5A5Au);
  TEST_CHECK(bops->close(vfs_node) == OK);
  TEST_CHECK(g_clk_active_count == 0);

  /* -----------------------------------------------------------------------
   * Probe D ([B1-5]): media_gen == 0 -> OS_IO_ERROR & open-window hotplug rollback
   * ----------------------------------------------------------------------- */
  {
    uint32_t saved_gen = g_mock_hw.media_gen;

    /* 1. Backend open returns media_gen == 0 */
    g_mock_hw.card_present = true;
    g_mock_hw.media_gen = 0u;
    TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_IO_ERROR);
    TEST_CHECK(g_clk_active_count == 0);
    TEST_CHECK(bops->open(vfs_node) == -EIO);
    TEST_CHECK(g_clk_active_count == 0);
    TEST_CHECK(bops->geometry(vfs_node, &g_geo) == -EIO);
    TEST_CHECK(g_clk_active_count == 0);

    /* 2. Backend open returns valid gen, get_info returns media_generation == 0 */
    g_mock_hw.media_gen = saved_gen;
    g_mock_hw.override_info_media_gen = true;
    g_mock_hw.forced_info_media_gen = 0u;
    TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_IO_ERROR);
    TEST_CHECK(g_clk_active_count == 0);
    TEST_CHECK(bops->open(vfs_node) == -EIO);
    TEST_CHECK(g_clk_active_count == 0);

    /* 3. get_info returns mismatched media_generation != open media_gen */
    g_mock_hw.forced_info_media_gen = saved_gen + 7u;
    TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_MEDIA_CHANGED);
    TEST_CHECK(g_clk_active_count == 0);
    TEST_CHECK(bops->open(vfs_node) == -ENODEV);
    TEST_CHECK(g_clk_active_count == 0);
    g_mock_hw.override_info_media_gen = false;

    /* 4. get_info reports MEDIA_PRESENT == 0 after open */
    g_mock_hw.force_info_not_present = true;
    TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_NO_MEDIA);
    TEST_CHECK(g_clk_active_count == 0);
    TEST_CHECK(bops->open(vfs_node) == -ENOMEDIUM);
    TEST_CHECK(g_clk_active_count == 0);
    g_mock_hw.force_info_not_present = false;

    /* 5. Open-window concurrent OS_BLOCK_EV_MEDIA_INSERTED / REMOVED rollback */
    g_mock_hw.notify_during_open_events = OS_BLOCK_EV_MEDIA_INSERTED;
    TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_MEDIA_CHANGED);
    TEST_CHECK(g_clk_active_count == 0);
    TEST_CHECK(bops->open(vfs_node) == -ENODEV);
    TEST_CHECK(g_clk_active_count == 0);
    g_mock_hw.notify_during_open_events = 0u;
  }

  /* -----------------------------------------------------------------------
   * Probe E ([B1-7]):
   *   1) sector_bytes = 32768u -> BIOC_BLKSSZGET returns -EOVERFLOW & canary intact
   *   2) UINT32_MAX sector/LBA & pointer wrap-around bounds
   * ----------------------------------------------------------------------- */
  TEST_CHECK(bops->open(vfs_node) == OK);
  g_mock_hw.sector_bytes = 32768u; /* INT16_MAX + 1 */
  memset(&ssz_frame, 0xA5, sizeof(ssz_frame));
  ssz_frame.ssz = 0x1234;
  TEST_CHECK(bops->ioctl(vfs_node,
                         BIOC_BLKSSZGET,
                         (unsigned long)(uintptr_t)&ssz_frame.ssz) == -EOVERFLOW);
  TEST_CHECK(ssz_frame.ssz == 0x1234);
  TEST_CHECK(ssz_frame.pre[0] == 0xA5u && ssz_frame.pre[1] == 0xA5u &&
             ssz_frame.pre[2] == 0xA5u && ssz_frame.pre[3] == 0xA5u);
  TEST_CHECK(ssz_frame.post[0] == 0xA5u && ssz_frame.post[1] == 0xA5u &&
             ssz_frame.post[2] == 0xA5u && ssz_frame.post[3] == 0xA5u);
  TEST_CHECK(bops->geometry(vfs_node, &g_geo) == -EOVERFLOW);
  g_mock_hw.sector_bytes = MOCK_SECTOR_BYTES;

  /* VFS UINT32_MAX & pointer wrap-around */
  TEST_CHECK(bops->read(vfs_node, g_rx_buf, 1u, UINT32_MAX) == -EINVAL);
  TEST_CHECK(bops->write(vfs_node, g_tx_buf, UINT32_MAX, 2u) == -EINVAL);
  TEST_CHECK(bops->read(vfs_node,
                        (unsigned char *)(UINTPTR_MAX - 100u),
                        0u,
                        1u) == -EINVAL);
  TEST_CHECK(bops->close(vfs_node) == OK);

  /* Raw UINT32_MAX & pointer wrap-around */
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_read(blk,
                           1u,
                           g_rx_buf,
                           UINT32_MAX,
                           OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_write(blk,
                            (uint64_t)UINT32_MAX,
                            g_tx_buf,
                            2u,
                            OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_read(blk,
                           0u,
                           (uint8_t *)(UINTPTR_MAX - 100u),
                           1u,
                           OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_clk_active_count == 0);

  return 0;
}

static int test_illegal_vfs_paths_and_family_reset_cleanup(void)
{
  static const char *const k_bad_paths[] =
  {
    "/dev/typed",
    "/dev/typed/",
    "/dev/typed/sd0",
    "/dev//typed/sd0",
    "/dev/./typed/sd0",
    "/dev/sd0/../typed/x",
    "sd0",
    "/mnt/sd0",
    "/dev/",
    "/dev/sd0/"
  };
  uint32_t dtb_b_len;
  size_t i;

  /* 1. Verify os_block_family_reset unregisters /dev/sd0 ([D-10]) */
  TEST_CHECK(host_fs_find_blockdriver("/dev/sd0") != NULL);
  os_block_family_reset();
  TEST_CHECK(host_fs_find_blockdriver("/dev/sd0") == NULL);
  TEST_CHECK(host_fs_blockdriver_count() == 0u);

  /* 2. Reject all illegal vfs_path variants including /dev/typed subpaths */
  for (i = 0u; i < sizeof(k_bad_paths) / sizeof(k_bad_paths[0]); i++)
    {
      memset(&g_bad_fcfg, 0, sizeof(g_bad_fcfg));
      memset(&g_temp_dev, 0, sizeof(g_temp_dev));
      memset(&g_block_devs[0], 0, sizeof(g_block_devs[0]));

      g_bad_fcfg.vfs_path = k_bad_paths[i];
      g_bad_fcfg.max_hz = 50000000u;
      g_temp_dev.name = "bad_blk";
      g_temp_dev.family = OS_FAMILY_BLOCK;
      g_temp_dev.state = OS_DEVICE_STATE_READY;
      g_temp_dev.family_config = (uint8_t *)&g_bad_fcfg;
      g_temp_dev.runtime = (uint8_t *)&g_block_devs[0];

      TEST_CHECK(test_block_reg(&g_temp_dev, &g_mock_hw.base) == NULL);
      TEST_CHECK(host_fs_blockdriver_count() == 0u);
    }

  /* 3. [B1-6] Reject max_hz == 0, tx_mode > OS_TRANSPORT_DMA, rx_mode != tx_mode,
   *    and duplicate os_block_backend_register without reset!
   */
  memset(&g_bad_fcfg, 0, sizeof(g_bad_fcfg));
  memset(&g_temp_dev, 0, sizeof(g_temp_dev));
  memset(&g_block_devs[0], 0, sizeof(g_block_devs[0]));
  g_bad_fcfg.vfs_path = "/dev/sd_cfg";
  g_bad_fcfg.max_hz = 0u; /* Illegal max_hz == 0 */
  g_temp_dev.name = "bad_hz";
  g_temp_dev.family = OS_FAMILY_BLOCK;
  g_temp_dev.state = OS_DEVICE_STATE_READY;
  g_temp_dev.family_config = (uint8_t *)&g_bad_fcfg;
  g_temp_dev.runtime = (uint8_t *)&g_block_devs[0];
  TEST_CHECK(test_block_reg(&g_temp_dev, &g_mock_hw.base) == NULL);
  TEST_CHECK(host_fs_blockdriver_count() == 0u);

  g_bad_fcfg.max_hz = 50000000u;
  g_bad_fcfg.dma.tx_mode = OS_TRANSPORT_DMA;
  g_bad_fcfg.dma.rx_mode = OS_TRANSPORT_IRQ; /* Mismatched tx_mode != rx_mode */
  TEST_CHECK(test_block_reg(&g_temp_dev, &g_mock_hw.base) == NULL);
  TEST_CHECK(host_fs_blockdriver_count() == 0u);

  g_bad_fcfg.dma.tx_mode = 99u; /* > OS_TRANSPORT_DMA */
  g_bad_fcfg.dma.rx_mode = 99u;
  TEST_CHECK(test_block_reg(&g_temp_dev, &g_mock_hw.base) == NULL);
  TEST_CHECK(host_fs_blockdriver_count() == 0u);

  /* First valid register succeeds; duplicate VFS register without reset returns error */
  g_bad_fcfg.dma.tx_mode = OS_TRANSPORT_DMA;
  g_bad_fcfg.dma.rx_mode = OS_TRANSPORT_DMA;
  g_bad_fcfg.vfs_path = "/dev/sd_dup0";
  TEST_CHECK(test_block_reg(&g_temp_dev, &g_mock_hw.base) != NULL);
  TEST_CHECK(host_fs_find_blockdriver("/dev/sd_dup0") != NULL);
  TEST_CHECK(host_fs_blockdriver_count() == 1u);

  g_bad_fcfg.vfs_path = "/dev/sd_dup1";
  TEST_CHECK(test_block_reg(&g_temp_dev, &g_mock_hw.base) == NULL);
  TEST_CHECK(host_fs_find_blockdriver("/dev/sd_dup0") != NULL);
  TEST_CHECK(host_fs_find_blockdriver("/dev/sd_dup1") == NULL);
  TEST_CHECK(host_fs_blockdriver_count() == 1u);

  os_block_family_reset();
  TEST_CHECK(host_fs_blockdriver_count() == 0u);

  /* 4. Malformed DTB with vfs_path = "/dev/typed/sd0" fails probe cleanly */
  dtb_b_len = build_block_dtb("/dev/typed/sd0", 0u, g_dtb_blob_b, sizeof(g_dtb_blob_b));
  TEST_CHECK(dtb_b_len > 0u);
  init_boot_desc(g_dtb_blob_b, dtb_b_len);
  TEST_CHECK(os_platform_boot(g_dtb_blob_b, dtb_b_len, &g_boot_desc).code == OS_DEPENDENCY_FAILED);
  TEST_CHECK(host_fs_blockdriver_count() == 0u);

  /* 5. Boot valid /dev/sd0 then re-boot /dev/mmc0 -> boot.c auto-calls
   * os_block_family_reset() and swaps VFS node cleanly without dangling /dev/sd0!
   */
  TEST_CHECK(os_platform_boot(g_dtb_blob,
                              build_block_dtb("/dev/sd0", 1024u, g_dtb_blob, sizeof(g_dtb_blob)),
                              &g_boot_desc).code == OS_OK);
  TEST_CHECK(host_fs_find_blockdriver("/dev/sd0") != NULL);

  dtb_b_len = build_block_dtb("/dev/mmc0", 0u, g_dtb_blob_b, sizeof(g_dtb_blob_b));
  TEST_CHECK(dtb_b_len > 0u);
  init_boot_desc(g_dtb_blob_b, dtb_b_len);
  TEST_CHECK(os_platform_boot(g_dtb_blob_b, dtb_b_len, &g_boot_desc).code == OS_OK);
  TEST_CHECK(host_fs_find_blockdriver("/dev/sd0") == NULL);
  TEST_CHECK(host_fs_find_blockdriver("/dev/mmc0") != NULL);
  TEST_CHECK(host_fs_blockdriver_count() == 1u);

  os_block_family_reset();
  TEST_CHECK(host_fs_blockdriver_count() == 0u);
  return 0;
}

static DWORD WINAPI sync_worker_proc(LPVOID param)
{
  worker_io_ctx *ctx = (worker_io_ctx *)param;
  ctx->result = os_block_sync(ctx->blk, OS_DEADLINE_MS(5000));
  return 0;
}

static DWORD WINAPI get_info_worker_proc(LPVOID param)
{
  worker_io_ctx *ctx = (worker_io_ctx *)param;
  os_block_info local_info;
  ctx->result = os_block_get_info(ctx->blk, &local_info);
  return 0;
}

typedef struct vfs_zero_probe_ctx
{
  struct inode *node;
  bool is_write;
  ssize_t rc;
} vfs_zero_probe_ctx;

static DWORD WINAPI vfs_zero_probe_worker_proc(LPVOID param)
{
  vfs_zero_probe_ctx *ctx = (vfs_zero_probe_ctx *)param;
  if (ctx->is_write)
    {
      ctx->rc = ctx->node->u.i_bops->write(ctx->node, g_tx_buf, 0u, 0u);
    }
  else
    {
      ctx->rc = ctx->node->u.i_bops->read(ctx->node, g_rx_buf, 0u, 0u);
    }
  return 0;
}

static int test_exp01_and_exp04_probes(void)
{
  uint32_t dtb_len;
  struct inode *vfs_node;
  const struct block_operations *bops;
  os_block blk = { 0u };
  os_block_info info;
  worker_io_ctx r_ctx;
  worker_io_ctx r2_ctx;
  abort_worker_ctx a_ctx;
  HANDLE th_r;
  HANDLE th_r2;
  HANDLE th_a;
  uint32_t clear_before;

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  g_clk_active_count = 0;
  g_clk_enable_calls = 0u;
  g_clk_disable_calls = 0u;
  mock_hw_reset(true);

  dtb_len = build_block_dtb("/dev/sd0", 1024u, g_dtb_blob, sizeof(g_dtb_blob));
  TEST_CHECK(dtb_len > 0u);
  init_boot_desc(g_dtb_blob, dtb_len);
  TEST_CHECK(os_platform_boot(g_dtb_blob, dtb_len, &g_boot_desc).code == OS_OK);

  vfs_node = host_fs_find_blockdriver("/dev/sd0");
  TEST_CHECK(vfs_node != NULL && vfs_node->u.i_bops != NULL);
  bops = vfs_node->u.i_bops;

  /* -----------------------------------------------------------------------
   * [EXP-01] Part 1: Parked VFS geometry (refs == 0) uses allow_bus_xfer=false;
   * active VFS geometry (refs > 0), 0-sector VFS RW, and os_block_get_info use
   * allow_bus_xfer=true; non-zero-sector read/write/trim use allow_bus_xfer=false.
   * ----------------------------------------------------------------------- */
  g_mock_hw.probe_bus_xfer_calls = 0u;
  g_mock_hw.probe_no_bus_calls = 0u;
  TEST_CHECK(bops->geometry(vfs_node, &g_geo) == OK);
  TEST_CHECK(g_mock_hw.probe_bus_xfer_calls == 0u &&
             g_mock_hw.probe_no_bus_calls == 1u);

  TEST_CHECK(bops->open(vfs_node) == OK);
  g_mock_hw.probe_bus_xfer_calls = 0u;
  g_mock_hw.probe_no_bus_calls = 0u;
  TEST_CHECK(bops->geometry(vfs_node, &g_geo) == OK);
  TEST_CHECK(g_mock_hw.probe_bus_xfer_calls == 1u &&
             g_mock_hw.probe_no_bus_calls == 0u);

  /* 0-sector VFS read/write probe liveness with allow_bus_xfer=true */
  g_mock_hw.probe_bus_xfer_calls = 0u;
  g_mock_hw.probe_no_bus_calls = 0u;
  TEST_CHECK(bops->read(vfs_node, g_rx_buf, 0u, 0u) == 0);
  TEST_CHECK(bops->write(vfs_node, g_tx_buf, 0u, 0u) == 0);
  TEST_CHECK(g_mock_hw.probe_bus_xfer_calls == 2u &&
             g_mock_hw.probe_no_bus_calls == 0u);

  /* Non-zero VFS read/write avoid redundant proactive bus probe */
  g_mock_hw.probe_bus_xfer_calls = 0u;
  g_mock_hw.probe_no_bus_calls = 0u;
  memset(g_tx_buf, 0x5Au, MOCK_SECTOR_BYTES);
  TEST_CHECK(bops->write(vfs_node, g_tx_buf, 2u, 1u) == 1);
  TEST_CHECK(bops->read(vfs_node, g_rx_buf, 2u, 1u) == 1);
  TEST_CHECK(g_mock_hw.probe_bus_xfer_calls == 0u &&
             g_mock_hw.probe_no_bus_calls == 2u);
  /* Final VFS close with ops->sync != NULL avoids redundant bus probe before ops->sync */
  TEST_CHECK(bops->close(vfs_node) == OK);
  TEST_CHECK(g_mock_hw.probe_bus_xfer_calls == 0u &&
             g_mock_hw.probe_no_bus_calls == 3u);

  /* -----------------------------------------------------------------------
   * [EXP-01] Part 2: query_live_info runs probe_media BEFORE get_info so an
   * idle card removal/swap detected only on bus probe never leaks Card A's
   * stale geometry, and latches port->media_stale for subsequent session I/O.
   * ----------------------------------------------------------------------- */
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  g_mock_hw.probe_bus_xfer_calls = 0u;
  g_mock_hw.probe_no_bus_calls = 0u;
  TEST_CHECK(os_block_write(blk, 3u, g_tx_buf, 1u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_block_read(blk, 3u, g_rx_buf, 1u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_block_trim(blk, 3u, 1u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock_hw.probe_bus_xfer_calls == 0u &&
             g_mock_hw.probe_no_bus_calls == 3u);

  g_mock_hw.clear_geometry_on_bus_probe = true;
  memset(&info, 0xFF, sizeof(info));
  TEST_CHECK(os_block_get_info(blk, &info).code == OS_OK);
  TEST_CHECK(info.sector_count == 0u);
  TEST_CHECK(info.media_generation == 0u);
  TEST_CHECK((info.flags & OS_BLOCK_FLAG_MEDIA_PRESENT) == 0u);

  /* Even if replacement card appears, stale session handle MUST fail OS_MEDIA_CHANGED */
  g_mock_hw.card_present = true;
  g_mock_hw.reported_sectors = MOCK_MAX_SECTORS * 2u;
  g_mock_hw.media_gen = 9u;
  TEST_CHECK(os_block_read(blk, 0u, g_rx_buf, 1u, OS_DEADLINE_MS(200)).code == OS_MEDIA_CHANGED);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(200)).code == OS_OK);

  /* -----------------------------------------------------------------------
   * [EXP-04]: Late os_block_abort latching backend abort_called AFTER reader
   * returns from backend->read (while finish_backend_io_and_release waits on
   * abort_done_sem) MUST be cleared by ops->clear_abort BEFORE release_block_io,
   * so the very next un-aborted read succeeds cleanly!
   * ----------------------------------------------------------------------- */
  mock_hw_reset(true);
  TEST_CHECK(os_platform_boot(g_dtb_blob, dtb_len, &g_boot_desc).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

  ResetEvent(g_mock_hw.read_entered_event);
  ResetEvent(g_mock_hw.abort_wake_event);
  ResetEvent(g_mock_hw.abort_entered_event);
  ResetEvent(g_mock_hw.abort_release_event);
  g_mock_hw.stall_read = true;
  mock_hw_abort_set(&g_mock_hw, false);
  g_mock_hw.hold_abort = true;
  g_mock_hw.set_abort_called_at_abort_exit = true;
  g_mock_hw.check_residual_abort_on_read = true;
  clear_before = g_mock_hw.clear_abort_calls;

  memset(&r_ctx, 0, sizeof(r_ctx));
  r_ctx.blk = blk;
  r_ctx.is_write = false;
  th_r = CreateThread(NULL, 0, block_io_worker_proc, &r_ctx, 0, NULL);
  TEST_CHECK(th_r != NULL);
  TEST_CHECK(WaitForSingleObject(g_mock_hw.read_entered_event, 2000u) == WAIT_OBJECT_0);

  memset(&a_ctx, 0, sizeof(a_ctx));
  a_ctx.blk = blk;
  th_a = CreateThread(NULL, 0, abort_worker_proc, &a_ctx, 0, NULL);
  TEST_CHECK(th_a != NULL);
  TEST_CHECK(WaitForSingleObject(g_mock_hw.abort_entered_event, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(wait_for_io_waiting_abort_done(g_mock_hw.port, 2000u));
  g_mock_hw.stall_read = false;

  /* Queue innocent second reader while first reader drains abort_done_sem */
  memset(&r2_ctx, 0, sizeof(r2_ctx));
  r2_ctx.blk = blk;
  r2_ctx.is_write = false;
  th_r2 = CreateThread(NULL, 0, block_io_worker_proc, &r2_ctx, 0, NULL);
  TEST_CHECK(th_r2 != NULL);
  TEST_CHECK(wait_for_active_ops_at_least(g_mock_hw.port, 3u, 2000u));

  /* Release mock_hw_abort (which sets abort_called=true at exit!) */
  SetEvent(g_mock_hw.abort_release_event);
  TEST_CHECK(WaitForSingleObject(th_a, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_r, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_r2, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_a);
  CloseHandle(th_r);
  CloseHandle(th_r2);

  g_mock_hw.hold_abort = false;
  g_mock_hw.set_abort_called_at_abort_exit = false;
  g_mock_hw.check_residual_abort_on_read = false;

  TEST_CHECK(a_ctx.result.code == OS_OK);
  TEST_CHECK(r_ctx.result.code == OS_CANCELLED);
  TEST_CHECK(g_mock_hw.clear_abort_calls >= clear_before + 1u);
  TEST_CHECK(!mock_hw_abort_get(&g_mock_hw));
  TEST_CHECK(r2_ctx.result.code == OS_OK);

  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(200)).code == OS_OK);

  /* -----------------------------------------------------------------------
   * [R2-03]: When ops->sync == NULL, os_block_sync brackets its live bus
   * probe_media(allow_bus_xfer=true) in io_in_backend + finish_backend_io
   * AND checks post-probe abort_seq before returning OS_RESULT_OK!
   * Also verify [R2-02] VFS block_vfs_geometry scrubs geo_model when !available.
   * ----------------------------------------------------------------------- */
  mock_hw_reset(true);
  g_mock_hw.base.ops = &k_mock_block_ops_no_sync;
  TEST_CHECK(os_platform_boot(g_dtb_blob, dtb_len, &g_boot_desc).code == OS_OK);
  g_mock_hw.base.ops = &k_mock_block_ops_no_sync;

  vfs_node = host_fs_find_blockdriver("/dev/sd0");
  TEST_CHECK(vfs_node != NULL && vfs_node->u.i_bops != NULL);
  bops = vfs_node->u.i_bops;

  /* [R2-02] geo_model copied when available, left empty when !available */
  memset(&g_geo, 0x5A, sizeof(g_geo));
  TEST_CHECK(bops->geometry(vfs_node, &g_geo) == OK);
  TEST_CHECK(g_geo.geo_available && strcmp(g_geo.geo_model, "MOCKSD") == 0);
  g_mock_hw.card_present = false;
  memset(&g_geo, 0x5A, sizeof(g_geo));
  TEST_CHECK(bops->geometry(vfs_node, &g_geo) == OK);
  TEST_CHECK(!g_geo.geo_available && g_geo.geo_model[0] == '\0');
  g_mock_hw.card_present = true;

  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

  /* Case 1: probe_media wakes on backend->abort and returns OS_CANCELLED */
  {
    uint32_t aborts_before = g_mock_hw.abort_calls;
    clear_before = g_mock_hw.clear_abort_calls;
    ResetEvent(g_mock_hw.read_entered_event);
    ResetEvent(g_mock_hw.abort_wake_event);
    g_mock_hw.stall_bus_probe = true;
    g_mock_hw.bus_probe_ignore_abort_status = false;

    memset(&r_ctx, 0, sizeof(r_ctx));
    r_ctx.blk = blk;
    th_r = CreateThread(NULL, 0, sync_worker_proc, &r_ctx, 0, NULL);
    TEST_CHECK(th_r != NULL);
    TEST_CHECK(WaitForSingleObject(g_mock_hw.read_entered_event, 2000u) == WAIT_OBJECT_0);

    TEST_CHECK(os_block_abort(blk).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th_r, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th_r);
    g_mock_hw.stall_bus_probe = false;

    TEST_CHECK(r_ctx.result.code == OS_CANCELLED);
    TEST_CHECK(g_mock_hw.abort_calls == aborts_before + 1u);
    TEST_CHECK(g_mock_hw.clear_abort_calls >= clear_before + 1u);
    TEST_CHECK(!mock_hw_abort_get(&g_mock_hw));
  }

  /* Case 2: probe_media wakes on backend->abort and returns OS_OK anyway ->
   * post-probe abort_seq check still returns OS_CANCELLED!
   */
  {
    uint32_t aborts_before = g_mock_hw.abort_calls;
    clear_before = g_mock_hw.clear_abort_calls;
    ResetEvent(g_mock_hw.read_entered_event);
    ResetEvent(g_mock_hw.abort_wake_event);
    g_mock_hw.stall_bus_probe = true;
    g_mock_hw.bus_probe_ignore_abort_status = true;

    memset(&r_ctx, 0, sizeof(r_ctx));
    r_ctx.blk = blk;
    th_r = CreateThread(NULL, 0, sync_worker_proc, &r_ctx, 0, NULL);
    TEST_CHECK(th_r != NULL);
    TEST_CHECK(WaitForSingleObject(g_mock_hw.read_entered_event, 2000u) == WAIT_OBJECT_0);

    TEST_CHECK(os_block_abort(blk).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th_r, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th_r);
    g_mock_hw.stall_bus_probe = false;
    g_mock_hw.bus_probe_ignore_abort_status = false;

    TEST_CHECK(r_ctx.result.code == OS_CANCELLED);
    TEST_CHECK(g_mock_hw.abort_calls == aborts_before + 1u);
    TEST_CHECK(g_mock_hw.clear_abort_calls >= clear_before + 1u);
    TEST_CHECK(!mock_hw_abort_get(&g_mock_hw));
  }

  /* Case 3: os_block_get_info post-probe abort_seq check returns OS_CANCELLED
   * even when probe_media returns OS_OK!
   */
  {
    uint32_t aborts_before = g_mock_hw.abort_calls;
    clear_before = g_mock_hw.clear_abort_calls;
    ResetEvent(g_mock_hw.read_entered_event);
    ResetEvent(g_mock_hw.abort_wake_event);
    g_mock_hw.stall_bus_probe = true;
    g_mock_hw.bus_probe_ignore_abort_status = true;

    memset(&r_ctx, 0, sizeof(r_ctx));
    r_ctx.blk = blk;
    th_r = CreateThread(NULL, 0, get_info_worker_proc, &r_ctx, 0, NULL);
    TEST_CHECK(th_r != NULL);
    TEST_CHECK(WaitForSingleObject(g_mock_hw.read_entered_event, 2000u) == WAIT_OBJECT_0);

    TEST_CHECK(os_block_abort(blk).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th_r, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th_r);
    g_mock_hw.stall_bus_probe = false;
    g_mock_hw.bus_probe_ignore_abort_status = false;

    TEST_CHECK(r_ctx.result.code == OS_CANCELLED);
    TEST_CHECK(g_mock_hw.abort_calls == aborts_before + 1u);
    TEST_CHECK(g_mock_hw.clear_abort_calls >= clear_before + 1u);
    TEST_CHECK(!mock_hw_abort_get(&g_mock_hw));
  }

  /* Normal un-aborted sync with ops->sync == NULL still succeeds cleanly */
  TEST_CHECK(os_block_sync(blk, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(200)).code == OS_OK);

  /* Case 4: Concurrent VFS 0-sector read & write probes stalled in probe_media
   * racing against bops->close (os_block_vfs_close_session) wake via backend
   * abort, return -ECANCELED, and unmount cleanly!
   */
  {
    int dir;
    for (dir = 0; dir < 2; dir++)
      {
        vfs_zero_probe_ctx vctx;
        uint32_t aborts_before = g_mock_hw.abort_calls;
        clear_before = g_mock_hw.clear_abort_calls;

        TEST_CHECK(bops->open(vfs_node) == OK);
        ResetEvent(g_mock_hw.read_entered_event);
        ResetEvent(g_mock_hw.abort_wake_event);
        g_mock_hw.stall_bus_probe = true;
        g_mock_hw.bus_probe_ignore_abort_status = (dir == 1);

        memset(&vctx, 0, sizeof(vctx));
        vctx.node = vfs_node;
        vctx.is_write = (dir == 1);
        th_r = CreateThread(NULL, 0, vfs_zero_probe_worker_proc, &vctx, 0, NULL);
        TEST_CHECK(th_r != NULL);
        TEST_CHECK(WaitForSingleObject(g_mock_hw.read_entered_event, 2000u) == WAIT_OBJECT_0);

        TEST_CHECK(bops->close(vfs_node) == OK);
        TEST_CHECK(WaitForSingleObject(th_r, 2000u) == WAIT_OBJECT_0);
        CloseHandle(th_r);
        g_mock_hw.stall_bus_probe = false;
        g_mock_hw.bus_probe_ignore_abort_status = false;

        TEST_CHECK(vctx.rc == -ECANCELED);
        TEST_CHECK(g_mock_hw.abort_calls == aborts_before + 1u);
        TEST_CHECK(g_mock_hw.clear_abort_calls >= clear_before + 1u);
        TEST_CHECK(!mock_hw_abort_get(&g_mock_hw));
      }
  }

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  return 0;
}

typedef struct media_watch_sink
{
  os_block_listener base;
  volatile LONG     count;
  volatile LONG     events;
  HANDLE            entered_ev;
  HANDLE            release_ev;
} media_watch_sink;

static void media_watch_on_event(os_block_listener *self, uint32_t events)
{
  media_watch_sink *s = OS_CONTAINER_OF(self, media_watch_sink, base);

  InterlockedIncrement(&s->count);
  InterlockedOr(&s->events, (LONG)events);
  if (s->entered_ev != NULL)
    {
      SetEvent(s->entered_ev);
    }
  if (s->release_ev != NULL)
    {
      (void)WaitForSingleObject(s->release_ev, 2000u);
    }
}

typedef struct unwatch_worker_ctx
{
  const os_block_alias *alias;
  os_block_listener    *listener;
  os_result             res;
  volatile LONG         done;
} unwatch_worker_ctx;

static DWORD WINAPI unwatch_worker_proc(LPVOID param)
{
  unwatch_worker_ctx *ctx = (unwatch_worker_ctx *)param;
  ctx->res = os_block_unwatch_media(ctx->alias, ctx->listener);
  InterlockedExchange(&ctx->done, 1);
  return 0;
}

typedef struct media_notify_worker_ctx
{
  os_block_port *port;
  uint32_t       events;
} media_notify_worker_ctx;

static DWORD WINAPI media_notify_worker_proc(LPVOID param)
{
  media_notify_worker_ctx *ctx = (media_notify_worker_ctx *)param;
  os_block_backend_notify_event(ctx->port, ctx->events);
  return 0;
}

static uint32_t build_empty_board_dtb(uint8_t *out, size_t out_cap)
{
  uint32_t crc_sblk_off;
  memset(&g_fb, 0, sizeof(g_fb));

  fb_begin(&g_fb, "");
  fb_prop_u32(&g_fb, "format-version", OS_DTB_FORMAT_VERSION);
  crc_sblk_off = (uint32_t)(g_fb.slen + 12u);
  fb_prop_u32(&g_fb, "crc32", 0u);
  fb_prop_bytes(&g_fb, "firmware-fingerprint", k_block_test_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_prop_str(&g_fb, "board", "ics-stm32h723zg-no-sd-derived");

  fb_begin(&g_fb, "chosen");
  fb_end(&g_fb);

  fb_begin(&g_fb, "aliases");
  fb_end(&g_fb);

  fb_begin(&g_fb, "providers");
  fb_prop_u32(&g_fb, "count", 1u);
  fb_begin(&g_fb, "g_mock_clk_prov");
  fb_prop_u32(&g_fb, "phandle", 1u);
  fb_prop_str(&g_fb, "symbol", "g_mock_clk_prov");
  fb_prop_u32(&g_fb, "kind", OS_RESOURCE_CLOCK);
  fb_end(&g_fb);
  fb_end(&g_fb);

  fb_begin(&g_fb, "devices");
  fb_prop_u32(&g_fb, "count", 0u);
  fb_end(&g_fb);

  fb_end(&g_fb);
  fb_w32(&g_fb, FDT_END);

  return finalize_fdt(&g_fb, crc_sblk_off, out, out_cap);
}

static int test_device_media_watch_and_automount_helpers(void)
{
  static const os_block_alias k_alias_opt_sdcard = { "sdcard", true };
  uint32_t dtb_len;
  struct inode *vfs_node;
  const struct block_operations *bops;
  os_block blk = { 0u };
  os_block_media_state state;
  os_block_automount_info am_info;
  media_watch_sink media_sink;
  media_watch_sink second_sink;
  media_watch_sink raw_sink;
  os_result res;

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  g_clk_active_count = 0;
  g_clk_enable_calls = 0u;
  g_clk_disable_calls = 0u;

  /* 1) Empty slot (no card inserted): watch succeeds, reports present=false,
   *    and receives OS_BLOCK_EV_MEDIA_INSERTED when card is inserted!
   */
  mock_hw_reset(false);
  dtb_len = build_block_dtb("/dev/sd0", 1024u, g_dtb_blob, sizeof(g_dtb_blob));
  TEST_CHECK(dtb_len > 0u);
  init_boot_desc(g_dtb_blob, dtb_len);
  TEST_CHECK(os_platform_boot(g_dtb_blob, dtb_len, &g_boot_desc).code == OS_OK);

  memset(&media_sink, 0, sizeof(media_sink));
  media_sink.base.on_event = media_watch_on_event;
  memset(&state, 0xA5, sizeof(state));
  res = os_block_watch_media(&k_alias_sdcard,
                             &media_sink.base,
                             OS_BLOCK_EV_MEDIA_INSERTED |
                             OS_BLOCK_EV_MEDIA_REMOVED,
                             &state);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(!state.present);
  TEST_CHECK(state.removable);
  TEST_CHECK(!state.vfs_mounted);
  TEST_CHECK(state.vfs_path != NULL && strcmp(state.vfs_path, "/dev/sd0") == 0);

  /* Duplicate registration of same listener is rejected with OS_ALREADY_EXISTS */
  TEST_CHECK(os_block_watch_media(&k_alias_sdcard,
                                  &media_sink.base,
                                  OS_BLOCK_EV_MEDIA_INSERTED,
                                  NULL).code == OS_ALREADY_EXISTS);

  /* NULL listener rejected by watch_media (explicit unwatch_media required) */
  TEST_CHECK(os_block_watch_media(&k_alias_sdcard,
                                  NULL,
                                  OS_BLOCK_EV_MEDIA_INSERTED,
                                  NULL).code == OS_INVALID_ARGUMENT);

  /* Second distinct watcher SUCCEEDS (multi-observer intrusive list, max 8) */
  memset(&second_sink, 0, sizeof(second_sink));
  second_sink.base.on_event = media_watch_on_event;
  TEST_CHECK(os_block_watch_media(&k_alias_sdcard,
                                  &second_sink.base,
                                  OS_BLOCK_EV_MEDIA_INSERTED,
                                  NULL).code == OS_OK);

  /* Unlimited concurrent watchers (> 8 batch size, multi-chunk ISR-safe dispatch!) */
  {
    media_watch_sink extra_sinks[20];
    uint32_t k;

    for (k = 0u; k < 20u; k++)
      {
        memset(&extra_sinks[k], 0, sizeof(extra_sinks[k]));
        extra_sinks[k].base.on_event = media_watch_on_event;
        TEST_CHECK(os_block_watch_media(&k_alias_sdcard,
                                        &extra_sinks[k].base,
                                        OS_BLOCK_EV_MEDIA_REMOVED,
                                        NULL).code == OS_OK);
      }

    /* Fire REMOVED -> all 20 extra watchers + media_sink receive it across 3 chunks */
    InterlockedExchange(&media_sink.count, 0);
    InterlockedExchange(&media_sink.events, 0);
    os_block_backend_notify_event(g_mock_hw.port, OS_BLOCK_EV_MEDIA_REMOVED);
    TEST_CHECK(media_sink.count == 1 &&
               media_sink.events == (LONG)OS_BLOCK_EV_MEDIA_REMOVED);
    for (k = 0u; k < 20u; k++)
      {
        TEST_CHECK(extra_sinks[k].count == 1 &&
                   extra_sinks[k].events == (LONG)OS_BLOCK_EV_MEDIA_REMOVED);
      }
    InterlockedExchange(&media_sink.count, 0);
    InterlockedExchange(&media_sink.events, 0);

    /* Concurrent unwatch of a chunk-1+ watcher while chunk-0 callback blocks!
     * Watchers are prepended at head, so extra_sinks[19] is at head (chunk 0)
     * and extra_sinks[0..11] sit in later chunks!
     */
    {
      HANDLE cb_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
      HANDLE cb_release = CreateEventW(NULL, TRUE, FALSE, NULL);
      media_notify_worker_ctx nctx;
      unwatch_worker_ctx uctx;
      HANDLE th_notify;
      HANDLE th_unwatch;

      TEST_CHECK(cb_entered != NULL && cb_release != NULL);
      for (k = 0u; k < 20u; k++)
        {
          InterlockedExchange(&extra_sinks[k].count, 0);
          InterlockedExchange(&extra_sinks[k].events, 0);
        }
      extra_sinks[19].entered_ev = cb_entered;
      extra_sinks[19].release_ev = cb_release;

      nctx.port = g_mock_hw.port;
      nctx.events = OS_BLOCK_EV_MEDIA_REMOVED;
      th_notify = CreateThread(NULL, 0, media_notify_worker_proc, &nctx, 0, NULL);
      TEST_CHECK(th_notify != NULL);
      TEST_CHECK(WaitForSingleObject(cb_entered, 2000u) == WAIT_OBJECT_0);

      /* Unwatch extra_sinks[5] (idle, in a later chunk) while chunk 0 is
       * blocked: strict per-node Detach->Drain completes immediately with zero
       * starvation and safe immediate memory poison (sentinel cursor)!
       */
      memset(&uctx, 0, sizeof(uctx));
      uctx.alias = &k_alias_sdcard;
      uctx.listener = &extra_sinks[5].base;
      th_unwatch = CreateThread(NULL, 0, unwatch_worker_proc, &uctx, 0, NULL);
      TEST_CHECK(th_unwatch != NULL);

      TEST_CHECK(WaitForSingleObject(th_unwatch, 2000u) == WAIT_OBJECT_0);
      TEST_CHECK(InterlockedCompareExchange(&uctx.done, 0, 0) == 1);
      TEST_CHECK(uctx.res.code == OS_OK);
      TEST_CHECK(extra_sinks[5].count == 0);
      memset(&extra_sinks[5], 0xDD, sizeof(extra_sinks[5]));

      SetEvent(cb_release);
      TEST_CHECK(WaitForSingleObject(th_notify, 2000u) == WAIT_OBJECT_0);
      CloseHandle(th_notify);
      CloseHandle(th_unwatch);
      CloseHandle(cb_entered);
      CloseHandle(cb_release);

      extra_sinks[19].entered_ev = NULL;
      extra_sinks[19].release_ev = NULL;
      /* Unwatched & poisoned chunk-1 watcher was never touched; all other 19 fired! */
      {
        const uint8_t *raw = (const uint8_t *)&extra_sinks[5];
        size_t bi;
        for (bi = 0u; bi < sizeof(extra_sinks[5]); bi++)
          {
            TEST_CHECK(raw[bi] == 0xDDu);
          }
      }
      for (k = 0u; k < 20u; k++)
        {
          if (k != 5u)
            {
              TEST_CHECK(extra_sinks[k].count == 1);
            }
        }
      TEST_CHECK(os_block_unwatch_media(&k_alias_sdcard,
                                        &extra_sinks[5].base).code == OS_NOT_FOUND);
    }

    for (k = 0u; k < 20u; k++)
      {
        if (k != 5u)
          {
            TEST_CHECK(os_block_unwatch_media(&k_alias_sdcard,
                                              &extra_sinks[k].base).code == OS_OK);
          }
      }
    TEST_CHECK(os_block_unwatch_media(&k_alias_sdcard,
                                      &extra_sinks[0].base).code == OS_NOT_FOUND);
    InterlockedExchange(&media_sink.count, 0);
    InterlockedExchange(&media_sink.events, 0);
  }

  /* Direct device-descriptor APIs: os_block_watch_media_device / unwatch / open_device */
  {
    media_watch_sink dev_sink;
    os_block_media_state dev_state;
    const os_device_desc *blk_dev = g_mock_hw.port->dev;

    memset(&dev_sink, 0, sizeof(dev_sink));
    dev_sink.base.on_event = media_watch_on_event;
    memset(&dev_state, 0xAA, sizeof(dev_state));
    TEST_CHECK(os_block_watch_media_device(NULL, &dev_sink.base,
                                           OS_BLOCK_EV_MEDIA_INSERTED,
                                           &dev_state).code ==
               OS_INVALID_ARGUMENT);
    TEST_CHECK(!dev_state.present && !dev_state.removable &&
               !dev_state.vfs_mounted && dev_state.vfs_path == NULL);

    memset(&dev_state, 0xAA, sizeof(dev_state));
    TEST_CHECK(os_block_watch_media_device(blk_dev, &dev_sink.base,
                                           OS_BLOCK_EV_MEDIA_INSERTED,
                                           &dev_state).code ==
               OS_OK);
    TEST_CHECK(!dev_state.present && dev_state.removable &&
               !dev_state.vfs_mounted && dev_state.vfs_path != NULL &&
               strcmp(dev_state.vfs_path, "/dev/sd0") == 0);
    os_block_backend_notify_event(g_mock_hw.port, OS_BLOCK_EV_MEDIA_INSERTED);
    TEST_CHECK(dev_sink.count == 1 &&
               dev_sink.events == (LONG)OS_BLOCK_EV_MEDIA_INSERTED);
    TEST_CHECK(os_block_unwatch_media_device(blk_dev, &dev_sink.base).code ==
               OS_OK);
    TEST_CHECK(os_block_unwatch_media_device(blk_dev, &dev_sink.base).code ==
               OS_NOT_FOUND);
    InterlockedExchange(&media_sink.count, 0);
    InterlockedExchange(&media_sink.events, 0);
    InterlockedExchange(&second_sink.count, 0);
    InterlockedExchange(&second_sink.events, 0);
  }

  /* Invalid mask rejected */
  TEST_CHECK(os_block_watch_media(&k_alias_sdcard,
                                  &media_sink.base,
                                  1u << 15,
                                  NULL).code == OS_INVALID_ARGUMENT);

  /* Card insertion fires OS_BLOCK_EV_MEDIA_INSERTED to BOTH watchers! */
  mock_simulate_card_insert(MOCK_MAX_SECTORS, false);
  TEST_CHECK(media_sink.count == 1);
  TEST_CHECK(media_sink.events == (LONG)OS_BLOCK_EV_MEDIA_INSERTED);
  TEST_CHECK(second_sink.count == 1);
  TEST_CHECK(second_sink.events == (LONG)OS_BLOCK_EV_MEDIA_INSERTED);
  TEST_CHECK(os_block_unwatch_media(&k_alias_sdcard,
                                    &second_sink.base).code == OS_OK);

  /* Atomic initial-state snapshot via os_block_watch_media_device while present */
  {
    media_watch_sink dev_sink;
    os_block_media_state dev_state;
    const os_device_desc *blk_dev = g_mock_hw.port->dev;

    memset(&dev_sink, 0, sizeof(dev_sink));
    dev_sink.base.on_event = media_watch_on_event;
    memset(&dev_state, 0, sizeof(dev_state));
    TEST_CHECK(os_block_watch_media_device(blk_dev, &dev_sink.base,
                                           OS_BLOCK_EV_MEDIA_REMOVED,
                                           &dev_state).code == OS_OK);
    TEST_CHECK(dev_state.present && dev_state.removable &&
               !dev_state.vfs_mounted && dev_state.vfs_path != NULL &&
               strcmp(dev_state.vfs_path, "/dev/sd0") == 0);
    TEST_CHECK(os_block_unwatch_media_device(blk_dev, &dev_sink.base).code ==
               OS_OK);

    /* Failure during initial snapshot leaves out_initial_state completely zeroed */
    g_mock_hw.fail_next_get_info = true;
    memset(&dev_state, 0x5A, sizeof(dev_state));
    TEST_CHECK(os_block_watch_media_device(blk_dev, &dev_sink.base,
                                           OS_BLOCK_EV_MEDIA_REMOVED,
                                           &dev_state).code == OS_IO_ERROR);
    TEST_CHECK(!dev_state.present && !dev_state.removable &&
               !dev_state.vfs_mounted && dev_state.vfs_path == NULL);
  }

  /* 2) Watch via path while VFS is mounted (vfs_open_refs > 0):
   *    reports vfs_mounted=true & present=true; card removal fires
   *    OS_BLOCK_EV_MEDIA_REMOVED AND marks port->media_stale!
   */
  vfs_node = host_fs_find_blockdriver("/dev/sd0");
  TEST_CHECK(vfs_node != NULL && vfs_node->u.i_bops != NULL);
  bops = vfs_node->u.i_bops;
  TEST_CHECK(bops->open(vfs_node) == OK);

  InterlockedExchange(&media_sink.count, 0);
  InterlockedExchange(&media_sink.events, 0);
  memset(&second_sink, 0, sizeof(second_sink));
  second_sink.base.on_event = media_watch_on_event;
  memset(&state, 0, sizeof(state));
  res = os_block_watch_media_path("/dev/typed/sdcard",
                                  &second_sink.base,
                                  OS_BLOCK_EV_MEDIA_INSERTED |
                                  OS_BLOCK_EV_MEDIA_REMOVED,
                                  &state);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(state.present);
  TEST_CHECK(state.removable);
  TEST_CHECK(state.vfs_mounted);
  TEST_CHECK(strcmp(state.vfs_path, "/dev/sd0") == 0);

  mock_simulate_card_remove();
  TEST_CHECK(media_sink.count == 1);
  TEST_CHECK(media_sink.events == (LONG)OS_BLOCK_EV_MEDIA_REMOVED);
  TEST_CHECK(second_sink.count == 1);
  TEST_CHECK(second_sink.events == (LONG)OS_BLOCK_EV_MEDIA_REMOVED);
  TEST_CHECK(os_block_unwatch_media_path("/dev/typed/sdcard",
                                         &second_sink.base).code == OS_OK);
  /* Stale VFS session MUST fail I/O with -ENODEV and report geo_mediachanged */
  TEST_CHECK(bops->read(vfs_node, g_rx_buf, 0u, 1u) == -ENODEV);
  memset(&g_geo, 0, sizeof(g_geo));
  TEST_CHECK(bops->geometry(vfs_node, &g_geo) == OK);
  TEST_CHECK(!g_geo.geo_available && g_geo.geo_mediachanged);
  TEST_CHECK(bops->close(vfs_node) == OK);

  /* 3) While raw session is open: BOTH raw session listener AND device media
   *    watcher receive hot-plug events!
   */
  mock_simulate_card_insert(MOCK_MAX_SECTORS, false);
  InterlockedExchange(&media_sink.count, 0);
  InterlockedExchange(&media_sink.events, 0);

  TEST_CHECK(os_block_open_device(g_mock_hw.port->dev, &blk).code == OS_OK);
  TEST_CHECK(blk.v != OS_BLOCK_INVALID.v);
  memset(&raw_sink, 0, sizeof(raw_sink));
  raw_sink.base.on_event = media_watch_on_event;
  TEST_CHECK(os_block_set_listener(blk,
                                   &raw_sink.base,
                                   OS_BLOCK_EV_MEDIA_REMOVED).code == OS_OK);
  mock_simulate_card_remove();
  TEST_CHECK(raw_sink.count == 1 &&
             raw_sink.events == (LONG)OS_BLOCK_EV_MEDIA_REMOVED);
  TEST_CHECK(media_sink.count == 1 &&
             media_sink.events == (LONG)OS_BLOCK_EV_MEDIA_REMOVED);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(200)).code == OS_OK);

  /* 4) Concurrent unwatch_media while multi-observer snapshot callback is
   *    in-flight: unwatch waits for quiesce (zero UAF) and second watcher
   *    still receives the snapshotted event!
   */
  {
    HANDLE cb_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
    HANDLE cb_release = CreateEventW(NULL, TRUE, FALSE, NULL);
    media_notify_worker_ctx nctx;
    unwatch_worker_ctx uctx;
    HANDLE th_notify;
    HANDLE th_unwatch;

    TEST_CHECK(cb_entered != NULL && cb_release != NULL);
    memset(&second_sink, 0, sizeof(second_sink));
    second_sink.base.on_event = media_watch_on_event;
    TEST_CHECK(os_block_watch_media(&k_alias_sdcard,
                                    &second_sink.base,
                                    OS_BLOCK_EV_MEDIA_INSERTED,
                                    NULL).code == OS_OK);

    media_sink.entered_ev = cb_entered;
    media_sink.release_ev = cb_release;
    InterlockedExchange(&media_sink.count, 0);
    InterlockedExchange(&media_sink.events, 0);

    nctx.port = g_mock_hw.port;
    nctx.events = OS_BLOCK_EV_MEDIA_INSERTED;
    th_notify = CreateThread(NULL, 0, media_notify_worker_proc, &nctx, 0, NULL);
    TEST_CHECK(th_notify != NULL);
    TEST_CHECK(WaitForSingleObject(cb_entered, 2000u) == WAIT_OBJECT_0);

    memset(&uctx, 0, sizeof(uctx));
    uctx.alias = &k_alias_sdcard;
    uctx.listener = &media_sink.base;
    th_unwatch = CreateThread(NULL, 0, unwatch_worker_proc, &uctx, 0, NULL);
    TEST_CHECK(th_unwatch != NULL);

    /* Unwatch MUST stay blocked until in-flight snapshot callback exits */
    Sleep(25);
    TEST_CHECK(InterlockedCompareExchange(&uctx.done, 0, 0) == 0);

    SetEvent(cb_release);
    TEST_CHECK(WaitForSingleObject(th_notify, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(th_unwatch, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th_notify);
    CloseHandle(th_unwatch);
    CloseHandle(cb_entered);
    CloseHandle(cb_release);

    media_sink.entered_ev = NULL;
    media_sink.release_ev = NULL;
    TEST_CHECK(uctx.res.code == OS_OK);
    TEST_CHECK(second_sink.count == 1 &&
               second_sink.events == (LONG)OS_BLOCK_EV_MEDIA_INSERTED);
    TEST_CHECK(os_block_unwatch_media(&k_alias_sdcard,
                                      &second_sink.base).code == OS_OK);
  }

  InterlockedExchange(&media_sink.count, 0);
  InterlockedExchange(&media_sink.events, 0);
  mock_simulate_card_insert(MOCK_MAX_SECTORS, false);
  mock_simulate_card_remove();
  TEST_CHECK(media_sink.count == 0 && media_sink.events == 0);

  /* 5) Automount port discovery & disabled stubs (all return OS_UNSUPPORTED) */
  {
    os_block_port *first_am = NULL;
    TEST_CHECK(test_count_am_ports(&first_am) == 1u);
    TEST_CHECK(first_am == g_mock_hw.port);
    g_mock_hw.removable = false;
    TEST_CHECK(test_count_am_ports(&first_am) == 0u);
    TEST_CHECK(first_am == NULL);
    g_mock_hw.removable = true;
  }

  TEST_CHECK(os_block_automount_start(&k_alias_opt_sdcard, "/mnt/sd", "vfat").code ==
             OS_UNSUPPORTED);
  TEST_CHECK(os_block_automount_stop_all().code == OS_UNSUPPORTED);
  TEST_CHECK(os_block_automount_suspend(&k_alias_opt_sdcard, false).code ==
             OS_UNSUPPORTED);
  TEST_CHECK(os_block_automount_resume(&k_alias_opt_sdcard).code ==
             OS_UNSUPPORTED);
  TEST_CHECK(os_block_automount_suspend_path("/dev/typed/sdcard", true).code ==
             OS_UNSUPPORTED);
  TEST_CHECK(os_block_automount_resume_path("/dev/typed/sdcard").code ==
             OS_UNSUPPORTED);
  {
    char dev_buf[32] = "dirty";
    char mp_buf[32] = "dirty";
    memset(&am_info, 0xFF, sizeof(am_info));
    TEST_CHECK(os_block_automount_get_info_alias(&k_alias_opt_sdcard,
                                                 &am_info,
                                                 dev_buf, sizeof(dev_buf),
                                                 mp_buf, sizeof(mp_buf)).code ==
               OS_UNSUPPORTED);
    TEST_CHECK(!am_info.running && !am_info.mounted && !am_info.suspended);
    TEST_CHECK(am_info.dev_path == NULL && am_info.mount_point == NULL);
    TEST_CHECK(dev_buf[0] == '\0' && mp_buf[0] == '\0');
  }
  os_block_automount_boot();

  /* 6) DerivedBoard without TF card (0 block devices in DTB):
   *    os_block_watch_media returns OS_NOT_FOUND and automount discovery
   *    returns NULL!
   */
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  dtb_len = build_empty_board_dtb(g_dtb_blob, sizeof(g_dtb_blob));
  TEST_CHECK(dtb_len > 0u);
  init_boot_desc(g_dtb_blob, dtb_len);
  g_test_aliases[0].optional = true;
  TEST_CHECK(os_platform_boot(g_dtb_blob, dtb_len, &g_boot_desc).code == OS_OK);
  g_test_aliases[0].optional = false;

  TEST_CHECK(test_count_am_ports(NULL) == 0u);
  TEST_CHECK(os_block_watch_media(&k_alias_opt_sdcard,
                                  &media_sink.base,
                                  OS_BLOCK_EV_MEDIA_INSERTED,
                                  &state).code == OS_NOT_FOUND);
  TEST_CHECK(os_block_watch_media_path("/dev/typed/sdcard",
                                       &media_sink.base,
                                       OS_BLOCK_EV_MEDIA_INSERTED,
                                       &state).code == OS_NOT_FOUND);

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  return 0;
}

static int test_block_get_state_and_ev_all(void)
{
  os_block blk = OS_BLOCK_INVALID;
  os_block_state bst;
  media_watch_sink sink;
  uint32_t dtb_len;

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  dtb_len = build_block_dtb("/dev/sd0", 1024u, g_dtb_blob, sizeof(g_dtb_blob));
  TEST_CHECK(dtb_len > 0u);
  init_boot_desc(g_dtb_blob, dtb_len);
  TEST_CHECK(os_platform_boot(g_dtb_blob, dtb_len, &g_boot_desc).code == OS_OK);

  g_mock_hw.card_present = true;
  g_mock_hw.read_only = false;
  g_mock_hw.supports_trim = true;

  TEST_CHECK(os_block_get_state(OS_BLOCK_INVALID, &bst).code == OS_NOT_FOUND);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_get_state(blk, NULL).code == OS_INVALID_ARGUMENT);

  TEST_CHECK(os_block_get_state(blk, &bst).code == OS_OK);
  TEST_CHECK(!bst.media_stale && !bst.read_only && !bst.vfs_mounted);
  TEST_CHECK(bst.media_generation == g_mock_hw.media_gen);
  TEST_CHECK(bst.read_sectors == 0u && bst.write_sectors == 0u &&
             bst.trim_sectors == 0u && bst.error_count == 0u);

  memset(g_tx_buf, 0x7Au, MOCK_SECTOR_BYTES * 2u);
  TEST_CHECK(os_block_write(blk, 0u, g_tx_buf, 2u,
                            OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_block_read(blk, 0u, g_rx_buf, 3u,
                           OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_block_trim(blk, 4u, 5u, OS_DEADLINE_MS(500)).code == OS_OK);

  TEST_CHECK(os_block_get_state(blk, &bst).code == OS_OK);
  TEST_CHECK(bst.write_sectors == 2u);
  TEST_CHECK(bst.read_sectors == 3u);
  TEST_CHECK(bst.trim_sectors == 5u);
  TEST_CHECK(bst.error_count == 0u);

  /* OS_BLOCK_EV_ALL accepted; unknown bit rejected; IO_ERROR increments error_count */
  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = media_watch_on_event;
  TEST_CHECK(os_block_set_listener(blk, &sink.base, OS_BLOCK_EV_ALL).code == OS_OK);
  TEST_CHECK(os_block_set_listener(blk, &sink.base,
                                   (uint32_t)OS_BLOCK_EV_ALL | (1u << 12)).code ==
             OS_INVALID_ARGUMENT);
  os_block_backend_notify_event(g_mock_hw.port, OS_BLOCK_EV_IO_ERROR);
  TEST_CHECK(sink.count == 1 && sink.events == (LONG)OS_BLOCK_EV_IO_ERROR);
  TEST_CHECK(os_block_get_state(blk, &bst).code == OS_OK);
  TEST_CHECK(bst.error_count == 1u);

  /* Hot-removal marks media_stale=true in os_block_get_state */
  mock_simulate_card_remove();
  TEST_CHECK(os_block_get_state(blk, &bst).code == OS_OK);
  TEST_CHECK(bst.media_stale);

  TEST_CHECK(os_block_set_listener(blk, NULL, 0u).code == OS_OK);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_block_get_state(blk, &bst).code == OS_NOT_FOUND);

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  return 0;
}

/* T14: Real os_block_posix_bridge_path() read-only family hook verification */
static int test_block_posix_bridge_path(void)
{
  const os_device_desc *dev;
  os_device_desc scratch;
  const char *p;
  uint32_t dtb_len;

  /* 1) Bridged block device ("/dev/sd0") -> returns "/dev/sd0" */
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  dtb_len = build_block_dtb("/dev/sd0", 1024u, g_dtb_blob, sizeof(g_dtb_blob));
  TEST_CHECK(dtb_len > 0u);
  init_boot_desc(g_dtb_blob, dtb_len);
  TEST_CHECK(os_platform_boot(g_dtb_blob, dtb_len, &g_boot_desc).code == OS_OK);

  dev = os_platform_find_by_name("sd0");
  TEST_CHECK(dev != NULL);
  p = os_block_posix_bridge_path(dev);
  TEST_CHECK(p != NULL && strcmp(p, "/dev/sd0") == 0);

  /* Defensive checks: NULL, wrong family, non-READY states, unaligned runtime */
  TEST_CHECK(os_block_posix_bridge_path(NULL) == NULL);

  scratch = *dev;
  scratch.family = OS_FAMILY_UART;
  TEST_CHECK(os_block_posix_bridge_path(&scratch) == NULL);

  scratch = *dev;
  scratch.state = OS_DEVICE_STATE_FAILED;
  TEST_CHECK(os_block_posix_bridge_path(&scratch) == NULL);

  scratch = *dev;
  scratch.state = OS_DEVICE_STATE_UNPROBED;
  TEST_CHECK(os_block_posix_bridge_path(&scratch) == NULL);

  scratch = *dev;
  scratch.runtime = dev->runtime + 1u;
  TEST_CHECK(os_block_posix_bridge_path(&scratch) == NULL);

  /* After family reset, must return NULL */
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  TEST_CHECK(os_block_posix_bridge_path(dev) == NULL);

  /* 2) Raw (unbridged, empty vfs_path) block device -> returns NULL */
  dtb_len = build_block_dtb("", 1024u, g_dtb_blob, sizeof(g_dtb_blob));
  TEST_CHECK(dtb_len > 0u);
  init_boot_desc(g_dtb_blob, dtb_len);
  TEST_CHECK(os_platform_boot(g_dtb_blob, dtb_len, &g_boot_desc).code == OS_OK);

  dev = os_platform_find_by_name("sd0");
  TEST_CHECK(dev != NULL);
  TEST_CHECK(os_block_posix_bridge_path(dev) == NULL);

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  return 0;
}

/* =========================================================================
 * Wave 4C Regression Tests: [T-W4-BLK-2], [T-W4-BLK-3], [T-W4-BLK-4]
 * ========================================================================= */

typedef struct w4_blk_hw
{
  os_block_backend base;
  os_block_port   *port;
  HANDLE           open_entered_ev;
  HANDLE           open_release_ev;
  HANDLE           read_entered_ev;
  HANDLE           read_release_ev;
  bool             hold_open;
  bool             hold_read;
  bool             supports_trim;
  uint32_t         media_gen;
  uint32_t         open_count;
  uint32_t         close_count;
  uint32_t         sync_count;
  uint32_t         trim_count;
  uint32_t         abort_count;
} w4_blk_hw;

static os_result w4_hw_open(os_block_backend *b, os_deadline dl, uint32_t *gen)
{
  w4_blk_hw *hw = OS_CONTAINER_OF(b, w4_blk_hw, base);
  (void)dl;
  if (hw->hold_open && hw->open_entered_ev != NULL)
    {
      SetEvent(hw->open_entered_ev);
      (void)WaitForSingleObject(hw->open_release_ev, 5000u);
    }
  __atomic_fetch_add(&hw->open_count, 1u, __ATOMIC_RELAXED);
  *gen = hw->media_gen;
  return OS_RESULT_OK;
}

static void w4_hw_close(os_block_backend *b)
{
  w4_blk_hw *hw = OS_CONTAINER_OF(b, w4_blk_hw, base);
  __atomic_fetch_add(&hw->close_count, 1u, __ATOMIC_RELAXED);
}

static void w4_hw_abort(os_block_backend *b)
{
  w4_blk_hw *hw = OS_CONTAINER_OF(b, w4_blk_hw, base);
  __atomic_fetch_add(&hw->abort_count, 1u, __ATOMIC_RELAXED);
  if (hw->read_release_ev != NULL)
    {
      SetEvent(hw->read_release_ev);
    }
}

static os_result w4_hw_probe_media(os_block_backend *b, bool allow_bus,
                                   os_deadline dl, bool *out_present,
                                   bool *out_ro, uint32_t *out_gen)
{
  w4_blk_hw *hw = OS_CONTAINER_OF(b, w4_blk_hw, base);
  (void)allow_bus;
  (void)dl;
  *out_present = true;
  *out_ro = false;
  *out_gen = hw->media_gen;
  return OS_RESULT_OK;
}

static os_result w4_hw_get_info(os_block_backend *b, os_block_info *out)
{
  w4_blk_hw *hw = OS_CONTAINER_OF(b, w4_blk_hw, base);
  memset(out, 0, sizeof(*out));
  out->sector_count = 128u;
  out->sector_bytes = 512u;
  out->media_generation = hw->media_gen;
  out->flags = OS_BLOCK_FLAG_REMOVABLE | OS_BLOCK_FLAG_MEDIA_PRESENT |
               (hw->supports_trim ? OS_BLOCK_FLAG_SUPPORTS_TRIM : 0u);
  return OS_RESULT_OK;
}

static os_result w4_hw_read(os_block_backend *b, uint64_t lba, uint8_t *buf,
                            uint32_t count, os_deadline dl)
{
  w4_blk_hw *hw = OS_CONTAINER_OF(b, w4_blk_hw, base);
  (void)lba;
  (void)dl;
  if (__atomic_load_n(&hw->hold_read, __ATOMIC_ACQUIRE) &&
      hw->read_entered_ev != NULL)
    {
      SetEvent(hw->read_entered_ev);
      (void)WaitForSingleObject(hw->read_release_ev, 5000u);
    }
  memset(buf, 0x3Cu, (size_t)count * 512u);
  return OS_RESULT_OK;
}

static os_result w4_hw_write(os_block_backend *b, uint64_t lba,
                             const uint8_t *buf, uint32_t count, os_deadline dl)
{
  (void)b;
  (void)lba;
  (void)buf;
  (void)count;
  (void)dl;
  return OS_RESULT_OK;
}

static os_result w4_hw_sync(os_block_backend *b, os_deadline dl)
{
  w4_blk_hw *hw = OS_CONTAINER_OF(b, w4_blk_hw, base);
  (void)dl;
  __atomic_fetch_add(&hw->sync_count, 1u, __ATOMIC_RELAXED);
  return OS_RESULT_OK;
}

static os_result w4_hw_trim(os_block_backend *b, uint64_t lba,
                            uint64_t count, os_deadline dl)
{
  w4_blk_hw *hw = OS_CONTAINER_OF(b, w4_blk_hw, base);
  (void)lba;
  (void)count;
  (void)dl;
  __atomic_fetch_add(&hw->trim_count, 1u, __ATOMIC_RELAXED);
  return OS_RESULT_OK;
}

static const os_block_backend_ops k_w4_hw_ops =
{
  .open        = w4_hw_open,
  .close       = w4_hw_close,
  .abort       = w4_hw_abort,
  .probe_media = w4_hw_probe_media,
  .get_info    = w4_hw_get_info,
  .read        = w4_hw_read,
  .write       = w4_hw_write,
  .sync        = w4_hw_sync,
  .trim        = w4_hw_trim
};

typedef struct w4_hold_watcher
{
  os_block_listener base;
  HANDLE            in_cb_ev;
  HANDLE            rel_cb_ev;
  bool              cb_done;
  uint32_t          canary;
} w4_hold_watcher;

static void w4_hold_watcher_cb(os_block_listener *self, uint32_t events)
{
  w4_hold_watcher *w = OS_CONTAINER_OF(self, w4_hold_watcher, base);
  (void)events;
  SetEvent(w->in_cb_ev);
  (void)WaitForSingleObject(w->rel_cb_ev, 5000u);
  __atomic_store_n(&w->cb_done, true, __ATOMIC_RELEASE);
}

static DWORD WINAPI w4_notify_io_err_proc(LPVOID arg)
{
  os_block_backend_notify_event((os_block_port *)arg, OS_BLOCK_EV_IO_ERROR);
  return 0u;
}

static DWORD WINAPI w4_reset_proc(LPVOID arg)
{
  (void)arg;
  os_block_family_reset();
  return 0u;
}

typedef struct w4_unwatch_ctx
{
  os_block_port     *port;
  os_block_listener *listener;
  os_result          res;
  bool               done;
} w4_unwatch_ctx;

static DWORD WINAPI w4_unwatch_proc(LPVOID arg)
{
  w4_unwatch_ctx *ctx = (w4_unwatch_ctx *)arg;
  ctx->res = os_block_unwatch_media_port(ctx->port, ctx->listener);
  __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);
  return 0u;
}

typedef struct w4_atomic_spam_ctx
{
  os_block_port        *port;
  const os_device_desc *dev;
  bool                  stop;
} w4_atomic_spam_ctx;

static DWORD WINAPI w4_atomic_spam_proc(LPVOID arg)
{
  w4_atomic_spam_ctx *ctx = (w4_atomic_spam_ctx *)arg;
  os_block_listener dummy;

  memset(&dummy, 0, sizeof(dummy));
  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      os_block_backend_notify_event(ctx->port, OS_BLOCK_EV_MEDIA_INSERTED);
      (void)os_block_posix_bridge_path(ctx->dev);
      (void)os_block_unwatch_media_port(ctx->port, &dummy);
      (void)SwitchToThread();
    }
  return 0u;
}

/* [T-W4-BLK-2] os_typed_reg_add failure never exposes VFS inode, unwatch()
 * teardown drains active watcher callbacks via drain_all_locked(), and
 * atomic acquire/release initialized stays race-free across resets.
 */
static int test_reg_add_fail_no_vfs_and_atomic_init(void)
{
  static os_block_dev bdev1;
  static os_block_dev bdev2;
  static os_block_family_config_t fcfg1;
  static os_block_family_config_t fcfg2;
  static os_device_desc dev1;
  static os_device_desc dev2;
  static w4_blk_hw hw1;
  static w4_blk_hw hw2;
  w4_hold_watcher *wl;
  w4_unwatch_ctx uw1;
  w4_unwatch_ctx uw2;
  os_block_listener unlinked_l;
  HANDLE in_cb_ev;
  HANDLE rel_cb_ev;
  HANDLE th_notify;
  HANDLE th_reset;
  HANDLE th_uw1;
  HANDLE th_uw2;
  uint32_t iter;

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  memset(&bdev1, 0, sizeof(bdev1));
  memset(&bdev2, 0, sizeof(bdev2));
  memset(&fcfg1, 0, sizeof(fcfg1));
  memset(&fcfg2, 0, sizeof(fcfg2));
  memset(&dev1, 0, sizeof(dev1));
  memset(&dev2, 0, sizeof(dev2));
  memset(&hw1, 0, sizeof(hw1));
  memset(&hw2, 0, sizeof(hw2));

  fcfg1.vfs_path = "/dev/w4blk_p1";
  fcfg1.max_hz = 25000000u;
  fcfg1.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg1.dma.rx_mode = OS_TRANSPORT_POLL;
  dev1.name = "w4blk1";
  dev1.family = OS_FAMILY_BLOCK;
  dev1.state = OS_DEVICE_STATE_READY;
  dev1.runtime = (uint8_t *)&bdev1;
  dev1.family_config = (uint8_t *)&fcfg1;
  hw1.base.ops = &k_w4_hw_ops;
  hw1.media_gen = 1u;

  fcfg2.vfs_path = "/dev/w4blk_never";
  fcfg2.max_hz = 25000000u;
  fcfg2.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg2.dma.rx_mode = OS_TRANSPORT_POLL;
  dev2.name = "w4blk2";
  dev2.family = OS_FAMILY_BLOCK;
  dev2.state = OS_DEVICE_STATE_READY;
  dev2.runtime = (uint8_t *)&bdev2;
  dev2.family_config = (uint8_t *)&fcfg2;
  hw2.base.ops = &k_w4_hw_ops;
  hw2.media_gen = 1u;

  hw1.port = test_block_reg(&dev1, &hw1.base);
  TEST_CHECK(hw1.port != NULL);
  TEST_CHECK(host_fs_find_blockdriver("/dev/w4blk_p1") != NULL);

  /* Duplicate registration must fail cleanly without touching VFS. */
  TEST_CHECK(test_block_reg(&dev1, &hw1.base) == NULL);

  in_cb_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  rel_cb_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  wl = (w4_hold_watcher *)calloc(1u, sizeof(*wl));
  TEST_CHECK(in_cb_ev != NULL && rel_cb_ev != NULL && wl != NULL);
  wl->base.on_event = w4_hold_watcher_cb;
  wl->in_cb_ev = in_cb_ev;
  wl->rel_cb_ev = rel_cb_ev;
  wl->canary = UINT32_C(0x5734424C);

  TEST_CHECK(os_block_watch_media_port(hw1.port, &wl->base,
                                       OS_BLOCK_EV_IO_ERROR, NULL).code ==
             OS_OK);

  th_notify = CreateThread(NULL, 0, w4_notify_io_err_proc, hw1.port, 0, NULL);
  TEST_CHECK(th_notify != NULL);
  TEST_CHECK(WaitForSingleObject(in_cb_ev, 2000u) == WAIT_OBJECT_0);

  th_reset = CreateThread(NULL, 0, w4_reset_proc, NULL, 0, NULL);
  TEST_CHECK(th_reset != NULL);
  TEST_CHECK(wait_for_port_closing(hw1.port, 2000u));
  Sleep(5);

  /* While family_reset holds g_block_registry.resetting == true, registering
   * dev2 MUST fail and NEVER publish /dev/w4blk_never in VFS!
   */
  TEST_CHECK(test_block_reg(&dev2, &hw2.base) == NULL);
  TEST_CHECK(host_fs_find_blockdriver("/dev/w4blk_never") == NULL);

  /* Both unwatch of the active watcher AND unwatch of an already-unlinked
   * watcher while resetting MUST block in drain_all_locked() until callback
   * completes (preventing stack-use-after-scope / heap UAF).
   */
  memset(&uw1, 0, sizeof(uw1));
  uw1.port = hw1.port;
  uw1.listener = &wl->base;
  memset(&unlinked_l, 0, sizeof(unlinked_l));
  memset(&uw2, 0, sizeof(uw2));
  uw2.port = hw1.port;
  uw2.listener = &unlinked_l;

  th_uw1 = CreateThread(NULL, 0, w4_unwatch_proc, &uw1, 0, NULL);
  th_uw2 = CreateThread(NULL, 0, w4_unwatch_proc, &uw2, 0, NULL);
  TEST_CHECK(th_uw1 != NULL && th_uw2 != NULL);
  Sleep(5);
  TEST_CHECK(!__atomic_load_n(&uw1.done, __ATOMIC_ACQUIRE));
  TEST_CHECK(!__atomic_load_n(&uw2.done, __ATOMIC_ACQUIRE));

  SetEvent(rel_cb_ev);
  TEST_CHECK(WaitForSingleObject(th_uw1, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_uw2, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(__atomic_load_n(&wl->cb_done, __ATOMIC_ACQUIRE));
  TEST_CHECK(uw2.res.code == OS_UNAVAILABLE);
  free(wl);

  TEST_CHECK(WaitForSingleObject(th_reset, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_notify, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_uw1);
  CloseHandle(th_uw2);
  CloseHandle(th_reset);
  CloseHandle(th_notify);
  CloseHandle(in_cb_ev);
  CloseHandle(rel_cb_ev);
  host_fs_reset_blockdrivers();

  /* Concurrent notify/bridge_path/unwatch vs reset + re-register (atomic init
   * + preserved sync_storage spinlock across Pass 2).
   */
  for (iter = 0u; iter < 20u; iter++)
    {
      w4_atomic_spam_ctx sctx;
      HANDLE th_spam;

      hw1.media_gen = iter + 1u;
      hw1.port = test_block_reg(&dev1, &hw1.base);
      TEST_CHECK(hw1.port != NULL);

      sctx.port = hw1.port;
      sctx.dev = &dev1;
      sctx.stop = false;
      th_spam = CreateThread(NULL, 0, w4_atomic_spam_proc, &sctx, 0, NULL);
      TEST_CHECK(th_spam != NULL);
      Sleep(1);
      os_block_family_reset();
      __atomic_store_n(&sctx.stop, true, __ATOMIC_RELEASE);
      TEST_CHECK(WaitForSingleObject(th_spam, 2000u) == WAIT_OBJECT_0);
      CloseHandle(th_spam);
      host_fs_reset_blockdrivers();
    }

  return 0;
}

typedef struct w4_probe_geo_ctx
{
  os_block_port *port;
  os_block_info  info;
  bool           avail;
  bool           changed;
  bool           writable;
  os_result      res;
} w4_probe_geo_ctx;

static DWORD WINAPI w4_probe_geo_proc(LPVOID arg)
{
  w4_probe_geo_ctx *ctx = (w4_probe_geo_ctx *)arg;
  ctx->res = os_block_vfs_probe_geometry(ctx->port, &ctx->info, &ctx->avail,
                                         &ctx->changed, &ctx->writable, 0u);
  return 0u;
}

typedef struct w4_fifo_read_ctx
{
  os_block blk;
  int      inject_sem_init_err;
  int      inject_sem_wait_err;
  uint32_t inject_count;
  uint32_t worker_hits;
  os_result res;
} w4_fifo_read_ctx;

static DWORD WINAPI w4_fifo_read_proc(LPVOID arg)
{
  w4_fifo_read_ctx *ctx = (w4_fifo_read_ctx *)arg;
  uint8_t buf[512];

  host_fault_inject_reset();
  if (ctx->inject_sem_init_err != 0)
    {
      host_fault_inject_sem_init_err(ctx->inject_sem_init_err,
                                     ctx->inject_count);
    }
  if (ctx->inject_sem_wait_err != 0)
    {
      host_fault_inject_sem_wait_err(ctx->inject_sem_wait_err,
                                     ctx->inject_count);
    }

  ctx->res = os_block_read(ctx->blk, 0u, buf, 1u, OS_DEADLINE_MS(1000));

  if (ctx->inject_sem_init_err != 0)
    {
      ctx->worker_hits = host_fault_inject_sem_init_hits();
    }
  else if (ctx->inject_sem_wait_err != 0)
    {
      ctx->worker_hits = host_fault_inject_sem_wait_hits();
    }
  host_fault_inject_reset();
  return 0u;
}

/* [T-W4-BLK-3] Three-way block_owner_mode mutual exclusion (TYPED / VFS /
 * VFS_TRANSIENT), unified read/write/sync/trim + abort, and os_typed_fifo_gate
 * worker-thread TLS -ENOMEM / -ECANCELED fault injection with worker_hits > 0.
 */
static int test_owner_mode_mutex_and_fifo_gate_faults(void)
{
  static os_block_dev bdev;
  static os_block_family_config_t fcfg;
  static os_device_desc dev;
  static w4_blk_hw hw;
  os_block blk = OS_BLOCK_INVALID;
  os_block dup = OS_BLOCK_INVALID;
  os_block_info info;
  os_block_state st;
  uint8_t sec[512];
  bool avail = false;
  bool changed = false;
  bool writable = false;
  w4_probe_geo_ctx gctx;
  w4_fifo_read_ctx r_hold;
  w4_fifo_read_ctx r_oom;
  w4_fifo_read_ctx r_cancel;
  w4_fifo_read_ctx r_ok;
  HANDLE th_geo;
  HANDLE th_hold;
  HANDLE th_oom;
  HANDLE th_cancel;
  HANDLE th_ok;

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  memset(&bdev, 0, sizeof(bdev));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev, 0, sizeof(dev));
  memset(&hw, 0, sizeof(hw));

  fcfg.vfs_path = "/dev/w4blk_mux";
  fcfg.max_hz = 25000000u;
  fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg.dma.rx_mode = OS_TRANSPORT_POLL;
  dev.name = "w4mux";
  dev.family = OS_FAMILY_BLOCK;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&bdev;
  dev.family_config = (uint8_t *)&fcfg;

  hw.base.ops = &k_w4_hw_ops;
  hw.media_gen = 7u;
  hw.supports_trim = true;
  hw.open_entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  hw.open_release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  hw.read_entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  hw.read_release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(hw.open_entered_ev != NULL && hw.open_release_ev != NULL &&
             hw.read_entered_ev != NULL && hw.read_release_ev != NULL);

  hw.port = test_block_reg(&dev, &hw.base);
  TEST_CHECK(hw.port != NULL);

  /* 1) VFS_TRANSIENT probe_geometry on parked port rejects TYPED open */
  hw.hold_open = true;
  memset(&gctx, 0, sizeof(gctx));
  gctx.port = hw.port;
  th_geo = CreateThread(NULL, 0, w4_probe_geo_proc, &gctx, 0, NULL);
  TEST_CHECK(th_geo != NULL);
  TEST_CHECK(WaitForSingleObject(hw.open_entered_ev, 2000u) == WAIT_OBJECT_0);

  TEST_CHECK(os_block_open_device(&dev, &blk).code == OS_BUSY);
  TEST_CHECK(blk.v == 0u);

  SetEvent(hw.open_release_ev);
  TEST_CHECK(WaitForSingleObject(th_geo, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_geo);
  hw.hold_open = false;
  TEST_CHECK(gctx.res.code == OS_OK && gctx.avail && gctx.writable);

  /* 2) TYPED session excludes VFS open, VFS probe_geometry & duplicate TYPED */
  TEST_CHECK(os_block_open_device(&dev, &blk).code == OS_OK);
  TEST_CHECK(os_block_open_device(&dev, &dup).code == OS_BUSY);
  TEST_CHECK(os_block_vfs_open_session(hw.port, 0u).code == OS_BUSY);
  TEST_CHECK(os_block_vfs_probe_geometry(hw.port, &info, &avail,
                                         &changed, &writable, 0u).code == OS_BUSY);

  /* Unified block_run_io(): read / write / sync / trim accounting */
  memset(sec, 0x5Au, sizeof(sec));
  TEST_CHECK(os_block_write(blk, 2u, sec, 1u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_block_read(blk, 2u, sec, 1u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_block_sync(blk, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_block_trim(blk, 4u, 3u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_block_get_state(blk, &st).code == OS_OK);
  TEST_CHECK(st.read_sectors == 1u && st.write_sectors == 1u &&
             st.trim_sectors == 3u && hw.sync_count == 1u &&
             hw.trim_count == 1u);

  /* 3) os_typed_fifo_gate worker TLS -ENOMEM & -ECANCELED fault injection */
  ResetEvent(hw.read_entered_ev);
  ResetEvent(hw.read_release_ev);
  __atomic_store_n(&hw.hold_read, true, __ATOMIC_RELEASE);

  memset(&r_hold, 0, sizeof(r_hold));
  r_hold.blk = blk;
  th_hold = CreateThread(NULL, 0, w4_fifo_read_proc, &r_hold, 0, NULL);
  TEST_CHECK(th_hold != NULL);
  TEST_CHECK(WaitForSingleObject(hw.read_entered_ev, 2000u) == WAIT_OBJECT_0);

  memset(&r_oom, 0, sizeof(r_oom));
  r_oom.blk = blk;
  r_oom.inject_sem_init_err = -ENOMEM;
  r_oom.inject_count = 1u;
  th_oom = CreateThread(NULL, 0, w4_fifo_read_proc, &r_oom, 0, NULL);
  TEST_CHECK(th_oom != NULL);
  TEST_CHECK(WaitForSingleObject(th_oom, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_oom);
  TEST_CHECK(r_oom.worker_hits > 0u);
  TEST_CHECK(r_oom.res.code == OS_NO_MEMORY);

  memset(&r_cancel, 0, sizeof(r_cancel));
  r_cancel.blk = blk;
  r_cancel.inject_sem_wait_err = -ECANCELED;
  r_cancel.inject_count = 2u;
  th_cancel = CreateThread(NULL, 0, w4_fifo_read_proc, &r_cancel, 0, NULL);
  TEST_CHECK(th_cancel != NULL);
  TEST_CHECK(WaitForSingleObject(th_cancel, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_cancel);
  TEST_CHECK(r_cancel.worker_hits > 0u);
  TEST_CHECK(r_cancel.res.code != OS_OK);

  /* Subsequent healthy waiter must acquire FIFO gate cleanly once released */
  memset(&r_ok, 0, sizeof(r_ok));
  r_ok.blk = blk;
  th_ok = CreateThread(NULL, 0, w4_fifo_read_proc, &r_ok, 0, NULL);
  TEST_CHECK(th_ok != NULL);
  TEST_CHECK(wait_for_active_ops_at_least(hw.port, 2u, 2000u));

  __atomic_store_n(&hw.hold_read, false, __ATOMIC_RELEASE);
  SetEvent(hw.read_release_ev);
  TEST_CHECK(WaitForSingleObject(th_hold, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_ok, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_hold);
  CloseHandle(th_ok);
  TEST_CHECK(r_hold.res.code == OS_OK && r_ok.res.code == OS_OK);

  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 4) VFS multi-ref session excludes TYPED open until final ref closes */
  TEST_CHECK(os_block_vfs_open_session(hw.port, 0u).code == OS_OK);
  TEST_CHECK(os_block_vfs_open_session(hw.port, 0u).code == OS_OK);
  TEST_CHECK(hw.port->vfs_open_refs == 2u);
  TEST_CHECK(os_block_open_device(&dev, &blk).code == OS_BUSY);
  TEST_CHECK(os_block_vfs_read_sectors(hw.port, 0u, sec, 0u, 0u).code == OS_OK);
  TEST_CHECK(os_block_vfs_write_sectors(hw.port, 0u, sec, 0u, 0u).code == OS_OK);
  TEST_CHECK(os_block_vfs_sync_session(hw.port, 0u).code == OS_OK);
  TEST_CHECK(os_block_vfs_close_session(hw.port, 0u).code == OS_OK);
  TEST_CHECK(os_block_open_device(&dev, &blk).code == OS_BUSY);
  TEST_CHECK(os_block_vfs_close_session(hw.port, 0u).code == OS_OK);
  TEST_CHECK(hw.port->vfs_open_refs == 0u);

  TEST_CHECK(os_block_open_device(&dev, &blk).code == OS_OK);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(hw.open_count == hw.close_count);

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  CloseHandle(hw.open_entered_ev);
  CloseHandle(hw.open_release_ev);
  CloseHandle(hw.read_entered_ev);
  CloseHandle(hw.read_release_ev);
  return 0;
}

static uint32_t g_w4_reset_hook_calls;

static void w4_custom_reset_hook(void)
{
  g_w4_reset_hook_calls++;
}

/* [T-W4-BLK-4] Data-driven os_block_reset_hook decoupling verification */
static int test_block_reset_hook_decoupling(void)
{
  os_block_reset_hook hook;
  os_block_reset_hook empty_hook;

  g_w4_reset_hook_calls = 0u;
  memset(&hook, 0, sizeof(hook));
  memset(&empty_hook, 0, sizeof(empty_hook));
  hook.on_reset = w4_custom_reset_hook;

  os_block_register_reset_hook(NULL);
  os_block_register_reset_hook(&empty_hook);
  os_block_register_reset_hook(&hook);
  os_block_register_reset_hook(&hook); /* idempotent dedup */

  os_block_family_reset();
  TEST_CHECK(g_w4_reset_hook_calls == 1u);

  os_block_family_reset();
  TEST_CHECK(g_w4_reset_hook_calls == 2u);

  os_block_unregister_reset_hook(&hook);
  os_block_unregister_reset_hook(&hook);
  os_block_unregister_reset_hook(NULL);

  os_block_family_reset();
  TEST_CHECK(g_w4_reset_hook_calls == 2u);
  return 0;
}

typedef struct gb_blk_min_hw
{
  os_block_backend base;
} gb_blk_min_hw;

static os_result gb_blk_open(os_block_backend *hw, os_deadline dl,
                             uint32_t *out_gen)
{
  (void)hw;
  (void)dl;
  if (out_gen != NULL)
    {
      *out_gen = 1u;
    }
  return OS_RESULT_OK;
}

static os_result gb_blk_probe(os_block_backend *hw, bool allow_bus,
                              os_deadline dl, bool *out_present,
                              bool *out_ro, uint32_t *out_gen)
{
  (void)hw;
  (void)allow_bus;
  (void)dl;
  if (out_present != NULL)
    {
      *out_present = true;
    }
  if (out_ro != NULL)
    {
      *out_ro = false;
    }
  if (out_gen != NULL)
    {
      *out_gen = 1u;
    }
  return OS_RESULT_OK;
}

static os_result gb_blk_get_info(os_block_backend *hw, os_block_info *out)
{
  (void)hw;
  memset(out, 0, sizeof(*out));
  out->sector_bytes = 512u;
  out->sector_count = 64u;
  out->media_generation = 1u;
  out->flags = OS_BLOCK_FLAG_MEDIA_PRESENT;
  return OS_RESULT_OK;
}

static os_result gb_blk_read(os_block_backend *hw, uint64_t lba, uint8_t *buf,
                             uint32_t count, os_deadline dl)
{
  (void)hw;
  (void)lba;
  (void)dl;
  if (buf != NULL && count > 0u)
    {
      memset(buf, 0x5Au, (size_t)count * 512u);
    }
  return OS_RESULT_OK;
}

static os_result gb_blk_write(os_block_backend *hw, uint64_t lba,
                              const uint8_t *buf, uint32_t count,
                              os_deadline dl)
{
  (void)hw;
  (void)lba;
  (void)buf;
  (void)count;
  (void)dl;
  return OS_RESULT_OK;
}

static const os_block_backend_ops k_gb_blk_ops =
{
  .open        = gb_blk_open,
  .close       = NULL,
  .abort       = NULL,
  .clear_abort = NULL,
  .probe_media = gb_blk_probe,
  .get_info    = gb_blk_get_info,
  .read        = gb_blk_read,
  .write       = gb_blk_write,
  .sync        = NULL,
  .trim        = NULL
};

typedef struct gb_blk_reg_ctx
{
  const os_device_desc *dev;
  os_block_backend     *hw;
  HANDLE                go;
  os_block_port        *ret;
} gb_blk_reg_ctx;

static DWORD WINAPI gb_blk_reg_worker(LPVOID arg)
{
  gb_blk_reg_ctx *ctx = (gb_blk_reg_ctx *)arg;
  WaitForSingleObject(ctx->go, 5000u);
  ctx->ret = test_block_reg(ctx->dev, ctx->hw);
  return 0u;
}

static void gb_blk_dummy_listener(os_block_listener *self, uint32_t events)
{
  (void)self;
  (void)events;
}

static HANDLE g_gb_hook_entered;
static HANDLE g_gb_hook_release;
static uint32_t g_gb_hook1_calls;
static uint32_t g_gb_hook2_calls;
static uint32_t g_gb_hook3_calls;

static void gb_hook1_fn(void)
{
  __atomic_fetch_add(&g_gb_hook1_calls, 1u, __ATOMIC_RELAXED);
}

static void gb_hook2_fn(void)
{
  __atomic_fetch_add(&g_gb_hook2_calls, 1u, __ATOMIC_RELAXED);
}

static void gb_hook3_fn(void)
{
  __atomic_fetch_add(&g_gb_hook3_calls, 1u, __ATOMIC_RELAXED);
  SetEvent(g_gb_hook_entered);
  WaitForSingleObject(g_gb_hook_release, 5000u);
}

static DWORD WINAPI gb_blk_reset_thread(LPVOID arg)
{
  (void)arg;
  os_block_family_reset();
  return 0u;
}

static volatile bool g_gb_unreg_started;

static DWORD WINAPI gb_blk_unreg_free_thread(LPVOID arg)
{
  os_block_reset_hook *hook = (os_block_reset_hook *)arg;
  __atomic_store_n(&g_gb_unreg_started, true, __ATOMIC_RELEASE);
  os_block_unregister_reset_hook(hook);
  free(hook);
  return 0u;
}

/* Gate B regressions: [BLK-P2-1], [BLK-P3-1], [BLK-P3-4(a)], ISR reject */
static int test_gate_b_block_register_listener_and_hook_safety(void)
{
  static os_block_dev s_bdev;
  os_block_family_config_t fcfg;
  os_device_desc dev;
  gb_blk_min_hw hw;
  os_block_port *port;
  os_block blk = OS_BLOCK_INVALID;
  os_block_listener cb;
  HANDLE go;
  uint32_t iter;

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  memset(&s_bdev, 0, sizeof(s_bdev));
  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.max_hz = 25000000u;
  fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg.dma.rx_mode = OS_TRANSPORT_POLL;
  memset(&hw, 0, sizeof(hw));
  hw.base.ops = &k_gb_blk_ops;

  memset(&dev, 0, sizeof(dev));
  dev.name = "gb_blk";
  dev.family = OS_FAMILY_BLOCK;
  dev.state = OS_DEVICE_STATE_READY;
  dev.family_config = (uint8_t *)&fcfg;
  dev.runtime = (uint8_t *)&s_bdev;

  /* 1) ISR register rejected */
  g_host_in_isr = true;
  TEST_CHECK(test_block_reg(&dev, &hw.base) == NULL);
  g_host_in_isr = false;
  TEST_CHECK(!os_block_port_is_ready_acq(&s_bdev.port));

  /* 2) Concurrent 4-thread register race across 30 post-reset cycles (no memset) */
  go = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(go != NULL);
  for (iter = 0u; iter < 30u; iter++)
    {
      gb_blk_reg_ctx ctx[4];
      HANDLE th[4];
      uint32_t wins = 0u;
      uint32_t i;

      ResetEvent(go);
      for (i = 0u; i < 4u; i++)
        {
          ctx[i].dev = &dev;
          ctx[i].hw = &hw.base;
          ctx[i].go = go;
          ctx[i].ret = NULL;
          th[i] = CreateThread(NULL, 0u, gb_blk_reg_worker, &ctx[i], 0u, NULL);
          TEST_CHECK(th[i] != NULL);
        }
      SetEvent(go);
      for (i = 0u; i < 4u; i++)
        {
          TEST_CHECK(WaitForSingleObject(th[i], 2000u) == WAIT_OBJECT_0);
          CloseHandle(th[i]);
          if (ctx[i].ret != NULL)
            {
              TEST_CHECK(ctx[i].ret == &s_bdev.port);
              wins++;
            }
        }
      TEST_CHECK(wins >= 1u && wins <= 4u);
      os_block_family_reset();
      TEST_CHECK(!os_block_port_is_ready_acq(&s_bdev.port));
    }
  CloseHandle(go);

  /* 3) [BLK-P3-4(a)] set_listener(blk, &cb, 0u) clears port->listener to NULL */
  port = test_block_reg(&dev, &hw.base);
  TEST_CHECK(port != NULL);
  TEST_CHECK(os_block_open_device(&dev, &blk).code == OS_OK);
  memset(&cb, 0, sizeof(cb));
  cb.on_event = gb_blk_dummy_listener;
  TEST_CHECK(os_block_set_listener(blk, &cb, OS_BLOCK_EV_MEDIA_REMOVED).code ==
             OS_OK);
  TEST_CHECK(port->listener == &cb &&
             port->listener_mask == OS_BLOCK_EV_MEDIA_REMOVED);
  TEST_CHECK(os_block_set_listener(blk, &cb, 0u).code == OS_OK);
  TEST_CHECK(port->listener == NULL && port->listener_mask == 0u);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500u)).code == OS_OK);
  os_block_family_reset();

  /* 4) [BLK-P3-1] block_run_reset_hooks() vs concurrent unregister + free */
  {
    os_block_reset_hook *h1 = (os_block_reset_hook *)calloc(1u, sizeof(*h1));
    os_block_reset_hook *h2 = (os_block_reset_hook *)calloc(1u, sizeof(*h2));
    os_block_reset_hook *h3 = (os_block_reset_hook *)calloc(1u, sizeof(*h3));
    HANDLE th_reset;
    HANDLE th_unreg;

    TEST_CHECK(h1 != NULL && h2 != NULL && h3 != NULL);
    g_gb_hook_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
    g_gb_hook_release = CreateEventW(NULL, TRUE, FALSE, NULL);
    TEST_CHECK(g_gb_hook_entered != NULL && g_gb_hook_release != NULL);
    g_gb_hook1_calls = 0u;
    g_gb_hook2_calls = 0u;
    g_gb_hook3_calls = 0u;

    h1->on_reset = gb_hook1_fn;
    h2->on_reset = gb_hook2_fn;
    h3->on_reset = gb_hook3_fn;
    /* Head-insert order: head -> h3 -> h2 -> h1 */
    os_block_register_reset_hook(h1);
    os_block_register_reset_hook(h2);
    os_block_register_reset_hook(h3);

    th_reset = CreateThread(NULL, 0u, gb_blk_reset_thread, NULL, 0u, NULL);
    TEST_CHECK(th_reset != NULL);
    TEST_CHECK(WaitForSingleObject(g_gb_hook_entered, 2000u) == WAIT_OBJECT_0);

    /* Unregister & free h2 (the next node after active h3) mid-traversal */
    __atomic_store_n(&g_gb_unreg_started, false, __ATOMIC_RELEASE);
    th_unreg = CreateThread(NULL, 0u, gb_blk_unreg_free_thread, h2, 0u, NULL);
    TEST_CHECK(th_unreg != NULL);
    for (iter = 0u; iter < 500u &&
         !__atomic_load_n(&g_gb_unreg_started, __ATOMIC_ACQUIRE); iter++)
      {
        Sleep(1u);
      }
    TEST_CHECK(__atomic_load_n(&g_gb_unreg_started, __ATOMIC_ACQUIRE));
    /* Must block until in-flight reset hooks complete */
    TEST_CHECK(WaitForSingleObject(th_unreg, 25u) == WAIT_TIMEOUT);

    SetEvent(g_gb_hook_release);
    TEST_CHECK(WaitForSingleObject(th_reset, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(th_unreg, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th_reset);
    CloseHandle(th_unreg);

    TEST_CHECK(g_gb_hook3_calls == 1u);
    TEST_CHECK(g_gb_hook2_calls == 0u);
    TEST_CHECK(g_gb_hook1_calls == 1u);

    os_block_unregister_reset_hook(h3);
    os_block_unregister_reset_hook(h1);
    free(h3);
    free(h1);
    CloseHandle(g_gb_hook_entered);
    CloseHandle(g_gb_hook_release);
    g_gb_hook_entered = NULL;
    g_gb_hook_release = NULL;
  }

  return 0;
}

static const struct block_operations k_gb_squatter_bops =
{
  .open = NULL
};

typedef struct gb_blk_vfs_fail_ctx
{
  const os_device_desc *dev;
  os_block_backend     *hw;
  volatile bool        *done;
  os_block_port        *ret;
} gb_blk_vfs_fail_ctx;

typedef struct gb_blk_vfs_retry_ctx
{
  const os_device_desc *dev;
  os_block_backend     *hw;
  os_block_port        *port;
  const char           *expire_squatter_path;
  volatile bool        *ready;
  volatile bool        *fail_done;
  os_block_port        *ret;
  uint32_t              rejects;
} gb_blk_vfs_retry_ctx;

static DWORD WINAPI gb_blk_vfs_fail_worker(LPVOID arg)
{
  gb_blk_vfs_fail_ctx *ctx = (gb_blk_vfs_fail_ctx *)arg;

  ctx->ret = test_block_reg(ctx->dev, ctx->hw);
  __atomic_store_n(ctx->done, true, __ATOMIC_RELEASE);
  return 0u;
}

static DWORD WINAPI gb_blk_vfs_retry_worker(LPVOID arg)
{
  gb_blk_vfs_retry_ctx *ctx = (gb_blk_vfs_retry_ctx *)arg;
  ULONGLONG start_ms = GetTickCount64();
  uint32_t spins = 0u;

  __atomic_store_n(ctx->ready, true, __ATOMIC_RELEASE);

  /* Wait until the failing thread publishes initialized=true (about to hit
   * os_block_vfs_register() -> -EEXIST rollback) or finishes teardown.
   */
  while (!os_block_port_is_ready_acq(ctx->port) &&
         !__atomic_load_n(ctx->fail_done, __ATOMIC_ACQUIRE))
    {
      YieldProcessor();
      if ((++spins & 255u) == 0u)
        {
          Sleep(0u);
        }
    }

  if (ctx->expire_squatter_path != NULL)
    {
      /* Wait until rollback flips initialized=false (inside block_teardown_port
       * right before block_destroy_sync_primitives), then expire the squatter.
       */
      while (os_block_port_is_ready_acq(ctx->port) &&
             !__atomic_load_n(ctx->fail_done, __ATOMIC_ACQUIRE))
        {
          YieldProcessor();
          if ((++spins & 255u) == 0u)
            {
              Sleep(0u);
            }
        }
      (void)unregister_blockdriver(ctx->expire_squatter_path);
    }

  spins = 0u;
  for (;;)
    {
      os_block_port *p = test_block_reg(ctx->dev, ctx->hw);
      if (p != NULL)
        {
          ctx->ret = p;
          return 0u;
        }
      ctx->rejects++;
      YieldProcessor();
      if ((++spins & 255u) == 0u)
        {
          if ((GetTickCount64() - start_ms) >= 5000u)
            {
              ctx->ret = NULL;
              return 0u;
            }
          Sleep(0u);
        }
    }
}

/* [BLK-R2-P2-1] Concurrent os_block_backend_register() vs VFS-register rollback
 * teardown on the same os_block_port storage: block_teardown_port() MUST run
 * memset() strictly before os_typed_session_destroy() clears session.slot = 0u
 * so a winning re-registration is never wiped post-publish.
 */
static int test_gate_b_block_vfs_rollback_reregister_race(void)
{
  static os_block_dev s_rdev;
  os_block_family_config_t fcfg_fail;
  os_block_family_config_t fcfg_ok;
  os_device_desc dev_fail;
  os_device_desc dev_ok;
  gb_blk_min_hw hw_fail;
  gb_blk_min_hw hw_ok;
  uint32_t round;

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  memset(&s_rdev, 0, sizeof(s_rdev));
  memset(&fcfg_fail, 0, sizeof(fcfg_fail));
  memset(&fcfg_ok, 0, sizeof(fcfg_ok));
  memset(&hw_fail, 0, sizeof(hw_fail));
  memset(&hw_ok, 0, sizeof(hw_ok));

  fcfg_fail.max_hz = 25000000u;
  fcfg_fail.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg_fail.dma.rx_mode = OS_TRANSPORT_POLL;
  fcfg_fail.vfs_path = "/dev/gb_blk_busy";

  fcfg_ok = fcfg_fail;
  fcfg_ok.vfs_path = "/dev/gb_blk_ok";

  hw_fail.base.ops = &k_gb_blk_ops;
  hw_ok.base.ops = &k_gb_blk_ops;

  memset(&dev_fail, 0, sizeof(dev_fail));
  dev_fail.name = "gb_blk_fail";
  dev_fail.family = OS_FAMILY_BLOCK;
  dev_fail.state = OS_DEVICE_STATE_READY;
  dev_fail.family_config = (uint8_t *)&fcfg_fail;
  dev_fail.runtime = (uint8_t *)&s_rdev;

  dev_ok = dev_fail;
  dev_ok.name = "gb_blk_ok";
  dev_ok.family_config = (uint8_t *)&fcfg_ok;

  /* Occupy /dev/gb_blk_busy so dev_fail always fails register_blockdriver(-EEXIST) */
  TEST_CHECK(register_blockdriver("/dev/gb_blk_busy", &k_gb_squatter_bops,
                                  0660, NULL) == 0);

  for (round = 0u; round < 64u; round++)
    {
      bool same_path = (round >= 48u);
      const os_device_desc *win_dev = same_path ? &dev_fail : &dev_ok;
      const char *win_vfs = same_path ? "/dev/gb_blk_busy" : "/dev/gb_blk_ok";
      volatile bool ready = false;
      volatile bool fail_done = false;
      gb_blk_vfs_fail_ctx fctx;
      gb_blk_vfs_retry_ctx rctx;
      HANDLE th_retry;
      HANDLE th_fail;
      os_block blk = OS_BLOCK_INVALID;
      os_block_info info;

      if (same_path && host_fs_find_blockdriver("/dev/gb_blk_busy") == NULL)
        {
          TEST_CHECK(register_blockdriver("/dev/gb_blk_busy",
                                          &k_gb_squatter_bops,
                                          0660, NULL) == 0);
        }

      memset(&fctx, 0, sizeof(fctx));
      memset(&rctx, 0, sizeof(rctx));
      fctx.dev = &dev_fail;
      fctx.hw = &hw_fail.base;
      fctx.done = &fail_done;

      rctx.dev = win_dev;
      rctx.hw = &hw_ok.base;
      rctx.port = &s_rdev.port;
      rctx.expire_squatter_path = same_path ? "/dev/gb_blk_busy" : NULL;
      rctx.ready = &ready;
      rctx.fail_done = &fail_done;

      th_retry = CreateThread(NULL, 0u, gb_blk_vfs_retry_worker, &rctx, 0u, NULL);
      TEST_CHECK(th_retry != NULL);
      while (!__atomic_load_n(&ready, __ATOMIC_ACQUIRE))
        {
          YieldProcessor();
        }

      th_fail = CreateThread(NULL, 0u, gb_blk_vfs_fail_worker, &fctx, 0u, NULL);
      if (th_fail == NULL)
        {
          __atomic_store_n(&fail_done, true, __ATOMIC_RELEASE);
          WaitForSingleObject(th_retry, 5000u);
          CloseHandle(th_retry);
          return 1;
        }

      TEST_CHECK(WaitForSingleObject(th_fail, 5000u) == WAIT_OBJECT_0);
      TEST_CHECK(WaitForSingleObject(th_retry, 5000u) == WAIT_OBJECT_0);
      CloseHandle(th_fail);
      CloseHandle(th_retry);

      TEST_CHECK(fctx.ret == NULL);
      TEST_CHECK(rctx.ret == &s_rdev.port);
      TEST_CHECK(os_block_port_is_ready_acq(&s_rdev.port));
      TEST_CHECK(s_rdev.port.dev == win_dev);
      TEST_CHECK(s_rdev.port.hw == &hw_ok.base);
      TEST_CHECK(s_rdev.port.config.max_hz == 25000000u);
      TEST_CHECK(os_block_port_is_vfs_registered(&s_rdev.port));
      TEST_CHECK(host_fs_find_blockdriver(win_vfs) != NULL);

      memset(g_rx_buf, 0, MOCK_SECTOR_BYTES);
      memset(&info, 0, sizeof(info));
      TEST_CHECK(os_block_open_device(win_dev, &blk).code == OS_OK);
      TEST_CHECK(os_block_get_info(blk, &info).code == OS_OK);
      TEST_CHECK(info.sector_bytes == 512u &&
                 info.sector_count == 64u &&
                 info.media_generation == 1u);
      TEST_CHECK(os_block_read(blk, 0u, g_rx_buf, 1u,
                               OS_DEADLINE_MS(500u)).code == OS_OK);
      TEST_CHECK(g_rx_buf[0] == 0x5Au && g_rx_buf[511] == 0x5Au);
      TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500u)).code == OS_OK);

      /* Reset without memset(&s_rdev) to keep reusing session.lock across rounds */
      os_block_family_reset();
      TEST_CHECK(!os_block_port_is_ready_acq(&s_rdev.port));
      TEST_CHECK(host_fs_find_blockdriver(win_vfs) == NULL);
      if (!same_path)
        {
          TEST_CHECK(host_fs_find_blockdriver("/dev/gb_blk_busy") != NULL);
        }
    }

  host_fs_reset_blockdrivers();
  return 0;
}

int main(void)
{
  int rc = 0;

  g_mock_hw.read_entered_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_mock_hw.abort_wake_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_mock_hw.abort_entered_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_mock_hw.abort_release_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  if (g_mock_hw.read_entered_event == NULL ||
      g_mock_hw.abort_wake_event == NULL ||
      g_mock_hw.abort_entered_event == NULL ||
      g_mock_hw.abort_release_event == NULL)
    {
      return 1;
    }

  rc = test_dtb_decode_boot_and_empty_slot();
  if (rc == 0)
    {
      rc = test_handle_generation_and_io_bounds();
    }
  if (rc == 0)
    {
      rc = test_media_generation_hot_swap_protection();
    }
  if (rc == 0)
    {
      rc = test_cross_thread_abort_and_close_quiesce();
    }
  if (rc == 0)
    {
      rc = test_vfs_mutex_partitions_and_ioctl_widths();
    }
  if (rc == 0)
    {
      rc = test_vfs_multithreaded_concurrent_stress();
    }
  if (rc == 0)
    {
      rc = test_b1_red_probes();
    }
  if (rc == 0)
    {
      rc = test_illegal_vfs_paths_and_family_reset_cleanup();
    }
  if (rc == 0)
    {
      rc = test_exp01_and_exp04_probes();
    }
  if (rc == 0)
    {
      rc = test_device_media_watch_and_automount_helpers();
    }
  if (rc == 0)
    {
      rc = test_block_get_state_and_ev_all();
    }
  if (rc == 0)
    {
      rc = test_block_posix_bridge_path();
    }
  if (rc == 0)
    {
      rc = test_reg_add_fail_no_vfs_and_atomic_init();
    }
  if (rc == 0)
    {
      rc = test_owner_mode_mutex_and_fifo_gate_faults();
    }
  if (rc == 0)
    {
      rc = test_block_reset_hook_decoupling();
    }
  if (rc == 0)
    {
      rc = test_gate_b_block_register_listener_and_hook_safety();
    }
  if (rc == 0)
    {
      rc = test_gate_b_block_vfs_rollback_reregister_race();
    }

  os_platform_reset();
  os_dma_reset();
  CloseHandle(g_mock_hw.read_entered_event);
  CloseHandle(g_mock_hw.abort_wake_event);
  CloseHandle(g_mock_hw.abort_entered_event);
  CloseHandle(g_mock_hw.abort_release_event);
  g_mock_hw.read_entered_event = NULL;
  g_mock_hw.abort_wake_event = NULL;
  g_mock_hw.abort_entered_event = NULL;
  g_mock_hw.abort_release_event = NULL;

  if (rc == 0)
    {
      printf("typed_block_family: PASS\n");
    }

  return rc;
}
