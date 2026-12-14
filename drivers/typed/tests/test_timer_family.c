#define OS_TYPED_ALLOW_STORAGE_HEADERS 1

#include <drivers/typed/core/internal.h>
#include <drivers/typed/tests/host_runtime.h>
#include <errno.h>
#include <host_fault_inject.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/timer.h>
#include <nuttx/typed/backend/timer_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/timer.h>
#include <nuttx/typed/types.h>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#endif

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

typedef struct mock_timer_hw
{
  os_timer_backend base;
  spinlock_t       lock;
  uint32_t         open_calls;
  uint32_t         close_calls;
  uint32_t         start_calls;
  uint32_t         stop_calls;
  uint32_t         set_period_calls;
  uint32_t         encoder_read_calls;
  uint32_t         encoder_reset_calls;
  uint64_t         live_ticks;
  uint64_t         live_ns;
  uint64_t         period_ns;
  bool             hw_open;
  bool             hw_running;
  bool             fire_oneshot_in_start;
  bool             fail_next_start;
  bool             fail_next_stop;
  bool             fail_next_open;
  bool             fail_next_close;
  bool             hold_in_start;
  atomic_bool      in_start;
  atomic_bool      release_start;
  bool             domain0_next_open;
  /* 3-checkpoint modular 16-bit encoder simulation */
  int64_t          enc_raw_pos;
  int64_t          enc_zero_offset;
  uint16_t         enc_last_cnt;
  uint16_t         enc_hw_cnt;
  os_timer_dir     enc_dir;
  bool             enc_is_32bit;
  os_timer_encoder_scale enc_scale;
} mock_timer_hw;

static uint16_t mock_enc_sample_locked(mock_timer_hw *hw)
{
  uint16_t cnt = hw->enc_hw_cnt;
  int64_t delta = (int64_t)(int16_t)((uint16_t)(cnt - hw->enc_last_cnt));
  hw->enc_raw_pos += delta;
  hw->enc_last_cnt = cnt;
  return cnt;
}

static void mock_enc_step(mock_timer_hw *hw, int32_t steps)
{
  int32_t step = (steps >= 0) ? 1 : -1;
  int32_t count = (steps >= 0) ? steps : -steps;
  int32_t i;

  for (i = 0; i < count; i++)
    {
      uint16_t prev;
      uint16_t cur;
      bool notify_ovf = false;
      irqstate_t flags = spin_lock_irqsave(&hw->lock);

      prev = hw->enc_hw_cnt;
      cur = (uint16_t)(prev + (uint16_t)step);
      hw->enc_hw_cnt = cur;
      hw->enc_dir = (step >= 0) ? OS_TIMER_DIR_UP : OS_TIMER_DIR_DOWN;

      /* 3 checkpoints: UIF @ 0x0000, CC3 @ 0x5555, CC4 @ 0xAAAA */
      if (cur == 0x5555u || cur == 0xAAAAu)
        {
          (void)mock_enc_sample_locked(hw);
        }
      else if ((step > 0 && prev == 0xFFFFu && cur == 0x0000u) ||
               (step < 0 && prev == 0x0000u && cur == 0xFFFFu))
        {
          (void)mock_enc_sample_locked(hw);
          notify_ovf = true;
        }
      spin_unlock_irqrestore(&hw->lock, flags);

      if (notify_ovf)
        {
          os_timer_hw_notify_overflow(&hw->base, (uint64_t)cur);
        }
    }
}

