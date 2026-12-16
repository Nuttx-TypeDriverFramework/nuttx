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

#include <drivers/typed/platform/platform_internal.h>
#include <errno.h>
#include <host_fault_inject.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/can.h>
#include <nuttx/typed/backend/can_storage.h>
#include <nuttx/typed/can.h>
#include <nuttx/typed/platform.h>

static os_can_dev *test_can_reg(const os_device_desc *dev, os_can_backend *hw)
{
  if (os_can_register_device(dev, hw).code != OS_OK)
    {
      return NULL;
    }
  return __atomic_load_n(&hw->owner, __ATOMIC_ACQUIRE);
}
#include <nuttx/typed/types.h>

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef ECANCELED
#  define ECANCELED 105
#endif
#ifndef ENOMEM
#  define ENOMEM 12
#endif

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

#ifdef _WIN32
typedef HANDLE test_thread_t;
typedef DWORD test_thread_ret_t;
#  define TEST_THREAD_CALL     WINAPI
#  define TEST_THREAD_RET_ZERO 0u

static bool test_thread_start(test_thread_t *t,
                              LPTHREAD_START_ROUTINE fn,
                              void *arg)
{
  *t = CreateThread(NULL, 0u, fn, arg, 0u, NULL);
  return *t != NULL;
}

static bool test_thread_join(test_thread_t t)
{
  DWORD r = WaitForSingleObject(t, 5000u);
  CloseHandle(t);
  return r == WAIT_OBJECT_0;
}

static void test_sleep_ms(uint32_t ms)
{
  Sleep(ms);
}
#else
typedef pthread_t test_thread_t;
typedef void *test_thread_ret_t;
#  define TEST_THREAD_CALL
#  define TEST_THREAD_RET_ZERO NULL

static bool test_thread_start(test_thread_t *t,
                              void *(*fn)(void *),
                              void *arg)
{
  return pthread_create(t, NULL, fn, arg) == 0;
}

static bool test_thread_join(test_thread_t t)
{
  return pthread_join(t, NULL) == 0;
}

static void test_sleep_ms(uint32_t ms)
{
  usleep((useconds_t)ms * 1000u);
}
#endif

/* =========================================================================
 * Mock CAN backend (3 instances: FD+BRS IRQ, Classic IRQ, FD Poll)
 * ========================================================================= */

#define MOCK_CAN_COUNT      3u
#define MOCK_CAN_RING_DEPTH 8u
#define MOCK_CAN_TX_LOG_CAP 16u

typedef struct mock_can_hw
{
  os_can_backend        base;
  os_can_dev           *dev;
  spinlock_t            lock;
  os_can_frame          rx_ring[MOCK_CAN_RING_DEPTH];
  os_can_frame          tx_log[MOCK_CAN_TX_LOG_CAP];
  uint32_t              tx_log_count;
  uint32_t              tx_fifo_used;
  uint32_t              tx_fifo_cap;
  bool                  is_open;
  bool                  is_started;
  bool                  fail_next_open;
  bool                  bad_ring_next_open;
  bool                  fail_next_start;
  bool                  emit_frame_on_start;
  os_can_frame          start_frame;
  bool                  poll_has_frame;
  uint32_t              poll_delay_calls;
  uint32_t              poll_tx_complete_delay;
  uint32_t              poll_tx_complete_budget;
  bool                  poll_inject_bus_off;
  uint32_t              poll_bus_off_delay;
  uint32_t              poll_calls;
  os_can_frame          poll_frame;
  os_can_hw_state       hw_state;
  os_can_global_filter  last_global_filter;
  uint32_t              last_filter_count;
  uint32_t              open_calls;
  uint32_t              start_calls;
  uint32_t              close_calls;
  uint32_t              tx_abort_calls;
  uint32_t              set_filters_calls;
  uint32_t              set_mode_calls;
  uint32_t              recover_calls;
  uint32_t              shutdown_calls;
  bool                  hold_in_start;
  atomic_bool           in_start;
  atomic_bool           release_start;
  bool                  hold_in_set_mode;
  atomic_bool           in_set_mode;
  atomic_bool           release_set_mode;
  bool                  hold_in_tx_enqueue;
  atomic_bool           in_tx_enqueue;
  atomic_bool           release_tx_enqueue;
  bool                  fail_domain0_open;
  bool                  fail_domain0_tx;
  bool                  fail_domain0_mode;
  bool                  fail_domain0_filters;
  bool                  fail_domain0_recover;
  bool                  fail_domain0_hw_state;
  bool                  fail_next_close;
} mock_can_hw;

