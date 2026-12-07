#define OS_TYPED_ALLOW_STORAGE_HEADERS 1

#include <drivers/typed/core/internal.h>
#include <drivers/typed/tests/host_runtime.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/wdt.h>
#include <nuttx/typed/backend/wdt_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/wdt.h>
#include <stm32h7_iwdg.h>
#include <stm32h7_wwdg.h>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#endif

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

typedef struct mock_wdt_hw
{
  os_wdt_backend base;
  spinlock_t     lock;
  uint32_t       session_open_calls;
  uint32_t       session_close_calls;
  uint32_t       start_calls;
  uint32_t       feed_calls;
  uint32_t       stop_calls;
  bool           hw_running;
  bool           fail_next_session_open;
  bool           fail_next_start;
  bool           fail_next_feed;
  bool           fail_next_stop;
  os_result      next_start_err;
} mock_wdt_hw;

static os_result mock_session_open(os_wdt_backend *b)
{
  mock_wdt_hw *hw = OS_CONTAINER_OF(b, mock_wdt_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->session_open_calls++;
  if (hw->fail_next_session_open)
    {
      hw->fail_next_session_open = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_WDT, 0u, 0u };
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static void mock_session_close(os_wdt_backend *b)
{
  mock_wdt_hw *hw = OS_CONTAINER_OF(b, mock_wdt_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->session_close_calls++;
  spin_unlock_irqrestore(&hw->lock, flags);
}

static os_result mock_start(os_wdt_backend *b,
                            const os_wdt_config *cfg,
                            os_wdt_hw_timing *out_timing)
{
  mock_wdt_hw *hw = OS_CONTAINER_OF(b, mock_wdt_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->start_calls++;
  if (hw->fail_next_start)
    {
      os_result err = hw->next_start_err.code != OS_OK
                        ? hw->next_start_err
                        : (os_result){ OS_TIMEOUT, OS_DOMAIN_WDT, 0u,
                                       (uint32_t)OS_WDT_ERR_HW_SYNC_TIMEOUT };
      hw->fail_next_start = false;
      hw->next_start_err = OS_RESULT_OK;
      spin_unlock_irqrestore(&hw->lock, flags);
      return err;
    }

  hw->hw_running = true;
  out_timing->actual_timeout_us = cfg->timeout_us;
  out_timing->actual_window_min_us = cfg->window_min_us;
  out_timing->actual_pretimeout_us =
    (cfg->pretimeout_us == 1u) ? 500u : cfg->pretimeout_us;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_feed(os_wdt_backend *b)
{
  mock_wdt_hw *hw = OS_CONTAINER_OF(b, mock_wdt_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->feed_calls++;
  if (hw->fail_next_feed)
    {
      hw->fail_next_feed = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_WDT, 0u, 0u };
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_stop(os_wdt_backend *b)
{
  mock_wdt_hw *hw = OS_CONTAINER_OF(b, mock_wdt_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->stop_calls++;
  if (hw->fail_next_stop)
    {
      hw->fail_next_stop = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_WDT, 0u, 0u };
    }
  hw->hw_running = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static const os_wdt_backend_ops g_stoppable_ops =
{
  .session_open  = mock_session_open,
  .session_close = mock_session_close,
  .start         = mock_start,
  .feed          = mock_feed,
  .stop          = mock_stop
};

static const os_wdt_backend_ops g_nonstoppable_ops =
{
  .session_open  = mock_session_open,
  .session_close = mock_session_close,
  .start         = mock_start,
  .feed          = mock_feed,
  .stop          = NULL
};

static void init_mock_dev(os_device_desc *desc,
                          os_wdt_dev *storage,
                          os_wdt_family_config_t *fcfg,
                          mock_wdt_hw *hw,
                          const char *name,
                          uint32_t caps,
                          const os_wdt_backend_ops *ops)
{
  memset(desc, 0, sizeof(*desc));
  memset(storage, 0, sizeof(*storage));
  memset(fcfg, 0, sizeof(*fcfg));
  memset(hw, 0, sizeof(*hw));

  spin_lock_init(&hw->lock);
  hw->base.ops = ops;
  hw->base.info.min_timeout_us = 100u;
  hw->base.info.max_timeout_us = 10000000u;
  hw->base.info.clock_hz = 32000u;
  hw->base.info.caps = caps;
  hw->base.info.clock_tolerance_ppm = 50000u;
  hw->base.info.caused_last_reset = false;
  hw->base.info.debug_freeze_enabled = true;

  desc->name = name;
  desc->compatible = "mock,wdt";
  desc->family = OS_FAMILY_WDT;
  desc->init_level = OS_INIT_LEVEL_BUS;
  desc->state = OS_DEVICE_STATE_READY;
  desc->family_config = (uint8_t *)fcfg;
  desc->runtime = (uint8_t *)storage;
}

/* =========================================================================
 * Test 1: Registration Fail-Closed Validation
 * =========================================================================
 */

static int test_register_fail_closed(void)
{
  os_device_desc desc;
  os_wdt_dev storage;
  os_wdt_family_config_t fcfg;
  mock_wdt_hw hw;
  os_wdt_backend_ops bad_ops;

  os_wdt_family_reset();

  /* Missing start */
  init_mock_dev(&desc, &storage, &fcfg, &hw, "wdt_bad", 0u, &g_nonstoppable_ops);
  bad_ops = g_nonstoppable_ops;
  bad_ops.start = NULL;
  hw.base.ops = &bad_ops;
  TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  /* Missing feed */
  bad_ops = g_nonstoppable_ops;
  bad_ops.feed = NULL;
  hw.base.ops = &bad_ops;
  TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  /* CAP_STOPPABLE set without ops->stop */
  init_mock_dev(&desc, &storage, &fcfg, &hw, "wdt_bad",
                OS_WDT_CAP_STOPPABLE, &g_nonstoppable_ops);
  TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  /* CAP_STOPPABLE clear with ops->stop != NULL */
  init_mock_dev(&desc, &storage, &fcfg, &hw, "wdt_bad",
                OS_WDT_CAP_WINDOW, &g_stoppable_ops);
  TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  /* min_timeout_us == 0 or min > max */
  init_mock_dev(&desc, &storage, &fcfg, &hw, "wdt_bad", 0u, &g_nonstoppable_ops);
  hw.base.info.min_timeout_us = 0u;
  TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  hw.base.info.min_timeout_us = 5000u;
  hw.base.info.max_timeout_us = 4000u;
  TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  /* clock_hz == 0 */
  init_mock_dev(&desc, &storage, &fcfg, &hw, "wdt_bad", 0u, &g_nonstoppable_ops);
  hw.base.info.clock_hz = 0u;
  TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  /* Unknown capability bit */
  init_mock_dev(&desc, &storage, &fcfg, &hw, "wdt_bad",
                (1u << 16), &g_nonstoppable_ops);
  TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  /* Non-zero reserved byte */
  init_mock_dev(&desc, &storage, &fcfg, &hw, "wdt_bad", 0u, &g_nonstoppable_ops);
  hw.base.info.reserved[1] = 1u;
  TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  /* Non-zero family_config.flags */
  init_mock_dev(&desc, &storage, &fcfg, &hw, "wdt_bad", 0u, &g_nonstoppable_ops);
  fcfg.flags = 1u;
  TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  /* Wrong family */
  init_mock_dev(&desc, &storage, &fcfg, &hw, "wdt_bad", 0u, &g_nonstoppable_ops);
  desc.family = OS_FAMILY_PWM;
  TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  os_wdt_family_reset();
  return 0;
}

/* =========================================================================
 * Test 2: Exclusive Open, Generation Guard, Host ISR Rejection
 * =========================================================================
 */

static void dummy_pretimeout_cb(os_wdt_pretimeout_listener *self,
                                const os_wdt_pretimeout_event *ev)
{
  (void)self;
  (void)ev;
}

static int test_open_generation_and_isr_context(void)
{
  os_device_desc desc;
  os_wdt_dev storage;
  os_wdt_family_config_t fcfg;
  mock_wdt_hw hw;
  os_wdt h1 = OS_WDT_INVALID;
  os_wdt h2 = OS_WDT_INVALID;
  os_wdt_info info;
  os_wdt_state state;
  os_wdt_config cfg = { 100000u, 0u, 0u };
  os_wdt_pretimeout_listener listener = { dummy_pretimeout_cb };
  os_wdt_alias alias = { "wdt", false };

  os_wdt_family_reset();
  init_mock_dev(&desc, &storage, &fcfg, &hw, "wdt0",
                OS_WDT_CAP_STOPPABLE | OS_WDT_CAP_PRETIMEOUT_IRQ,
                &g_stoppable_ops);
  TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_OK);

  /* Wrong family / unavailable state */
  desc.family = OS_FAMILY_GPIO;
  TEST_CHECK(os_wdt_open_device(&desc, &h1).code == OS_TYPE_MISMATCH);
  TEST_CHECK(h1.v == 0u);
  desc.family = OS_FAMILY_WDT;
  desc.state = OS_DEVICE_STATE_FAILED;
  TEST_CHECK(os_wdt_open_device(&desc, &h1).code == OS_UNAVAILABLE);
  desc.state = OS_DEVICE_STATE_READY;

  /* Exclusive open */
  TEST_CHECK(os_wdt_open_device(&desc, &h1).code == OS_OK);
  TEST_CHECK(h1.v != 0u);
  TEST_CHECK(hw.session_open_calls == 1u);
  TEST_CHECK(os_wdt_open_device(&desc, &h2).code == OS_BUSY);
  TEST_CHECK(h2.v == 0u);

  /* Start before ISR check so feed() can run in ISR */
  TEST_CHECK(os_wdt_start(h1, &cfg).code == OS_OK);

  /* Simulated ISR context: ALL thread-only APIs must return OS_INVALID_CONTEXT */
  g_host_in_isr = true;
  TEST_CHECK(os_wdt_open(&alias, &h2).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_wdt_open_path("/dev/typed/wdt0", &h2).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_wdt_open_device(&desc, &h2).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_wdt_start(h1, &cfg).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_wdt_stop(h1).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_wdt_set_pretimeout_listener(h1, &listener).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_wdt_close(h1, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);

  /* ISR-safe fast paths MUST succeed */
  TEST_CHECK(os_wdt_get_info(h1, &info).code == OS_OK);
  TEST_CHECK(os_wdt_get_state(h1, &state).code == OS_OK);
  TEST_CHECK(os_wdt_feed(h1).code == OS_OK);
  TEST_CHECK(hw.feed_calls == 1u);
  g_host_in_isr = false;

  /* Stop, close, reopen -> stale handle h1 must fail everywhere */
  TEST_CHECK(os_wdt_stop(h1).code == OS_OK);
  TEST_CHECK(os_wdt_close(h1, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(hw.session_close_calls == 1u);

  TEST_CHECK(os_wdt_open_device(&desc, &h2).code == OS_OK);
  TEST_CHECK(h2.v != h1.v);
  TEST_CHECK(os_wdt_get_info(h1, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_wdt_get_state(h1, &state).code == OS_NOT_FOUND);
  TEST_CHECK(os_wdt_start(h1, &cfg).code == OS_NOT_FOUND);
  TEST_CHECK(os_wdt_feed(h1).code == OS_NOT_FOUND);
  TEST_CHECK(os_wdt_stop(h1).code == OS_NOT_FOUND);
  TEST_CHECK(os_wdt_set_pretimeout_listener(h1, &listener).code == OS_NOT_FOUND);
  TEST_CHECK(os_wdt_close(h1, OS_DEADLINE_INFINITE).code == OS_NOT_FOUND);

  TEST_CHECK(os_wdt_close(h2, OS_DEADLINE_INFINITE).code == OS_OK);
  os_wdt_family_reset();
  return 0;
}

/* =========================================================================
 * Test 3: Capability vs Argument Errors, stop() Order, Listener Rules
 * =========================================================================
 */

static int test_caps_args_and_listener_rules(void)
{
  os_device_desc desc_min;
  os_wdt_dev storage_min;
  os_wdt_family_config_t fcfg_min;
  mock_wdt_hw hw_min;

  os_device_desc desc_full;
  os_wdt_dev storage_full;
  os_wdt_family_config_t fcfg_full;
  mock_wdt_hw hw_full;

  os_wdt h_min = OS_WDT_INVALID;
  os_wdt h_full = OS_WDT_INVALID;
  os_wdt_pretimeout_listener bad_listener = { NULL };
  os_wdt_pretimeout_listener good_listener = { dummy_pretimeout_cb };
  os_result res;

  os_wdt_family_reset();

  /* Device with NO window, NO pretimeout, NO stoppable */
  init_mock_dev(&desc_min, &storage_min, &fcfg_min, &hw_min, "wdt_min",
                OS_WDT_CAP_RESET_CAUSE, &g_nonstoppable_ops);
  TEST_CHECK(os_wdt_register_device(&desc_min, &hw_min.base).code == OS_OK);

  /* Device with ALL capabilities */
  init_mock_dev(&desc_full, &storage_full, &fcfg_full, &hw_full, "wdt_full",
                OS_WDT_CAP_ALL_MASK, &g_stoppable_ops);
  TEST_CHECK(os_wdt_register_device(&desc_full, &hw_full.base).code == OS_OK);

  TEST_CHECK(os_wdt_open_device(&desc_min, &h_min).code == OS_OK);
  TEST_CHECK(os_wdt_open_device(&desc_full, &h_full).code == OS_OK);

  /* stop() on DISARMED non-stoppable MUST check CAP_STOPPABLE first */
  res = os_wdt_stop(h_min);
  TEST_CHECK(res.code == OS_UNSUPPORTED);
  TEST_CHECK(os_wdt_result_detail(res) == OS_WDT_ERR_NON_STOPPABLE);

  /* stop() on DISARMED stoppable -> OS_INVALID_ARGUMENT / NOT_RUNNING */
  res = os_wdt_stop(h_full);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_wdt_result_detail(res) == OS_WDT_ERR_NOT_RUNNING);

  /* feed() when disarmed -> OS_INVALID_ARGUMENT / NOT_RUNNING */
  res = os_wdt_feed(h_full);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_wdt_result_detail(res) == OS_WDT_ERR_NOT_RUNNING);

  /* Timeout range checks */
  {
    os_wdt_config c_zero = { 0u, 0u, 0u };
    os_wdt_config c_low  = { 99u, 0u, 0u };
    os_wdt_config c_high = { 10000001u, 0u, 0u };

    res = os_wdt_start(h_full, &c_zero);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
               os_wdt_result_detail(res) == OS_WDT_ERR_TIMEOUT_RANGE);
    res = os_wdt_start(h_full, &c_low);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
               os_wdt_result_detail(res) == OS_WDT_ERR_TIMEOUT_RANGE);
    res = os_wdt_start(h_full, &c_high);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
               os_wdt_result_detail(res) == OS_WDT_ERR_TIMEOUT_RANGE);
  }

  /* Missing CAP_WINDOW -> OS_UNSUPPORTED; present CAP_WINDOW + bad val -> OS_INVALID_ARGUMENT */
  {
    os_wdt_config c_win_ok = { 10000u, 2000u, 0u };
    os_wdt_config c_win_eq = { 10000u, 10000u, 0u };

    res = os_wdt_start(h_min, &c_win_ok);
    TEST_CHECK(res.code == OS_UNSUPPORTED &&
               os_wdt_result_detail(res) == OS_WDT_ERR_WINDOW_INVALID);

    res = os_wdt_start(h_full, &c_win_eq);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
               os_wdt_result_detail(res) == OS_WDT_ERR_WINDOW_INVALID);
  }

  /* Missing CAP_PRETIMEOUT_IRQ -> OS_UNSUPPORTED; present + >= timeout -> OS_INVALID_ARGUMENT */
  {
    os_wdt_config c_pre_ok = { 10000u, 0u, 1000u };
    os_wdt_config c_pre_eq = { 10000u, 0u, 10000u };

    res = os_wdt_start(h_min, &c_pre_ok);
    TEST_CHECK(res.code == OS_UNSUPPORTED &&
               os_wdt_result_detail(res) == OS_WDT_ERR_PRETIMEOUT_UNSUP);

    res = os_wdt_start(h_full, &c_pre_eq);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
               os_wdt_result_detail(res) == OS_WDT_ERR_PRETIMEOUT_UNSUP);
  }

  /* Listener checks */
  res = os_wdt_set_pretimeout_listener(h_full, &bad_listener);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);

  res = os_wdt_set_pretimeout_listener(h_min, &good_listener);
  TEST_CHECK(res.code == OS_UNSUPPORTED &&
             os_wdt_result_detail(res) == OS_WDT_ERR_PRETIMEOUT_UNSUP);

  /* Uninstalling NULL listener is always legal even without CAP_PRETIMEOUT_IRQ */
  TEST_CHECK(os_wdt_set_pretimeout_listener(h_min, NULL).code == OS_OK);

  /* Installing listener BEFORE start() is legal and persists across start() */
  TEST_CHECK(os_wdt_set_pretimeout_listener(h_full, &good_listener).code == OS_OK);

  TEST_CHECK(os_wdt_close(h_min, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(os_wdt_close(h_full, OS_DEADLINE_INFINITE).code == OS_OK);
  os_wdt_family_reset();
  return 0;
}

/* =========================================================================
 * Test 4: Stoppable Guard, Non-Stoppable Safe Detach, Live Reconfig Rollback,
 *         and Telemetry Preservation
 * =========================================================================
 */

typedef struct pretimeout_reentrant_ctx
{
  os_wdt_pretimeout_listener base;
  os_wdt                     handle;
  uint32_t                   calls;
  uint32_t                   last_seq;
  uint32_t                   last_remaining_us;
  os_result                  reentrant_feed_res;
  bool                       do_reentrant_feed;
} pretimeout_reentrant_ctx;

static void reentrant_pretimeout_cb(os_wdt_pretimeout_listener *self,
                                    const os_wdt_pretimeout_event *ev)
{
  pretimeout_reentrant_ctx *ctx =
    OS_CONTAINER_OF(self, pretimeout_reentrant_ctx, base);

  ctx->calls++;
  ctx->last_seq = ev->seq;
  ctx->last_remaining_us = ev->remaining_us;
  if (ctx->do_reentrant_feed)
    {
      ctx->reentrant_feed_res = os_wdt_feed(ctx->handle);
    }
}

static int test_lifecycle_detach_reconfig_and_telemetry(void)
{
  os_device_desc desc_s;
  os_wdt_dev storage_s;
  os_wdt_family_config_t fcfg_s;
  mock_wdt_hw hw_s;

  os_device_desc desc_ns;
  os_wdt_dev storage_ns;
  os_wdt_family_config_t fcfg_ns;
  mock_wdt_hw hw_ns;

  os_wdt hs = OS_WDT_INVALID;
  os_wdt hns = OS_WDT_INVALID;
  os_wdt hns2 = OS_WDT_INVALID;
  os_wdt_state st;
  os_wdt_config cfg1 = { 500000u, 100000u, 5000u };
  os_wdt_config cfg2 = { 800000u, 200000u, 10000u };
  pretimeout_reentrant_ctx pctx;
  os_result res;
  uint64_t saved_last_feed;

  os_wdt_family_reset();

  /* 4a. Stoppable + Reconfigurable WDT */
  init_mock_dev(&desc_s, &storage_s, &fcfg_s, &hw_s, "wdt_s",
                OS_WDT_CAP_ALL_MASK, &g_stoppable_ops);
  TEST_CHECK(os_wdt_register_device(&desc_s, &hw_s.base).code == OS_OK);
  TEST_CHECK(os_wdt_open_device(&desc_s, &hs).code == OS_OK);

  memset(&pctx, 0, sizeof(pctx));
  pctx.base.on_pretimeout = reentrant_pretimeout_cb;
  pctx.handle = hs;
  pctx.do_reentrant_feed = true;

  /* Pre-install listener before start */
  TEST_CHECK(os_wdt_set_pretimeout_listener(hs, &pctx.base).code == OS_OK);
  TEST_CHECK(os_wdt_start(hs, &cfg1).code == OS_OK);

  /* Close while armed on stoppable -> OS_BUSY/ALREADY_RUNNING, closing untouched */
  res = os_wdt_close(hs, OS_DEADLINE_INFINITE);
  TEST_CHECK(res.code == OS_BUSY &&
             os_wdt_result_detail(res) == OS_WDT_ERR_ALREADY_RUNNING);

  /* Feed immediately after rejected close MUST succeed */
  TEST_CHECK(os_wdt_feed(hs).code == OS_OK);

  /* Fire pretimeout -> reentrant feed() inside callback MUST succeed (0 deadlock) */
  os_wdt_backend_on_pretimeout(&hw_s.base);
  TEST_CHECK(pctx.calls == 1u);
  TEST_CHECK(pctx.last_seq == 1u);
  TEST_CHECK(pctx.last_remaining_us == 5000u);
  TEST_CHECK(pctx.reentrant_feed_res.code == OS_OK);

  TEST_CHECK(os_wdt_get_state(hs, &st).code == OS_OK);
  TEST_CHECK(st.running);
  TEST_CHECK(st.feed_count == 2u);
  TEST_CHECK(st.pretimeout_count == 1u);
  TEST_CHECK(st.timeout_us == 500000u);
  TEST_CHECK(st.window_min_us == 100000u);
  TEST_CHECK(st.pretimeout_us == 5000u);
  TEST_CHECK(st.last_feed_us > 0u);

  /* Live reconfigure failure: clears reconfiguring & preserves old timing/running */
  hw_s.fail_next_start = true;
  res = os_wdt_start(hs, &cfg2);
  TEST_CHECK(res.code == OS_TIMEOUT &&
             os_wdt_result_detail(res) == OS_WDT_ERR_HW_SYNC_TIMEOUT);
  TEST_CHECK(os_wdt_feed(hs).code == OS_OK);
  TEST_CHECK(os_wdt_get_state(hs, &st).code == OS_OK);
  TEST_CHECK(st.running && st.timeout_us == 500000u && st.feed_count == 3u);

  /* Live reconfigure success: updates timing & preserves cumulative counters */
  TEST_CHECK(os_wdt_start(hs, &cfg2).code == OS_OK);
  TEST_CHECK(os_wdt_get_state(hs, &st).code == OS_OK);
  TEST_CHECK(st.running && st.timeout_us == 800000u &&
             st.window_min_us == 200000u && st.pretimeout_us == 10000u &&
             st.feed_count == 3u && st.pretimeout_count == 1u);
  saved_last_feed = st.last_feed_us;

  /* stop() zeroes running & timing, preserves cumulative feed/pretimeout/last_feed */
  TEST_CHECK(os_wdt_stop(hs).code == OS_OK);
  TEST_CHECK(os_wdt_get_state(hs, &st).code == OS_OK);
  TEST_CHECK(!st.running && st.timeout_us == 0u &&
             st.window_min_us == 0u && st.pretimeout_us == 0u &&
             st.feed_count == 3u && st.pretimeout_count == 1u &&
             st.last_feed_us == saved_last_feed);
  TEST_CHECK(os_wdt_close(hs, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(hw_s.session_close_calls == 1u);

  /* 4b. Non-Stoppable Safe Detach & Supervisor Handoff */
  init_mock_dev(&desc_ns, &storage_ns, &fcfg_ns, &hw_ns, "wdt_ns",
                OS_WDT_CAP_WINDOW | OS_WDT_CAP_PRETIMEOUT_IRQ,
                &g_nonstoppable_ops);
  TEST_CHECK(os_wdt_register_device(&desc_ns, &hw_ns.base).code == OS_OK);
  TEST_CHECK(os_wdt_open_device(&desc_ns, &hns).code == OS_OK);
  TEST_CHECK(hw_ns.session_open_calls == 1u);

  memset(&pctx, 0, sizeof(pctx));
  pctx.base.on_pretimeout = reentrant_pretimeout_cb;
  pctx.handle = hns;
  pctx.do_reentrant_feed = false;
  TEST_CHECK(os_wdt_set_pretimeout_listener(hns, &pctx.base).code == OS_OK);

  TEST_CHECK(os_wdt_start(hns, &cfg1).code == OS_OK);
  /* Second start without CAP_RECONFIGURE_RUNNING -> OS_BUSY / ALREADY_RUNNING */
  res = os_wdt_start(hns, &cfg2);
  TEST_CHECK(res.code == OS_BUSY &&
             os_wdt_result_detail(res) == OS_WDT_ERR_ALREADY_RUNNING);

  TEST_CHECK(os_wdt_feed(hns).code == OS_OK);

  /* Safe Detach on armed non-stoppable WDT */
  TEST_CHECK(os_wdt_close(hns, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(hw_ns.session_close_calls == 0u);
  TEST_CHECK(hw_ns.hw_running);

  /* Pretimeout while ClosedArmed: count increments, detached listener NOT called */
  os_wdt_backend_on_pretimeout(&hw_ns.base);
  TEST_CHECK(pctx.calls == 0u);

  /* Supervisor handoff via reopen: no duplicate session_open, state preserved */
  TEST_CHECK(os_wdt_open_device(&desc_ns, &hns2).code == OS_OK);
  TEST_CHECK(hw_ns.session_open_calls == 1u);
  TEST_CHECK(os_wdt_get_state(hns2, &st).code == OS_OK);
  TEST_CHECK(st.running && st.timeout_us == 500000u &&
             st.feed_count == 1u && st.pretimeout_count == 1u);
  TEST_CHECK(os_wdt_feed(hns2).code == OS_OK);

  /* family_reset must NOT call session_close on armed non-stoppable WDT */
  os_wdt_family_reset();
  TEST_CHECK(hw_ns.session_close_calls == 0u);
  return 0;
}

/* =========================================================================
 * Test 5: Multi-threaded Close Timeout Rollback & Detach->Drain Zero UAF
 * =========================================================================
 */

typedef struct blocking_cb_ctx
{
  os_wdt_pretimeout_listener base;
  sem_t                      entered;
  sem_t                      release;
  uint32_t                   calls;
  bool                       block_once;
  os_wdt_backend            *backend;
} blocking_cb_ctx;

static void blocking_pretimeout_cb(os_wdt_pretimeout_listener *self,
                                   const os_wdt_pretimeout_event *ev)
{
  blocking_cb_ctx *ctx = OS_CONTAINER_OF(self, blocking_cb_ctx, base);

  (void)ev;
  ctx->calls++;
  if (ctx->block_once)
    {
      ctx->block_once = false;
      (void)nxsem_post(&ctx->entered);
      (void)nxsem_wait_uninterruptible(&ctx->release);
    }
}

#ifdef _WIN32
static DWORD WINAPI isr_worker_thread(LPVOID param)
{
  blocking_cb_ctx *ctx = (blocking_cb_ctx *)param;
  os_wdt_backend_on_pretimeout(ctx->backend);
  return 0u;
}
#else
static void *isr_worker_thread(void *param)
{
  blocking_cb_ctx *ctx = (blocking_cb_ctx *)param;
  os_wdt_backend_on_pretimeout(ctx->backend);
  return NULL;
}
#endif

static int test_close_timeout_rollback_and_drain(void)
{
  os_device_desc desc;
  os_wdt_dev storage;
  os_wdt_family_config_t fcfg;
  mock_wdt_hw hw;
  os_wdt h = OS_WDT_INVALID;
  os_wdt_config cfg = { 500000u, 0u, 5000u };
  blocking_cb_ctx bctx;
  os_result res;
#ifdef _WIN32
  HANDLE th = NULL;
#else
  pthread_t th;
#endif

  os_wdt_family_reset();
  init_mock_dev(&desc, &storage, &fcfg, &hw, "wdt_mt",
                OS_WDT_CAP_PRETIMEOUT_IRQ, &g_nonstoppable_ops);
  TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_wdt_open_device(&desc, &h).code == OS_OK);

  memset(&bctx, 0, sizeof(bctx));
  bctx.base.on_pretimeout = blocking_pretimeout_cb;
  bctx.backend = &hw.base;
  TEST_CHECK(nxsem_init(&bctx.entered, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&bctx.release, 0, 0) == 0);

  TEST_CHECK(os_wdt_set_pretimeout_listener(h, &bctx.base).code == OS_OK);
  TEST_CHECK(os_wdt_start(h, &cfg).code == OS_OK);

  /* 5a. Hold callback -> close() times out -> closing rolled back & listener preserved */
  bctx.block_once = true;
#ifdef _WIN32
  th = CreateThread(NULL, 0u, isr_worker_thread, &bctx, 0u, NULL);
  TEST_CHECK(th != NULL);
#else
  TEST_CHECK(pthread_create(&th, NULL, isr_worker_thread, &bctx) == 0);
#endif
  TEST_CHECK(nxsem_wait_uninterruptible(&bctx.entered) == 0);

  res = os_wdt_close(h, OS_DEADLINE_MS(25));
  TEST_CHECK(res.code == OS_TIMEOUT);

  (void)nxsem_post(&bctx.release);
#ifdef _WIN32
  WaitForSingleObject(th, INFINITE);
  CloseHandle(th);
#else
  pthread_join(th, NULL);
#endif

  /* Listener MUST still be installed after failed close() rollback */
  os_wdt_backend_on_pretimeout(&hw.base);
  TEST_CHECK(bctx.calls == 2u);

  /* 5b. Detach -> Drain blocks until active callback exits */
  bctx.block_once = true;
#ifdef _WIN32
  th = CreateThread(NULL, 0u, isr_worker_thread, &bctx, 0u, NULL);
  TEST_CHECK(th != NULL);
#else
  TEST_CHECK(pthread_create(&th, NULL, isr_worker_thread, &bctx) == 0);
#endif
  TEST_CHECK(nxsem_wait_uninterruptible(&bctx.entered) == 0);
  /* Release right after a tiny delay on another thread or verify direct post */
  (void)nxsem_post(&bctx.release);
  TEST_CHECK(os_wdt_set_pretimeout_listener(h, NULL).code == OS_OK);
#ifdef _WIN32
  WaitForSingleObject(th, INFINITE);
  CloseHandle(th);
#else
  pthread_join(th, NULL);
#endif
  TEST_CHECK(bctx.calls == 3u);

  /* Detached listener must not be called anymore */
  os_wdt_backend_on_pretimeout(&hw.base);
  TEST_CHECK(bctx.calls == 3u);

  TEST_CHECK(os_wdt_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  (void)nxsem_destroy(&bctx.entered);
  (void)nxsem_destroy(&bctx.release);
  os_wdt_family_reset();
  return 0;
}

/* =========================================================================
 * Test 6: STM32H7 IWDG & WWDG Pure Integer Solver Boundary Tests
 * =========================================================================
 */

static int test_stm32h7_solvers(void)
{
  uint32_t min_us = 0u;
  uint32_t max_us = 0u;
  stm32h7_iwdg_reg_plan iplan;
  stm32h7_wwdg_reg_plan wplan;
  os_wdt_hw_timing timing;
  os_wdt_config cfg;
  os_result res;

  /* --- IWDG @ 32 kHz LSI --- */
  TEST_CHECK(stm32h7_iwdg_calc_bounds(32000u, &min_us, &max_us));
  TEST_CHECK(min_us == 125u);
  TEST_CHECK(max_us == 32768000u);

  /* Below min */
  cfg = (os_wdt_config){ 124u, 0u, 0u };
  res = stm32h7_iwdg_solve_timing(32000u, &cfg, &iplan, &timing);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_wdt_result_detail(res) == OS_WDT_ERR_TIMEOUT_RANGE);

  /* Exact min: 125 us -> P=4, RLR=0 */
  cfg = (os_wdt_config){ 125u, 0u, 0u };
  TEST_CHECK(stm32h7_iwdg_solve_timing(32000u, &cfg, &iplan, &timing).code == OS_OK);
  TEST_CHECK(iplan.prescaler_div == 4u && iplan.reload == 0u &&
             iplan.window == STM32H7_IWDG_WINDOW_OFF &&
             timing.actual_timeout_us == 125u &&
             timing.actual_window_min_us == 0u);

  /* Exact max: 32,768,000 us -> P=256, RLR=4095 */
  cfg = (os_wdt_config){ 32768000u, 0u, 0u };
  TEST_CHECK(stm32h7_iwdg_solve_timing(32000u, &cfg, &iplan, &timing).code == OS_OK);
  TEST_CHECK(iplan.prescaler_div == 256u && iplan.reload == 4095u &&
             timing.actual_timeout_us == 32768000u);

  /* Above max */
  cfg = (os_wdt_config){ 32768001u, 0u, 0u };
  res = stm32h7_iwdg_solve_timing(32000u, &cfg, &iplan, &timing);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_wdt_result_detail(res) == OS_WDT_ERR_TIMEOUT_RANGE);

  /* Valid window: 1 s timeout, 250 ms lower window */
  cfg = (os_wdt_config){ 1000000u, 250000u, 0u };
  TEST_CHECK(stm32h7_iwdg_solve_timing(32000u, &cfg, &iplan, &timing).code == OS_OK);
  TEST_CHECK(iplan.prescaler_div == 8u && iplan.reload == 3999u &&
             iplan.window == 2999u &&
             timing.actual_timeout_us == 1000000u &&
             timing.actual_window_min_us == 250000u);

  /* Window < 1 tick -> OS_WDT_ERR_WINDOW_INVALID */
  cfg = (os_wdt_config){ 1000000u, 100u, 0u };
  res = stm32h7_iwdg_solve_timing(32000u, &cfg, &iplan, &timing);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_wdt_result_detail(res) == OS_WDT_ERR_WINDOW_INVALID);

  /* Pretimeout unsupported on IWDG */
  cfg = (os_wdt_config){ 1000000u, 0u, 1000u };
  res = stm32h7_iwdg_solve_timing(32000u, &cfg, &iplan, &timing);
  TEST_CHECK(res.code == OS_UNSUPPORTED &&
             os_wdt_result_detail(res) == OS_WDT_ERR_PRETIMEOUT_UNSUP);

  /* --- WWDG @ 120 MHz (STM32H743 PCLK3) --- */
  TEST_CHECK(stm32h7_wwdg_calc_bounds(120000000u, &min_us, &max_us));
  TEST_CHECK(min_us == 68u);
  TEST_CHECK(max_us == 279620u);

  cfg = (os_wdt_config){ 67u, 0u, 0u };
  res = stm32h7_wwdg_solve_timing(120000000u, &cfg, &wplan, &timing);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_wdt_result_detail(res) == OS_WDT_ERR_TIMEOUT_RANGE);

  cfg = (os_wdt_config){ 68u, 0u, 0u };
  TEST_CHECK(stm32h7_wwdg_solve_timing(120000000u, &cfg, &wplan, &timing).code == OS_OK);
  TEST_CHECK(wplan.prescaler_div == 1u && wplan.counter == 0x41u &&
             wplan.window == 0x7Fu && !wplan.ewi_enable &&
             timing.actual_timeout_us == 68u);

  cfg = (os_wdt_config){ 279620u, 0u, 0u };
  TEST_CHECK(stm32h7_wwdg_solve_timing(120000000u, &cfg, &wplan, &timing).code == OS_OK);
  TEST_CHECK(wplan.prescaler_div == 128u && wplan.counter == 0x7Fu &&
             timing.actual_timeout_us == 279620u);

  cfg = (os_wdt_config){ 279621u, 0u, 0u };
  res = stm32h7_wwdg_solve_timing(120000000u, &cfg, &wplan, &timing);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_wdt_result_detail(res) == OS_WDT_ERR_TIMEOUT_RANGE);

  /* WWDG EWI upshift: 10 ms timeout, 1 ms pretimeout -> P=32 (tick=1092 us) */
  cfg = (os_wdt_config){ 10000u, 0u, 1000u };
  TEST_CHECK(stm32h7_wwdg_solve_timing(120000000u, &cfg, &wplan, &timing).code == OS_OK);
  TEST_CHECK(wplan.prescaler_div == 32u && wplan.ewi_enable &&
             timing.actual_pretimeout_us >= 1000u &&
             timing.actual_timeout_us >= 10000u);

  /* WWDG EWI exceeding max 1-tick margin (P=128 -> 4369 us) -> PRETIMEOUT_UNSUP */
  cfg = (os_wdt_config){ 50000u, 0u, 5000u };
  res = stm32h7_wwdg_solve_timing(120000000u, &cfg, &wplan, &timing);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_wdt_result_detail(res) == OS_WDT_ERR_PRETIMEOUT_UNSUP);

  /* WWDG valid window + EWI */
  cfg = (os_wdt_config){ 50000u, 15000u, 1u };
  TEST_CHECK(stm32h7_wwdg_solve_timing(120000000u, &cfg, &wplan, &timing).code == OS_OK);
  TEST_CHECK(wplan.ewi_enable &&
             wplan.window >= 0x40u && wplan.window < wplan.counter &&
             timing.actual_timeout_us >= 50000u &&
             timing.actual_window_min_us > 0u &&
             timing.actual_window_min_us <= 15000u &&
             timing.actual_pretimeout_us > 0u);

  /* --- WWDG @ 137.5 MHz (STM32H723 PCLK3) --- */
  TEST_CHECK(stm32h7_wwdg_calc_bounds(137500000u, &min_us, &max_us));
  TEST_CHECK(min_us == 59u);
  TEST_CHECK(max_us == 244032u);

  cfg = (os_wdt_config){ 59u, 0u, 0u };
  TEST_CHECK(stm32h7_wwdg_solve_timing(137500000u, &cfg, &wplan, &timing).code == OS_OK);
  TEST_CHECK(wplan.prescaler_div == 1u && wplan.counter == 0x41u &&
             timing.actual_timeout_us == 59u);

  cfg = (os_wdt_config){ 244032u, 0u, 0u };
  TEST_CHECK(stm32h7_wwdg_solve_timing(137500000u, &cfg, &wplan, &timing).code == OS_OK);
  TEST_CHECK(wplan.prescaler_div == 128u && wplan.counter == 0x7Fu &&
             timing.actual_timeout_us == 244032u);

  /* Exceeding max 1-tick margin @ 137.5 MHz (3813 us) */
  cfg = (os_wdt_config){ 50000u, 0u, 4000u };
  res = stm32h7_wwdg_solve_timing(137500000u, &cfg, &wplan, &timing);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_wdt_result_detail(res) == OS_WDT_ERR_PRETIMEOUT_UNSUP);

  return 0;
}

int main(void)
{
  if (test_register_fail_closed() != 0 ||
      test_open_generation_and_isr_context() != 0 ||
      test_caps_args_and_listener_rules() != 0 ||
      test_lifecycle_detach_reconfig_and_telemetry() != 0 ||
      test_close_timeout_rollback_and_drain() != 0 ||
      test_stm32h7_solvers() != 0)
    {
      return 1;
    }

  printf("PASS: test_wdt_family\n");
  return 0;
}