static os_result mock_open(os_timer_backend *b)
{
  mock_timer_hw *hw = OS_CONTAINER_OF(b, mock_timer_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->open_calls++;
  if (hw->fail_next_open)
    {
      uint8_t dom = hw->domain0_next_open ? 0u : OS_DOMAIN_TIMER;
      hw->fail_next_open = false;
      hw->domain0_next_open = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, dom, 0u,
                          (uint32_t)OS_TIMER_ERR_HW_FAULT };
    }

  hw->hw_open = true;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_close(os_timer_backend *b)
{
  mock_timer_hw *hw = OS_CONTAINER_OF(b, mock_timer_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->close_calls++;
  if (hw->fail_next_close)
    {
      hw->fail_next_close = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_TIMER, 0u,
                          (uint32_t)OS_TIMER_ERR_HW_FAULT };
    }

  hw->hw_open = false;
  hw->hw_running = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_start(os_timer_backend *b,
                            os_timer_mode active_mode,
                            uint64_t period_ns,
                            uint64_t *out_actual_period_ns)
{
  mock_timer_hw *hw = OS_CONTAINER_OF(b, mock_timer_hw, base);
  bool fire_now;
  bool hold_now;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->start_calls++;
  hold_now = hw->hold_in_start;
  if (hw->fail_next_start)
    {
      hw->fail_next_start = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_TIMER, 0u,
                          (uint32_t)OS_TIMER_ERR_PERIOD_RANGE };
    }
  spin_unlock_irqrestore(&hw->lock, flags);

  if (hold_now)
    {
      atomic_store(&hw->in_start, true);
      while (!atomic_load(&hw->release_start))
        {
          os_typed_sleep_us(1000u);
        }
    }

  flags = spin_lock_irqsave(&hw->lock);

  hw->hw_running = true;
  hw->period_ns = period_ns;
  if (active_mode == OS_TIMER_MODE_ENCODER)
    {
      hw->enc_hw_cnt = 0x8000u;
      hw->enc_last_cnt = 0x8000u;
      hw->enc_raw_pos = 0;
      hw->enc_zero_offset = 0;
      hw->enc_dir = OS_TIMER_DIR_UP;
    }

  if (out_actual_period_ns != NULL)
    {
      *out_actual_period_ns = period_ns;
    }

  fire_now = hw->fire_oneshot_in_start && active_mode == OS_TIMER_MODE_ONESHOT;
  hw->fire_oneshot_in_start = false;
  spin_unlock_irqrestore(&hw->lock, flags);

  if (fire_now)
    {
      os_timer_hw_notify_expire(b, true);
    }

  return OS_RESULT_OK;
}

static os_result mock_stop(os_timer_backend *b)
{
  mock_timer_hw *hw = OS_CONTAINER_OF(b, mock_timer_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->stop_calls++;
  if (hw->fail_next_stop)
    {
      hw->fail_next_stop = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_TIMER, 0u,
                          (uint32_t)OS_TIMER_ERR_HW_FAULT };
    }

  hw->hw_running = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_get_counter(os_timer_backend *b,
                                  uint64_t *out_ticks,
                                  uint64_t *out_ns)
{
  mock_timer_hw *hw = OS_CONTAINER_OF(b, mock_timer_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  if (out_ticks != NULL)
    {
      *out_ticks = hw->live_ticks;
    }
  if (out_ns != NULL)
    {
      *out_ns = hw->live_ns;
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_set_period_ns(os_timer_backend *b,
                                    uint64_t period_ns,
                                    uint64_t *out_actual_period_ns)
{
  mock_timer_hw *hw = OS_CONTAINER_OF(b, mock_timer_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->set_period_calls++;
  if (period_ns > UINT64_C(1000000000000))
    {
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_TIMER, 0u,
                          (uint32_t)OS_TIMER_ERR_PERIOD_RANGE };
    }

  hw->period_ns = period_ns;
  if (out_actual_period_ns != NULL)
    {
      *out_actual_period_ns = period_ns;
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_encoder_read(os_timer_backend *b,
                                   os_timer_encoder_sample *out)
{
  mock_timer_hw *hw = OS_CONTAINER_OF(b, mock_timer_hw, base);
  uint16_t cnt;
  int64_t raw;
  int64_t wraps;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->encoder_read_calls++;
  cnt = mock_enc_sample_locked(hw);
  raw = (int64_t)((uint64_t)hw->enc_raw_pos - (uint64_t)hw->enc_zero_offset);
  if (hw->enc_scale == OS_TIMER_ENCODER_X1)
    {
      out->position = (raw >= 0) ? (raw / 2) : (((raw + 1) / 2) - 1);
    }
  else
    {
      out->position = raw;
    }

  out->raw_counter = (uint32_t)cnt;
  out->direction = hw->enc_dir;
  wraps = hw->enc_raw_pos / (hw->enc_is_32bit ? (INT64_C(1) << 32)
                                              : INT64_C(65536));
  if (wraps > INT32_MAX)
    {
      wraps = INT32_MAX;
    }
  else if (wraps < INT32_MIN)
    {
      wraps = INT32_MIN;
    }
  out->wraps = (int32_t)wraps;
  out->overflow_irqs = 0u;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_encoder_reset(os_timer_backend *b,
                                    int64_t initial_position)
{
  mock_timer_hw *hw = OS_CONTAINER_OF(b, mock_timer_hw, base);
  uint64_t scaled;
  irqstate_t flags;

  if (hw->enc_scale == OS_TIMER_ENCODER_X1 &&
      (initial_position < (INT64_MIN / 2) ||
       initial_position > (INT64_MAX / 2)))
    {
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_TIMER, 0u, 0u };
    }

  flags = spin_lock_irqsave(&hw->lock);
  hw->encoder_reset_calls++;
  (void)mock_enc_sample_locked(hw);
  scaled = (hw->enc_scale == OS_TIMER_ENCODER_X1)
             ? ((uint64_t)initial_position << 1)
             : (uint64_t)initial_position;
  hw->enc_zero_offset = (int64_t)((uint64_t)hw->enc_raw_pos - scaled);
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static const os_timer_backend_ops g_no_enc_ops =
{
  .open          = mock_open,
  .close         = mock_close,
  .start         = mock_start,
  .stop          = mock_stop,
  .get_counter   = mock_get_counter,
  .set_period_ns = mock_set_period_ns,
  .encoder_read  = NULL,
  .encoder_reset = NULL
};

static const os_timer_backend_ops g_full_ops =
{
  .open          = mock_open,
  .close         = mock_close,
  .start         = mock_start,
  .stop          = mock_stop,
  .get_counter   = mock_get_counter,
  .set_period_ns = mock_set_period_ns,
  .encoder_read  = mock_encoder_read,
  .encoder_reset = mock_encoder_reset
};

static void init_counter_dev(os_device_desc *desc,
                             os_timer_dev *storage,
                             os_timer_family_config_t *fcfg,
                             mock_timer_hw *hw,
                             const char *name,
                             bool mutable_period)
{
  memset(desc, 0, sizeof(*desc));
  memset(storage, 0, sizeof(*storage));
  memset(fcfg, 0, sizeof(*fcfg));
  memset(hw, 0, sizeof(*hw));
  spin_lock_init(&hw->lock);

  fcfg->mode = OS_TIMER_MODE_PERIODIC;
  fcfg->initial_period_ns = UINT64_C(1000000);
  fcfg->trgo = OS_TIMER_TRGO_UPDATE;
  fcfg->period_mutable = mutable_period;

  hw->base.ops = &g_no_enc_ops;
  hw->base.info.caps = OS_TIMER_CAP_PERIODIC | OS_TIMER_CAP_ONESHOT |
                       OS_TIMER_CAP_WIDTH_32BIT | OS_TIMER_CAP_TRGO;
  hw->base.info.default_mode = OS_TIMER_MODE_PERIODIC;
  hw->base.info.timer_clk_hz = 240000000u;
  hw->base.info.tick_hz = 240000000u;
  hw->base.info.counter_bits = 32u;
  hw->base.info.trgo = OS_TIMER_TRGO_UPDATE;
  hw->base.info.period_mutable = mutable_period;

  desc->name = name;
  desc->compatible = "mock,timer";
  desc->family = OS_FAMILY_TIMER;
  desc->init_level = OS_INIT_LEVEL_BUS;
  desc->state = OS_DEVICE_STATE_READY;
  desc->family_config = (uint8_t *)fcfg;
  desc->runtime = (uint8_t *)storage;
}

static void init_encoder_dev(os_device_desc *desc,
                             os_timer_dev *storage,
                             os_timer_family_config_t *fcfg,
                             mock_timer_hw *hw,
                             const char *name,
                             os_timer_encoder_scale scale)
{
  memset(desc, 0, sizeof(*desc));
  memset(storage, 0, sizeof(*storage));
  memset(fcfg, 0, sizeof(*fcfg));
  memset(hw, 0, sizeof(*hw));
  spin_lock_init(&hw->lock);

  fcfg->mode = OS_TIMER_MODE_ENCODER;
  fcfg->encoder_scale = scale;
  fcfg->input_filter = 4u;

  hw->enc_scale = scale;
  hw->enc_is_32bit = false;
  hw->base.ops = &g_full_ops;
  hw->base.info.caps = OS_TIMER_CAP_ENCODER;
  hw->base.info.default_mode = OS_TIMER_MODE_ENCODER;
  hw->base.info.timer_clk_hz = 240000000u;
  hw->base.info.tick_hz = 0u;
  hw->base.info.counter_bits = 16u;
  hw->base.info.encoder_scale = scale;
  hw->base.info.input_filter = 4u;

  desc->name = name;
  desc->compatible = "mock,timer";
  desc->family = OS_FAMILY_TIMER;
  desc->init_level = OS_INIT_LEVEL_BUS;
  desc->state = OS_DEVICE_STATE_READY;
  desc->family_config = (uint8_t *)fcfg;
  desc->runtime = (uint8_t *)storage;
}

static void init_capture_dev(os_device_desc *desc,
                             os_timer_dev *storage,
                             os_timer_family_config_t *fcfg,
                             mock_timer_hw *hw,
                             const char *name,
                             os_timer_capture_mode cmode)
{
  memset(desc, 0, sizeof(*desc));
  memset(storage, 0, sizeof(*storage));
  memset(fcfg, 0, sizeof(*fcfg));
  memset(hw, 0, sizeof(*hw));
  spin_lock_init(&hw->lock);

  fcfg->mode = OS_TIMER_MODE_CAPTURE;
  fcfg->capture_tick_hz = 1000000u;
  fcfg->capture_mode = cmode;
  fcfg->capture_edge = OS_TIMER_EDGE_RISING;
  fcfg->input_filter = 2u;
  fcfg->input_prescaler = 1u;

  hw->base.ops = &g_no_enc_ops;
  hw->base.info.caps = OS_TIMER_CAP_CAPTURE | OS_TIMER_CAP_CAPTURE_PWM_IN;
  hw->base.info.default_mode = OS_TIMER_MODE_CAPTURE;
  hw->base.info.timer_clk_hz = 240000000u;
  hw->base.info.tick_hz = 1000000u;
  hw->base.info.counter_bits = 16u;
  hw->base.info.capture_mode = cmode;
  hw->base.info.capture_edge = OS_TIMER_EDGE_RISING;
  hw->base.info.capture_channel = 1u;
  hw->base.info.input_filter = 2u;
  hw->base.info.input_prescaler = 1u;

  desc->name = name;
  desc->compatible = "mock,timer";
  desc->family = OS_FAMILY_TIMER;
  desc->init_level = OS_INIT_LEVEL_BUS;
  desc->state = OS_DEVICE_STATE_READY;
  desc->family_config = (uint8_t *)fcfg;
  desc->runtime = (uint8_t *)storage;
}

/* =========================================================================
 * Test 1: Registration Fail-Closed Validation
 * =========================================================================
 */

static int test_registration_validation(void)
{
  os_device_desc desc;
  os_timer_dev storage;
  os_timer_family_config_t fcfg;
  mock_timer_hw hw;
  os_timer_backend_ops bad_ops = g_full_ops;

  os_timer_family_reset();
  init_counter_dev(&desc, &storage, &fcfg, &hw, "tim0", true);

  TEST_CHECK(os_timer_register_device(NULL, &hw.base).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_timer_register_device(&desc, NULL).code == OS_INVALID_ARGUMENT);

  /* Unknown capability bit rejected */
  hw.base.info.caps |= (1u << 30);
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);
  hw.base.info.caps &= ~(1u << 30);

  /* Bad counter_bits rejected */
  hw.base.info.counter_bits = 24u;
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);
  hw.base.info.counter_bits = 32u;

  /* Zero clock rejected */
  hw.base.info.timer_clk_hz = 0u;
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);
  hw.base.info.timer_clk_hz = 240000000u;

  /* Missing set_period_ns when mutable rejected */
  bad_ops.set_period_ns = NULL;
  hw.base.ops = &bad_ops;
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);
  hw.base.ops = &g_full_ops;

  /* Capture BOTH edge rejected in PWM_INPUT */
  init_capture_dev(&desc, &storage, &fcfg, &hw, "cap0", OS_TIMER_CAPTURE_PWM_INPUT);
  fcfg.capture_edge = OS_TIMER_EDGE_BOTH;
  hw.base.info.capture_edge = OS_TIMER_EDGE_BOTH;
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  /* Capture invalid input_prescaler rejected (EDGE vs PWM_INPUT) */
  init_capture_dev(&desc, &storage, &fcfg, &hw, "cap0", OS_TIMER_CAPTURE_EDGE);
  fcfg.input_prescaler = 3u;
  hw.base.info.input_prescaler = 3u;
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);
  init_capture_dev(&desc, &storage, &fcfg, &hw, "cap0", OS_TIMER_CAPTURE_PWM_INPUT);
  fcfg.input_prescaler = 2u;
  hw.base.info.input_prescaler = 2u;
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  /* info vs fcfg mismatch rejected */
  init_counter_dev(&desc, &storage, &fcfg, &hw, "tim0", true);
  hw.base.info.period_mutable = false;
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);
  hw.base.info.period_mutable = true;
  hw.base.info.trgo = OS_TIMER_TRGO_NONE;
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_INVALID_ARGUMENT);

  /* Valid registration succeeds, idle re-registration succeeds (C3-P2-10) */
  init_counter_dev(&desc, &storage, &fcfg, &hw, "tim0", true);
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_OK);

  os_timer_family_reset();
  TEST_CHECK(hw.base.owner == NULL);
  return 0;
}

/* =========================================================================
 * Test 2: Counter Mode (Periodic, One-Shot Fast Race, Immutable, Wait/Abort)
 * =========================================================================
 */

typedef struct waiter_thread_arg
{
  os_timer        handle;
  os_deadline     deadline;
  os_result       res;
  os_timer_event  ev;
  os_timer_capture_sample cap;
  bool            is_capture;
} waiter_thread_arg;

#ifdef _WIN32
static DWORD WINAPI waiter_thread_fn(LPVOID p)
#else
static void *waiter_thread_fn(void *p)
#endif
{
  waiter_thread_arg *arg = (waiter_thread_arg *)p;
  if (arg->is_capture)
    {
      arg->res = os_timer_capture_wait(arg->handle, &arg->cap, arg->deadline);
    }
  else
    {
      arg->res = os_timer_wait(arg->handle, &arg->ev, arg->deadline);
    }
#ifdef _WIN32
  return 0;
#else
  return NULL;
#endif
}