static os_result mock_can_open(os_can_backend *b)
{
  mock_can_hw *hw = OS_CONTAINER_OF(b, mock_can_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->open_calls++;
  if (hw->fail_next_open)
    {
      uint8_t dom = hw->fail_domain0_open ? 0u : OS_DOMAIN_CAN;
      hw->fail_next_open = false;
      hw->fail_domain0_open = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, dom, 0u, 0u };
    }

  hw->is_open = true;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_can_start(os_can_backend *b)
{
  mock_can_hw *hw = OS_CONTAINER_OF(b, mock_can_hw, base);
  bool emit_now = false;
  bool hold_now = false;
  bool fail_now = false;
  os_can_dev *dev = NULL;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->start_calls++;
  hold_now = hw->hold_in_start;
  fail_now = hw->fail_next_start;
  hw->fail_next_start = false;
  if (hw->emit_frame_on_start)
    {
      hw->emit_frame_on_start = false;
      emit_now = true;
      dev = hw->dev;
    }
  spin_unlock_irqrestore(&hw->lock, flags);

  if (hold_now)
    {
      atomic_store(&hw->in_start, true);
      while (!atomic_load(&hw->release_start))
        {
          test_sleep_ms(1u);
        }
    }

  if (emit_now && dev != NULL)
    {
      os_can_backend_notify_rx(dev, &hw->start_frame);
    }

  if (fail_now)
    {
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0u };
    }

  flags = spin_lock_irqsave(&hw->lock);
  hw->is_started = true;
  hw->hw_state.bus_state = OS_CAN_STATE_ERROR_ACTIVE;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_can_close(os_can_backend *b, os_deadline deadline)
{
  mock_can_hw *hw = OS_CONTAINER_OF(b, mock_can_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  (void)deadline;

  hw->close_calls++;
  if (hw->fail_next_close)
    {
      hw->fail_next_close = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x77u };
    }

  hw->is_open = false;
  hw->is_started = false;
  hw->tx_fifo_used = 0u;
  hw->hw_state.bus_state = OS_CAN_STATE_STOPPED;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_can_tx_try_enqueue(os_can_backend *b,
                                         const os_can_frame *frame)
{
  mock_can_hw *hw = OS_CONTAINER_OF(b, mock_can_hw, base);
  bool hold_now;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hold_now = hw->hold_in_tx_enqueue;
  if (hw->fail_domain0_tx)
    {
      hw->fail_domain0_tx = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0u };
    }
  spin_unlock_irqrestore(&hw->lock, flags);

  if (hold_now)
    {
      atomic_store(&hw->in_tx_enqueue, true);
      while (!atomic_load(&hw->release_tx_enqueue))
        {
          test_sleep_ms(1u);
        }
    }

  flags = spin_lock_irqsave(&hw->lock);
  if (hw->tx_fifo_used >= hw->tx_fifo_cap)
    {
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_BUSY, OS_DOMAIN_CAN, 0u, 0u };
    }

  hw->tx_fifo_used++;
  if (hw->tx_log_count < MOCK_CAN_TX_LOG_CAP)
    {
      hw->tx_log[hw->tx_log_count++] = *frame;
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static bool mock_can_tx_is_idle(os_can_backend *b)
{
  mock_can_hw *hw = OS_CONTAINER_OF(b, mock_can_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  bool idle = (hw->tx_fifo_used == 0u);
  spin_unlock_irqrestore(&hw->lock, flags);
  return idle;
}

static os_result mock_can_tx_abort_all(os_can_backend *b,
                                       uint32_t *out_aborted)
{
  mock_can_hw *hw = OS_CONTAINER_OF(b, mock_can_hw, base);
  uint32_t aborted;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->tx_abort_calls++;
  aborted = hw->tx_fifo_used;
  hw->tx_fifo_used = 0u;
  spin_unlock_irqrestore(&hw->lock, flags);

  if (out_aborted != NULL)
    {
      *out_aborted = aborted;
    }
  return OS_RESULT_OK;
}

static os_result mock_can_poll_rx(os_can_backend *b)
{
  mock_can_hw *hw = OS_CONTAINER_OF(b, mock_can_hw, base);
  bool push_now = false;
  uint32_t tx_done = 0u;
  bool fire_bus_off = false;
  os_can_dev *dev = NULL;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->poll_calls++;
  dev = hw->dev;
  if (hw->poll_has_frame)
    {
      if (hw->poll_delay_calls > 0u)
        {
          hw->poll_delay_calls--;
        }
      else
        {
          hw->poll_has_frame = false;
          push_now = true;
        }
    }

  if (hw->poll_tx_complete_budget > 0u && hw->tx_fifo_used > 0u)
    {
      if (hw->poll_tx_complete_delay > 0u)
        {
          hw->poll_tx_complete_delay--;
        }
      else
        {
          hw->poll_tx_complete_budget--;
          hw->tx_fifo_used--;
          tx_done = 1u;
        }
    }

  if (hw->poll_inject_bus_off)
    {
      if (hw->poll_bus_off_delay > 0u)
        {
          hw->poll_bus_off_delay--;
        }
      else
        {
          hw->poll_inject_bus_off = false;
          hw->hw_state.bus_state = OS_CAN_STATE_BUS_OFF;
          fire_bus_off = true;
        }
    }
  spin_unlock_irqrestore(&hw->lock, flags);

  if (push_now && dev != NULL)
    {
      os_can_backend_notify_rx(dev, &hw->poll_frame);
    }

  if (tx_done > 0u && dev != NULL)
    {
      os_can_backend_notify_tx_space(dev, tx_done);
    }

  if (fire_bus_off && dev != NULL)
    {
      os_can_backend_notify_event(dev, OS_CAN_EV_BUS_OFF);
    }

  return OS_RESULT_OK;
}

static os_result mock_can_set_filters(os_can_backend *b,
                                      const os_can_filter *filters,
                                      uint32_t count,
                                      const os_can_global_filter *global_policy)
{
  mock_can_hw *hw = OS_CONTAINER_OF(b, mock_can_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  (void)filters;

  hw->set_filters_calls++;
  if (hw->fail_domain0_filters)
    {
      hw->fail_domain0_filters = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0u };
    }
  hw->last_filter_count = count;
  hw->last_global_filter = *global_policy;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_can_set_mode(os_can_backend *b, os_can_mode mode)
{
  mock_can_hw *hw = OS_CONTAINER_OF(b, mock_can_hw, base);
  bool hold_now;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->set_mode_calls++;
  hold_now = hw->hold_in_set_mode;
  if (hw->fail_domain0_mode)
    {
      hw->fail_domain0_mode = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0u };
    }
  spin_unlock_irqrestore(&hw->lock, flags);

  if (hold_now)
    {
      atomic_store(&hw->in_set_mode, true);
      while (!atomic_load(&hw->release_set_mode))
        {
          test_sleep_ms(1u);
        }
    }

  flags = spin_lock_irqsave(&hw->lock);
  hw->hw_state.mode = mode;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_can_recover_bus_off(os_can_backend *b,
                                          os_deadline deadline,
                                          const volatile bool *abort_flag)
{
  mock_can_hw *hw = OS_CONTAINER_OF(b, mock_can_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  (void)deadline;
  (void)abort_flag;

  hw->recover_calls++;
  if (hw->fail_domain0_recover)
    {
      hw->fail_domain0_recover = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0u };
    }
  hw->tx_fifo_used = 0u;
  hw->hw_state.bus_state = OS_CAN_STATE_ERROR_ACTIVE;
  hw->hw_state.tec = 0u;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_can_get_hw_state(os_can_backend *b,
                                       os_can_hw_state *out)
{
  mock_can_hw *hw = OS_CONTAINER_OF(b, mock_can_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  if (hw->fail_domain0_hw_state)
    {
      hw->fail_domain0_hw_state = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0u };
    }
  *out = hw->hw_state;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_can_shutdown(os_can_backend *b)
{
  mock_can_hw *hw = OS_CONTAINER_OF(b, mock_can_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->shutdown_calls++;
  hw->is_open = false;
  hw->is_started = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static const os_can_backend_ops g_mock_can_ops_irq =
{
  .open            = mock_can_open,
  .start           = mock_can_start,
  .close           = mock_can_close,
  .tx_try_enqueue  = mock_can_tx_try_enqueue,
  .tx_is_idle      = mock_can_tx_is_idle,
  .tx_abort_all    = mock_can_tx_abort_all,
  .poll_rx         = NULL,
  .set_filters     = mock_can_set_filters,
  .set_mode        = mock_can_set_mode,
  .recover_bus_off = mock_can_recover_bus_off,
  .get_hw_state    = mock_can_get_hw_state,
  .shutdown        = mock_can_shutdown
};

static const os_can_backend_ops g_mock_can_ops_poll =
{
  .open            = mock_can_open,
  .start           = mock_can_start,
  .close           = mock_can_close,
  .tx_try_enqueue  = mock_can_tx_try_enqueue,
  .tx_is_idle      = mock_can_tx_is_idle,
  .tx_abort_all    = mock_can_tx_abort_all,
  .poll_rx         = mock_can_poll_rx,
  .set_filters     = mock_can_set_filters,
  .set_mode        = mock_can_set_mode,
  .recover_bus_off = mock_can_recover_bus_off,
  .get_hw_state    = mock_can_get_hw_state,
  .shutdown        = mock_can_shutdown
};

static void mock_can_complete_tx(mock_can_hw *hw, uint32_t n)
{
  os_can_dev *dev;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  if (n > hw->tx_fifo_used)
    {
      hw->tx_fifo_used = 0u;
    }
  else
    {
      hw->tx_fifo_used -= n;
    }
  dev = hw->dev;
  spin_unlock_irqrestore(&hw->lock, flags);

  if (dev != NULL)
    {
      os_can_backend_notify_tx_space(dev, n);
    }
}

/* =========================================================================
 * Mock platform & DTB setup (3 CAN devices: can0 FD+BRS, can1 Classic, can2 Poll)
 * ========================================================================= */

static os_can_dev             g_can_devs[MOCK_CAN_COUNT];
static mock_can_hw            g_can_hw[MOCK_CAN_COUNT];
static os_can_family_config_t g_can_fcfg[MOCK_CAN_COUNT];
static os_device_desc         g_devs[MOCK_CAN_COUNT];
static os_alias_entry         g_aliases[4];

static const char *const k_can_names[MOCK_CAN_COUNT] =
{
  "can0",
  "can1",
  "can2"
};

static int find_can_idx(const char *name)
{
  uint32_t i;

  for (i = 0u; i < MOCK_CAN_COUNT; i++)
    {
      if (strcmp(name, k_can_names[i]) == 0)
        {
          return (int)i;
        }
    }
  return -1;
}

static os_result mock_can_probe(const os_device_desc *d, const uint8_t *c)
{
  int idx = find_can_idx(d->name);
  (void)c;

  if (idx < 0)
    {
      return (os_result){ OS_NOT_FOUND, OS_DOMAIN_CAN, 0u, 0u };
    }

  ((os_device_desc *)(uintptr_t)d)->family_config = (uint8_t *)&g_can_fcfg[idx];
  g_can_hw[idx].dev = test_can_reg(d, &g_can_hw[idx].base);
  return g_can_hw[idx].dev != NULL ? OS_RESULT_OK :
         (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_CAN, 0u, 0u };
}

static const os_driver g_mock_can_drv =
{
  .name = "mock_can",
  .probe = mock_can_probe,
  .hw_config_size = 0u,
  .hw_config_align = 1u,
  .priv_size = 0u,
  .priv_align = 0u,
  .exclusive_mmio_base = NULL,
  .flags = 0u
};

static const os_driver_entry g_drv_entries[1] =
{
  { .compatible = "test,can", .driver = &g_mock_can_drv, .family = OS_FAMILY_CAN }
};

static const os_family_entry g_fam_entries[1] =
{
  {
    .name = "can",
    .family = OS_FAMILY_CAN,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .family_fields = NULL,
    .family_field_count = 0u,
    .flags = OS_FAMILY_FLAG_SESSION_PARKED,
    .dev_pool = (uint8_t *)g_can_devs,
    .dev_align = _Alignof(os_can_dev),
    .dev_stride = sizeof(os_can_dev),
    .dev_capacity = MOCK_CAN_COUNT,
    .reset = os_can_family_reset
  }
};

static int setup_mock_can_platform(void)
{
  static uint8_t blob[4096];
  static _Alignas(8) uint8_t arena[1024];
  static os_platform_boot_desc bd;
  uint8_t sblk[2048];
  size_t slen = 0u;
  uint32_t crc_sblk_off;
  uint32_t i;
  os_result boot_res;

  static const char strs[] =
    "board\0"                /* 0 */
    "count\0"                /* 6 */
    "can0_fd\0"              /* 12 */
    "can1_classic\0"         /* 20 */
    "can2_poll\0"            /* 33 */
    "phandle\0"              /* 43 */
    "compatible\0"           /* 51 */
    "family\0"               /* 62 */
    "init-level\0"           /* 69 */
    "format-version\0"       /* 80 */
    "crc32\0"                /* 95 */
    "firmware-fingerprint\0"; /* 101 */
  size_t str_len = sizeof(strs) - 1u;

  os_platform_reset();

  for (i = 0u; i < MOCK_CAN_COUNT; i++)
    {
      memset(&g_can_hw[i], 0, sizeof(g_can_hw[i]));
      spin_lock_init(&g_can_hw[i].lock);
      g_can_hw[i].tx_fifo_cap = 2u;
      g_can_hw[i].base.ops = (i == 2u) ? &g_mock_can_ops_poll
                                       : &g_mock_can_ops_irq;
      memset(&g_can_fcfg[i], 0, sizeof(g_can_fcfg[i]));
    }

  /* can0: CAN-FD + BRS, 500k / 5M, 64B payload, 4 Std / 2 Ext filters */
  g_can_fcfg[0].nominal_bps         = UINT32_C(500000);
  g_can_fcfg[0].data_bps            = UINT32_C(5000000);
  g_can_fcfg[0].std_filter_capacity = 4u;
  g_can_fcfg[0].ext_filter_capacity = 2u;
  g_can_fcfg[0].rx_ring_buf         = g_can_hw[0].rx_ring;
  g_can_fcfg[0].sw_rx_ring_frames   = MOCK_CAN_RING_DEPTH;
  g_can_fcfg[0].max_payload_bytes   = 64u;
  g_can_fcfg[0].initial_mode        = OS_CAN_MODE_NORMAL;
  g_can_fcfg[0].fd_enabled          = true;
  g_can_fcfg[0].brs_enabled         = true;

  /* can1: Classic CAN only, 500k, 8B payload */
  g_can_fcfg[1].nominal_bps         = UINT32_C(500000);
  g_can_fcfg[1].data_bps            = UINT32_C(500000);
  g_can_fcfg[1].std_filter_capacity = 2u;
  g_can_fcfg[1].ext_filter_capacity = 1u;
  g_can_fcfg[1].rx_ring_buf         = g_can_hw[1].rx_ring;
  g_can_fcfg[1].sw_rx_ring_frames   = MOCK_CAN_RING_DEPTH;
  g_can_fcfg[1].max_payload_bytes   = 8u;
  g_can_fcfg[1].initial_mode        = OS_CAN_MODE_NORMAL;
  g_can_fcfg[1].fd_enabled          = false;
  g_can_fcfg[1].brs_enabled         = false;

  /* can2: CAN-FD without BRS, Poll mode */
  g_can_fcfg[2].nominal_bps         = UINT32_C(500000);
  g_can_fcfg[2].data_bps            = UINT32_C(500000);
  g_can_fcfg[2].std_filter_capacity = 4u;
  g_can_fcfg[2].ext_filter_capacity = 2u;
  g_can_fcfg[2].rx_ring_buf         = g_can_hw[2].rx_ring;
  g_can_fcfg[2].sw_rx_ring_frames   = MOCK_CAN_RING_DEPTH;
  g_can_fcfg[2].max_payload_bytes   = 32u;
  g_can_fcfg[2].initial_mode        = OS_CAN_MODE_NORMAL;
  g_can_fcfg[2].fd_enabled          = true;
  g_can_fcfg[2].brs_enabled         = false;

#define W32(v) \
  do { \
    sblk[slen]     = (uint8_t)((v) >> 24); \
    sblk[slen + 1] = (uint8_t)((v) >> 16); \
    sblk[slen + 2] = (uint8_t)((v) >> 8); \
    sblk[slen + 3] = (uint8_t)(v); \
    slen += 4u; \
  } while (0)
#define NODE(nm) \
  do { \
    size_t l = strlen(nm) + 1u; \
    W32(1u); \
    memcpy(sblk + slen, nm, l); \
    slen = (slen + l + 3u) & ~3u; \
  } while (0)
#define ENDN() W32(2u)
#define PU32(off, val) \
  do { W32(3u); W32(4u); W32(off); W32(val); } while (0)
#define PSTR(off, s) \
  do { \
    size_t l = strlen(s) + 1u; \
    W32(3u); W32((uint32_t)l); W32(off); \
    memcpy(sblk + slen, s, l); \
    slen = (slen + l + 3u) & ~3u; \
  } while (0)
#define PZERO(off, n) \
  do { W32(3u); W32((uint32_t)(n)); W32(off); slen += (((size_t)(n)) + 3u) & ~3u; } while (0)

  memset(sblk, 0, sizeof(sblk));
  NODE("");
  PU32(80u, OS_DTB_FORMAT_VERSION);
  crc_sblk_off = (uint32_t)(slen + 12u);
  PU32(95u, 0u);
  PZERO(101u, OS_DTB_FINGERPRINT_BYTES);
  PSTR(0u, "mock-can");
  NODE("chosen"); ENDN();
  NODE("aliases");
    PSTR(12u, "can0");
    PSTR(20u, "can1");
    PSTR(33u, "can2");
  ENDN();
  NODE("providers"); PU32(6u, 0u); ENDN();
  NODE("devices"); PU32(6u, MOCK_CAN_COUNT);
  for (i = 0u; i < MOCK_CAN_COUNT; i++)
    {
      NODE(k_can_names[i]);
        PU32(43u, i + 1u);
        PSTR(51u, "test,can");
        PSTR(62u, "can");
        PU32(69u, OS_INIT_LEVEL_BUS);
        NODE("resources"); PU32(6u, 0u); ENDN();
      ENDN();
    }
  ENDN();
  ENDN();
  W32(9u);

#undef W32
#undef NODE
#undef ENDN
#undef PU32
#undef PSTR
#undef PZERO

  {
    uint32_t tot = 56u + (uint32_t)slen + (uint32_t)str_len;
    uint32_t crc_off = 56u + crc_sblk_off;
    uint32_t crc = UINT32_C(0xFFFFFFFF);

    TEST_CHECK(tot <= sizeof(blob));
    memset(blob, 0, tot);
#define WB32(p, v) \
  do { \
    (p)[0] = (uint8_t)((v) >> 24); \
    (p)[1] = (uint8_t)((v) >> 16); \
    (p)[2] = (uint8_t)((v) >> 8); \
    (p)[3] = (uint8_t)(v); \
  } while (0)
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
          {
            crc = (crc & 1u) ? ((crc >> 1) ^ UINT32_C(0xEDB88320)) : (crc >> 1);
          }
      }
    crc ^= UINT32_C(0xFFFFFFFF);
    WB32(blob + crc_off, crc);
#undef WB32

    g_aliases[0] = (os_alias_entry){ .alias = "can0_fd",      .family = OS_FAMILY_CAN, .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[1] = (os_alias_entry){ .alias = "can1_classic", .family = OS_FAMILY_CAN, .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[2] = (os_alias_entry){ .alias = "can2_poll",    .family = OS_FAMILY_CAN, .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[3] = (os_alias_entry){ .alias = "opt_can",      .family = OS_FAMILY_CAN, .optional = true,  .target = NULL, .compatible = NULL };

    memset(&bd, 0, sizeof(bd));
    bd.drivers            = g_drv_entries;
    bd.driver_count       = 1u;
    bd.families           = g_fam_entries;
    bd.family_count       = 1u;
    bd.devices            = g_devs;
    bd.device_capacity    = MOCK_CAN_COUNT;
    bd.config_arena       = arena;
    bd.config_arena_bytes = sizeof(arena);
    bd.aliases            = g_aliases;
    bd.alias_count        = 4u;
    bd.system_clock_hz    = UINT64_C(550000000);

    boot_res = os_platform_boot(blob, tot, &bd);
    TEST_CHECK(boot_res.code == OS_OK);
  }

  return 0;
}

static void fill_frame(os_can_frame *f,
                       uint32_t id,
                       uint32_t flags,
                       uint8_t len,
                       uint8_t seed)
{
  uint8_t i;

  memset(f, 0, sizeof(*f));
  f->timestamp_ns = UINT64_C(100000) + (uint64_t)seed;
  f->id = id;
  f->flags = flags;
  f->hw_timestamp = (uint16_t)(0x1000u + seed);
  f->len = len;
  f->filter_idx = OS_CAN_FILTER_IDX_NONE;
  for (i = 0u; i < len && i < OS_CAN_MAX_DATA_LEN; i++)
    {
      f->data[i] = (uint8_t)(seed + i);
    }
}

/* =========================================================================
 * Test 1: DLC <-> Length helpers (full range, invalid FD lengths, Classic clamp)
 * ========================================================================= */
static int test_dlc_helpers(void)
{
  static const uint8_t k_expected_fd[16] =
  {
    0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 12u, 16u, 20u, 24u, 32u, 48u, 64u
  };
  uint32_t d;
  uint32_t len;
  uint8_t out_dlc = 0u;

  for (d = 0u; d <= 15u; d++)
    {
      uint8_t cl = os_can_dlc_to_len((uint8_t)d, false);
      uint8_t fd = os_can_dlc_to_len((uint8_t)d, true);

      TEST_CHECK(cl == (d <= 8u ? (uint8_t)d : 8u));
      TEST_CHECK(fd == k_expected_fd[d]);
      TEST_CHECK(os_can_len_to_dlc(fd, true, &out_dlc));
      TEST_CHECK(out_dlc == (uint8_t)d);
    }

  TEST_CHECK(os_can_dlc_to_len(16u, false) == 8u);
  TEST_CHECK(os_can_dlc_to_len(255u, false) == 8u);
  TEST_CHECK(os_can_dlc_to_len(16u, true) == 64u);
  TEST_CHECK(os_can_dlc_to_len(255u, true) == 64u);

  TEST_CHECK(!os_can_len_to_dlc(8u, false, NULL));
  TEST_CHECK(!os_can_len_to_dlc(8u, true, NULL));

  for (len = 0u; len <= 70u; len++)
    {
      bool classic_ok = os_can_len_to_dlc((uint8_t)len, false, &out_dlc);
      bool expected_classic = (len <= 8u);
      bool fd_ok = os_can_len_to_dlc((uint8_t)len, true, &out_dlc);
      bool expected_fd = (len <= 8u) || len == 12u || len == 16u ||
                         len == 20u || len == 24u || len == 32u ||
                         len == 48u || len == 64u;

      TEST_CHECK(classic_ok == expected_classic);
      if (classic_ok)
        {
          TEST_CHECK(out_dlc == (uint8_t)len);
        }

      TEST_CHECK(fd_ok == expected_fd);
      if (fd_ok)
        {
          TEST_CHECK(os_can_dlc_to_len(out_dlc, true) == (uint8_t)len);
        }
    }

  return 0;
}

/* =========================================================================
 * Test 2: Lifecycle, open/start split, rollback, startup first frame, generation
 * ========================================================================= */
static int test_lifecycle_and_startup_window(void)
{
  static const os_can_alias k_can0 = { "can0_fd", false };
  static const os_can_alias k_opt  = { "opt_can", true };
  static const os_can_alias k_bad  = { "no_such_can", false };
  static os_can_frame rx_buf;
  os_can h1 = OS_CAN_INVALID;
  os_can h2 = OS_CAN_INVALID;
  os_can_info info;
  os_can_state st;

  TEST_CHECK(setup_mock_can_platform() == 0);

  /* Invalid arguments & missing aliases */
  TEST_CHECK(os_can_open(NULL, &h1).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_can_open(&k_can0, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_can_open_path(NULL, &h1).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_can_open_path("/dev/typed/can0", NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_can_open(&k_opt, &h1).code == OS_NOT_FOUND);
  TEST_CHECK(os_can_open(&k_bad, &h1).code == OS_INVALID_ARGUMENT);

  /* Backend open() failure rollback */
  g_can_hw[0].fail_next_open = true;
  TEST_CHECK(os_can_open(&k_can0, &h1).code == OS_IO_ERROR);
  TEST_CHECK(h1.v == 0u);

  /* Registration rejects NULL rx_ring_buf (CanFamily owns rx_ring_buf in v3) */
  {
    os_can_frame *saved_ring = g_can_fcfg[0].rx_ring_buf;
    g_can_fcfg[0].rx_ring_buf = NULL;
    TEST_CHECK(os_can_register_device(&g_devs[0], &g_can_hw[0].base).code ==
               OS_INVALID_ARGUMENT);
    g_can_fcfg[0].rx_ring_buf = saved_ring;
  }

  /* Backend start() failure triggers automatic ops->close rollback */
  g_can_hw[0].fail_next_start = true;
  TEST_CHECK(os_can_open(&k_can0, &h1).code == OS_IO_ERROR);
  TEST_CHECK(h1.v == 0u);
  TEST_CHECK(g_can_hw[0].close_calls == 1u);
  TEST_CHECK(!g_can_hw[0].is_open);

  /* First frame emitted INSIDE ops->start() must NOT be lost */
  fill_frame(&g_can_hw[0].start_frame, 0x123u, OS_CAN_FRAME_NONE, 4u, 0xA0u);
  g_can_hw[0].emit_frame_on_start = true;
  TEST_CHECK(os_can_open(&k_can0, &h1).code == OS_OK);
  TEST_CHECK(h1.v != 0u);

  /* Exclusive single-session enforcement */
  TEST_CHECK(os_can_open(&k_can0, &h2).code == OS_BUSY);
  TEST_CHECK(os_can_open_path("/dev/typed/can0", &h2).code == OS_BUSY);
  TEST_CHECK(os_can_open_path("/dev/typed/can0_fd", &h2).code == OS_BUSY);

  /* Read the frame that arrived during start() */
  memset(&rx_buf, 0, sizeof(rx_buf));
  TEST_CHECK(os_can_read(h1, &rx_buf, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(rx_buf.id == 0x123u);
  TEST_CHECK(rx_buf.len == 4u);
  TEST_CHECK(rx_buf.data[0] == 0xA0u && rx_buf.data[3] == 0xA3u);

  /* Static info snapshot */
  TEST_CHECK(os_can_get_info(h1, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_can_get_info(h1, &info).code == OS_OK);
  TEST_CHECK(info.nominal_bps == UINT32_C(500000));
  TEST_CHECK(info.data_bps == UINT32_C(5000000));
  TEST_CHECK(info.std_filter_capacity == 4u);
  TEST_CHECK(info.ext_filter_capacity == 2u);
  TEST_CHECK(info.max_payload_bytes == 64u);
  TEST_CHECK(info.fd_enabled);
  TEST_CHECK(info.brs_enabled);

  /* Close and reopen via open_path -> generation increments, old handle rejected */
  TEST_CHECK(os_can_close(h1, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_can_close(h1, OS_DEADLINE_MS(200)).code == OS_NOT_FOUND);
  TEST_CHECK(os_can_open_path("/dev/typed/can0", &h2).code == OS_OK);
  TEST_CHECK(h2.v != h1.v);

  /* Stale handle rejected across APIs */
  TEST_CHECK(os_can_get_info(h1, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_can_get_state(h1, &st).code == OS_NOT_FOUND);
  TEST_CHECK(os_can_read(h1, &rx_buf, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);
  TEST_CHECK(os_can_drain(h1, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);
  TEST_CHECK(os_can_abort(h1).code == OS_NOT_FOUND);

  TEST_CHECK(os_can_close(h2, OS_DEADLINE_MS(200)).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Test 3: TX validation, TxFIFO full blocking + notify_tx_space, drain
 * ========================================================================= */
typedef struct tx_worker_ctx
{
  os_can        handle;
  os_can_frame *frame;
  os_deadline   deadline;
  os_result     result;
} tx_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL tx_send_thread(void *arg)
{
  tx_worker_ctx *ctx = (tx_worker_ctx *)arg;
  ctx->result = os_can_send(ctx->handle, ctx->frame, ctx->deadline);
  return TEST_THREAD_RET_ZERO;
}

typedef struct drain_worker_ctx
{
  os_can      handle;
  os_deadline deadline;
  os_result   result;
} drain_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL tx_drain_thread(void *arg)
{
  drain_worker_ctx *ctx = (drain_worker_ctx *)arg;
  ctx->result = os_can_drain(ctx->handle, ctx->deadline);
  return TEST_THREAD_RET_ZERO;
}

static int test_tx_validation_and_blocking(void)
{
  static const os_can_alias k_fd      = { "can0_fd", false };
  static const os_can_alias k_classic = { "can1_classic", false };
  static const os_can_alias k_nobrs   = { "can2_poll", false };
  static os_can_frame f_ok;
  static os_can_frame f_bad;
  static os_can_frame f_blocked;
  os_can h_fd = OS_CAN_INVALID;
  os_can h_cl = OS_CAN_INVALID;
  os_can h_nb = OS_CAN_INVALID;
  os_can_state st;
  os_result res;
  tx_worker_ctx sctx;
  drain_worker_ctx dctx;
  test_thread_t t_send;
  test_thread_t t_drain;

  TEST_CHECK(setup_mock_can_platform() == 0);
  TEST_CHECK(os_can_open(&k_fd, &h_fd).code == OS_OK);
  TEST_CHECK(os_can_open(&k_classic, &h_cl).code == OS_OK);
  TEST_CHECK(os_can_open(&k_nobrs, &h_nb).code == OS_OK);

  /* Negative frame validations */
  TEST_CHECK(os_can_send(h_fd, NULL, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);

  fill_frame(&f_bad, 0x100u, (1u << 10), 4u, 1u);
  TEST_CHECK(os_can_send(h_fd, &f_bad, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);

  fill_frame(&f_bad, OS_CAN_STD_ID_MAX + 1u, OS_CAN_FRAME_NONE, 4u, 1u);
  TEST_CHECK(os_can_send(h_fd, &f_bad, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);

  fill_frame(&f_bad, OS_CAN_EXT_ID_MAX + 1u, OS_CAN_FRAME_EXT, 4u, 1u);
  TEST_CHECK(os_can_send(h_fd, &f_bad, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);

  /* ISO 11898-1 forbids FD + RTR */
  fill_frame(&f_bad, 0x100u, OS_CAN_FRAME_FD | OS_CAN_FRAME_RTR, 0u, 1u);
  TEST_CHECK(os_can_send(h_fd, &f_bad, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);

  /* BRS without FD */
  fill_frame(&f_bad, 0x100u, OS_CAN_FRAME_BRS, 8u, 1u);
  TEST_CHECK(os_can_send(h_fd, &f_bad, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);

  /* FD on Classic-only device -> OS_UNSUPPORTED + OS_CAN_ERR_FD_UNSUPPORTED */
  fill_frame(&f_bad, 0x100u, OS_CAN_FRAME_FD, 12u, 1u);
  res = os_can_send(h_cl, &f_bad, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_UNSUPPORTED);
  TEST_CHECK(res.detail == OS_CAN_ERR_FD_UNSUPPORTED);

  /* BRS on FD-without-BRS device -> OS_UNSUPPORTED + OS_CAN_ERR_FD_UNSUPPORTED */
  fill_frame(&f_bad, 0x100u, OS_CAN_FRAME_FD | OS_CAN_FRAME_BRS, 16u, 1u);
  res = os_can_send(h_nb, &f_bad, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_UNSUPPORTED);
  TEST_CHECK(res.detail == OS_CAN_ERR_FD_UNSUPPORTED);

  /* Invalid FD payload length (10 bytes is illegal in CAN-FD) */
  fill_frame(&f_bad, 0x100u, OS_CAN_FRAME_FD, 10u, 1u);
  res = os_can_send(h_fd, &f_bad, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
  TEST_CHECK(res.detail == OS_CAN_ERR_INVALID_DLC);

  /* Exceeds max_payload_bytes (can2 max is 32B) */
  fill_frame(&f_bad, 0x100u, OS_CAN_FRAME_FD, 48u, 1u);
  res = os_can_send(h_nb, &f_bad, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
  TEST_CHECK(res.detail == OS_CAN_ERR_INVALID_DLC);

  /* Valid Classic STD + EXT + RTR on can1 */
  fill_frame(&f_ok, OS_CAN_STD_ID_MAX, OS_CAN_FRAME_NONE, 8u, 0x10u);
  TEST_CHECK(os_can_send(h_cl, &f_ok, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  fill_frame(&f_ok, OS_CAN_EXT_ID_MAX, OS_CAN_FRAME_EXT | OS_CAN_FRAME_RTR, 4u, 0x20u);
  TEST_CHECK(os_can_send(h_cl, &f_ok, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  mock_can_complete_tx(&g_can_hw[1], 2u);
  TEST_CHECK(os_can_drain(h_cl, OS_DEADLINE_IMMEDIATE).code == OS_OK);

  /* Valid CAN-FD 64B BRS fills 2-slot TxFIFO on can0 */
  fill_frame(&f_ok, 0x321u, OS_CAN_FRAME_FD | OS_CAN_FRAME_BRS, 64u, 0x30u);
  TEST_CHECK(os_can_send(h_fd, &f_ok, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  fill_frame(&f_ok, 0x322u, OS_CAN_FRAME_FD | OS_CAN_FRAME_BRS, 64u, 0x40u);
  TEST_CHECK(os_can_send(h_fd, &f_ok, OS_DEADLINE_IMMEDIATE).code == OS_OK);

  /* 3rd immediate send times out because TxFIFO (cap=2) is full */
  fill_frame(&f_blocked, 0x323u, OS_CAN_FRAME_FD | OS_CAN_FRAME_BRS, 64u, 0x50u);
  TEST_CHECK(os_can_send(h_fd, &f_blocked, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);
  TEST_CHECK(os_can_drain(h_fd, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);

  /* Blocking send + blocking drain concurrently woken by notify_tx_space */
  sctx.handle = h_fd;
  sctx.frame = &f_blocked;
  sctx.deadline = OS_DEADLINE_MS(2000);
  sctx.result = (os_result){ OS_PENDING, OS_DOMAIN_CAN, 0u, 0u };

  dctx.handle = h_fd;
  dctx.deadline = OS_DEADLINE_MS(2000);
  dctx.result = (os_result){ OS_PENDING, OS_DOMAIN_CAN, 0u, 0u };

  TEST_CHECK(test_thread_start(&t_send, tx_send_thread, &sctx));
  TEST_CHECK(test_thread_start(&t_drain, tx_drain_thread, &dctx));
  test_sleep_ms(30u);

  /* Free 1 slot -> wakes blocked send (which enqueues 3rd frame) */
  mock_can_complete_tx(&g_can_hw[0], 1u);
  TEST_CHECK(test_thread_join(t_send));
  TEST_CHECK(sctx.result.code == OS_OK);

  /* Free remaining 2 slots -> wakes drain */
  mock_can_complete_tx(&g_can_hw[0], 2u);
  TEST_CHECK(test_thread_join(t_drain));
  TEST_CHECK(dctx.result.code == OS_OK);

  TEST_CHECK(os_can_get_state(h_fd, &st).code == OS_OK);
  TEST_CHECK(st.tx_frames == 3u);
  TEST_CHECK(g_can_hw[0].tx_log_count == 3u);
  TEST_CHECK(g_can_hw[0].tx_log[2].id == 0x323u);
  TEST_CHECK(g_can_hw[0].tx_log[2].len == 64u);

  TEST_CHECK(os_can_close(h_nb, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_can_close(h_cl, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_can_close(h_fd, OS_DEADLINE_MS(200)).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Test 4: RX ring wrap-around, overflow drop stats, batch read, poll_rx
 * ========================================================================= */
typedef struct rx_worker_ctx
{
  os_can        handle;
  os_can_frame *out_frame;
  os_deadline   deadline;
  os_result     result;
} rx_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL rx_read_thread(void *arg)
{
  rx_worker_ctx *ctx = (rx_worker_ctx *)arg;
  ctx->result = os_can_read(ctx->handle, ctx->out_frame, ctx->deadline);
  return TEST_THREAD_RET_ZERO;
}

static int test_rx_ring_batch_and_poll(void)
{
  static const os_can_alias k_fd   = { "can0_fd", false };
  static const os_can_alias k_poll = { "can2_poll", false };
  static os_can_frame tx_f;
  static os_can_frame batch[MOCK_CAN_RING_DEPTH];
  static os_can_frame single_rx;
  os_can h_fd = OS_CAN_INVALID;
  os_can h_poll = OS_CAN_INVALID;
  os_can_state st;
  uint32_t got = 0u;
  uint32_t i;
  rx_worker_ctx rctx;
  test_thread_t t_rx;

  TEST_CHECK(setup_mock_can_platform() == 0);
  TEST_CHECK(os_can_open(&k_fd, &h_fd).code == OS_OK);
  TEST_CHECK(os_can_open(&k_poll, &h_poll).code == OS_OK);

  /* Invalid arguments & empty immediate read */
  TEST_CHECK(os_can_read(h_fd, NULL, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_can_read_batch(h_fd, NULL, 4u, OS_DEADLINE_IMMEDIATE, &got).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_can_read_batch(h_fd, batch, 0u, OS_DEADLINE_IMMEDIATE, &got).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_can_read_batch(h_fd, batch, 4u, OS_DEADLINE_IMMEDIATE, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_can_read(h_fd, &single_rx, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);

  /* Single-reader exclusion: second concurrent reader gets OS_BUSY */
  rctx.handle = h_fd;
  rctx.out_frame = &single_rx;
  rctx.deadline = OS_DEADLINE_MS(2000);
  rctx.result = (os_result){ OS_PENDING, OS_DOMAIN_CAN, 0u, 0u };
  TEST_CHECK(test_thread_start(&t_rx, rx_read_thread, &rctx));
  test_sleep_ms(30u);

  TEST_CHECK(os_can_read(h_fd, &batch[0], OS_DEADLINE_IMMEDIATE).code == OS_BUSY);

  fill_frame(&tx_f, 0x050u, OS_CAN_FRAME_NONE, 2u, 0x11u);
  os_can_backend_notify_rx(g_can_hw[0].dev, &tx_f);
  TEST_CHECK(test_thread_join(t_rx));
  TEST_CHECK(rctx.result.code == OS_OK);
  TEST_CHECK(single_rx.id == 0x050u);

  /* Fill software RX ring (depth=8) plus 3 overflow frames */
  for (i = 0u; i < MOCK_CAN_RING_DEPTH + 3u; i++)
    {
      fill_frame(&tx_f, 0x100u + i, OS_CAN_FRAME_FD, 16u, (uint8_t)i);
      os_can_backend_notify_rx(g_can_hw[0].dev, &tx_f);
    }

  TEST_CHECK(os_can_get_state(h_fd, &st).code == OS_OK);
  TEST_CHECK(st.rx_frames == 1u + MOCK_CAN_RING_DEPTH);
  TEST_CHECK(st.rx_sw_drop_count == 3u);

  /* Read first 5 frames via batch (leaves 3 frames at tail end of ring) */
  TEST_CHECK(os_can_read_batch(h_fd, batch, 5u, OS_DEADLINE_IMMEDIATE, &got).code == OS_OK);
  TEST_CHECK(got == 5u);
  for (i = 0u; i < 5u; i++)
    {
      TEST_CHECK(batch[i].id == 0x100u + i);
      TEST_CHECK(batch[i].data[0] == (uint8_t)i);
    }

  /* Push 5 more frames -> forces wrap-around across ring boundary */
  for (i = 0u; i < 5u; i++)
    {
      fill_frame(&tx_f, 0x200u + i, OS_CAN_FRAME_FD, 12u, (uint8_t)(0x80u + i));
      os_can_backend_notify_rx(g_can_hw[0].dev, &tx_f);
    }

  /* Read all 8 frames across wrap boundary in one batch */
  TEST_CHECK(os_can_read_batch(h_fd, batch, MOCK_CAN_RING_DEPTH,
                               OS_DEADLINE_IMMEDIATE, &got).code == OS_OK);
  TEST_CHECK(got == MOCK_CAN_RING_DEPTH);
  TEST_CHECK(batch[0].id == 0x105u);
  TEST_CHECK(batch[1].id == 0x106u);
  TEST_CHECK(batch[2].id == 0x107u);
  for (i = 0u; i < 5u; i++)
    {
      TEST_CHECK(batch[3u + i].id == 0x200u + i);
      TEST_CHECK(batch[3u + i].data[0] == (uint8_t)(0x80u + i));
    }

  /* Poll backend path: delayed arrival after 2 poll slices */
  fill_frame(&g_can_hw[2].poll_frame, 0x444u, OS_CAN_FRAME_FD, 32u, 0xC0u);
  g_can_hw[2].poll_delay_calls = 2u;
  g_can_hw[2].poll_has_frame = true;

  memset(&single_rx, 0, sizeof(single_rx));
  TEST_CHECK(os_can_read(h_poll, &single_rx, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(single_rx.id == 0x444u);
  TEST_CHECK(single_rx.len == 32u);
  TEST_CHECK(g_can_hw[2].poll_calls >= 3u);

  TEST_CHECK(os_can_close(h_poll, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_can_close(h_fd, OS_DEADLINE_MS(200)).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Test 5: Filters validation & mode transitions (including Listen-Only)
 * ========================================================================= */
static int test_filters_and_mode(void)
{
  static const os_can_alias k_fd = { "can0_fd", false };
  static os_can_frame f_tx;
  os_can h = OS_CAN_INVALID;
  os_can_global_filter gf;
  os_can_filter flt[5];
  os_result res;

  TEST_CHECK(setup_mock_can_platform() == 0);
  TEST_CHECK(os_can_open(&k_fd, &h).code == OS_OK);

  gf.non_matching_std  = OS_CAN_NON_MATCH_REJECT;
  gf.non_matching_ext  = OS_CAN_NON_MATCH_ACCEPT;
  gf.reject_remote_std = true;
  gf.reject_remote_ext = false;

  /* Invalid arguments */
  TEST_CHECK(os_can_set_filters(h, NULL, 0u, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_can_set_filters(h, NULL, 1u, &gf).code == OS_INVALID_ARGUMENT);

  /* STD ID out of bounds */
  flt[0] = (os_can_filter){ OS_CAN_ID_STD, OS_CAN_FILTER_MASK, OS_CAN_FILTER_ACCEPT,
                            OS_CAN_STD_ID_MAX + 1u, 0x7FFu };
  TEST_CHECK(os_can_set_filters(h, flt, 1u, &gf).code == OS_INVALID_ARGUMENT);

  /* EXT ID out of bounds */
  flt[0] = (os_can_filter){ OS_CAN_ID_EXT, OS_CAN_FILTER_MASK, OS_CAN_FILTER_ACCEPT,
                            OS_CAN_EXT_ID_MAX + 1u, 0x1FFFFFFFu };
  TEST_CHECK(os_can_set_filters(h, flt, 1u, &gf).code == OS_INVALID_ARGUMENT);

  /* Inverted RANGE (id1 > id2) */
  flt[0] = (os_can_filter){ OS_CAN_ID_STD, OS_CAN_FILTER_RANGE, OS_CAN_FILTER_ACCEPT,
                            0x200u, 0x100u };
  TEST_CHECK(os_can_set_filters(h, flt, 1u, &gf).code == OS_INVALID_ARGUMENT);

  /* STD filter capacity exceeded (can0 cap = 4) */
  for (uint32_t i = 0u; i < 5u; i++)
    {
      flt[i] = (os_can_filter){ OS_CAN_ID_STD, OS_CAN_FILTER_DUAL, OS_CAN_FILTER_ACCEPT,
                                0x100u + i, 0x200u + i };
    }
  res = os_can_set_filters(h, flt, 5u, &gf);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
  TEST_CHECK(res.detail == OS_CAN_ERR_FILTER_CAPACITY);

  /* EXT filter capacity exceeded (can0 cap = 2) */
  for (uint32_t i = 0u; i < 3u; i++)
    {
      flt[i] = (os_can_filter){ OS_CAN_ID_EXT, OS_CAN_FILTER_MASK, OS_CAN_FILTER_ACCEPT,
                                0x1000u + i, 0x1FFFFFFFu };
    }
  res = os_can_set_filters(h, flt, 3u, &gf);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
  TEST_CHECK(res.detail == OS_CAN_ERR_FILTER_CAPACITY);

  /* Valid mixed STD + EXT filters */
  flt[0] = (os_can_filter){ OS_CAN_ID_STD, OS_CAN_FILTER_RANGE, OS_CAN_FILTER_ACCEPT,
                            0x100u, 0x1FFu };
  flt[1] = (os_can_filter){ OS_CAN_ID_EXT, OS_CAN_FILTER_MASK, OS_CAN_FILTER_REJECT,
                            0x18DAF110u, 0x1FFFFFFFu };
  TEST_CHECK(os_can_set_filters(h, flt, 2u, &gf).code == OS_OK);
  TEST_CHECK(g_can_hw[0].set_filters_calls == 1u);
  TEST_CHECK(g_can_hw[0].last_filter_count == 2u);

  /* Zero filters with global policy */
  TEST_CHECK(os_can_set_filters(h, NULL, 0u, &gf).code == OS_OK);
  TEST_CHECK(g_can_hw[0].last_filter_count == 0u);

  /* Mode validation and Listen-Only send block */
  TEST_CHECK(os_can_set_mode(h, (os_can_mode)99u).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_can_set_mode(h, OS_CAN_MODE_LISTEN_ONLY).code == OS_OK);

  fill_frame(&f_tx, 0x123u, OS_CAN_FRAME_NONE, 4u, 1u);
  res = os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_PERMISSION_DENIED);
  TEST_CHECK(res.detail == OS_CAN_ERR_LISTEN_ONLY);

  TEST_CHECK(os_can_set_mode(h, OS_CAN_MODE_INTERNAL_LOOPBACK).code == OS_OK);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);

  TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Test 6: Bus-Off event blocks & wakes send/drain + explicit recover_bus_off
 * ========================================================================= */
static int test_bus_off_and_recovery(void)
{
  static const os_can_alias k_fd = { "can0_fd", false };
  static os_can_frame f_tx;
  static os_can_frame f_blk;
  os_can h = OS_CAN_INVALID;
  os_can_state st;
  os_result res;
  tx_worker_ctx sctx;
  drain_worker_ctx dctx;
  test_thread_t t_send;
  test_thread_t t_drain;

  TEST_CHECK(setup_mock_can_platform() == 0);
  TEST_CHECK(os_can_open(&k_fd, &h).code == OS_OK);

  /* Fill TxFIFO (cap=2) */
  fill_frame(&f_tx, 0x101u, OS_CAN_FRAME_NONE, 8u, 1u);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);

  /* Spawn blocked send + blocked drain */
  fill_frame(&f_blk, 0x102u, OS_CAN_FRAME_NONE, 8u, 2u);
  sctx.handle = h;
  sctx.frame = &f_blk;
  sctx.deadline = OS_DEADLINE_MS(2000);
  dctx.handle = h;
  dctx.deadline = OS_DEADLINE_MS(2000);

  TEST_CHECK(test_thread_start(&t_send, tx_send_thread, &sctx));
  TEST_CHECK(test_thread_start(&t_drain, tx_drain_thread, &dctx));
  test_sleep_ms(30u);

  /* Inject warning, passive, HW overrun, and BUS_OFF */
  g_can_hw[0].hw_state.bus_state = OS_CAN_STATE_BUS_OFF;
  g_can_hw[0].hw_state.tec = 248u;
  g_can_hw[0].hw_state.rec = 12u;
  g_can_hw[0].hw_state.last_error_code = OS_CAN_LEC_ACK;
  g_can_hw[0].hw_state.tdc_value = 9u;

  os_can_backend_notify_event(g_can_hw[0].dev,
                              OS_CAN_EV_ERROR_WARNING |
                              OS_CAN_EV_ERROR_PASSIVE |
                              OS_CAN_EV_RX_OVERRUN |
                              OS_CAN_EV_BUS_OFF);

  TEST_CHECK(test_thread_join(t_send));
  TEST_CHECK(test_thread_join(t_drain));
  TEST_CHECK(sctx.result.code == OS_IO_ERROR);
  TEST_CHECK(sctx.result.detail == OS_CAN_ERR_BUS_OFF);
  TEST_CHECK(dctx.result.code == OS_IO_ERROR);
  TEST_CHECK(dctx.result.detail == OS_CAN_ERR_BUS_OFF);

  /* New send & drain immediately rejected while Bus-Off */
  res = os_can_send(h, &f_blk, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_IO_ERROR && res.detail == OS_CAN_ERR_BUS_OFF);
  res = os_can_drain(h, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_IO_ERROR && res.detail == OS_CAN_ERR_BUS_OFF);

  TEST_CHECK(os_can_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.bus_state == OS_CAN_STATE_BUS_OFF);
  TEST_CHECK(st.tec == 248u && st.rec == 12u);
  TEST_CHECK(st.last_error_code == OS_CAN_LEC_ACK);
  TEST_CHECK(st.tdc_value == 9u);
  TEST_CHECK(st.error_warning_count == 1u);
  TEST_CHECK(st.error_passive_count == 1u);
  TEST_CHECK(st.rx_hw_overrun_count == 1u);
  TEST_CHECK(st.bus_off_count == 1u);

  /* Explicit recovery restores transmission */
  TEST_CHECK(os_can_recover_bus_off(h, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_can_hw[0].recover_calls == 1u);
  TEST_CHECK(os_can_send(h, &f_blk, OS_DEADLINE_IMMEDIATE).code == OS_OK);

  TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Test 7: Listener drain, abort waking read/send/drain, close timeout rollback
 * ========================================================================= */
typedef struct test_listener_ctx
{
  os_can_listener base;
  spinlock_t      lock;
  sem_t           entered_sem;
  sem_t           release_sem;
  bool            block_once;
  uint32_t        calls;
  uint32_t        last_events;
  uint32_t        accum_events;
} test_listener_ctx;

static void on_test_can_event(os_can_listener *self, uint32_t events)
{
  test_listener_ctx *ctx = OS_CONTAINER_OF(self, test_listener_ctx, base);
  bool should_block;
  irqstate_t flags = spin_lock_irqsave(&ctx->lock);

  ctx->calls++;
  ctx->last_events = events;
  ctx->accum_events |= events;
  should_block = ctx->block_once;
  if (should_block)
    {
      ctx->block_once = false;
    }
  spin_unlock_irqrestore(&ctx->lock, flags);

  if (should_block)
    {
      (void)nxsem_post(&ctx->entered_sem);
      (void)os_typed_sem_wait_deadline(&ctx->release_sem,
                                       OS_DEADLINE_INFINITE,
                                       OS_DOMAIN_CAN);
    }
}

typedef struct event_fire_ctx
{
  os_can_dev *dev;
  uint32_t    events;
} event_fire_ctx;

static test_thread_ret_t TEST_THREAD_CALL fire_event_thread(void *arg)
{
  event_fire_ctx *ctx = (event_fire_ctx *)arg;
  os_can_backend_notify_event(ctx->dev, ctx->events);
  return TEST_THREAD_RET_ZERO;
}

typedef struct unregister_listener_ctx
{
  os_can    handle;
  os_result result;
  volatile bool done;
} unregister_listener_ctx;

static test_thread_ret_t TEST_THREAD_CALL unregister_listener_thread(void *arg)
{
  unregister_listener_ctx *ctx = (unregister_listener_ctx *)arg;
  ctx->result = os_can_set_listener(ctx->handle, NULL, 0u);
  ctx->done = true;
  return TEST_THREAD_RET_ZERO;
}

static int test_listener_abort_and_close_rollback(void)
{
  static const os_can_alias k_fd = { "can0_fd", false };
  static os_can_frame f_tx;
  static os_can_frame f_blk;
  static os_can_frame f_rx;
  os_can h = OS_CAN_INVALID;
  os_can_state st;
  test_listener_ctx lctx;
  event_fire_ctx ectx;
  unregister_listener_ctx uctx;
  rx_worker_ctx rctx;
  tx_worker_ctx sctx;
  drain_worker_ctx dctx;
  test_thread_t t_ev;
  test_thread_t t_unreg;
  test_thread_t t_rx;
  test_thread_t t_tx;
  test_thread_t t_dr;

  TEST_CHECK(setup_mock_can_platform() == 0);
  TEST_CHECK(os_can_open(&k_fd, &h).code == OS_OK);

  memset(&lctx, 0, sizeof(lctx));
  lctx.base.on_event = on_test_can_event;
  spin_lock_init(&lctx.lock);
  TEST_CHECK(nxsem_init(&lctx.entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&lctx.release_sem, 0, 0) == 0);

  /* Invalid listener mask / NULL callback rejected */
  TEST_CHECK(os_can_set_listener(h, &lctx.base, (1u << 12)).code == OS_INVALID_ARGUMENT);
  {
    os_can_listener bad_l = { NULL };
    TEST_CHECK(os_can_set_listener(h, &bad_l, OS_CAN_EV_RX_READY).code == OS_INVALID_ARGUMENT);
  }

  /* Register listener for RX_READY + ERROR_WARNING */
  TEST_CHECK(os_can_set_listener(h, &lctx.base,
                                 OS_CAN_EV_RX_READY | OS_CAN_EV_ERROR_WARNING).code == OS_OK);

  /* Masked-out event does NOT fire listener */
  os_can_backend_notify_event(g_can_hw[0].dev, OS_CAN_EV_ERROR_PASSIVE);
  TEST_CHECK(lctx.calls == 0u);

  /* Part A: close() timeout rollback restores listener & active state */
  lctx.block_once = true;
  ectx.dev = g_can_hw[0].dev;
  ectx.events = OS_CAN_EV_ERROR_WARNING;
  TEST_CHECK(test_thread_start(&t_ev, fire_event_thread, &ectx));
  TEST_CHECK(os_typed_sem_wait_deadline(&lctx.entered_sem,
                                        OS_DEADLINE_MS(2000),
                                        OS_DOMAIN_CAN).code == OS_OK);

  /* close() must time out while callback is active, and roll back cleanly */
  TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(30)).code == OS_TIMEOUT);

  /* Unblock in-flight callback */
  (void)nxsem_post(&lctx.release_sem);
  TEST_CHECK(test_thread_join(t_ev));
  TEST_CHECK(lctx.calls == 1u);

  /* Verify listener was restored by rollback and session is still usable */
  os_can_backend_notify_event(g_can_hw[0].dev, OS_CAN_EV_ERROR_WARNING);
  TEST_CHECK(lctx.calls == 2u);

  /* Part B: set_listener(NULL) waits for active callback drain */
  lctx.block_once = true;
  TEST_CHECK(test_thread_start(&t_ev, fire_event_thread, &ectx));
  TEST_CHECK(os_typed_sem_wait_deadline(&lctx.entered_sem,
                                        OS_DEADLINE_MS(2000),
                                        OS_DOMAIN_CAN).code == OS_OK);

  uctx.handle = h;
  uctx.done = false;
  TEST_CHECK(test_thread_start(&t_unreg, unregister_listener_thread, &uctx));
  test_sleep_ms(30u);
  TEST_CHECK(!uctx.done);

  (void)nxsem_post(&lctx.release_sem);
  TEST_CHECK(test_thread_join(t_ev));
  TEST_CHECK(test_thread_join(t_unreg));
  TEST_CHECK(uctx.done);
  TEST_CHECK(uctx.result.code == OS_OK);

  /* Further events no longer call unregistered listener */
  os_can_backend_notify_event(g_can_hw[0].dev, OS_CAN_EV_ERROR_WARNING);
  TEST_CHECK(lctx.calls == 3u);

  /* Part C: os_can_abort() wakes concurrent read + send + drain & counts tx_abort_count */
  fill_frame(&f_tx, 0x555u, OS_CAN_FRAME_NONE, 8u, 1u);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);

  fill_frame(&f_blk, 0x556u, OS_CAN_FRAME_NONE, 8u, 2u);
  rctx.handle = h;
  rctx.out_frame = &f_rx;
  rctx.deadline = OS_DEADLINE_MS(2000);
  sctx.handle = h;
  sctx.frame = &f_blk;
  sctx.deadline = OS_DEADLINE_MS(2000);
  dctx.handle = h;
  dctx.deadline = OS_DEADLINE_MS(2000);

  TEST_CHECK(test_thread_start(&t_rx, rx_read_thread, &rctx));
  TEST_CHECK(test_thread_start(&t_tx, tx_send_thread, &sctx));
  TEST_CHECK(test_thread_start(&t_dr, tx_drain_thread, &dctx));
  test_sleep_ms(30u);

  TEST_CHECK(os_can_abort(h).code == OS_OK);

  TEST_CHECK(test_thread_join(t_rx));
  TEST_CHECK(test_thread_join(t_tx));
  TEST_CHECK(test_thread_join(t_dr));
  TEST_CHECK(rctx.result.code == OS_CANCELLED);
  TEST_CHECK(sctx.result.code == OS_CANCELLED);
  TEST_CHECK(dctx.result.code == OS_CANCELLED);

  TEST_CHECK(os_can_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.tx_abort_count == 2u);
  TEST_CHECK(g_can_hw[0].tx_abort_calls == 1u);

  TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  (void)nxsem_destroy(&lctx.entered_sem);
  (void)nxsem_destroy(&lctx.release_sem);
  return 0;
}

/* =========================================================================
 * Test 8: Poll-mode send/drain progress driving poll_rx (TX frames + Bus-Off)
 * ========================================================================= */
static int test_poll_tx_drain_and_bus_off(void)
{
  static const os_can_alias k_poll = { "can2_poll", false };
  static os_can_frame f_tx;
  os_can h = OS_CAN_INVALID;
  os_can_state st;
  os_result res;

  TEST_CHECK(setup_mock_can_platform() == 0);
  TEST_CHECK(os_can_open(&k_poll, &h).code == OS_OK);

  /* Fill 2-slot TxFIFO on Poll device */
  fill_frame(&f_tx, 0x601u, OS_CAN_FRAME_FD, 16u, 0x10u);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  fill_frame(&f_tx, 0x602u, OS_CAN_FRAME_FD, 16u, 0x20u);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);

  /* 3rd send blocks on full TxFIFO; poll_rx frees 1 slot after 2 polls */
  g_can_hw[2].poll_calls = 0u;
  g_can_hw[2].poll_tx_complete_delay = 2u;
  g_can_hw[2].poll_tx_complete_budget = 1u;
  fill_frame(&f_tx, 0x603u, OS_CAN_FRAME_FD, 16u, 0x30u);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_can_hw[2].poll_calls >= 3u);

  TEST_CHECK(os_can_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.tx_frames == 1u);

  /* drain() drives poll_rx to finish the remaining 2 queued frames */
  g_can_hw[2].poll_calls = 0u;
  g_can_hw[2].poll_tx_complete_delay = 1u;
  g_can_hw[2].poll_tx_complete_budget = 2u;
  TEST_CHECK(os_can_drain(h, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_can_hw[2].poll_calls >= 3u);

  TEST_CHECK(os_can_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.tx_frames == 3u);

  /* Poll-driven Bus-Off detected inside drain() */
  fill_frame(&f_tx, 0x604u, OS_CAN_FRAME_NONE, 8u, 0x40u);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  g_can_hw[2].poll_inject_bus_off = true;
  g_can_hw[2].poll_bus_off_delay = 1u;

  res = os_can_drain(h, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_IO_ERROR);
  TEST_CHECK(res.detail == OS_CAN_ERR_BUS_OFF);

  TEST_CHECK(os_can_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.bus_off_count == 1u);

  /* Recover Bus-Off, refill TxFIFO, and verify poll-driven Bus-Off inside send() */
  TEST_CHECK(os_can_recover_bus_off(h, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);

  g_can_hw[2].poll_inject_bus_off = true;
  g_can_hw[2].poll_bus_off_delay = 1u;
  res = os_can_send(h, &f_tx, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_IO_ERROR);
  TEST_CHECK(res.detail == OS_CAN_ERR_BUS_OFF);

  TEST_CHECK(os_can_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.bus_off_count == 2u);

  TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Test 9: os_can_open_device, os_can_result_detail & OS_CAN_EV_ALL
 * ========================================================================= */
static void can_ev_all_cb(os_can_listener *self, uint32_t events)
{
  (void)self;
  (void)events;
}

static int test_open_device_detail_and_ev_all(void)
{
  const os_device_desc *can0_dev;
  os_device_desc wrong_dev;
  os_can h = OS_CAN_INVALID;
  os_can h2 = OS_CAN_INVALID;
  os_can_listener cb = { can_ev_all_cb };
  os_can_info info;
  os_result can_err_res;
  os_result other_res;

  TEST_CHECK(setup_mock_can_platform() == 0);
  can0_dev = &g_devs[0];
  TEST_CHECK(can0_dev != NULL);

  /* os_can_result_detail: extracts detail only for OS_DOMAIN_CAN */
  can_err_res = (os_result){ OS_IO_ERROR, OS_DOMAIN_CAN, 0u,
                             (uint32_t)OS_CAN_ERR_BUS_OFF };
  other_res   = (os_result){ OS_IO_ERROR, OS_DOMAIN_SPI, 0u,
                             (uint32_t)OS_CAN_ERR_BUS_OFF };
  TEST_CHECK(os_can_result_detail(can_err_res) == OS_CAN_ERR_BUS_OFF);
  TEST_CHECK(os_can_result_detail(other_res) == OS_CAN_ERR_NONE);
  TEST_CHECK(os_can_result_detail(OS_RESULT_OK) == OS_CAN_ERR_NONE);

  /* os_can_open_device error paths */
  TEST_CHECK(os_can_open_device(NULL, &h).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(h.v == 0u);
  TEST_CHECK(os_can_open_device(can0_dev, NULL).code == OS_INVALID_ARGUMENT);
  memset(&wrong_dev, 0, sizeof(wrong_dev));
  wrong_dev.family = OS_FAMILY_UART;
  wrong_dev.state = OS_DEVICE_STATE_READY;
  TEST_CHECK(os_can_open_device(&wrong_dev, &h).code == OS_TYPE_MISMATCH);
  TEST_CHECK(h.v == 0u);

  /* Valid direct device open, duplicate busy rejection, OS_CAN_EV_ALL mask */
  TEST_CHECK(os_can_open_device(can0_dev, &h).code == OS_OK);
  TEST_CHECK(h.v != 0u);
  TEST_CHECK(os_can_open_device(can0_dev, &h2).code == OS_BUSY);
  TEST_CHECK(h2.v == 0u);
  TEST_CHECK(os_can_get_info(h, &info).code == OS_OK);
  TEST_CHECK(info.nominal_bps == UINT32_C(500000));
  TEST_CHECK(info.fd_enabled && info.brs_enabled);

  TEST_CHECK(os_can_set_listener(h, &cb, OS_CAN_EV_ALL).code == OS_OK);
  TEST_CHECK(os_can_set_listener(h, &cb, (uint32_t)OS_CAN_EV_ALL | (1u << 16))
               .code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_can_set_listener(h, NULL, 0u).code == OS_OK);
  TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Wave 3C Regressions: [T-W3-CAN-1] .. [T-W3-CAN-4]
 * ========================================================================= */

static bool can_wait_flag_true(const atomic_bool *flag, uint32_t timeout_ms)
{
  uint32_t i;

  for (i = 0u; i < timeout_ms; i++)
    {
      if (atomic_load(flag))
        {
          return true;
        }
      test_sleep_ms(1u);
    }
  return atomic_load(flag);
}

typedef enum can_fault_op_kind
{
  CAN_FOP_SEND     = 0,
  CAN_FOP_DRAIN    = 1,
  CAN_FOP_READ     = 2,
  CAN_FOP_SET_MODE = 3,
  CAN_FOP_RECOVER  = 4
} can_fault_op_kind;

typedef struct can_fault_worker_ctx
{
  os_can            handle;
  can_fault_op_kind kind;
  os_can_mode       mode;
  os_deadline       deadline;
  int               sem_init_err;
  int               sem_wait_err;
  uint32_t          worker_init_hits;
  uint32_t          worker_wait_hits;
  atomic_bool       started;
  os_result         res;
} can_fault_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL can_fault_op_worker(void *arg)
{
  can_fault_worker_ctx *ctx = (can_fault_worker_ctx *)arg;
  os_can_frame f;

  fill_frame(&f, 0x222u, OS_CAN_FRAME_NONE, 4u, 0x5Au);
  host_fault_inject_reset();
  if (ctx->sem_init_err != 0)
    {
      host_fault_inject_sem_init_err(ctx->sem_init_err, 1u);
    }
  if (ctx->sem_wait_err != 0)
    {
      host_fault_inject_sem_wait_err(ctx->sem_wait_err, 1u);
    }

  atomic_store(&ctx->started, true);
  switch (ctx->kind)
    {
      case CAN_FOP_SEND:
        ctx->res = os_can_send(ctx->handle, &f, ctx->deadline);
        break;
      case CAN_FOP_DRAIN:
        ctx->res = os_can_drain(ctx->handle, ctx->deadline);
        break;
      case CAN_FOP_READ:
        ctx->res = os_can_read(ctx->handle, &f, ctx->deadline);
        break;
      case CAN_FOP_SET_MODE:
        ctx->res = os_can_set_mode(ctx->handle, ctx->mode);
        break;
      case CAN_FOP_RECOVER:
        ctx->res = os_can_recover_bus_off(ctx->handle, ctx->deadline);
        break;
    }

  ctx->worker_init_hits = host_fault_inject_sem_init_hits();
  ctx->worker_wait_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

/* [T-W3-CAN-1]: All CAN wait queues contend cleanly; out-of-lock sem_init_err
 * (-ENOMEM) and sem_wait_err (-ECANCELED) injected inside real blocking worker
 * threads return clean errors with worker_hits > 0 and zero lock leaks.
 */
static int test_w3_can1_wait_queues_fault_inject(void)
{
  static const os_can_alias k_fd = { "can0_fd", false };
  static os_can_frame f_tx;
  static os_can_frame f_rx;
  os_can h = OS_CAN_INVALID;
  os_can_state st;
  can_fault_worker_ctx w;
  can_fault_worker_ctx holder;
  test_thread_t th;
  test_thread_t th_hold;

  TEST_CHECK(setup_mock_can_platform() == 0);
  TEST_CHECK(os_can_open(&k_fd, &h).code == OS_OK);

  /* Fill 2-slot TxFIFO so send & drain must wait */
  fill_frame(&f_tx, 0x701u, OS_CAN_FRAME_NONE, 8u, 1u);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);

  /* (1) tx_waiters: -ENOMEM & -ECANCELED */
  memset(&w, 0, sizeof(w));
  w.handle = h;
  w.kind = CAN_FOP_SEND;
  w.deadline = OS_DEADLINE_MS(500);
  w.sem_init_err = -ENOMEM;
  TEST_CHECK(test_thread_start(&th, can_fault_op_worker, &w));
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(w.worker_init_hits > 0u && w.res.code == OS_NO_MEMORY);

  memset(&w, 0, sizeof(w));
  w.handle = h;
  w.kind = CAN_FOP_SEND;
  w.deadline = OS_DEADLINE_MS(500);
  w.sem_wait_err = -ECANCELED;
  TEST_CHECK(test_thread_start(&th, can_fault_op_worker, &w));
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(w.worker_wait_hits > 0u && w.res.code == OS_IO_ERROR);
  TEST_CHECK(os_can_get_state(h, &st).code == OS_OK);

  /* (2) drain_waiters: -ENOMEM & -ECANCELED */
  memset(&w, 0, sizeof(w));
  w.handle = h;
  w.kind = CAN_FOP_DRAIN;
  w.deadline = OS_DEADLINE_MS(500);
  w.sem_init_err = -ENOMEM;
  TEST_CHECK(test_thread_start(&th, can_fault_op_worker, &w));
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(w.worker_init_hits > 0u && w.res.code == OS_NO_MEMORY);

  memset(&w, 0, sizeof(w));
  w.handle = h;
  w.kind = CAN_FOP_DRAIN;
  w.deadline = OS_DEADLINE_MS(500);
  w.sem_wait_err = -ECANCELED;
  TEST_CHECK(test_thread_start(&th, can_fault_op_worker, &w));
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(w.worker_wait_hits > 0u && w.res.code == OS_IO_ERROR);

  /* (3) rx_waiters: -ENOMEM & -ECANCELED (verify reader_busy cleared!) */
  memset(&w, 0, sizeof(w));
  w.handle = h;
  w.kind = CAN_FOP_READ;
  w.deadline = OS_DEADLINE_MS(500);
  w.sem_init_err = -ENOMEM;
  TEST_CHECK(test_thread_start(&th, can_fault_op_worker, &w));
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(w.worker_init_hits > 0u && w.res.code == OS_NO_MEMORY);

  memset(&w, 0, sizeof(w));
  w.handle = h;
  w.kind = CAN_FOP_READ;
  w.deadline = OS_DEADLINE_MS(500);
  w.sem_wait_err = -ECANCELED;
  TEST_CHECK(test_thread_start(&th, can_fault_op_worker, &w));
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(w.worker_wait_hits > 0u && w.res.code == OS_IO_ERROR);

  fill_frame(&f_tx, 0x702u, OS_CAN_FRAME_NONE, 4u, 9u);
  os_can_backend_notify_rx(g_can_hw[0].dev, &f_tx);
  TEST_CHECK(os_can_read(h, &f_rx, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(f_rx.id == 0x702u);

  /* (4) tx_gate (contended FIFO sender): -ENOMEM & -ECANCELED */
  memset(&holder, 0, sizeof(holder));
  holder.handle = h;
  holder.kind = CAN_FOP_SEND;
  holder.deadline = OS_DEADLINE_MS(2000);
  TEST_CHECK(test_thread_start(&th_hold, can_fault_op_worker, &holder));
  TEST_CHECK(can_wait_flag_true(&holder.started, 1000u));
  test_sleep_ms(10u);

  memset(&w, 0, sizeof(w));
  w.handle = h;
  w.kind = CAN_FOP_SEND;
  w.deadline = OS_DEADLINE_MS(500);
  w.sem_init_err = -ENOMEM;
  TEST_CHECK(test_thread_start(&th, can_fault_op_worker, &w));
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(w.worker_init_hits > 0u && w.res.code == OS_NO_MEMORY);

  memset(&w, 0, sizeof(w));
  w.handle = h;
  w.kind = CAN_FOP_SEND;
  w.deadline = OS_DEADLINE_MS(500);
  w.sem_wait_err = -ECANCELED;
  TEST_CHECK(test_thread_start(&th, can_fault_op_worker, &w));
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(w.worker_wait_hits > 0u && w.res.code == OS_IO_ERROR);

  mock_can_complete_tx(&g_can_hw[0], 2u);
  TEST_CHECK(test_thread_join(th_hold));
  TEST_CHECK(holder.res.code == OS_OK);
  mock_can_complete_tx(&g_can_hw[0], 1u);

  /* (5) ctrl_gate + (6) hw_io_waiters + deferred pending_tx_abort */
  g_can_hw[0].hold_in_set_mode = true;
  atomic_store(&g_can_hw[0].in_set_mode, false);
  atomic_store(&g_can_hw[0].release_set_mode, false);

  memset(&holder, 0, sizeof(holder));
  holder.handle = h;
  holder.kind = CAN_FOP_SET_MODE;
  holder.mode = OS_CAN_MODE_NORMAL;
  TEST_CHECK(test_thread_start(&th_hold, can_fault_op_worker, &holder));
  TEST_CHECK(can_wait_flag_true(&g_can_hw[0].in_set_mode, 1000u));

  /* Contended ctrl_gate waiter -ENOMEM */
  memset(&w, 0, sizeof(w));
  w.handle = h;
  w.kind = CAN_FOP_SET_MODE;
  w.mode = OS_CAN_MODE_NORMAL;
  w.sem_init_err = -ENOMEM;
  TEST_CHECK(test_thread_start(&th, can_fault_op_worker, &w));
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(w.worker_init_hits > 0u && w.res.code == OS_NO_MEMORY);

  /* Contended ctrl_gate waiter -ECANCELED */
  memset(&w, 0, sizeof(w));
  w.handle = h;
  w.kind = CAN_FOP_RECOVER;
  w.deadline = OS_DEADLINE_MS(500);
  w.sem_wait_err = -ECANCELED;
  TEST_CHECK(test_thread_start(&th, can_fault_op_worker, &w));
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(w.worker_wait_hits > 0u && w.res.code == OS_IO_ERROR);

  /* Contended hw_io_waiters -ENOMEM & -ECANCELED */
  memset(&w, 0, sizeof(w));
  w.handle = h;
  w.kind = CAN_FOP_DRAIN;
  w.deadline = OS_DEADLINE_MS(500);
  w.sem_init_err = -ENOMEM;
  TEST_CHECK(test_thread_start(&th, can_fault_op_worker, &w));
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(w.worker_init_hits > 0u && w.res.code == OS_NO_MEMORY);

  memset(&w, 0, sizeof(w));
  w.handle = h;
  w.kind = CAN_FOP_DRAIN;
  w.deadline = OS_DEADLINE_MS(500);
  w.sem_wait_err = -ECANCELED;
  TEST_CHECK(test_thread_start(&th, can_fault_op_worker, &w));
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(w.worker_wait_hits > 0u && w.res.code == OS_IO_ERROR);

  /* abort while ctrl_gate held: defers tx_abort_all until release_ctrl_quiesce */
  {
    can_fault_worker_ctx w_nonabort;
    can_fault_worker_ctx w_abortable;
    test_thread_t t_na;
    test_thread_t t_ab;

    memset(&w_nonabort, 0, sizeof(w_nonabort));
    w_nonabort.handle = h;
    w_nonabort.kind = CAN_FOP_SET_MODE;
    w_nonabort.mode = OS_CAN_MODE_INTERNAL_LOOPBACK;

    memset(&w_abortable, 0, sizeof(w_abortable));
    w_abortable.handle = h;
    w_abortable.kind = CAN_FOP_RECOVER;
    w_abortable.deadline = OS_DEADLINE_MS(2000);

    TEST_CHECK(test_thread_start(&t_na, can_fault_op_worker, &w_nonabort));
    TEST_CHECK(test_thread_start(&t_ab, can_fault_op_worker, &w_abortable));
    TEST_CHECK(can_wait_flag_true(&w_nonabort.started, 1000u));
    TEST_CHECK(can_wait_flag_true(&w_abortable.started, 1000u));
    test_sleep_ms(10u);

    TEST_CHECK(os_can_abort(h).code == OS_OK);
    TEST_CHECK(test_thread_join(t_ab));
    TEST_CHECK(w_abortable.res.code == OS_CANCELLED);
    TEST_CHECK(g_can_hw[0].tx_abort_calls == 0u);

    g_can_hw[0].hold_in_set_mode = false;
    atomic_store(&g_can_hw[0].release_set_mode, true);
    TEST_CHECK(test_thread_join(th_hold));
    TEST_CHECK(test_thread_join(t_na));
    TEST_CHECK(holder.res.code == OS_OK);
    TEST_CHECK(w_nonabort.res.code == OS_OK);
    TEST_CHECK(g_can_hw[0].tx_abort_calls == 1u);
  }

  /* (7) hw_io.waiters (ctrl Phase B drain): -ENOMEM releases ctrl_gate cleanly */
  g_can_hw[0].hold_in_tx_enqueue = true;
  atomic_store(&g_can_hw[0].in_tx_enqueue, false);
  atomic_store(&g_can_hw[0].release_tx_enqueue, false);

  memset(&holder, 0, sizeof(holder));
  holder.handle = h;
  holder.kind = CAN_FOP_SEND;
  holder.deadline = OS_DEADLINE_MS(2000);
  TEST_CHECK(test_thread_start(&th_hold, can_fault_op_worker, &holder));
  TEST_CHECK(can_wait_flag_true(&g_can_hw[0].in_tx_enqueue, 1000u));

  memset(&w, 0, sizeof(w));
  w.handle = h;
  w.kind = CAN_FOP_SET_MODE;
  w.mode = OS_CAN_MODE_NORMAL;
  w.sem_init_err = -ENOMEM;
  TEST_CHECK(test_thread_start(&th, can_fault_op_worker, &w));
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(w.worker_init_hits > 0u && w.res.code == OS_NO_MEMORY);

  g_can_hw[0].hold_in_tx_enqueue = false;
  atomic_store(&g_can_hw[0].release_tx_enqueue, true);
  TEST_CHECK(test_thread_join(th_hold));
  TEST_CHECK(holder.res.code == OS_OK);

  /* ctrl_gate is NOT leaked after Phase B -ENOMEM */
  TEST_CHECK(os_can_set_mode(h, OS_CAN_MODE_NORMAL).code == OS_OK);
  TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  return 0;
}

typedef struct can_isr_spam_ctx
{
  os_can_dev *dev;
  atomic_bool stop;
} can_isr_spam_ctx;

static test_thread_ret_t TEST_THREAD_CALL can_isr_spam_worker(void *arg)
{
  can_isr_spam_ctx *ctx = (can_isr_spam_ctx *)arg;
  os_can_frame f;
  uint32_t seq = 0u;

  fill_frame(&f, 0x333u, OS_CAN_FRAME_NONE, 8u, 0x22u);
  while (!atomic_load(&ctx->stop))
    {
      os_can_backend_notify_rx(ctx->dev, &f);
      os_can_backend_notify_tx_space(ctx->dev, 1u);
      os_can_backend_notify_event(ctx->dev,
                                  ((seq & 1u) == 0u)
                                    ? OS_CAN_EV_ERROR_WARNING
                                    : OS_CAN_EV_ERROR_PASSIVE);
      seq++;
    }
  return TEST_THREAD_RET_ZERO;
}

/* [T-W3-CAN-2]: High-frequency notify_rx/tx_space/event ISR storm vs
 * os_can_family_reset() single-lock snapshot/pin (zero 2nd-lock teardown race).
 */
static int test_w3_can2_isr_teardown_race_stress(void)
{
  os_can_dev dev_store;
  mock_can_hw hw;
  os_can_family_config_t fcfg;
  os_device_desc desc;
  uint32_t round;

  os_can_family_reset();
  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.nominal_bps = UINT32_C(500000);
  fcfg.rx_ring_buf = hw.rx_ring;
  fcfg.sw_rx_ring_frames = MOCK_CAN_RING_DEPTH;
  fcfg.max_payload_bytes = 8u;
  fcfg.initial_mode = OS_CAN_MODE_NORMAL;

  for (round = 0u; round < 20u; round++)
    {
      os_can h = OS_CAN_INVALID;
      test_listener_ctx *dyn;
      can_isr_spam_ctx ictx;
      test_thread_t t1;
      test_thread_t t2;

      memset(&dev_store, 0, sizeof(dev_store));
      memset(&hw, 0, sizeof(hw));
      spin_lock_init(&hw.lock);
      hw.tx_fifo_cap = 2u;
      hw.base.ops = &g_mock_can_ops_irq;

      memset(&desc, 0, sizeof(desc));
      desc.name = "can_isr";
      desc.compatible = "test,can";
      desc.family = OS_FAMILY_CAN;
      desc.init_level = OS_INIT_LEVEL_BUS;
      desc.state = OS_DEVICE_STATE_READY;
      desc.family_config = (uint8_t *)&fcfg;
      desc.runtime = (uint8_t *)&dev_store;

      hw.dev = test_can_reg(&desc, &hw.base);
      TEST_CHECK(hw.dev != NULL);
      TEST_CHECK(os_can_open_device(&desc, &h).code == OS_OK);

      dyn = (test_listener_ctx *)calloc(1u, sizeof(*dyn));
      TEST_CHECK(dyn != NULL);
      dyn->base.on_event = on_test_can_event;
      spin_lock_init(&dyn->lock);
      TEST_CHECK(os_can_set_listener(h, &dyn->base, OS_CAN_EV_ALL).code == OS_OK);

      ictx.dev = hw.dev;
      atomic_store(&ictx.stop, false);
      TEST_CHECK(test_thread_start(&t1, can_isr_spam_worker, &ictx));
      TEST_CHECK(test_thread_start(&t2, can_isr_spam_worker, &ictx));
      test_sleep_ms(2u);

      os_can_family_reset();
      /* Listener callbacks MUST be fully drained before reset returns */
      free(dyn);

      atomic_store(&ictx.stop, true);
      TEST_CHECK(test_thread_join(t1));
      TEST_CHECK(test_thread_join(t2));
      TEST_CHECK(hw.close_calls == 1u && hw.shutdown_calls == 1u);
    }

  return 0;
}

typedef struct can_open_worker_ctx
{
  const os_device_desc *desc;
  os_can                handle;
  os_result             res;
} can_open_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL can_open_worker(void *arg)
{
  can_open_worker_ctx *ctx = (can_open_worker_ctx *)arg;
  ctx->handle = OS_CAN_INVALID;
  ctx->res = os_can_open_device(ctx->desc, &ctx->handle);
  return TEST_THREAD_RET_ZERO;
}

/* [T-W3-CAN-3]: OPENING isolation during hw->ops->start() + failed start()
 * cleanup + uniform listen_only > bus_off priority across TX paths.
 */
static int test_w3_can3_start_isolation_and_tx_priority(void)
{
  static const os_can_alias k_fd = { "can0_fd", false };
  static os_can_frame f_tx;
  static os_can_frame f_rx;
  const os_device_desc *can0_dev;
  os_can h = OS_CAN_INVALID;
  os_can h_dup = OS_CAN_INVALID;
  os_can guessed;
  os_can_state st;
  os_result res;
  can_open_worker_ctx octx;
  test_thread_t t_open;

  TEST_CHECK(setup_mock_can_platform() == 0);
  can0_dev = &g_devs[0];
  TEST_CHECK(can0_dev != NULL);

  /* Hold open inside ops->start(): external ops MUST NOT observe handle,
   * duplicate open returns OS_BUSY, re-register returns NULL, startup RX works.
   */
  g_can_hw[0].hold_in_start = true;
  atomic_store(&g_can_hw[0].in_start, false);
  atomic_store(&g_can_hw[0].release_start, false);
  fill_frame(&g_can_hw[0].start_frame, 0x1AAu, OS_CAN_FRAME_NONE, 4u, 0x33u);
  g_can_hw[0].emit_frame_on_start = true;

  octx.desc = can0_dev;
  TEST_CHECK(test_thread_start(&t_open, can_open_worker, &octx));
  TEST_CHECK(can_wait_flag_true(&g_can_hw[0].in_start, 1000u));

  /* Concurrent open -> OS_BUSY; re-register during OPENING -> NULL */
  TEST_CHECK(os_can_open_device(can0_dev, &h_dup).code == OS_BUSY);
  TEST_CHECK(test_can_reg(can0_dev, &g_can_hw[0].base) == NULL);

  /* Guessed handle (gen=1, slot=1..3) MUST be rejected while OPENING */
  fill_frame(&f_tx, 0x101u, OS_CAN_FRAME_NONE, 4u, 1u);
  for (uint16_t slot = 1u; slot <= 3u; slot++)
    {
      guessed.v = ((uint32_t)1u << 16) | (uint32_t)slot;
      TEST_CHECK(os_can_read(guessed, &f_rx, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);
      TEST_CHECK(os_can_send(guessed, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);
      TEST_CHECK(os_can_drain(guessed, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);
      TEST_CHECK(os_can_abort(guessed).code == OS_NOT_FOUND);
      TEST_CHECK(os_can_close(guessed, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);
    }

  g_can_hw[0].hold_in_start = false;
  atomic_store(&g_can_hw[0].release_start, true);
  TEST_CHECK(test_thread_join(t_open));
  TEST_CHECK(octx.res.code == OS_OK);
  h = octx.handle;

  /* Frame emitted during start() preserved and readable */
  TEST_CHECK(os_can_read(h, &f_rx, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(f_rx.id == 0x1AAu);
  TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(200)).code == OS_OK);

  /* Failed start() after startup frame emitted: stats & domain normalized */
  fill_frame(&g_can_hw[0].start_frame, 0x1BBu, OS_CAN_FRAME_NONE, 4u, 0x44u);
  g_can_hw[0].emit_frame_on_start = true;
  g_can_hw[0].fail_next_start = true;
  res = os_can_open(&k_fd, &h);
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_CAN);
  TEST_CHECK(h.v == 0u);

  TEST_CHECK(os_can_open(&k_fd, &h).code == OS_OK);
  TEST_CHECK(os_can_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.rx_frames == 0u && st.rx_queued_frames == 0u);

  /* Uniform priority when BOTH listen_only & bus_off are active:
   * listen_only (OS_PERMISSION_DENIED / OS_CAN_ERR_LISTEN_ONLY) wins over bus_off.
   */
  /* Order A: bus_off first, then listen_only */
  os_can_backend_notify_event(g_can_hw[0].dev, OS_CAN_EV_BUS_OFF);
  TEST_CHECK(os_can_set_mode(h, OS_CAN_MODE_LISTEN_ONLY).code == OS_OK);
  res = os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_PERMISSION_DENIED &&
             res.detail == OS_CAN_ERR_LISTEN_ONLY);
  /* drain still reports BUS_OFF since drain does not check listen_only */
  res = os_can_drain(h, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_IO_ERROR && res.detail == OS_CAN_ERR_BUS_OFF);

  /* Recover and verify Order B: listen_only first, then bus_off */
  TEST_CHECK(os_can_recover_bus_off(h, OS_DEADLINE_MS(200)).code == OS_OK);
  os_can_backend_notify_event(g_can_hw[0].dev, OS_CAN_EV_BUS_OFF);
  res = os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_PERMISSION_DENIED &&
             res.detail == OS_CAN_ERR_LISTEN_ONLY);

  /* Contended tx_gate woken by set_mode(LISTEN_ONLY) returns LISTEN_ONLY */
  TEST_CHECK(os_can_recover_bus_off(h, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_can_set_mode(h, OS_CAN_MODE_NORMAL).code == OS_OK);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  {
    can_fault_worker_ctx tx1;
    can_fault_worker_ctx tx2;
    test_thread_t t1;
    test_thread_t t2;

    memset(&tx1, 0, sizeof(tx1));
    memset(&tx2, 0, sizeof(tx2));
    tx1.handle = h;
    tx1.kind = CAN_FOP_SEND;
    tx1.deadline = OS_DEADLINE_MS(2000);
    tx2.handle = h;
    tx2.kind = CAN_FOP_SEND;
    tx2.deadline = OS_DEADLINE_MS(2000);

    TEST_CHECK(test_thread_start(&t1, can_fault_op_worker, &tx1));
    TEST_CHECK(can_wait_flag_true(&tx1.started, 1000u));
    test_sleep_ms(10u);
    TEST_CHECK(test_thread_start(&t2, can_fault_op_worker, &tx2));
    TEST_CHECK(can_wait_flag_true(&tx2.started, 1000u));
    test_sleep_ms(10u);

    TEST_CHECK(os_can_set_mode(h, OS_CAN_MODE_LISTEN_ONLY).code == OS_OK);
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(t2));
    TEST_CHECK(tx1.res.code == OS_PERMISSION_DENIED &&
               tx1.res.detail == OS_CAN_ERR_LISTEN_ONLY);
    TEST_CHECK(tx2.res.code == OS_PERMISSION_DENIED &&
               tx2.res.detail == OS_CAN_ERR_LISTEN_ONLY);
  }

  TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  return 0;
}

typedef struct can_mask0_detach_ctx
{
  os_can           handle;
  os_can_listener *listener;
  atomic_bool      started;
  atomic_bool      done;
  os_result        res;
} can_mask0_detach_ctx;

static test_thread_ret_t TEST_THREAD_CALL can_mask0_detach_worker(void *arg)
{
  can_mask0_detach_ctx *ctx = (can_mask0_detach_ctx *)arg;

  atomic_store(&ctx->started, true);
  ctx->res = os_can_set_listener(ctx->handle, ctx->listener, 0u);
  atomic_store(&ctx->done, true);
  return TEST_THREAD_RET_ZERO;
}

typedef struct can_teardown_ctx
{
  os_can      handle;
  bool        do_reset;
  atomic_bool started;
  os_result   res;
} can_teardown_ctx;

static test_thread_ret_t TEST_THREAD_CALL can_teardown_worker(void *arg)
{
  can_teardown_ctx *ctx = (can_teardown_ctx *)arg;

  atomic_store(&ctx->started, true);
  if (ctx->do_reset)
    {
      os_can_family_reset();
      ctx->res = OS_RESULT_OK;
    }
  else
    {
      ctx->res = os_can_close(ctx->handle, OS_DEADLINE_MS(2000));
    }
  return TEST_THREAD_RET_ZERO;
}

/* [T-W3-CAN-4]: set_listener(h, &cb, 0) drains on open/close/reset, active
 * re-registration rejected (idle succeeds), hw_io drain_ref saturation guard,
 * ISR context rejection, and OS_DOMAIN_CAN error normalization.
 */
static int test_w3_can4_mask0_drain_reregister_and_guards(void)
{
  static const os_can_alias k_fd = { "can0_fd", false };
  static os_can_frame f_tx;
  static os_can_frame f_rx;
  os_can h = OS_CAN_INVALID;
  os_can_info info;
  os_can_state st;
  os_can_global_filter gf;
  uint32_t got = 0u;
  os_result res;
  int td_mode;

  /* Part A: set_listener(h, &cb, 0u) drains in-flight callback during close & reset */
  for (td_mode = 0; td_mode < 2; td_mode++)
    {
      test_listener_ctx lctx;
      event_fire_ctx ectx;
      can_teardown_ctx td;
      can_mask0_detach_ctx det;
      test_thread_t t_ev;
      test_thread_t t_td;
      test_thread_t t_det;

      TEST_CHECK(setup_mock_can_platform() == 0);
      TEST_CHECK(os_can_open(&k_fd, &h).code == OS_OK);

      memset(&lctx, 0, sizeof(lctx));
      lctx.base.on_event = on_test_can_event;
      spin_lock_init(&lctx.lock);
      TEST_CHECK(nxsem_init(&lctx.entered_sem, 0, 0) == 0);
      TEST_CHECK(nxsem_init(&lctx.release_sem, 0, 0) == 0);
      TEST_CHECK(os_can_set_listener(h, &lctx.base, OS_CAN_EV_ERROR_WARNING).code == OS_OK);

      lctx.block_once = true;
      ectx.dev = g_can_hw[0].dev;
      ectx.events = OS_CAN_EV_ERROR_WARNING;
      TEST_CHECK(test_thread_start(&t_ev, fire_event_thread, &ectx));
      TEST_CHECK(os_typed_sem_wait_deadline(&lctx.entered_sem,
                                            OS_DEADLINE_MS(2000),
                                            OS_DOMAIN_CAN).code == OS_OK);

      memset(&td, 0, sizeof(td));
      td.handle = h;
      td.do_reset = (td_mode == 1);
      TEST_CHECK(test_thread_start(&t_td, can_teardown_worker, &td));
      TEST_CHECK(can_wait_flag_true(&td.started, 1000u));
      test_sleep_ms(12u);

      memset(&det, 0, sizeof(det));
      det.handle = h;
      det.listener = &lctx.base;
      TEST_CHECK(test_thread_start(&t_det, can_mask0_detach_worker, &det));
      TEST_CHECK(can_wait_flag_true(&det.started, 1000u));
      test_sleep_ms(12u);
      TEST_CHECK(!atomic_load(&det.done));

      (void)nxsem_post(&lctx.release_sem);
      TEST_CHECK(test_thread_join(t_ev));
      TEST_CHECK(test_thread_join(t_det));
      TEST_CHECK(test_thread_join(t_td));
      TEST_CHECK(det.res.code == (td_mode == 1 ? OS_UNAVAILABLE : OS_CANCELLED));

      (void)nxsem_destroy(&lctx.entered_sem);
      (void)nxsem_destroy(&lctx.release_sem);
    }

  /* Part B: Active re-registration rejected; idle re-registration succeeds */
  TEST_CHECK(setup_mock_can_platform() == 0);
  {
    const os_device_desc *can0_dev = &g_devs[0];
    TEST_CHECK(os_can_open_device(can0_dev, &h).code == OS_OK);
    TEST_CHECK(test_can_reg(can0_dev, &g_can_hw[0].base) == NULL);

    /* Normal set_listener(h, &cb, 0u) clears listener without error */
    {
      os_can_listener cb;
      cb.on_event = can_ev_all_cb;
      TEST_CHECK(os_can_set_listener(h, &cb, OS_CAN_EV_RX_READY).code == OS_OK);
      TEST_CHECK(os_can_set_listener(h, &cb, 0u).code == OS_OK);
    }

    /* Part C: ISR context guard (clears *out before rejecting) */
    fill_frame(&f_tx, 0x111u, OS_CAN_FRAME_NONE, 4u, 1u);
    gf.non_matching_std = OS_CAN_NON_MATCH_ACCEPT;
    gf.non_matching_ext = OS_CAN_NON_MATCH_ACCEPT;
    gf.reject_remote_std = false;
    gf.reject_remote_ext = false;
    {
      os_can tmp = h;
      got = 99u;
      g_host_in_isr = true;
      TEST_CHECK(os_can_open(&k_fd, &tmp).code == OS_INVALID_CONTEXT && tmp.v == 0u);
      tmp = h;
      TEST_CHECK(os_can_open_path("/dev/typed/can0", &tmp).code == OS_INVALID_CONTEXT &&
                 tmp.v == 0u);
      tmp = h;
      TEST_CHECK(os_can_open_device(can0_dev, &tmp).code == OS_INVALID_CONTEXT &&
                 tmp.v == 0u);
      TEST_CHECK(os_can_close(h, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
      TEST_CHECK(os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
      TEST_CHECK(os_can_drain(h, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
      TEST_CHECK(os_can_read(h, &f_rx, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
      TEST_CHECK(os_can_read_batch(h, &f_rx, 1u, OS_DEADLINE_IMMEDIATE, &got).code ==
                 OS_INVALID_CONTEXT && got == 0u);
      TEST_CHECK(os_can_set_listener(h, NULL, 0u).code == OS_INVALID_CONTEXT);
      TEST_CHECK(os_can_set_filters(h, NULL, 0u, &gf).code == OS_INVALID_CONTEXT);
      TEST_CHECK(os_can_set_mode(h, OS_CAN_MODE_NORMAL).code == OS_INVALID_CONTEXT);
      TEST_CHECK(os_can_recover_bus_off(h, OS_DEADLINE_IMMEDIATE).code ==
                 OS_INVALID_CONTEXT);
      /* ISR-safe queries & abort succeed */
      TEST_CHECK(os_can_get_info(h, &info).code == OS_OK);
      TEST_CHECK(os_can_get_state(h, &st).code == OS_OK);
      TEST_CHECK(os_can_abort(h).code == OS_OK);
      g_host_in_isr = false;
    }

    /* Part D: Domain-0 backend errors normalized to OS_DOMAIN_CAN */
    g_can_hw[0].fail_domain0_tx = true;
    res = os_can_send(h, &f_tx, OS_DEADLINE_IMMEDIATE);
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_CAN);

    g_can_hw[0].fail_domain0_mode = true;
    res = os_can_set_mode(h, OS_CAN_MODE_NORMAL);
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_CAN);

    g_can_hw[0].fail_domain0_filters = true;
    res = os_can_set_filters(h, NULL, 0u, &gf);
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_CAN);

    g_can_hw[0].fail_domain0_recover = true;
    res = os_can_recover_bus_off(h, OS_DEADLINE_IMMEDIATE);
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_CAN);

    g_can_hw[0].fail_domain0_hw_state = true;
    res = os_can_get_state(h, &st);
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_CAN);

    TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(200)).code == OS_OK);

    /* Closed & idle: re-registration succeeds atomically */
    TEST_CHECK(test_can_reg(can0_dev, &g_can_hw[0].base) == g_can_hw[0].dev);

    g_can_hw[0].fail_next_open = true;
    g_can_hw[0].fail_domain0_open = true;
    res = os_can_open_device(can0_dev, &h);
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_CAN);
  }

  /* Part E: hw_io drain_ref saturation boundary ([W3-CAN-P3-1]) */
  {
    os_typed_drain_ref ref;
    os_typed_drain_init(&ref);
    ref.count = UINT32_MAX;
    TEST_CHECK(!os_typed_drain_try_enter_locked(&ref));
    TEST_CHECK(ref.count == UINT32_MAX);
  }

  return 0;
}

typedef struct gb_can_reg_open_ctx
{
  const os_device_desc *desc;
  os_can_backend       *hw;
  atomic_bool          *go;
  atomic_bool          *reg_done;
  os_can_dev           *reg_dev;
  os_result             open_res;
  os_can                handle;
} gb_can_reg_open_ctx;

static test_thread_ret_t TEST_THREAD_CALL gb_can_reg_worker(void *arg)
{
  gb_can_reg_open_ctx *ctx = (gb_can_reg_open_ctx *)arg;

  while (!atomic_load(ctx->go))
    {
    }
  ctx->reg_dev = test_can_reg(ctx->desc, ctx->hw);
  atomic_store(ctx->reg_done, true);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL gb_can_open_worker(void *arg)
{
  gb_can_reg_open_ctx *ctx = (gb_can_reg_open_ctx *)arg;
  uint32_t tries;

  while (!atomic_load(ctx->go))
    {
    }
  ctx->handle = OS_CAN_INVALID;
  ctx->open_res = (os_result){ OS_UNAVAILABLE, OS_DOMAIN_CAN, 0u, 0u };
  for (tries = 0u; tries < UINT32_C(200000); tries++)
    {
      bool done_before = atomic_load(ctx->reg_done);
      os_result r = os_can_open_device(ctx->desc, &ctx->handle);
      if (r.code == OS_OK || r.code != OS_UNAVAILABLE)
        {
          ctx->open_res = r;
          break;
        }
      if (done_before)
        {
          break;
        }
#ifdef _WIN32
      if ((tries & 0x3Fu) == 0x3Fu)
        {
          SwitchToThread();
        }
#endif
    }
  return TEST_THREAD_RET_ZERO;
}

/* [GB-P3-CAN-P2-1] & [GB-P3-CAN-P2-2]:
 * - Concurrent dual-instance register + open_device never alias slot 1.
 * - Post-reset re-registration without memset reuses session.lock.
 * - os_can_family_reset() invoked in ISR context is safely rejected.
 */
static int test_gb_can_publish_no_slot_alias_and_isr_reset(void)
{
  static os_can_dev s1;
  static os_can_dev s2;
  static mock_can_hw hw1;
  static mock_can_hw hw2;
  os_can_family_config_t c1;
  os_can_family_config_t c2;
  os_device_desc d1;
  os_device_desc d2;
  uint32_t round;
  uint32_t concurrent_open_hits = 0u;

  os_can_family_reset();
  memset(&s1, 0, sizeof(s1));
  memset(&s2, 0, sizeof(s2));

  memset(&c1, 0, sizeof(c1));
  c1.nominal_bps = UINT32_C(500000);
  c1.rx_ring_buf = g_can_hw[0].rx_ring;
  c1.sw_rx_ring_frames = MOCK_CAN_RING_DEPTH;
  c1.max_payload_bytes = 8u;
  c1.initial_mode = OS_CAN_MODE_NORMAL;

  c2 = c1;
  c2.nominal_bps = UINT32_C(250000);

  memset(&d1, 0, sizeof(d1));
  d1.name = "can_gb1";
  d1.compatible = "test,can";
  d1.family = OS_FAMILY_CAN;
  d1.init_level = OS_INIT_LEVEL_BUS;
  d1.state = OS_DEVICE_STATE_READY;
  d1.family_config = (uint8_t *)&c1;
  d1.runtime = (uint8_t *)&s1;

  d2 = d1;
  d2.name = "can_gb2";
  d2.family_config = (uint8_t *)&c2;
  d2.runtime = (uint8_t *)&s2;

  for (round = 0u; round < 64u; round++)
    {
      atomic_bool go;
      atomic_bool reg_done1;
      atomic_bool reg_done2;
      gb_can_reg_open_ctx w1;
      gb_can_reg_open_ctx w2;
      gb_can_reg_open_ctx o1;
      gb_can_reg_open_ctx o2;
      test_thread_t tr1;
      test_thread_t tr2;
      test_thread_t to1;
      test_thread_t to2;
      os_can_info info1;
      os_can_info info2;
      uint16_t slot1 = 0u;
      uint16_t gen1 = 0u;
      uint16_t slot2 = 0u;
      uint16_t gen2 = 0u;

      if ((round & 1u) == 0u)
        {
          memset(&s1, 0, sizeof(s1));
          memset(&s2, 0, sizeof(s2));
        }
      memset(&hw1, 0, sizeof(hw1));
      memset(&hw2, 0, sizeof(hw2));
      spin_lock_init(&hw1.lock);
      spin_lock_init(&hw2.lock);
      hw1.tx_fifo_cap = 2u;
      hw2.tx_fifo_cap = 2u;
      hw1.base.ops = &g_mock_can_ops_irq;
      hw2.base.ops = &g_mock_can_ops_irq;

      atomic_store(&go, false);
      atomic_store(&reg_done1, false);
      atomic_store(&reg_done2, false);
      memset(&w1, 0, sizeof(w1));
      memset(&w2, 0, sizeof(w2));
      memset(&o1, 0, sizeof(o1));
      memset(&o2, 0, sizeof(o2));
      w1.desc = &d1;
      w1.hw = &hw1.base;
      w1.go = &go;
      w1.reg_done = &reg_done1;
      w2.desc = &d2;
      w2.hw = &hw2.base;
      w2.go = &go;
      w2.reg_done = &reg_done2;
      o1.desc = &d1;
      o1.go = &go;
      o1.reg_done = &reg_done1;
      o2.desc = &d2;
      o2.go = &go;
      o2.reg_done = &reg_done2;

      TEST_CHECK(test_thread_start(&tr1, gb_can_reg_worker, &w1));
      TEST_CHECK(test_thread_start(&tr2, gb_can_reg_worker, &w2));
      TEST_CHECK(test_thread_start(&to1, gb_can_open_worker, &o1));
      TEST_CHECK(test_thread_start(&to2, gb_can_open_worker, &o2));
      atomic_store(&go, true);

      TEST_CHECK(test_thread_join(tr1));
      TEST_CHECK(test_thread_join(tr2));
      TEST_CHECK(test_thread_join(to1));
      TEST_CHECK(test_thread_join(to2));

      TEST_CHECK(w1.reg_dev == &s1);
      TEST_CHECK(w2.reg_dev == &s2);
      hw1.dev = w1.reg_dev;
      hw2.dev = w2.reg_dev;

      TEST_CHECK(o1.open_res.code == OS_OK ||
                 o1.open_res.code == OS_UNAVAILABLE);
      TEST_CHECK(o2.open_res.code == OS_OK ||
                 o2.open_res.code == OS_UNAVAILABLE);
      if (o1.open_res.code == OS_OK)
        {
          concurrent_open_hits++;
        }
      else
        {
          TEST_CHECK(os_can_open_device(&d1, &o1.handle).code == OS_OK);
        }
      if (o2.open_res.code == OS_OK)
        {
          concurrent_open_hits++;
        }
      else
        {
          TEST_CHECK(os_can_open_device(&d2, &o2.handle).code == OS_OK);
        }

      TEST_CHECK(os_handle_unpack(o1.handle.v, &slot1, &gen1));
      TEST_CHECK(os_handle_unpack(o2.handle.v, &slot2, &gen2));
      TEST_CHECK(slot1 != 0u && slot2 != 0u && slot1 != slot2);
      TEST_CHECK(o1.handle.v != o2.handle.v);

      TEST_CHECK(os_can_get_info(o1.handle, &info1).code == OS_OK);
      TEST_CHECK(os_can_get_info(o2.handle, &info2).code == OS_OK);
      TEST_CHECK(info1.nominal_bps == UINT32_C(500000));
      TEST_CHECK(info2.nominal_bps == UINT32_C(250000));

      /* [GB-P3-CAN-P2-2]: ISR family_reset must be ignored as a no-op */
      if (round == 0u)
        {
          os_can_state st;
          g_host_in_isr = true;
          os_can_family_reset();
          g_host_in_isr = false;
          TEST_CHECK(os_can_get_state(o1.handle, &st).code == OS_OK);
          TEST_CHECK(hw1.close_calls == 0u && hw1.is_open);
        }

      TEST_CHECK(os_can_close(o1.handle, OS_DEADLINE_MS(200)).code == OS_OK);
      TEST_CHECK(os_can_close(o2.handle, OS_DEADLINE_MS(200)).code == OS_OK);
      os_can_family_reset();
    }

  TEST_CHECK(concurrent_open_hits > 0u);
  return 0;
}

typedef struct d5_can_listener_spy
{
  os_can_listener base;
  uint32_t        events;
} d5_can_listener_spy;

static void d5_can_on_event(os_can_listener *self, uint32_t events)
{
  d5_can_listener_spy *spy = OS_CONTAINER_OF(self, d5_can_listener_spy, base);
  spy->events |= events;
}

static int test_d5_can_fail_closed_close(void)
{
  static const os_can_alias k_fd = { "can0_fd", false };
  os_can h = OS_CAN_INVALID;
  os_can h2 = OS_CAN_INVALID;
  d5_can_listener_spy spy;
  os_can_frame f_in;
  os_can_frame f_out;
  os_result res;

  TEST_CHECK(setup_mock_can_platform() == 0);
  TEST_CHECK(os_can_open(&k_fd, &h).code == OS_OK);

  memset(&spy, 0, sizeof(spy));
  spy.base.on_event = d5_can_on_event;
  TEST_CHECK(os_can_set_listener(h, &spy.base, OS_CAN_EV_RX_READY).code ==
             OS_OK);

  fill_frame(&f_in, 0x321u, OS_CAN_FRAME_NONE, 4u, 0x10u);
  os_can_backend_notify_rx(g_can_hw[0].dev, &f_in);
  TEST_CHECK((spy.events & OS_CAN_EV_RX_READY) != 0u);
  spy.events = 0u;

  /* Failed hw->ops->close cancels close, blocks reopen, preserves ring/listener */
  g_can_hw[0].fail_next_close = true;
  res = os_can_close(h, OS_DEADLINE_MS(200));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_CAN);
  TEST_CHECK(os_can_open(&k_fd, &h2).code == OS_BUSY);

  TEST_CHECK(os_can_read(h, &f_out, OS_DEADLINE_IMMEDIATE).code == OS_OK &&
             f_out.id == 0x321u);
  fill_frame(&f_in, 0x322u, OS_CAN_FRAME_NONE, 4u, 0x20u);
  os_can_backend_notify_rx(g_can_hw[0].dev, &f_in);
  TEST_CHECK((spy.events & OS_CAN_EV_RX_READY) != 0u);
  TEST_CHECK(os_can_read(h, &f_out, OS_DEADLINE_IMMEDIATE).code == OS_OK &&
             f_out.id == 0x322u);

  /* Retry close succeeds; old handle invalid; reopen succeeds */
  TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(200)).code == OS_NOT_FOUND);
  TEST_CHECK(os_can_open(&k_fd, &h2).code == OS_OK);
  TEST_CHECK(os_can_close(h2, OS_DEADLINE_MS(200)).code == OS_OK);
  return 0;
}

static int test_c9_can_open_rollback_quarantine(void)
{
  static const os_can_alias k_fd = { "can0_fd", false };
  os_can h = OS_CAN_INVALID;
  uint32_t close_before;

  TEST_CHECK(setup_mock_can_platform() == 0);
  close_before = g_can_hw[0].close_calls;

  /* Open rollback: start() fails AND rollback close() fails -> quarantine */
  g_can_hw[0].fail_next_start = true;
  g_can_hw[0].fail_next_close = true;
  TEST_CHECK(os_can_open(&k_fd, &h).code == OS_IO_ERROR);
  TEST_CHECK(h.v == 0u);
  TEST_CHECK(g_can_hw[0].close_calls == close_before + 1u);

  /* Quarantined device rejects reopen and re-registration with OS_BUSY */
  TEST_CHECK(os_can_open(&k_fd, &h).code == OS_BUSY);
  TEST_CHECK(os_can_register_device(&g_devs[0],
                                    &g_can_hw[0].base).code == OS_BUSY);

  /* Family reset retries close(); once it succeeds, quarantine & owner clear */
  os_can_family_reset();
  TEST_CHECK(g_can_hw[0].close_calls == close_before + 2u);
  TEST_CHECK(g_can_hw[0].base.owner == NULL);

  /* Clean re-registration + open + close works again */
  TEST_CHECK(os_can_register_device(&g_devs[0],
                                    &g_can_hw[0].base).code == OS_OK);
  TEST_CHECK(os_can_open(&k_fd, &h).code == OS_OK);
  TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  return 0;
}

static int test_d1_can_reset_skip_shutdown_on_close_fail(void)
{
  static const os_can_alias k_fd = { "can0_fd", false };
  os_can h = OS_CAN_INVALID;
  os_can_dev alt_dev;
  os_device_desc alt_desc;
  uint32_t close_before;
  uint32_t shutdown_before;

  TEST_CHECK(setup_mock_can_platform() == 0);
  TEST_CHECK(os_can_open(&k_fd, &h).code == OS_OK);
  close_before = g_can_hw[0].close_calls;
  shutdown_before = g_can_hw[0].shutdown_calls;

  /* Failed close() during family_reset must skip shutdown(), latch quarantine,
   * and retain hw->owner.
   */
  g_can_hw[0].fail_next_close = true;
  os_can_family_reset();
  TEST_CHECK(g_can_hw[0].close_calls == close_before + 1u);
  TEST_CHECK(g_can_hw[0].shutdown_calls == shutdown_before);
  TEST_CHECK(g_can_hw[0].base.owner == &g_can_devs[0]);
  TEST_CHECK(os_can_register_device(&g_devs[0],
                                    &g_can_hw[0].base).code == OS_BUSY);

  memset(&alt_dev, 0, sizeof(alt_dev));
  alt_desc = g_devs[0];
  alt_desc.runtime = (uint8_t *)&alt_dev;
  TEST_CHECK(os_can_register_device(&alt_desc,
                                    &g_can_hw[0].base).code == OS_BUSY);

  /* Clear mock quarantine state for clean teardown */
  g_can_hw[0].base.owner = NULL;
  memset(&g_can_devs[0], 0, sizeof(g_can_devs[0]));
  os_platform_reset();
  return 0;
}

int main(void)
{
  TEST_CHECK(test_dlc_helpers() == 0);
  TEST_CHECK(test_lifecycle_and_startup_window() == 0);
  TEST_CHECK(test_tx_validation_and_blocking() == 0);
  TEST_CHECK(test_rx_ring_batch_and_poll() == 0);
  TEST_CHECK(test_filters_and_mode() == 0);
  TEST_CHECK(test_bus_off_and_recovery() == 0);
  TEST_CHECK(test_listener_abort_and_close_rollback() == 0);
  TEST_CHECK(test_poll_tx_drain_and_bus_off() == 0);
  TEST_CHECK(test_open_device_detail_and_ev_all() == 0);
  TEST_CHECK(test_w3_can1_wait_queues_fault_inject() == 0);
  TEST_CHECK(test_w3_can2_isr_teardown_race_stress() == 0);
  TEST_CHECK(test_w3_can3_start_isolation_and_tx_priority() == 0);
  TEST_CHECK(test_w3_can4_mask0_drain_reregister_and_guards() == 0);
  TEST_CHECK(test_gb_can_publish_no_slot_alias_and_isr_reset() == 0);
  TEST_CHECK(test_d5_can_fail_closed_close() == 0);
  TEST_CHECK(test_c9_can_open_rollback_quarantine() == 0);
  TEST_CHECK(test_d1_can_reset_skip_shutdown_on_close_fail() == 0);

  os_platform_reset();
  printf("typed_can_family: ALL TESTS PASSED\n");
  return 0;
}