static int test_counter_mode(void)
{
  os_device_desc desc_mut, desc_fix;
  os_timer_dev st_mut, st_fix;
  os_timer_family_config_t fcfg_mut, fcfg_fix;
  mock_timer_hw hw_mut, hw_fix;
  os_timer t = OS_TIMER_INVALID;
  os_timer t2 = OS_TIMER_INVALID;
  os_timer t_fix = OS_TIMER_INVALID;
  os_timer_info info;
  os_timer_state state;
  os_timer_event ev;
  uint64_t ticks = 0u;
  uint64_t ns = 0u;
  os_result res;

  os_timer_family_reset();
  init_counter_dev(&desc_mut, &st_mut, &fcfg_mut, &hw_mut, "tim_mut", true);
  init_counter_dev(&desc_fix, &st_fix, &fcfg_fix, &hw_fix, "tim_fix", false);

  TEST_CHECK(os_timer_register_device(&desc_mut, &hw_mut.base).code == OS_OK);
  TEST_CHECK(os_timer_register_device(&desc_fix, &hw_fix.base).code == OS_OK);

  /* Open exclusive + double open busy */
  TEST_CHECK(os_timer_open_device(&desc_mut, &t).code == OS_OK);
  TEST_CHECK(os_timer_open_device(&desc_mut, &t2).code == OS_BUSY);
  TEST_CHECK(t2.v == 0u);

  /* Info & state check */
  TEST_CHECK(os_timer_get_info(t, &info).code == OS_OK);
  TEST_CHECK(info.default_mode == OS_TIMER_MODE_PERIODIC);
  TEST_CHECK(info.counter_bits == 32u);
  TEST_CHECK(info.period_mutable == true);

  TEST_CHECK(os_timer_get_state(t, &state).code == OS_OK);
  TEST_CHECK(state.desired_period_ns == UINT64_C(1000000));
  TEST_CHECK(state.running == false);

  /* Idempotent stop when stopped */
  TEST_CHECK(os_timer_stop(t).code == OS_OK);
  TEST_CHECK(hw_mut.stop_calls == 0u);

  /* Start periodic + running OS_BUSY guard */
  TEST_CHECK(os_timer_start(t).code == OS_OK);
  TEST_CHECK(os_timer_start(t).code == OS_BUSY);
  TEST_CHECK(os_timer_start_periodic(t, UINT64_C(500000)).code == OS_BUSY);
  TEST_CHECK(os_timer_start_oneshot(t, UINT64_C(500000)).code == OS_BUSY);

  /* Live set_period_ns */
  res = os_timer_set_period_ns(t, 0u);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_timer_result_detail(res) == OS_TIMER_ERR_PERIOD_RANGE);
  TEST_CHECK(os_timer_set_period_ns(t, UINT64_C(250000)).code == OS_OK);
  TEST_CHECK(os_timer_get_state(t, &state).code == OS_OK);
  TEST_CHECK(state.desired_period_ns == UINT64_C(250000));
  TEST_CHECK(state.actual_period_ns == UINT64_C(250000));

  /* Live counter query (partial NULL out allowed, both NULL rejected) */
  hw_mut.live_ticks = 12345u;
  hw_mut.live_ns = 67890u;
  TEST_CHECK(os_timer_get_counter(t, NULL, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_timer_get_counter(t, &ticks, NULL).code == OS_OK && ticks == 12345u);
  TEST_CHECK(os_timer_get_counter(t, NULL, &ns).code == OS_OK && ns == 67890u);

  /* Wait immediate timeout when no pending event */
  TEST_CHECK(os_timer_wait(t, &ev, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);
  TEST_CHECK(os_timer_get_state(t, &state).code == OS_OK && state.timeout_count == 1u);

  /* ISR expire latches event and immediate wait consumes it */
  os_timer_hw_notify_expire(&hw_mut.base, false);
  TEST_CHECK(os_timer_wait(t, &ev, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(ev.events == OS_TIMER_EV_EXPIRE && ev.value == 1u);

  /* Blocking wait + abort wakes with OS_CANCELLED */
  {
    waiter_thread_arg warg;
    memset(&warg, 0, sizeof(warg));
    warg.handle = t;
    warg.deadline = OS_DEADLINE_MS(2000);
#ifdef _WIN32
    HANDLE th = CreateThread(NULL, 0, waiter_thread_fn, &warg, 0, NULL);
    TEST_CHECK(th != NULL);
    Sleep(30);
    TEST_CHECK(os_timer_abort(t).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th, 2000) == WAIT_OBJECT_0);
    CloseHandle(th);
#else
    pthread_t th;
    TEST_CHECK(pthread_create(&th, NULL, waiter_thread_fn, &warg) == 0);
    os_typed_sleep_us(30000u);
    TEST_CHECK(os_timer_abort(t).code == OS_OK);
    TEST_CHECK(pthread_join(th, NULL) == 0);
#endif
    TEST_CHECK(warg.res.code == OS_CANCELLED);
  }

  /* Stop + Fast One-Shot ISR race inside ops->start() */
  TEST_CHECK(os_timer_stop(t).code == OS_OK);
  hw_mut.fire_oneshot_in_start = true;
  TEST_CHECK(os_timer_start_oneshot(t, UINT64_C(5000)).code == OS_OK);
  TEST_CHECK(os_timer_get_state(t, &state).code == OS_OK);
  TEST_CHECK(state.running == false);
  TEST_CHECK(state.active_mode == OS_TIMER_MODE_ONESHOT);
  TEST_CHECK(state.event_count == 2u);
  TEST_CHECK(os_timer_wait(t, &ev, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(ev.value == 2u);

  /* Start failure rolls back running and increments error_count */
  hw_mut.fail_next_start = true;
  res = os_timer_start_periodic(t, UINT64_C(10000));
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_timer_result_detail(res) == OS_TIMER_ERR_PERIOD_RANGE);
  TEST_CHECK(os_timer_get_state(t, &state).code == OS_OK);
  TEST_CHECK(state.running == false && state.error_count == 1u);

  /* Immutable Counter gate */
  TEST_CHECK(os_timer_open_device(&desc_fix, &t_fix).code == OS_OK);
  res = os_timer_set_period_ns(t_fix, UINT64_C(500000));
  TEST_CHECK(res.code == OS_PERMISSION_DENIED &&
             os_timer_result_detail(res) == OS_TIMER_ERR_IMMUTABLE);
  res = os_timer_start_periodic(t_fix, UINT64_C(500000));
  TEST_CHECK(res.code == OS_PERMISSION_DENIED &&
             os_timer_result_detail(res) == OS_TIMER_ERR_IMMUTABLE);
  res = os_timer_start_oneshot(t_fix, UINT64_C(500000));
  TEST_CHECK(res.code == OS_PERMISSION_DENIED &&
             os_timer_result_detail(res) == OS_TIMER_ERR_IMMUTABLE);
  TEST_CHECK(os_timer_start(t_fix).code == OS_OK);
  TEST_CHECK(os_timer_close(t_fix, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Stale handle rejected after close */
  TEST_CHECK(os_timer_close(t, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_timer_start(t).code == OS_NOT_FOUND);
  TEST_CHECK(hw_mut.close_calls == 1u);

  os_timer_family_reset();
  return 0;
}

/* =========================================================================
 * Test 3: Encoder 3-Checkpoint 64-bit Wrap, Jitter Immunity, X1 Floor-Div-2
 * =========================================================================
 */

static int test_encoder_mode(void)
{
  os_device_desc desc_x4, desc_x1;
  os_timer_dev st_x4, st_x1;
  os_timer_family_config_t fcfg_x4, fcfg_x1;
  mock_timer_hw hw_x4, hw_x1;
  os_timer enc4 = OS_TIMER_INVALID;
  os_timer enc1 = OS_TIMER_INVALID;
  os_timer_encoder_sample smp;
  os_result res;
  int i;

  os_timer_family_reset();
  init_encoder_dev(&desc_x4, &st_x4, &fcfg_x4, &hw_x4, "enc4", OS_TIMER_ENCODER_X4);
  init_encoder_dev(&desc_x1, &st_x1, &fcfg_x1, &hw_x1, "enc1", OS_TIMER_ENCODER_X1);
  TEST_CHECK(os_timer_register_device(&desc_x4, &hw_x4.base).code == OS_OK);
  TEST_CHECK(os_timer_register_device(&desc_x1, &hw_x1.base).code == OS_OK);

  TEST_CHECK(os_timer_open_device(&desc_x4, &enc4).code == OS_OK);
  TEST_CHECK(os_timer_start(enc4).code == OS_OK);

  /* Forward > 2 full 16-bit wraps (+150000 counts) */
  mock_enc_step(&hw_x4, 150000);
  TEST_CHECK(os_timer_encoder_read(enc4, &smp).code == OS_OK);
  TEST_CHECK(smp.position == 150000);
  TEST_CHECK(smp.direction == OS_TIMER_DIR_UP);
  TEST_CHECK(smp.wraps == 2);
  TEST_CHECK(smp.overflow_irqs >= 2u);

  /* Reverse across 0 into negative (-300000 -> net -150000) */
  mock_enc_step(&hw_x4, -300000);
  TEST_CHECK(os_timer_encoder_read(enc4, &smp).code == OS_OK);
  TEST_CHECK(smp.position == -150000);
  TEST_CHECK(smp.direction == OS_TIMER_DIR_DOWN);
  TEST_CHECK(smp.wraps == -2);

  /* Rapid oscillation across 0x0000 <-> 0xFFFF boundary: zero drift! */
  mock_enc_step(&hw_x4, -(int32_t)smp.raw_counter);
  TEST_CHECK(os_timer_encoder_read(enc4, &smp).code == OS_OK);
  int64_t pos_before_jitter = smp.position;
  for (i = 0; i < 50; i++)
    {
      mock_enc_step(&hw_x4, -5);
      mock_enc_step(&hw_x4, 5);
    }
  TEST_CHECK(os_timer_encoder_read(enc4, &smp).code == OS_OK);
  TEST_CHECK(smp.position == pos_before_jitter);

  /* Lossless hot reset */
  TEST_CHECK(os_timer_encoder_reset(enc4, 1000).code == OS_OK);
  TEST_CHECK(os_timer_encoder_read(enc4, &smp).code == OS_OK);
  TEST_CHECK(smp.position == 1000);
  mock_enc_step(&hw_x4, -250);
  TEST_CHECK(os_timer_encoder_read(enc4, &smp).code == OS_OK);
  TEST_CHECK(smp.position == 750);

  /* X1 floor-div-2 & INT64_MIN/2 bounds */
  TEST_CHECK(os_timer_open_device(&desc_x1, &enc1).code == OS_OK);
  TEST_CHECK(os_timer_start(enc1).code == OS_OK);
  mock_enc_step(&hw_x1, -1);
  TEST_CHECK(os_timer_encoder_read(enc1, &smp).code == OS_OK);
  TEST_CHECK(smp.position == -1);
  mock_enc_step(&hw_x1, -1);
  TEST_CHECK(os_timer_encoder_read(enc1, &smp).code == OS_OK);
  TEST_CHECK(smp.position == -1);
  mock_enc_step(&hw_x1, -1);
  TEST_CHECK(os_timer_encoder_read(enc1, &smp).code == OS_OK);
  TEST_CHECK(smp.position == -2);

  res = os_timer_encoder_reset(enc1, (INT64_MIN / 2) - 1);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_timer_encoder_reset(enc1, INT64_MIN / 2).code == OS_OK);
  TEST_CHECK(os_timer_encoder_read(enc1, &smp).code == OS_OK);
  TEST_CHECK(smp.position == INT64_MIN / 2);

  TEST_CHECK(os_timer_close(enc4, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_timer_close(enc1, OS_DEADLINE_MS(500)).code == OS_OK);
  os_timer_family_reset();
  return 0;
}

/* =========================================================================
 * Test 4: Input Capture Mode (Read/Wait/Overcapture/No-Sample/Abort)
 * =========================================================================
 */

static int test_capture_mode(void)
{
  os_device_desc desc;
  os_timer_dev storage;
  os_timer_family_config_t fcfg;
  mock_timer_hw hw;
  os_timer cap = OS_TIMER_INVALID;
  os_timer_capture_sample raw_s;
  os_timer_capture_sample out_s;
  os_result res;

  os_timer_family_reset();
  init_capture_dev(&desc, &storage, &fcfg, &hw, "cap0", OS_TIMER_CAPTURE_PWM_INPUT);
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_timer_open_device(&desc, &cap).code == OS_OK);
  TEST_CHECK(os_timer_start(cap).code == OS_OK);

  /* Before any capture -> OS_UNAVAILABLE + NO_CAPTURE */
  res = os_timer_capture_read(cap, &out_s);
  TEST_CHECK(res.code == OS_UNAVAILABLE &&
             os_timer_result_detail(res) == OS_TIMER_ERR_NO_CAPTURE);
  TEST_CHECK(out_s.seq == 0u);

  /* Overflow + capture + overcapture stamped by timer.c */
  os_timer_hw_notify_overflow(&hw.base, 0u);
  memset(&raw_s, 0, sizeof(raw_s));
  raw_s.period_ticks = 1000u;
  raw_s.period_ns = 1000000u;
  raw_s.pulse_ticks = 250u;
  raw_s.pulse_ns = 250000u;
  raw_s.duty_ppm = 250000u;
  os_timer_hw_notify_capture(&hw.base, &raw_s, true);

  TEST_CHECK(os_timer_capture_read(cap, &out_s).code == OS_OK);
  TEST_CHECK(out_s.seq == 1u &&
             out_s.overflow_count == 1u &&
             out_s.overcapture_count == 1u &&
             out_s.duty_ppm == 250000u);

  /* capture_wait consumes unseen sample immediately, then times out */
  TEST_CHECK(os_timer_capture_wait(cap, &out_s, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(out_s.seq == 1u);
  TEST_CHECK(os_timer_capture_wait(cap, &out_s, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);

  /* Blocking capture_wait woken by ISR capture notify */
  {
    waiter_thread_arg warg;
    memset(&warg, 0, sizeof(warg));
    warg.handle = cap;
    warg.deadline = OS_DEADLINE_MS(2000);
    warg.is_capture = true;
#ifdef _WIN32
    HANDLE th = CreateThread(NULL, 0, waiter_thread_fn, &warg, 0, NULL);
    TEST_CHECK(th != NULL);
    Sleep(30);
    raw_s.duty_ppm = 500000u;
    os_timer_hw_notify_capture(&hw.base, &raw_s, false);
    TEST_CHECK(WaitForSingleObject(th, 2000) == WAIT_OBJECT_0);
    CloseHandle(th);
#else
    pthread_t th;
    TEST_CHECK(pthread_create(&th, NULL, waiter_thread_fn, &warg) == 0);
    os_typed_sleep_us(30000u);
    raw_s.duty_ppm = 500000u;
    os_timer_hw_notify_capture(&hw.base, &raw_s, false);
    TEST_CHECK(pthread_join(th, NULL) == 0);
#endif
    TEST_CHECK(warg.res.code == OS_OK &&
               warg.cap.seq == 2u &&
               warg.cap.duty_ppm == 500000u &&
               warg.cap.overcapture_count == 1u);
  }

  TEST_CHECK(os_timer_close(cap, OS_DEADLINE_MS(500)).code == OS_OK);
  os_timer_family_reset();
  return 0;
}

/* =========================================================================
 * Test 5: Cross-Mode Fail-Closed Gate & ISR Context Gate
 * =========================================================================
 */

static void dummy_on_event(os_timer_listener *self, const os_timer_event *ev)
{
  (void)self;
  (void)ev;
}

static int test_mode_and_isr_gates(void)
{
  os_device_desc d_cnt, d_enc, d_cap;
  os_timer_dev s_cnt, s_enc, s_cap;
  os_timer_family_config_t fc_cnt, fc_enc, fc_cap;
  mock_timer_hw h_cnt, h_enc, h_cap;
  os_timer t_cnt = OS_TIMER_INVALID;
  os_timer t_enc = OS_TIMER_INVALID;
  os_timer t_cap = OS_TIMER_INVALID;
  os_timer_encoder_sample esmp;
  os_timer_capture_sample csmp;
  os_timer_event ev;
  os_timer_info info;
  os_timer_state state;
  os_timer_listener lst = { .on_event = dummy_on_event };
  uint64_t ticks = 0u;
  os_result res;

  os_timer_family_reset();
  init_counter_dev(&d_cnt, &s_cnt, &fc_cnt, &h_cnt, "c0", true);
  init_encoder_dev(&d_enc, &s_enc, &fc_enc, &h_enc, "e0", OS_TIMER_ENCODER_X4);
  init_capture_dev(&d_cap, &s_cap, &fc_cap, &h_cap, "p0", OS_TIMER_CAPTURE_EDGE);

  TEST_CHECK(os_timer_register_device(&d_cnt, &h_cnt.base).code == OS_OK);
  TEST_CHECK(os_timer_register_device(&d_enc, &h_enc.base).code == OS_OK);
  TEST_CHECK(os_timer_register_device(&d_cap, &h_cap.base).code == OS_OK);

  TEST_CHECK(os_timer_open_device(&d_cnt, &t_cnt).code == OS_OK);
  TEST_CHECK(os_timer_open_device(&d_enc, &t_enc).code == OS_OK);
  TEST_CHECK(os_timer_open_device(&d_cap, &t_cap).code == OS_OK);

  /* Counter cross-mode rejection */
  res = os_timer_encoder_read(t_cnt, &esmp);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);
  res = os_timer_encoder_reset(t_cnt, 0);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);
  res = os_timer_capture_read(t_cnt, &csmp);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);
  res = os_timer_capture_wait(t_cnt, &csmp, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);
  res = os_timer_set_listener(t_cnt, &lst, OS_TIMER_EV_CAPTURE);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);

  /* Encoder cross-mode rejection */
  res = os_timer_start_periodic(t_enc, 1000u);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);
  res = os_timer_set_period_ns(t_enc, 1000u);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);
  res = os_timer_wait(t_enc, &ev, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);
  res = os_timer_capture_read(t_enc, &csmp);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);
  res = os_timer_set_listener(t_enc, &lst, OS_TIMER_EV_EXPIRE);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);

  /* Capture cross-mode rejection */
  res = os_timer_start_oneshot(t_cap, 1000u);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);
  res = os_timer_encoder_read(t_cap, &esmp);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);
  res = os_timer_wait(t_cap, &ev, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);
  res = os_timer_set_listener(t_cap, &lst, OS_TIMER_EV_EXPIRE);
  TEST_CHECK(res.code == OS_UNSUPPORTED && os_timer_result_detail(res) == OS_TIMER_ERR_MODE_MISMATCH);

  /* Unified listener mask rules (C3-P2-10): (non-NULL, 0) detaches cleanly */
  TEST_CHECK(os_timer_set_listener(t_cnt, &lst, 0u).code == OS_OK);
  TEST_CHECK(os_timer_set_listener(t_cnt, &lst, (1u << 16)).code == OS_INVALID_ARGUMENT);

  /* ISR context gate */
  {
    os_timer tmp = t_cnt;
    g_host_in_isr = true;
    TEST_CHECK(os_timer_open_device(&d_cnt, &tmp).code == OS_INVALID_CONTEXT);
    TEST_CHECK(tmp.v == 0u);
    TEST_CHECK(os_timer_open_device(NULL, NULL).code == OS_INVALID_CONTEXT);
    TEST_CHECK(os_timer_open(NULL, NULL).code == OS_INVALID_CONTEXT);
    TEST_CHECK(os_timer_open_path(NULL, NULL).code == OS_INVALID_CONTEXT);
  }
  TEST_CHECK(os_timer_close(t_cnt, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_timer_start(t_cnt).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_timer_stop(t_cnt).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_timer_set_period_ns(t_cnt, 1000u).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_timer_set_listener(t_cnt, &lst, OS_TIMER_EV_EXPIRE).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_timer_wait(t_cnt, &ev, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_timer_encoder_reset(t_enc, 0).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_timer_capture_wait(t_cap, &csmp, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);

  /* ISR-safe APIs MUST succeed */
  TEST_CHECK(os_timer_get_info(t_cnt, &info).code == OS_OK);
  TEST_CHECK(os_timer_get_state(t_cnt, &state).code == OS_OK);
  TEST_CHECK(os_timer_get_counter(t_cnt, &ticks, NULL).code == OS_OK);
  TEST_CHECK(os_timer_encoder_read(t_enc, &esmp).code == OS_OK);
  TEST_CHECK(os_timer_abort(t_cnt).code == OS_OK);
  g_host_in_isr = false;

  /* Close propagates backend stop failure and fails closed (session stays open) */
  TEST_CHECK(os_timer_start(t_cnt).code == OS_OK);
  h_cnt.fail_next_stop = true;
  TEST_CHECK(os_timer_close(t_cnt, OS_DEADLINE_MS(500)).code == OS_IO_ERROR);
  {
    os_timer dup = OS_TIMER_INVALID;
    TEST_CHECK(os_timer_open_device(&d_cnt, &dup).code == OS_BUSY);
  }
  TEST_CHECK(os_timer_get_state(t_cnt, &state).code == OS_OK);
  TEST_CHECK(state.running && state.error_count >= 1u);
  TEST_CHECK(os_timer_close(t_cnt, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_timer_open_device(&d_cnt, &t_cnt).code == OS_OK);
  TEST_CHECK(os_timer_close(t_cnt, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_timer_close(t_enc, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_timer_close(t_cap, OS_DEADLINE_MS(500)).code == OS_OK);
  os_timer_family_reset();
  return 0;
}

/* =========================================================================
 * Test 6: Close Timeout Rollback (Restores Listener) & Listener Drain Stress
 * =========================================================================
 */

typedef struct blocking_listener_ctx
{
  os_timer_listener base;
  sem_t             entered;
  sem_t             release;
  volatile uint32_t calls;
  bool              should_block;
} blocking_listener_ctx;

static void blocking_on_event(os_timer_listener *self, const os_timer_event *ev)
{
  blocking_listener_ctx *ctx =
    OS_CONTAINER_OF(self, blocking_listener_ctx, base);
  (void)ev;
  ctx->calls++;
  if (ctx->should_block)
    {
      (void)nxsem_post(&ctx->entered);
      (void)nxsem_wait_uninterruptible(&ctx->release);
    }
}

typedef struct isr_fire_arg
{
  mock_timer_hw *hw;
  volatile bool  stop_flag;
} isr_fire_arg;

#ifdef _WIN32
static DWORD WINAPI single_isr_thread(LPVOID p)
#else
static void *single_isr_thread(void *p)
#endif
{
  mock_timer_hw *hw = (mock_timer_hw *)p;
  os_timer_hw_notify_expire(&hw->base, false);
#ifdef _WIN32
  return 0;
#else
  return NULL;
#endif
}

#ifdef _WIN32
static DWORD WINAPI stress_isr_thread(LPVOID p)
#else
static void *stress_isr_thread(void *p)
#endif
{
  isr_fire_arg *arg = (isr_fire_arg *)p;
  while (!arg->stop_flag)
    {
      os_timer_hw_notify_expire(&arg->hw->base, false);
    }
#ifdef _WIN32
  return 0;
#else
  return NULL;
#endif
}

static int test_listener_and_close_rollback(void)
{
  os_device_desc desc;
  os_timer_dev storage;
  os_timer_family_config_t fcfg;
  mock_timer_hw hw;
  os_timer t = OS_TIMER_INVALID;
  blocking_listener_ctx lctx;
  os_timer_state state;
  int i;

  os_timer_family_reset();
  init_counter_dev(&desc, &storage, &fcfg, &hw, "tim_cb", true);
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_timer_open_device(&desc, &t).code == OS_OK);
  TEST_CHECK(os_timer_start(t).code == OS_OK);

  memset(&lctx, 0, sizeof(lctx));
  lctx.base.on_event = blocking_on_event;
  lctx.should_block = true;
  TEST_CHECK(nxsem_init(&lctx.entered, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&lctx.release, 0, 0) == 0);

  TEST_CHECK(os_timer_set_listener(t, &lctx.base, OS_TIMER_EV_EXPIRE).code == OS_OK);
  TEST_CHECK(os_timer_get_state(t, &state).code == OS_OK && state.listener_bound == true);

  /* Trigger ISR callback that blocks inside on_event; close(IMMEDIATE) must
   * return OS_TIMEOUT and cleanly roll back both session.closing and listener!
   */
  {
#ifdef _WIN32
    HANDLE th = CreateThread(NULL, 0, single_isr_thread, &hw, 0, NULL);
    TEST_CHECK(th != NULL);
#else
    pthread_t th;
    TEST_CHECK(pthread_create(&th, NULL, single_isr_thread, &hw) == 0);
#endif
    TEST_CHECK(nxsem_wait_uninterruptible(&lctx.entered) == 0);
    TEST_CHECK(os_timer_close(t, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);

    /* Release callback and verify listener is still intact */
    lctx.should_block = false;
    TEST_CHECK(nxsem_post(&lctx.release) == 0);
#ifdef _WIN32
    TEST_CHECK(WaitForSingleObject(th, 2000) == WAIT_OBJECT_0);
    CloseHandle(th);
#else
    TEST_CHECK(pthread_join(th, NULL) == 0);
#endif
    TEST_CHECK(os_timer_get_state(t, &state).code == OS_OK && state.listener_bound == true);
    os_timer_hw_notify_expire(&hw.base, false);
    TEST_CHECK(lctx.calls == 2u);
  }

  /* Concurrent Detach-Drain-Install stress under ASan (heap-allocated listener
   * freed immediately after set_listener(NULL) to catch any UAF!)
   */
  {
    isr_fire_arg sarg;
    sarg.hw = &hw;
    sarg.stop_flag = false;
#ifdef _WIN32
    HANDLE th = CreateThread(NULL, 0, stress_isr_thread, &sarg, 0, NULL);
    TEST_CHECK(th != NULL);
#else
    pthread_t th;
    TEST_CHECK(pthread_create(&th, NULL, stress_isr_thread, &sarg) == 0);
#endif
    for (i = 0; i < 64; i++)
      {
        blocking_listener_ctx *dyn =
          (blocking_listener_ctx *)calloc(1u, sizeof(*dyn));
        TEST_CHECK(dyn != NULL);
        dyn->base.on_event = blocking_on_event;
        dyn->should_block = false;
        TEST_CHECK(os_timer_set_listener(t, &dyn->base, OS_TIMER_EV_EXPIRE).code == OS_OK);
        TEST_CHECK(os_timer_set_listener(t, NULL, 0u).code == OS_OK);
        free(dyn);
      }
    sarg.stop_flag = true;
#ifdef _WIN32
    TEST_CHECK(WaitForSingleObject(th, 2000) == WAIT_OBJECT_0);
    CloseHandle(th);
#else
    TEST_CHECK(pthread_join(th, NULL) == 0);
#endif
  }

  (void)nxsem_destroy(&lctx.entered);
  (void)nxsem_destroy(&lctx.release);

  /* Family reset while open + running + waiter blocked */
  {
    waiter_thread_arg warg;
    memset(&warg, 0, sizeof(warg));
    warg.handle = t;
    warg.deadline = OS_DEADLINE_MS(2000);
#ifdef _WIN32
    HANDLE th = CreateThread(NULL, 0, waiter_thread_fn, &warg, 0, NULL);
    TEST_CHECK(th != NULL);
    Sleep(30);
    os_timer_family_reset();
    TEST_CHECK(WaitForSingleObject(th, 2000) == WAIT_OBJECT_0);
    CloseHandle(th);
#else
    pthread_t th;
    TEST_CHECK(pthread_create(&th, NULL, waiter_thread_fn, &warg) == 0);
    os_typed_sleep_us(30000u);
    os_timer_family_reset();
    TEST_CHECK(pthread_join(th, NULL) == 0);
#endif
    TEST_CHECK(warg.res.code == OS_CANCELLED || warg.res.code == OS_OK);
    TEST_CHECK(hw.stop_calls >= 1u && hw.close_calls == 1u);
    TEST_CHECK(hw.base.owner == NULL);
  }

  return 0;
}

/* =========================================================================
 * Wave 3C Helpers & Regressions ([T-W3-TMR-1], [T-W3-TMR-2])
 * =========================================================================
 */

#ifdef _WIN32
typedef HANDLE tmr_thread_t;
typedef DWORD tmr_thread_ret_t;
#  define TMR_THREAD_CALL WINAPI
#  define TMR_THREAD_RET0 0u

static bool tmr_thread_spawn(tmr_thread_t *t,
                             LPTHREAD_START_ROUTINE fn,
                             void *arg)
{
  *t = CreateThread(NULL, 0u, fn, arg, 0u, NULL);
  return *t != NULL;
}

static bool tmr_thread_join(tmr_thread_t t)
{
  DWORD r = WaitForSingleObject(t, 5000u);
  CloseHandle(t);
  return r == WAIT_OBJECT_0;
}

static void tmr_sleep_ms(uint32_t ms)
{
  Sleep(ms);
}
#else
typedef pthread_t tmr_thread_t;
typedef void *tmr_thread_ret_t;
#  define TMR_THREAD_CALL
#  define TMR_THREAD_RET0 NULL

static bool tmr_thread_spawn(tmr_thread_t *t, void *(*fn)(void *), void *arg)
{
  return pthread_create(t, NULL, fn, arg) == 0;
}

static bool tmr_thread_join(tmr_thread_t t)
{
  return pthread_join(t, NULL) == 0;
}

static void tmr_sleep_ms(uint32_t ms)
{
  os_typed_sleep_us(ms * 1000u);
}
#endif

static bool tmr_wait_true(const atomic_bool *flag, uint32_t timeout_ms)
{
  uint32_t i;

  for (i = 0u; i < timeout_ms; i++)
    {
      if (atomic_load(flag))
        {
          return true;
        }
      tmr_sleep_ms(1u);
    }
  return atomic_load(flag);
}

typedef struct tmr_start_ctx
{
  os_timer  handle;
  os_result res;
} tmr_start_ctx;

static tmr_thread_ret_t TMR_THREAD_CALL tmr_start_worker(void *arg)
{
  tmr_start_ctx *ctx = (tmr_start_ctx *)arg;
  ctx->res = os_timer_start(ctx->handle);
  return TMR_THREAD_RET0;
}

typedef struct tmr_reset_ctx
{
  atomic_bool started;
  atomic_bool done;
  uint32_t    inject_ecanceled;
  uint32_t    worker_hits;
} tmr_reset_ctx;

static tmr_thread_ret_t TMR_THREAD_CALL tmr_reset_worker(void *arg)
{
  tmr_reset_ctx *ctx = (tmr_reset_ctx *)arg;

  host_fault_inject_reset();
  if (ctx->inject_ecanceled > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_ecanceled);
    }
  atomic_store(&ctx->started, true);
  os_timer_family_reset();
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  atomic_store(&ctx->done, true);
  return TMR_THREAD_RET0;
}

typedef struct tmr_set_lst_ctx
{
  os_timer           handle;
  os_timer_listener *listener;
  uint32_t           mask;
  atomic_bool        started;
  atomic_bool        done;
  os_result          res;
} tmr_set_lst_ctx;

static tmr_thread_ret_t TMR_THREAD_CALL tmr_set_lst_worker(void *arg)
{
  tmr_set_lst_ctx *ctx = (tmr_set_lst_ctx *)arg;

  atomic_store(&ctx->started, true);
  ctx->res = os_timer_set_listener(ctx->handle, ctx->listener, ctx->mask);
  atomic_store(&ctx->done, true);
  return TMR_THREAD_RET0;
}

typedef struct tmr_close_ctx
{
  os_timer    handle;
  os_deadline deadline;
  uint32_t    inject_wait_cnt;
  uint32_t    worker_hits;
  atomic_bool started;
  atomic_bool done;
  os_result   res;
} tmr_close_ctx;

static tmr_thread_ret_t TMR_THREAD_CALL tmr_close_worker(void *arg)
{
  tmr_close_ctx *ctx = (tmr_close_ctx *)arg;

  host_fault_inject_reset();
  if (ctx->inject_wait_cnt > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_wait_cnt);
    }
  atomic_store(&ctx->started, true);
  ctx->res = os_timer_close(ctx->handle, ctx->deadline);
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  atomic_store(&ctx->done, true);
  return TMR_THREAD_RET0;
}

typedef struct tmr_fault_wait_ctx
{
  os_timer    handle;
  os_deadline deadline;
  int         sem_init_err;
  int         sem_wait_err;
  uint32_t    worker_init_hits;
  uint32_t    worker_wait_hits;
  atomic_bool started;
  os_result   res;
} tmr_fault_wait_ctx;

static tmr_thread_ret_t TMR_THREAD_CALL tmr_fault_wait_worker(void *arg)
{
  tmr_fault_wait_ctx *ctx = (tmr_fault_wait_ctx *)arg;
  os_timer_event ev;

  memset(&ev, 0, sizeof(ev));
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
  ctx->res = os_timer_wait(ctx->handle, &ev, ctx->deadline);
  ctx->worker_init_hits = host_fault_inject_sem_init_hits();
  ctx->worker_wait_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TMR_THREAD_RET0;
}

/* [T-W3-TMR-1]: set_listener returns consistent OS_UNAVAILABLE during
 * family_reset Pass 1 (both attach & detach via os_typed_reg_set_listener)
 * and OS_UNAVAILABLE (reset) vs OS_CANCELLED (close) post-drain, and
 * set_listener is never blocked by ctrl_lock.
 */
static int test_w3_tmr1_reset_cancel_and_listener_semantics(void)
{
  os_device_desc desc;
  os_timer_dev storage;
  os_timer_family_config_t fcfg;
  mock_timer_hw hw;
  os_timer t = OS_TIMER_INVALID;
  os_timer_listener lst_aux;
  os_result res;

  lst_aux.on_event = dummy_on_event;

  /* Part A: set_listener must NOT block on ctrl_lock held by slow start() */
  os_timer_family_reset();
  init_counter_dev(&desc, &storage, &fcfg, &hw, "tim_t1a", true);
  hw.fail_next_open = true;
  hw.domain0_next_open = true;
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_OK);
  res = os_timer_open_device(&desc, &t);
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_TIMER);

  TEST_CHECK(os_timer_open_device(&desc, &t).code == OS_OK);
  hw.hold_in_start = true;
  atomic_store(&hw.in_start, false);
  atomic_store(&hw.release_start, false);

  {
    tmr_start_ctx sctx;
    tmr_thread_t th;

    sctx.handle = t;
    sctx.res = OS_RESULT_OK;
    TEST_CHECK(tmr_thread_spawn(&th, tmr_start_worker, &sctx));
    TEST_CHECK(tmr_wait_true(&hw.in_start, 1000u));

    /* ctrl_lock is held inside mock_start(); set_listener must return immediately */
    TEST_CHECK(os_timer_set_listener(t, &lst_aux, OS_TIMER_EV_EXPIRE).code == OS_OK);
    TEST_CHECK(os_timer_set_listener(t, NULL, 0u).code == OS_OK);

    atomic_store(&hw.release_start, true);
    TEST_CHECK(tmr_thread_join(th));
    TEST_CHECK(sctx.res.code == OS_OK);
  }
  TEST_CHECK(os_timer_close(t, OS_DEADLINE_MS(500)).code == OS_OK);
  os_timer_family_reset();

  /* Part B: family_reset Pass 1 keeps reg visible -> set_listener(non-NULL)
   * classifies resetting session as OS_UNAVAILABLE (matching detach);
   * set_listener(NULL) drains in-flight callback and returns OS_UNAVAILABLE.
   */
  {
    blocking_listener_ctx lctx;
    tmr_reset_ctx rctx;
    tmr_set_lst_ctx det;
    tmr_thread_t t_isr;
    tmr_thread_t t_rst;
    tmr_thread_t t_det;

    init_counter_dev(&desc, &storage, &fcfg, &hw, "tim_t1b", true);
    TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_timer_open_device(&desc, &t).code == OS_OK);
    TEST_CHECK(os_timer_start(t).code == OS_OK);

    memset(&lctx, 0, sizeof(lctx));
    lctx.base.on_event = blocking_on_event;
    lctx.should_block = true;
    TEST_CHECK(nxsem_init(&lctx.entered, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&lctx.release, 0, 0) == 0);
    TEST_CHECK(os_timer_set_listener(t, &lctx.base, OS_TIMER_EV_EXPIRE).code == OS_OK);

    TEST_CHECK(tmr_thread_spawn(&t_isr, single_isr_thread, &hw));
    TEST_CHECK(nxsem_wait_uninterruptible(&lctx.entered) == 0);

    memset(&rctx, 0, sizeof(rctx));
    TEST_CHECK(tmr_thread_spawn(&t_rst, tmr_reset_worker, &rctx));
    TEST_CHECK(tmr_wait_true(&rctx.started, 1000u));
    tmr_sleep_ms(15u);
    TEST_CHECK(!atomic_load(&rctx.done));

    /* Unified os_typed_reg_set_listener contract: reset Pass 1 -> OS_UNAVAILABLE */
    res = os_timer_set_listener(t, &lst_aux, OS_TIMER_EV_EXPIRE);
    TEST_CHECK(res.code == OS_UNAVAILABLE && res.domain == OS_DOMAIN_TIMER);

    /* Concurrent detach must block until callback exits, then return OS_UNAVAILABLE */
    memset(&det, 0, sizeof(det));
    det.handle = t;
    det.listener = NULL;
    det.mask = 0u;
    TEST_CHECK(tmr_thread_spawn(&t_det, tmr_set_lst_worker, &det));
    TEST_CHECK(tmr_wait_true(&det.started, 1000u));
    tmr_sleep_ms(10u);
    TEST_CHECK(!atomic_load(&det.done));

    TEST_CHECK(nxsem_post(&lctx.release) == 0);
    TEST_CHECK(tmr_thread_join(t_isr));
    TEST_CHECK(tmr_thread_join(t_det));
    TEST_CHECK(tmr_thread_join(t_rst));
    TEST_CHECK(det.res.code == OS_UNAVAILABLE);

    (void)nxsem_destroy(&lctx.entered);
    (void)nxsem_destroy(&lctx.release);
  }

  /* Part C: [W3-TMR-P3-2] post-drain error code in set_listener returns
   * OS_UNAVAILABLE on family_reset and OS_CANCELLED on close.
   */
  {
    int mode;

    for (mode = 0; mode < 2; mode++)
      {
        blocking_listener_ctx lctx;
        tmr_set_lst_ctx upd;
        tmr_reset_ctx rctx;
        tmr_close_ctx cctx;
        tmr_thread_t t_isr;
        tmr_thread_t t_upd;
        tmr_thread_t t_td;

        init_counter_dev(&desc, &storage, &fcfg, &hw, "tim_t1c", true);
        TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_OK);
        TEST_CHECK(os_timer_open_device(&desc, &t).code == OS_OK);
        TEST_CHECK(os_timer_start(t).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.base.on_event = blocking_on_event;
        lctx.should_block = true;
        TEST_CHECK(nxsem_init(&lctx.entered, 0, 0) == 0);
        TEST_CHECK(nxsem_init(&lctx.release, 0, 0) == 0);
        TEST_CHECK(os_timer_set_listener(t, &lctx.base, OS_TIMER_EV_EXPIRE).code == OS_OK);

        TEST_CHECK(tmr_thread_spawn(&t_isr, single_isr_thread, &hw));
        TEST_CHECK(nxsem_wait_uninterruptible(&lctx.entered) == 0);

        /* Enter set_listener first so it blocks inside drain_locked */
        memset(&upd, 0, sizeof(upd));
        upd.handle = t;
        upd.listener = &lst_aux;
        upd.mask = OS_TIMER_EV_EXPIRE;
        TEST_CHECK(tmr_thread_spawn(&t_upd, tmr_set_lst_worker, &upd));
        TEST_CHECK(tmr_wait_true(&upd.started, 1000u));
        tmr_sleep_ms(15u);
        TEST_CHECK(!atomic_load(&upd.done));

        if (mode == 0)
          {
            memset(&rctx, 0, sizeof(rctx));
            TEST_CHECK(tmr_thread_spawn(&t_td, tmr_reset_worker, &rctx));
            TEST_CHECK(tmr_wait_true(&rctx.started, 1000u));
          }
        else
          {
            memset(&cctx, 0, sizeof(cctx));
            cctx.handle = t;
            cctx.deadline = OS_DEADLINE_MS(2000);
            TEST_CHECK(tmr_thread_spawn(&t_td, tmr_close_worker, &cctx));
            TEST_CHECK(tmr_wait_true(&cctx.started, 1000u));
          }
        tmr_sleep_ms(15u);

        TEST_CHECK(nxsem_post(&lctx.release) == 0);
        TEST_CHECK(tmr_thread_join(t_isr));
        TEST_CHECK(tmr_thread_join(t_upd));
        TEST_CHECK(tmr_thread_join(t_td));

        if (mode == 0)
          {
            TEST_CHECK(upd.res.code == OS_UNAVAILABLE);
          }
        else
          {
            TEST_CHECK(upd.res.code == OS_CANCELLED);
            TEST_CHECK(cctx.res.code == OS_OK);
            os_timer_family_reset();
          }

        (void)nxsem_destroy(&lctx.entered);
        (void)nxsem_destroy(&lctx.release);
      }
  }

  return 0;
}

typedef struct tmr_open_close_ctx
{
  const os_device_desc *desc;
  os_timer              handle;
  bool                  do_open;
  atomic_bool           started;
  os_result             res;
} tmr_open_close_ctx;

static tmr_thread_ret_t TMR_THREAD_CALL tmr_open_close_worker(void *arg)
{
  tmr_open_close_ctx *ctx = (tmr_open_close_ctx *)arg;

  atomic_store(&ctx->started, true);
  if (ctx->do_open)
    {
      os_timer h2 = OS_TIMER_INVALID;
      ctx->res = os_timer_open_device(ctx->desc, &h2);
      if (ctx->res.code == OS_OK)
        {
          (void)os_timer_close(h2, OS_DEADLINE_MS(100));
        }
    }
  else
    {
      ctx->res = os_timer_close(ctx->handle, OS_DEADLINE_MS(50));
    }
  return TMR_THREAD_RET0;
}

/* [T-W3-TMR-2]: Concurrent open/close/wait/reset drain without lifecycle_inflight,
 * close rollback under worker-thread TLS -ECANCELED, and wait -ENOMEM fault inject.
 */
static int test_w3_tmr2_concurrent_lifecycle_and_fault_inject(void)
{
  os_device_desc desc;
  os_timer_dev storage;
  os_timer_family_config_t fcfg;
  mock_timer_hw hw;
  os_timer t = OS_TIMER_INVALID;
  os_timer_event ev;
  os_timer_state st;
  uint32_t round;
  uint32_t total_wait_hits = 0u;

  /* Part A: Worker-thread TLS sem_init_err(-ENOMEM) & sem_wait_err(-ECANCELED) */
  os_timer_family_reset();
  init_counter_dev(&desc, &storage, &fcfg, &hw, "tim_t2a", true);
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_timer_open_device(&desc, &t).code == OS_OK);
  TEST_CHECK(os_timer_start(t).code == OS_OK);

  {
    tmr_fault_wait_ctx fw;
    tmr_thread_t th;

    memset(&fw, 0, sizeof(fw));
    fw.handle = t;
    fw.deadline = OS_DEADLINE_MS(500);
    fw.sem_init_err = -ENOMEM;
    TEST_CHECK(tmr_thread_spawn(&th, tmr_fault_wait_worker, &fw));
    TEST_CHECK(tmr_thread_join(th));
    TEST_CHECK(fw.worker_init_hits > 0u);
    TEST_CHECK(fw.res.code == OS_NO_MEMORY);

    memset(&fw, 0, sizeof(fw));
    fw.handle = t;
    fw.deadline = OS_DEADLINE_MS(500);
    fw.sem_wait_err = -ECANCELED;
    TEST_CHECK(tmr_thread_spawn(&th, tmr_fault_wait_worker, &fw));
    TEST_CHECK(tmr_thread_join(th));
    TEST_CHECK(fw.worker_wait_hits > 0u);
    TEST_CHECK(fw.res.code == OS_IO_ERROR);

    /* Session stays healthy and delivers subsequent events */
    os_timer_hw_notify_expire(&hw.base, false);
    TEST_CHECK(os_timer_wait(t, &ev, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.value == 1u);
  }

  /* Part B: close() rollback under worker-thread TLS -ECANCELED, then reset */
  {
    blocking_listener_ctx lctx;
    tmr_close_ctx cctx;
    tmr_thread_t t_isr;
    tmr_thread_t t_cl;

    memset(&lctx, 0, sizeof(lctx));
    lctx.base.on_event = blocking_on_event;
    lctx.should_block = true;
    TEST_CHECK(nxsem_init(&lctx.entered, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&lctx.release, 0, 0) == 0);
    TEST_CHECK(os_timer_set_listener(t, &lctx.base, OS_TIMER_EV_EXPIRE).code == OS_OK);

    TEST_CHECK(tmr_thread_spawn(&t_isr, single_isr_thread, &hw));
    TEST_CHECK(nxsem_wait_uninterruptible(&lctx.entered) == 0);

    memset(&cctx, 0, sizeof(cctx));
    cctx.handle = t;
    cctx.deadline = OS_DEADLINE_MS(500);
    cctx.inject_wait_cnt = 1u;
    TEST_CHECK(tmr_thread_spawn(&t_cl, tmr_close_worker, &cctx));
    TEST_CHECK(tmr_thread_join(t_cl));
    TEST_CHECK(cctx.worker_hits > 0u);
    TEST_CHECK(cctx.res.code == OS_IO_ERROR);

    lctx.should_block = false;
    TEST_CHECK(nxsem_post(&lctx.release) == 0);
    TEST_CHECK(tmr_thread_join(t_isr));

    /* Rolled back to OPEN with listener preserved */
    TEST_CHECK(os_timer_get_state(t, &st).code == OS_OK && st.listener_bound);
    os_timer_family_reset();
    TEST_CHECK(hw.open_calls == hw.close_calls);
    TEST_CHECK(hw.base.owner == NULL);

    (void)nxsem_destroy(&lctx.entered);
    (void)nxsem_destroy(&lctx.release);
  }

  /* Part C: High-frequency concurrent open/close/wait/ISR/family_reset stress */
  for (round = 0u; round < 24u; round++)
    {
      tmr_fault_wait_ctx wctx;
      tmr_open_close_ctx octx;
      tmr_open_close_ctx clctx;
      tmr_reset_ctx rctx;
      tmr_thread_t tw;
      tmr_thread_t to;
      tmr_thread_t tc;
      tmr_thread_t tr;

      init_counter_dev(&desc, &storage, &fcfg, &hw, "tim_t2c", true);
      TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_OK);
      TEST_CHECK(os_timer_open_device(&desc, &t).code == OS_OK);
      TEST_CHECK(os_timer_start(t).code == OS_OK);

      memset(&wctx, 0, sizeof(wctx));
      wctx.handle = t;
      wctx.deadline = OS_DEADLINE_MS(500);
      wctx.sem_wait_err = ((round & 1u) == 0u) ? -ECANCELED : 0;

      memset(&octx, 0, sizeof(octx));
      octx.desc = &desc;
      octx.do_open = true;

      memset(&clctx, 0, sizeof(clctx));
      clctx.handle = t;
      clctx.do_open = false;

      memset(&rctx, 0, sizeof(rctx));
      rctx.inject_ecanceled = 1u;

      TEST_CHECK(tmr_thread_spawn(&tw, tmr_fault_wait_worker, &wctx));
      TEST_CHECK(tmr_wait_true(&wctx.started, 1000u));
      tmr_sleep_ms(1u);
      TEST_CHECK(tmr_thread_spawn(&to, tmr_open_close_worker, &octx));
      TEST_CHECK(tmr_thread_spawn(&tc, tmr_open_close_worker, &clctx));
      os_timer_hw_notify_expire(&hw.base, false);

      TEST_CHECK(tmr_thread_spawn(&tr, tmr_reset_worker, &rctx));
      TEST_CHECK(tmr_thread_join(tw));
      TEST_CHECK(tmr_thread_join(to));
      TEST_CHECK(tmr_thread_join(tc));
      TEST_CHECK(tmr_thread_join(tr));

      total_wait_hits += wctx.worker_wait_hits + rctx.worker_hits;
      TEST_CHECK(hw.open_calls == hw.close_calls);
      TEST_CHECK(hw.base.owner == NULL);
      TEST_CHECK(!hw.hw_open && !hw.hw_running);
    }

  TEST_CHECK(total_wait_hits > 0u);
  return 0;
}

typedef struct gb_tmr_reg_open_ctx
{
  const os_device_desc *desc;
  os_timer_backend     *hw;
  atomic_bool          *go;
  atomic_bool          *reg_done;
  os_result             reg_res;
  os_result             open_res;
  os_timer              handle;
} gb_tmr_reg_open_ctx;

static tmr_thread_ret_t TMR_THREAD_CALL gb_tmr_reg_worker(void *arg)
{
  gb_tmr_reg_open_ctx *ctx = (gb_tmr_reg_open_ctx *)arg;

  while (!atomic_load(ctx->go))
    {
    }
  ctx->reg_res = os_timer_register_device(ctx->desc, ctx->hw);
  atomic_store(ctx->reg_done, true);
  return TMR_THREAD_RET0;
}

static tmr_thread_ret_t TMR_THREAD_CALL gb_tmr_open_worker(void *arg)
{
  gb_tmr_reg_open_ctx *ctx = (gb_tmr_reg_open_ctx *)arg;
  uint32_t tries;

  while (!atomic_load(ctx->go))
    {
    }
  ctx->handle = OS_TIMER_INVALID;
  ctx->open_res = (os_result){ OS_UNAVAILABLE, OS_DOMAIN_TIMER, 0u, 0u };
  for (tries = 0u; tries < UINT32_C(200000); tries++)
    {
      bool done_before = atomic_load(ctx->reg_done);
      os_result r = os_timer_open_device(ctx->desc, &ctx->handle);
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
  return TMR_THREAD_RET0;
}

/* [GB-P3-TMR-P2-1] & [GB-P3-TMR-P2-2]:
 * - Concurrent dual-instance register + open_device never alias slot 1.
 * - Re-entrant registration returns OS_BUSY; post-reset re-registration
 *   without memset reuses session.lock via os_typed_session_reinit_locked.
 * - os_timer_family_reset() invoked in ISR context is safely rejected.
 */
static int test_gb_tmr_publish_no_slot_alias_and_isr_reset(void)
{
  static os_timer_dev s1;
  static os_timer_dev s2;
  os_device_desc d1;
  os_device_desc d2;
  os_timer_family_config_t c1;
  os_timer_family_config_t c2;
  mock_timer_hw hw1;
  mock_timer_hw hw2;
  uint32_t round;
  uint32_t concurrent_open_hits = 0u;

  os_timer_family_reset();
  init_counter_dev(&d1, &s1, &c1, &hw1, "tim_gb1", true);
  init_counter_dev(&d2, &s2, &c2, &hw2, "tim_gb2", true);

  for (round = 0u; round < 64u; round++)
    {
      atomic_bool go;
      atomic_bool reg_done1;
      atomic_bool reg_done2;
      gb_tmr_reg_open_ctx w1;
      gb_tmr_reg_open_ctx w2;
      gb_tmr_reg_open_ctx o1;
      gb_tmr_reg_open_ctx o2;
      tmr_thread_t tr1;
      tmr_thread_t tr2;
      tmr_thread_t to1;
      tmr_thread_t to2;
      os_timer_info info1;
      os_timer_info info2;
      uint16_t slot1 = 0u;
      uint16_t gen1 = 0u;
      uint16_t slot2 = 0u;
      uint16_t gen2 = 0u;

      if ((round & 1u) == 0u)
        {
          init_counter_dev(&d1, &s1, &c1, &hw1, "tim_gb1", true);
          init_counter_dev(&d2, &s2, &c2, &hw2, "tim_gb2", true);
        }
      else
        {
          /* Exercise post-reset re-register WITHOUT clearing s1/s2 storage */
          os_timer_info saved1 = hw1.base.info;
          os_timer_info saved2 = hw2.base.info;
          memset(&hw1, 0, sizeof(hw1));
          memset(&hw2, 0, sizeof(hw2));
          spin_lock_init(&hw1.lock);
          spin_lock_init(&hw2.lock);
          hw1.base.ops = &g_no_enc_ops;
          hw2.base.ops = &g_no_enc_ops;
          hw1.base.info = saved1;
          hw2.base.info = saved2;
        }

      hw1.base.info.timer_clk_hz = UINT32_C(1000000);
      hw2.base.info.timer_clk_hz = UINT32_C(2000000);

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

      TEST_CHECK(tmr_thread_spawn(&tr1, gb_tmr_reg_worker, &w1));
      TEST_CHECK(tmr_thread_spawn(&tr2, gb_tmr_reg_worker, &w2));
      TEST_CHECK(tmr_thread_spawn(&to1, gb_tmr_open_worker, &o1));
      TEST_CHECK(tmr_thread_spawn(&to2, gb_tmr_open_worker, &o2));
      atomic_store(&go, true);

      TEST_CHECK(tmr_thread_join(tr1));
      TEST_CHECK(tmr_thread_join(tr2));
      TEST_CHECK(tmr_thread_join(to1));
      TEST_CHECK(tmr_thread_join(to2));

      TEST_CHECK(w1.reg_res.code == OS_OK);
      TEST_CHECK(w2.reg_res.code == OS_OK);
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
          TEST_CHECK(os_timer_open_device(&d1, &o1.handle).code == OS_OK);
        }
      if (o2.open_res.code == OS_OK)
        {
          concurrent_open_hits++;
        }
      else
        {
          TEST_CHECK(os_timer_open_device(&d2, &o2.handle).code == OS_OK);
        }

      TEST_CHECK(os_handle_unpack(o1.handle.v, &slot1, &gen1));
      TEST_CHECK(os_handle_unpack(o2.handle.v, &slot2, &gen2));
      TEST_CHECK(slot1 != 0u && slot2 != 0u && slot1 != slot2);
      TEST_CHECK(o1.handle.v != o2.handle.v);

      /* Verify each handle routes strictly to its own instance */
      TEST_CHECK(os_timer_get_info(o1.handle, &info1).code == OS_OK);
      TEST_CHECK(os_timer_get_info(o2.handle, &info2).code == OS_OK);
      TEST_CHECK(info1.timer_clk_hz == UINT32_C(1000000));
      TEST_CHECK(info2.timer_clk_hz == UINT32_C(2000000));

      /* Re-entrant registration rejected while open, succeeds when idle (C3-P2-10) */
      TEST_CHECK(os_timer_register_device(&d1, &hw1.base).code == OS_BUSY);
      TEST_CHECK(os_timer_close(o1.handle, OS_DEADLINE_MS(200)).code == OS_OK);
      TEST_CHECK(os_timer_register_device(&d1, &hw1.base).code == OS_OK);

      /* [GB-P3-TMR-P2-2]: ISR family_reset must be ignored as a no-op */
      if (round == 0u)
        {
          os_timer_state st;
          g_host_in_isr = true;
          os_timer_family_reset();
          g_host_in_isr = false;
          TEST_CHECK(os_timer_get_state(o2.handle, &st).code == OS_OK);
          TEST_CHECK(hw2.close_calls == 0u);
          TEST_CHECK(hw2.base.owner == &s2);
        }

      TEST_CHECK(os_timer_close(o2.handle, OS_DEADLINE_MS(200)).code == OS_OK);
      os_timer_family_reset();
      TEST_CHECK(hw1.base.owner == NULL && hw2.base.owner == NULL);
    }

  TEST_CHECK(concurrent_open_hits > 0u);
  return 0;
}

typedef struct v3_tmr_lst
{
  os_timer_listener base;
  uint32_t          events;
} v3_tmr_lst;

static void v3_tmr_on_ev(os_timer_listener *self, const os_timer_event *ev)
{
  v3_tmr_lst *l = OS_CONTAINER_OF(self, v3_tmr_lst, base);
  l->events |= ev->events;
}

static int test_v3_timer_regressions(void)
{
  os_device_desc d1;
  os_device_desc d2;
  os_timer_dev s1;
  os_timer_dev s2;
  os_timer_family_config_t fcfg;
  mock_timer_hw hw;
  os_timer h = OS_TIMER_INVALID;
  os_timer_state st;
  os_timer_capture_sample smp;
  v3_tmr_lst lst;

  os_timer_family_reset();
  init_capture_dev(&d1, &s1, &fcfg, &hw, "v3_cap1", OS_TIMER_CAPTURE_PULSE_WIDTH);
  init_capture_dev(&d2, &s2, &fcfg, &hw, "v3_cap2", OS_TIMER_CAPTURE_PULSE_WIDTH);

  /* C3-P3-5: counter_bits vs WIDTH_32BIT and ENCODER vs ops parity enforced */
  hw.base.info.counter_bits = 32u;
  TEST_CHECK(os_timer_register_device(&d1, &hw.base).code == OS_INVALID_ARGUMENT);
  hw.base.info.counter_bits = 16u;
  hw.base.ops = &g_full_ops;
  TEST_CHECK(os_timer_register_device(&d1, &hw.base).code == OS_INVALID_ARGUMENT);
  hw.base.ops = &g_no_enc_ops;

  /* Duplicate hw->owner rejected with OS_BUSY */
  TEST_CHECK(os_timer_register_device(&d1, &hw.base).code == OS_OK);
  TEST_CHECK(os_timer_register_device(&d2, &hw.base).code == OS_BUSY);

  /* H3-P2-6: os_timer_hw_notify_overcapture() when running increments counter & notifies */
  os_timer_hw_notify_overcapture(&hw.base);
  TEST_CHECK(os_timer_open_device(&d1, &h).code == OS_OK);
  os_timer_hw_notify_overcapture(&hw.base);
  TEST_CHECK(os_timer_get_state(h, &st).code == OS_OK && st.overcapture_count == 0u);
  memset(&lst, 0, sizeof(lst));
  lst.base.on_event = v3_tmr_on_ev;
  TEST_CHECK(os_timer_set_listener(h, &lst.base, OS_TIMER_EV_OVERCAPTURE).code == OS_OK);
  TEST_CHECK(os_timer_start(h).code == OS_OK);
  os_timer_hw_notify_overcapture(&hw.base);
  TEST_CHECK(os_timer_get_state(h, &st).code == OS_OK &&
             st.overcapture_count == 1u &&
             (lst.events & OS_TIMER_EV_OVERCAPTURE) != 0u);
  TEST_CHECK(os_timer_capture_wait(h, &smp, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);

  /* C3-P3-5: restart resets overflow_count and overcapture_count */
  TEST_CHECK(os_timer_stop(h).code == OS_OK);
  TEST_CHECK(os_timer_start(h).code == OS_OK);
  TEST_CHECK(os_timer_get_state(h, &st).code == OS_OK &&
             st.overcapture_count == 0u && st.overflow_count == 0u);

  /* [GB1 #18] Failed restart MUST preserve unread capture sample */
  {
    os_timer_capture_sample raw_s;
    memset(&raw_s, 0, sizeof(raw_s));
    raw_s.pulse_ticks = 333u;
    raw_s.pulse_ns = 333000u;
    raw_s.duty_ppm = 333000u;
    os_timer_hw_notify_capture(&hw.base, &raw_s, false);
    TEST_CHECK(os_timer_stop(h).code == OS_OK);
    hw.fail_next_start = true;
    TEST_CHECK(os_timer_start(h).code != OS_OK);
    TEST_CHECK(os_timer_capture_wait(h, &smp, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(smp.duty_ppm == 333000u && smp.pulse_ticks == 333u);
  }

  TEST_CHECK(os_timer_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  os_timer_family_reset();
  return 0;
}

static int test_d1_timer_fail_closed_close(void)
{
  os_device_desc desc;
  os_timer_dev store;
  os_timer_family_config_t fcfg;
  mock_timer_hw hw;
  os_timer h = OS_TIMER_INVALID;
  os_timer h2 = OS_TIMER_INVALID;
  os_timer_state st;
  v3_tmr_lst lst;
  uint32_t close_before;
  os_result res;

  os_timer_family_reset();
  init_capture_dev(&desc, &store, &fcfg, &hw, "d1_tmr",
                   OS_TIMER_CAPTURE_PULSE_WIDTH);
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_timer_open_device(&desc, &h).code == OS_OK);

  memset(&lst, 0, sizeof(lst));
  lst.base.on_event = v3_tmr_on_ev;
  TEST_CHECK(os_timer_set_listener(h, &lst.base,
                                   OS_TIMER_EV_OVERCAPTURE).code == OS_OK);
  TEST_CHECK(os_timer_start(h).code == OS_OK);

  /* 1. stop() fails -> skips ops->close(), preserves running + listener, blocks reopen */
  close_before = hw.close_calls;
  hw.fail_next_stop = true;
  res = os_timer_close(h, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_TIMER);
  TEST_CHECK(hw.close_calls == close_before);
  TEST_CHECK(os_timer_open_device(&desc, &h2).code == OS_BUSY);
  TEST_CHECK(os_timer_get_state(h, &st).code == OS_OK && st.running);
  os_timer_hw_notify_overcapture(&hw.base);
  TEST_CHECK((lst.events & OS_TIMER_EV_OVERCAPTURE) != 0u);

  /* 2. stop() succeeds, ops->close() fails -> running=false, listener preserved, blocks reopen */
  hw.fail_next_close = true;
  res = os_timer_close(h, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_TIMER);
  TEST_CHECK(hw.hw_open && !hw.hw_running);
  TEST_CHECK(os_timer_open_device(&desc, &h2).code == OS_BUSY);
  TEST_CHECK(os_timer_get_state(h, &st).code == OS_OK && !st.running);
  TEST_CHECK(store.listener == &lst.base &&
             store.listener_mask == OS_TIMER_EV_OVERCAPTURE);

  /* 3. Retry close succeeds; stale handle rejected; reopen succeeds */
  TEST_CHECK(os_timer_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(!hw.hw_open && store.listener == NULL);
  TEST_CHECK(os_timer_close(h, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_timer_open_device(&desc, &h2).code == OS_OK);

  /* 4. [C-Q1] timer_reset_pass2(): stop() failure skips close(), retains
   *    hw->owner, and latches sticky quarantine rejecting re-registration.
   */
  TEST_CHECK(os_timer_start(h2).code == OS_OK);
  close_before = hw.close_calls;
  hw.fail_next_stop = true;
  os_timer_family_reset();
  TEST_CHECK(hw.close_calls == close_before);
  TEST_CHECK(hw.base.owner == &store);
  TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_BUSY);
  return 0;
}

int main(void)
{
  if (test_registration_validation() != 0 ||
      test_counter_mode() != 0 ||
      test_encoder_mode() != 0 ||
      test_capture_mode() != 0 ||
      test_mode_and_isr_gates() != 0 ||
      test_listener_and_close_rollback() != 0 ||
      test_w3_tmr1_reset_cancel_and_listener_semantics() != 0 ||
      test_w3_tmr2_concurrent_lifecycle_and_fault_inject() != 0 ||
      test_gb_tmr_publish_no_slot_alias_and_isr_reset() != 0 ||
      test_v3_timer_regressions() != 0 ||
      test_d1_timer_fail_closed_close() != 0)
    {
      return 1;
    }

  printf("PASS: test_timer_family (all Counter/Encoder/Capture/Concurrency/Reset tests passed)\n");
  return 0;
}
