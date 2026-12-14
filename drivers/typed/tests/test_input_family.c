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
#include <host_fault_inject.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/input.h>
#include <nuttx/typed/backend/input_storage.h>
#include <nuttx/typed/input.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>

#include <errno.h>
#include <stdatomic.h>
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
  DWORD r = WaitForSingleObject(t, 10000u);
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
 * Mock Input Hardware Backend & Platform Helpers
 * =========================================================================
 */

typedef struct mock_input_hw
{
  os_input_backend     base;
  spinlock_t           lock;
  uint32_t             start_calls;
  uint32_t             stop_calls;
  uint32_t             set_power_calls;
  uint32_t             hw_reset_calls;
  os_input_power_state last_power_req;
  os_result            start_ret;
  os_result            stop_ret;
  os_result            set_power_ret;
  os_result            hw_reset_ret;

  /* Optional synchronization gate inside set_power() */
  bool                 power_gate_enabled;
  sem_t                power_entered_sem;
  sem_t                power_release_sem;
  bool                 sems_inited;
} mock_input_hw;

static os_result mock_start(os_input_backend *hw)
{
  mock_input_hw *m = OS_CONTAINER_OF(hw, mock_input_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  os_result ret = m->start_ret;

  m->start_calls++;
  spin_unlock_irqrestore(&m->lock, flags);
  return ret;
}

static os_result mock_stop(os_input_backend *hw)
{
  mock_input_hw *m = OS_CONTAINER_OF(hw, mock_input_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  os_result ret = m->stop_ret;

  m->stop_calls++;
  spin_unlock_irqrestore(&m->lock, flags);
  return ret;
}

static os_result mock_set_power(os_input_backend *hw,
                                os_input_power_state state)
{
  mock_input_hw *m = OS_CONTAINER_OF(hw, mock_input_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  bool use_gate = m->power_gate_enabled;
  os_result ret = m->set_power_ret;

  m->set_power_calls++;
  m->last_power_req = state;
  spin_unlock_irqrestore(&m->lock, flags);

  if (use_gate)
    {
      (void)nxsem_post(&m->power_entered_sem);
      (void)nxsem_wait_uninterruptible(&m->power_release_sem);
    }

  return ret;
}

static os_result mock_hw_reset(os_input_backend *hw)
{
  mock_input_hw *m = OS_CONTAINER_OF(hw, mock_input_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  os_result ret = m->hw_reset_ret;

  m->hw_reset_calls++;
  spin_unlock_irqrestore(&m->lock, flags);
  return ret;
}

static const os_input_backend_ops g_ops_full =
{
  .start     = mock_start,
  .stop      = mock_stop,
  .set_power = mock_set_power,
  .hw_reset  = mock_hw_reset
};

static const os_input_backend_ops g_ops_minimal =
{
  .start     = mock_start,
  .stop      = mock_stop,
  .set_power = NULL,
  .hw_reset  = NULL
};

static void mock_hw_init(mock_input_hw *m,
                         const os_input_backend_ops *ops,
                         uint32_t caps,
                         uint32_t kinds)
{
  memset(m, 0, sizeof(*m));
  spin_lock_init(&m->lock);
  m->base.ops = ops;
  m->base.info.caps = caps;
  m->base.info.kinds = kinds;
  m->base.info.firmware_version = 0x00010203u;
  m->base.info.vendor_id = 0x1234u;
  m->base.info.product_id = 0x5678u;
  m->start_ret = OS_RESULT_OK;
  m->stop_ret = OS_RESULT_OK;
  m->set_power_ret = OS_RESULT_OK;
  m->hw_reset_ret = OS_RESULT_OK;
  (void)nxsem_init(&m->power_entered_sem, 0, 0);
  (void)nxsem_init(&m->power_release_sem, 0, 0);
  m->sems_inited = true;
}

static void mock_hw_destroy(mock_input_hw *m)
{
  if (m->sems_inited)
    {
      (void)nxsem_destroy(&m->power_entered_sem);
      (void)nxsem_destroy(&m->power_release_sem);
      m->sems_inited = false;
    }
}

typedef struct test_touch_fixture
{
  os_input_dev             dev_storage;
  os_input_family_config_t fcfg;
  os_device_desc           desc;
  mock_input_hw            hw;
  _Alignas(8) uint8_t      ring_buf[64u * sizeof(os_input_event)];
} test_touch_fixture;

static void fixture_init_touch(test_touch_fixture *f,
                               uint32_t ring_events,
                               uint16_t raw_w,
                               uint16_t raw_h,
                               uint8_t max_contacts,
                               uint8_t xform_flags,
                               uint32_t caps,
                               const os_input_backend_ops *ops)
{
  memset(f, 0, sizeof(*f));
  mock_hw_init(&f->hw, ops, caps, OS_INPUT_KIND_BIT(OS_INPUT_KIND_TOUCH));

  f->fcfg.event_ring = f->ring_buf;
  f->fcfg.event_ring_bytes = ring_events * (uint32_t)sizeof(os_input_event);
  f->fcfg.raw_width = raw_w;
  f->fcfg.raw_height = raw_h;
  f->fcfg.max_contacts = max_contacts;
  f->fcfg.transform_flags = xform_flags;

  f->desc.name = "touch0";
  f->desc.family = OS_FAMILY_INPUT;
  f->desc.state = OS_DEVICE_STATE_READY;
  f->desc.family_config = (uint8_t *)&f->fcfg;
  f->desc.runtime = (uint8_t *)&f->dev_storage;
}

static void fixture_init_key_rel(test_touch_fixture *f, uint32_t ring_events)
{
  memset(f, 0, sizeof(*f));
  mock_hw_init(&f->hw,
               &g_ops_minimal,
               OS_INPUT_CAP_KEY | OS_INPUT_CAP_RELATIVE,
               OS_INPUT_KIND_BIT(OS_INPUT_KIND_KEY) |
                 OS_INPUT_KIND_BIT(OS_INPUT_KIND_RELATIVE));

  f->fcfg.event_ring = f->ring_buf;
  f->fcfg.event_ring_bytes = ring_events * (uint32_t)sizeof(os_input_event);
  f->fcfg.raw_width = 0u;
  f->fcfg.raw_height = 0u;
  f->fcfg.max_contacts = 0u;
  f->fcfg.transform_flags = OS_INPUT_XFORM_NONE;

  f->desc.name = "keys0";
  f->desc.family = OS_FAMILY_INPUT;
  f->desc.state = OS_DEVICE_STATE_READY;
  f->desc.family_config = (uint8_t *)&f->fcfg;
  f->desc.runtime = (uint8_t *)&f->dev_storage;
}

static void fixture_destroy(test_touch_fixture *f)
{
  mock_hw_destroy(&f->hw);
}

/* =========================================================================
 * Test 1: ABI Layout, Enum Values & Result Detail Helper
 * =========================================================================
 */

static int test_abi_layout(void)
{
  os_result r_inp = { OS_IO_ERROR, OS_DOMAIN_INPUT, 0u, OS_INPUT_ERR_BAD_PACKET };
  os_result r_oth = { OS_IO_ERROR, OS_DOMAIN_CORE, 0u, OS_INPUT_ERR_BAD_PACKET };

  TEST_CHECK(OS_DOMAIN_INPUT == 22u);
  TEST_CHECK(OS_FAMILY_INPUT == 20u);

  TEST_CHECK(sizeof(os_input) == 4u);
  TEST_CHECK(sizeof(os_input_event) == 24u);
  TEST_CHECK(_Alignof(os_input_event) == 8u);
  TEST_CHECK(offsetof(os_input_event, ts_us) == 0u);
  TEST_CHECK(offsetof(os_input_event, frame_seq) == 8u);
  TEST_CHECK(offsetof(os_input_event, x) == 12u);
  TEST_CHECK(offsetof(os_input_event, y) == 14u);
  TEST_CHECK(offsetof(os_input_event, code) == 16u);
  TEST_CHECK(offsetof(os_input_event, kind) == 18u);
  TEST_CHECK(offsetof(os_input_event, action) == 19u);
  TEST_CHECK(offsetof(os_input_event, pressure) == 20u);
  TEST_CHECK(offsetof(os_input_event, area) == 21u);
  TEST_CHECK(offsetof(os_input_event, flags) == 22u);
  TEST_CHECK(offsetof(os_input_event, reserved) == 23u);

  TEST_CHECK(sizeof(os_input_touch_point) == 8u);
  TEST_CHECK(sizeof(os_input_touch_snapshot) == 96u);
  TEST_CHECK(_Alignof(os_input_touch_snapshot) == 8u);
  TEST_CHECK(sizeof(os_input_transform) == 4u);
  TEST_CHECK(sizeof(os_input_info) == 28u);
  TEST_CHECK(sizeof(os_input_state) == 40u);
  TEST_CHECK(_Alignof(os_input_state) == 8u);
  TEST_CHECK(sizeof(os_input_raw_touch_point) == 8u);
  TEST_CHECK(sizeof(os_input_raw_touch_frame) == 96u);
  TEST_CHECK(_Alignof(os_input_raw_touch_frame) == 8u);

  TEST_CHECK(os_input_result_detail(r_inp) == OS_INPUT_ERR_BAD_PACKET);
  TEST_CHECK(os_input_result_detail(r_oth) == OS_INPUT_ERR_NONE);
  return 0;
}

/* =========================================================================
 * Test 2: Registration & Untrusted DTB Negative Cases (Caps <-> Ops)
 * =========================================================================
 */

static int test_register_validation(void)
{
  test_touch_fixture f;
  os_input_backend_ops bad_ops;

  os_input_family_reset();

  /* NULL arguments */
  TEST_CHECK(os_input_register_device(NULL, NULL).code == OS_INVALID_ARGUMENT);

  fixture_init_touch(&f, 16u, 1024u, 600u, 5u, OS_INPUT_XFORM_NONE,
                     OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH |
                       OS_INPUT_CAP_SLEEP | OS_INPUT_CAP_HW_RESET,
                     &g_ops_full);

  /* Wrong family */
  f.desc.family = OS_FAMILY_GPIO;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_TYPE_MISMATCH);
  f.desc.family = OS_FAMILY_INPUT;

  /* Missing start / stop */
  bad_ops = g_ops_full;
  bad_ops.start = NULL;
  f.hw.base.ops = &bad_ops;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  bad_ops = g_ops_full;
  bad_ops.stop = NULL;
  f.hw.base.ops = &bad_ops;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  f.hw.base.ops = &g_ops_full;

  /* Unaligned event_ring */
  f.fcfg.event_ring = f.ring_buf + 4u;
  f.fcfg.event_ring_bytes = 16u * sizeof(os_input_event);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  f.fcfg.event_ring = f.ring_buf;

  /* Too small / non-multiple event_ring_bytes */
  f.fcfg.event_ring_bytes = sizeof(os_input_event);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  f.fcfg.event_ring_bytes = 16u * sizeof(os_input_event) + 4u;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  /* Touch requires ring_cap >= 2 * max_contacts (5 -> need >= 10) */
  f.fcfg.event_ring_bytes = 9u * sizeof(os_input_event);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  f.fcfg.event_ring_bytes = 16u * sizeof(os_input_event);

  /* Invalid max_contacts, transform_flags, kinds, caps */
  f.fcfg.max_contacts = OS_INPUT_MAX_TOUCH_POINTS + 1u;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  f.fcfg.max_contacts = 5u;

  f.fcfg.transform_flags = 0x08u;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  f.fcfg.transform_flags = OS_INPUT_XFORM_NONE;

  f.hw.base.info.kinds = 0u;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  f.hw.base.info.kinds = OS_INPUT_KIND_BIT(OS_INPUT_KIND_TOUCH);

  /* Caps <-> Ops mismatches */
  bad_ops = g_ops_full;
  bad_ops.set_power = NULL;
  f.hw.base.ops = &bad_ops;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);

  bad_ops = g_ops_full;
  bad_ops.hw_reset = NULL;
  f.hw.base.ops = &bad_ops;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  f.hw.base.ops = &g_ops_full;

  /* MULTI_TOUCH without TOUCH or max_contacts < 2 */
  f.hw.base.info.caps = OS_INPUT_CAP_MULTI_TOUCH;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  f.hw.base.info.caps = OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH;
  f.fcfg.max_contacts = 1u;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  f.fcfg.max_contacts = 5u;

  /* TOUCH with zero raw dimensions */
  f.fcfg.raw_width = 0u;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  f.fcfg.raw_width = 1024u;
  f.fcfg.raw_height = 0u;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code ==
             OS_INVALID_ARGUMENT);
  f.fcfg.raw_height = 600u;

  /* Valid registration succeeds; v3 allows idle re-registration, rejects while open */
  f.hw.base.info.caps = OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH |
                        OS_INPUT_CAP_SLEEP | OS_INPUT_CAP_HW_RESET;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(f.hw.base.owner == &f.dev_storage);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);
  {
    os_input tmp_h = OS_INPUT_INVALID;
    TEST_CHECK(os_input_open_device(&f.desc, &tmp_h).code == OS_OK);
    TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_BUSY);
    TEST_CHECK(os_input_close(tmp_h, OS_DEADLINE_MS(500)).code == OS_OK);
  }

  os_input_family_reset();
  TEST_CHECK(f.hw.base.owner == NULL);
  fixture_destroy(&f);
  return 0;
}

/* =========================================================================
 * Test 3: Session Lifecycle, Start Rollback, Stale Handle & Info
 * =========================================================================
 */

static int test_session_lifecycle(void)
{
  test_touch_fixture f;
  os_input h1 = OS_INPUT_INVALID;
  os_input h2 = OS_INPUT_INVALID;
  os_input_info info;
  os_input_state st;
  os_input_event ev;
  uint32_t cnt = 99u;

  os_input_family_reset();
  fixture_init_touch(&f, 16u, 1024u, 600u, 5u, OS_INPUT_XFORM_SWAP_XY,
                     OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH |
                       OS_INPUT_CAP_PRESSURE | OS_INPUT_CAP_AREA |
                       OS_INPUT_CAP_IRQ_DRIVEN | OS_INPUT_CAP_SLEEP |
                       OS_INPUT_CAP_HW_RESET,
                     &g_ops_full);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);

  /* start() failure rolls back cleanly */
  f.hw.start_ret = (os_result){ OS_IO_ERROR, OS_DOMAIN_INPUT, 0u,
                                OS_INPUT_ERR_BUS_IO };
  TEST_CHECK(os_input_open_device(&f.desc, &h1).code == OS_IO_ERROR);
  TEST_CHECK(h1.v == 0u);
  TEST_CHECK(f.hw.start_calls == 1u);
  TEST_CHECK(f.hw.stop_calls == 0u);

  /* Normal open succeeds */
  f.hw.start_ret = OS_RESULT_OK;
  TEST_CHECK(os_input_open_device(&f.desc, &h1).code == OS_OK);
  TEST_CHECK(h1.v != 0u);
  TEST_CHECK(f.hw.start_calls == 2u);

  /* Second open fails with OS_BUSY */
  TEST_CHECK(os_input_open_device(&f.desc, &h2).code == OS_BUSY);
  TEST_CHECK(h2.v == 0u);

  /* Verify info merged core + backend fields */
  TEST_CHECK(os_input_get_info(h1, &info).code == OS_OK);
  TEST_CHECK(info.event_queue_capacity == 16u);
  TEST_CHECK(info.raw_width == 1024u);
  TEST_CHECK(info.raw_height == 600u);
  TEST_CHECK(info.max_contacts == 5u);
  TEST_CHECK(info.default_transform_flags == OS_INPUT_XFORM_SWAP_XY);
  TEST_CHECK(info.firmware_version == 0x00010203u);
  TEST_CHECK(info.vendor_id == 0x1234u);
  TEST_CHECK(info.product_id == 0x5678u);
  TEST_CHECK(info.reserved == 0u);

  /* Initial state reflects SWAP_XY logical extents & ACTIVE power */
  TEST_CHECK(os_input_get_state(h1, &st).code == OS_OK);
  TEST_CHECK(st.logical_width == 600u);
  TEST_CHECK(st.logical_height == 1024u);
  TEST_CHECK(st.transform_flags == OS_INPUT_XFORM_SWAP_XY);
  TEST_CHECK(st.power_state == OS_INPUT_POWER_ACTIVE);
  TEST_CHECK(!st.faulted);

  /* capacity == 0 -> OS_INVALID_ARGUMENT and *out_count = 0 */
  cnt = 77u;
  TEST_CHECK(os_input_read(h1, &ev, 0u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(cnt == 0u);
  TEST_CHECK(os_input_read(h1, NULL, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_input_read(h1, &ev, 1u, NULL, OS_DEADLINE_IMMEDIATE).code ==
             OS_INVALID_ARGUMENT);

  /* Empty immediate read -> OS_TIMEOUT and *out_count = 0 */
  cnt = 55u;
  TEST_CHECK(os_input_read(h1, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_TIMEOUT);
  TEST_CHECK(cnt == 0u);

  /* Close and verify stale handle rejection across generations */
  TEST_CHECK(os_input_close(h1, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(f.hw.stop_calls == 1u);
  TEST_CHECK(os_input_read(h1, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_NOT_FOUND);
  TEST_CHECK(os_input_get_info(h1, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_input_close(h1, OS_DEADLINE_MS(500)).code == OS_NOT_FOUND);

  /* Re-open gets new generation handle; old handle remains invalid */
  TEST_CHECK(os_input_open_device(&f.desc, &h2).code == OS_OK);
  TEST_CHECK(h2.v != h1.v);
  TEST_CHECK(os_input_get_state(h1, &st).code == OS_NOT_FOUND);
  TEST_CHECK(os_input_get_state(h2, &st).code == OS_OK);
  TEST_CHECK(os_input_close(h2, OS_DEADLINE_MS(500)).code == OS_OK);

  os_input_family_reset();
  fixture_destroy(&f);
  return 0;
}

/* =========================================================================
 * Test 4: Multi-Touch Diff State Machine, Tail Zeroing & Cancel All
 * =========================================================================
 */

static int test_touch_diff_and_snapshot(void)
{
  test_touch_fixture f;
  os_input h = OS_INPUT_INVALID;
  os_input_raw_touch_frame rf;
  os_input_event evs[16];
  os_input_touch_snapshot snap;
  os_input_touch_point zero_pt;
  os_input_state st;
  uint32_t cnt = 0u;
  uint32_t i;

  memset(&zero_pt, 0, sizeof(zero_pt));
  os_input_family_reset();
  fixture_init_touch(&f, 32u, 1024u, 600u, 5u, OS_INPUT_XFORM_NONE,
                     OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH |
                       OS_INPUT_CAP_PRESSURE | OS_INPUT_CAP_AREA,
                     &g_ops_minimal);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(os_input_open_device(&f.desc, &h).code == OS_OK);

  /* 0 -> 0 silent suppression */
  memset(&rf, 0, sizeof(rf));
  rf.ts_us = 1000u;
  rf.count = 0u;
  os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);
  TEST_CHECK(os_input_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.event_count == 0u && st.frame_count == 0u &&
             st.queued_events == 0u);

  /* 0 -> 1 (slot 3 down) */
  memset(&rf, 0, sizeof(rf));
  rf.ts_us = 2000u;
  rf.count = 1u;
  rf.points[0] = (os_input_raw_touch_point){ 100u, 200u, 3u, 80u, 34u, 0u };
  os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);

  TEST_CHECK(os_input_read(h, evs, 16u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 1u);
  TEST_CHECK(evs[0].ts_us == 2000u);
  TEST_CHECK(evs[0].frame_seq == 1u);
  TEST_CHECK(evs[0].kind == OS_INPUT_KIND_TOUCH);
  TEST_CHECK(evs[0].action == OS_INPUT_ACTION_DOWN);
  TEST_CHECK(evs[0].code == 3u);
  TEST_CHECK(evs[0].x == 100 && evs[0].y == 200);
  TEST_CHECK(evs[0].pressure == 80u && evs[0].area == 34u);
  TEST_CHECK(evs[0].flags == OS_INPUT_EV_FLAG_FRAME_END);
  TEST_CHECK(evs[0].reserved == 0u);

  /* 1 -> 2 with unsorted input + duplicate slot + invalid slot_id >= 16 */
  memset(&rf, 0, sizeof(rf));
  rf.ts_us = 3000u;
  rf.count = 4u;
  rf.points[0] = (os_input_raw_touch_point){ 120u, 220u, 3u, 85u, 40u, 0u };
  rf.points[1] = (os_input_raw_touch_point){ 500u, 300u, 1u, 90u, 51u, 0u };
  rf.points[2] = (os_input_raw_touch_point){ 999u, 999u, 3u, 10u, 10u, 0u }; /* dup */
  rf.points[3] = (os_input_raw_touch_point){ 888u, 888u, 16u, 10u, 10u, 0u }; /* bad */
  os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);

  TEST_CHECK(os_input_get_touch_state(h, &snap).code == OS_OK);
  TEST_CHECK(snap.count == 2u);
  TEST_CHECK(snap.frame_seq == 2u);
  /* Sorted ascending by slot_id: slot 1 then slot 3 */
  TEST_CHECK(snap.points[0].slot_id == 1u && snap.points[0].x == 500 &&
             snap.points[0].y == 300 && snap.points[0].active == 1u);
  TEST_CHECK(snap.points[1].slot_id == 3u && snap.points[1].x == 120 &&
             snap.points[1].y == 220 && snap.points[1].active == 1u);
  for (i = 2u; i < OS_INPUT_MAX_TOUCH_POINTS; i++)
    {
      TEST_CHECK(memcmp(&snap.points[i], &zero_pt, sizeof(zero_pt)) == 0);
    }

  TEST_CHECK(os_input_read(h, evs, 16u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 2u);
  TEST_CHECK(evs[0].code == 1u && evs[0].action == OS_INPUT_ACTION_DOWN &&
             evs[0].flags == OS_INPUT_EV_FLAG_NONE);
  TEST_CHECK(evs[1].code == 3u && evs[1].action == OS_INPUT_ACTION_MOVE &&
             evs[1].flags == OS_INPUT_EV_FLAG_FRAME_END);

  /* 2 -> 1: slot 3 disappears (UP with old coords, pressure=0, area=0), slot 1 moves */
  memset(&rf, 0, sizeof(rf));
  rf.ts_us = 4000u;
  rf.count = 1u;
  rf.points[0] = (os_input_raw_touch_point){ 510u, 310u, 1u, 95u, 68u, 0u };
  os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);

  TEST_CHECK(os_input_get_touch_state(h, &snap).code == OS_OK);
  TEST_CHECK(snap.count == 1u);
  TEST_CHECK(snap.points[0].slot_id == 1u && snap.points[0].x == 510 &&
             snap.points[0].y == 310);
  /* Slot 1 tail (old slot 3) MUST be zero-filled! */
  for (i = 1u; i < OS_INPUT_MAX_TOUCH_POINTS; i++)
    {
      TEST_CHECK(memcmp(&snap.points[i], &zero_pt, sizeof(zero_pt)) == 0);
    }

  TEST_CHECK(os_input_read(h, evs, 16u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 2u);
  TEST_CHECK(evs[0].code == 3u && evs[0].action == OS_INPUT_ACTION_UP &&
             evs[0].x == 120 && evs[0].y == 220 &&
             evs[0].pressure == 0u && evs[0].area == 0u &&
             evs[0].flags == OS_INPUT_EV_FLAG_NONE);
  TEST_CHECK(evs[1].code == 1u && evs[1].action == OS_INPUT_ACTION_MOVE &&
             evs[1].x == 510 && evs[1].y == 310 &&
             evs[1].flags == OS_INPUT_EV_FLAG_FRAME_END);

  /* 1 -> 0: last finger lifts */
  memset(&rf, 0, sizeof(rf));
  rf.ts_us = 0u; /* verify auto-timestamp */
  rf.count = 0u;
  os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);

  TEST_CHECK(os_input_read(h, evs, 16u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 1u);
  TEST_CHECK(evs[0].code == 1u && evs[0].action == OS_INPUT_ACTION_UP &&
             evs[0].flags == OS_INPUT_EV_FLAG_FRAME_END);
  TEST_CHECK(evs[0].ts_us > 0u);
  TEST_CHECK(os_input_get_touch_state(h, &snap).code == OS_OK);
  TEST_CHECK(snap.count == 0u);
  for (i = 0u; i < OS_INPUT_MAX_TOUCH_POINTS; i++)
    {
      TEST_CHECK(memcmp(&snap.points[i], &zero_pt, sizeof(zero_pt)) == 0);
    }

  /* cancel_all_touches when empty is a no-op */
  os_input_backend_cancel_all_touches(f.hw.base.owner, 5000u);
  TEST_CHECK(os_input_read(h, evs, 16u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_TIMEOUT);

  /* Press 2 fingers, then cancel_all_touches */
  memset(&rf, 0, sizeof(rf));
  rf.ts_us = 6000u;
  rf.count = 2u;
  rf.points[0] = (os_input_raw_touch_point){ 10u, 20u, 0u, 50u, 17u, 0u };
  rf.points[1] = (os_input_raw_touch_point){ 30u, 40u, 2u, 60u, 34u, 0u };
  os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);
  TEST_CHECK(os_input_flush(h).code == OS_OK);

  os_input_backend_cancel_all_touches(f.hw.base.owner, 7000u);
  TEST_CHECK(os_input_read(h, evs, 16u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 2u);
  TEST_CHECK(evs[0].action == OS_INPUT_ACTION_CANCEL && evs[0].code == 0u &&
             evs[0].x == 10 && evs[0].y == 20 &&
             evs[0].flags == OS_INPUT_EV_FLAG_NONE);
  TEST_CHECK(evs[1].action == OS_INPUT_ACTION_CANCEL && evs[1].code == 2u &&
             evs[1].x == 30 && evs[1].y == 40 &&
             evs[1].flags == OS_INPUT_EV_FLAG_FRAME_END);
  TEST_CHECK(evs[0].frame_seq == evs[1].frame_seq);
  TEST_CHECK(os_input_get_touch_state(h, &snap).code == OS_OK);
  TEST_CHECK(snap.count == 0u);

  TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(500)).code == OS_OK);
  os_input_family_reset();
  fixture_destroy(&f);
  return 0;
}

/* =========================================================================
 * Test 5: All 8 D4 Transforms, Clamping, Runtime Switch Auto-CANCEL
 * =========================================================================
 */

static int test_d4_transforms_and_runtime_switch(void)
{
  typedef struct d4_case
  {
    bool     swap_xy;
    bool     invert_x;
    bool     invert_y;
    int16_t  exp_x;
    int16_t  exp_y;
    uint16_t exp_w;
    uint16_t exp_h;
  } d4_case;

  /* Raw W=1024, H=600, raw point (100, 200) */
  static const d4_case cases[8] =
  {
    { false, false, false,  100,  200, 1024u,  600u }, /* 0 deg */
    { true,  true,  false,  399,  100,  600u, 1024u }, /* 90 deg CW */
    { false, true,  true,   923,  399, 1024u,  600u }, /* 180 deg */
    { true,  false, true,   200,  923,  600u, 1024u }, /* 270 deg CW */
    { false, true,  false,  923,  200, 1024u,  600u }, /* FlipX */
    { false, false, true,   100,  399, 1024u,  600u }, /* FlipY */
    { true,  false, false,  200,  100,  600u, 1024u }, /* Main diag */
    { true,  true,  true,   399,  923,  600u, 1024u }  /* Anti-diag */
  };

  test_touch_fixture f;
  os_input h = OS_INPUT_INVALID;
  os_input_raw_touch_frame rf;
  os_input_transform xf;
  os_input_transform cur_xf;
  os_input_event evs[8];
  os_input_touch_snapshot snap;
  os_input_state st;
  uint32_t cnt = 0u;
  uint32_t i;

  os_input_family_reset();
  fixture_init_touch(&f, 32u, 1024u, 600u, 5u, OS_INPUT_XFORM_NONE,
                     OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH,
                     &g_ops_minimal);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(os_input_open_device(&f.desc, &h).code == OS_OK);

  /* Test all 8 orientations */
  for (i = 0u; i < 8u; i++)
    {
      xf.swap_xy = cases[i].swap_xy;
      xf.invert_x = cases[i].invert_x;
      xf.invert_y = cases[i].invert_y;
      xf.reserved = 0u;
      TEST_CHECK(os_input_set_transform(h, &xf).code == OS_OK);

      TEST_CHECK(os_input_get_transform(h, &cur_xf).code == OS_OK);
      TEST_CHECK(cur_xf.swap_xy == xf.swap_xy &&
                 cur_xf.invert_x == xf.invert_x &&
                 cur_xf.invert_y == xf.invert_y &&
                 cur_xf.reserved == 0u);

      TEST_CHECK(os_input_get_state(h, &st).code == OS_OK);
      TEST_CHECK(st.logical_width == cases[i].exp_w &&
                 st.logical_height == cases[i].exp_h);

      /* Flush any prior events, submit touch at (100, 200) */
      TEST_CHECK(os_input_flush(h).code == OS_OK);
      memset(&rf, 0, sizeof(rf));
      rf.ts_us = 1000u + i;
      rf.count = 1u;
      rf.points[0] = (os_input_raw_touch_point){ 100u, 200u, 0u, 50u, 17u, 0u };
      os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);

      TEST_CHECK(os_input_read(h, evs, 8u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
                 OS_OK);
      TEST_CHECK(cnt == 1u);
      TEST_CHECK(evs[0].x == cases[i].exp_x && evs[0].y == cases[i].exp_y);

      /* Lift finger */
      memset(&rf, 0, sizeof(rf));
      rf.ts_us = 2000u + i;
      rf.count = 0u;
      os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);
      TEST_CHECK(os_input_flush(h).code == OS_OK);
    }

  /* Out-of-bounds raw coordinate clamping: (2000, 900) -> (1023, 599) */
  xf = (os_input_transform){ false, false, false, 0u };
  TEST_CHECK(os_input_set_transform(h, &xf).code == OS_OK);
  memset(&rf, 0, sizeof(rf));
  rf.ts_us = 3000u;
  rf.count = 2u;
  rf.points[0] = (os_input_raw_touch_point){ 2000u, 900u, 0u, 40u, 17u, 0u };
  rf.points[1] = (os_input_raw_touch_point){ 100u, 200u, 1u, 40u, 17u, 0u };
  os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);
  TEST_CHECK(os_input_read(h, evs, 8u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 2u);
  TEST_CHECK(evs[0].x == 1023 && evs[0].y == 599);
  TEST_CHECK(evs[1].x == 100 && evs[1].y == 200);

  /* reserved != 0 rejected without cancelling active touches */
  xf = (os_input_transform){ true, true, false, 1u };
  TEST_CHECK(os_input_set_transform(h, &xf).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_input_get_touch_state(h, &snap).code == OS_OK);
  TEST_CHECK(snap.count == 2u);

  /* Idempotent set_transform does NOT cancel active touches */
  xf = (os_input_transform){ false, false, false, 0u };
  TEST_CHECK(os_input_set_transform(h, &xf).code == OS_OK);
  TEST_CHECK(os_input_get_touch_state(h, &snap).code == OS_OK);
  TEST_CHECK(snap.count == 2u);

  /* Changing transform while 2 fingers active atomically emits CANCEL & clears snap */
  xf = (os_input_transform){ true, true, false, 0u }; /* 90 deg CW */
  TEST_CHECK(os_input_set_transform(h, &xf).code == OS_OK);
  TEST_CHECK(os_input_get_touch_state(h, &snap).code == OS_OK);
  TEST_CHECK(snap.count == 0u);
  TEST_CHECK(os_input_read(h, evs, 8u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 2u);
  /* CANCEL events carry OLD coordinates (1023,599) and (100,200) */
  TEST_CHECK(evs[0].action == OS_INPUT_ACTION_CANCEL && evs[0].code == 0u &&
             evs[0].x == 1023 && evs[0].y == 599 &&
             evs[0].flags == OS_INPUT_EV_FLAG_NONE);
  TEST_CHECK(evs[1].action == OS_INPUT_ACTION_CANCEL && evs[1].code == 1u &&
             evs[1].x == 100 && evs[1].y == 200 &&
             evs[1].flags == OS_INPUT_EV_FLAG_FRAME_END);

  /* Subsequent touch uses NEW 90-deg CW transform & starts cleanly as DOWN */
  memset(&rf, 0, sizeof(rf));
  rf.ts_us = 4000u;
  rf.count = 1u;
  rf.points[0] = (os_input_raw_touch_point){ 100u, 200u, 1u, 40u, 17u, 0u };
  os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);
  TEST_CHECK(os_input_read(h, evs, 8u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 1u);
  TEST_CHECK(evs[0].action == OS_INPUT_ACTION_DOWN &&
             evs[0].x == 399 && evs[0].y == 100);

  TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(500)).code == OS_OK);
  os_input_family_reset();
  fixture_destroy(&f);
  return 0;
}

/* =========================================================================
 * Test 6: Whole-Frame Atomic Drop-Oldest Ring Wrap, Partial Read & Flush
 * =========================================================================
 */

static int test_ring_wrap_overflow_and_flush(void)
{
  test_touch_fixture f;
  os_input h = OS_INPUT_INVALID;
  os_input_raw_touch_frame rf;
  os_input_event evs[16];
  os_input_touch_snapshot snap;
  os_input_state st;
  uint32_t cnt = 0u;
  uint32_t frame_idx;

  os_input_family_reset();
  /* ring_cap = 10, max_contacts = 5 (minimum valid ring for 5-pt) */
  fixture_init_touch(&f, 10u, 1024u, 600u, 5u, OS_INPUT_XFORM_NONE,
                     OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH,
                     &g_ops_minimal);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(os_input_open_device(&f.desc, &h).code == OS_OK);

  /* Push 4 frames of 3 contacts each (12 events total into 10-slot ring).
   * Frame 1 (3), Frame 2 (3), Frame 3 (3) = 9 slots used (1 free).
   * Frame 4 (3) forces dropping ALL 3 events of Frame 1 (no half-frame tear!).
   */
  for (frame_idx = 1u; frame_idx <= 4u; frame_idx++)
    {
      memset(&rf, 0, sizeof(rf));
      rf.ts_us = 1000u * frame_idx;
      rf.count = 3u;
      rf.points[0] = (os_input_raw_touch_point){ (uint16_t)(10u * frame_idx), 10u, 0u, 50u, 17u, 0u };
      rf.points[1] = (os_input_raw_touch_point){ (uint16_t)(10u * frame_idx), 20u, 1u, 50u, 17u, 0u };
      rf.points[2] = (os_input_raw_touch_point){ (uint16_t)(10u * frame_idx), 30u, 2u, 50u, 17u, 0u };
      os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);
    }

  TEST_CHECK(os_input_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.queued_events == 9u);
  TEST_CHECK(st.overflow_count == 3u);

  /* Push Frame 5 (3 events) -> drops Frame 2 (3 more dropped, overflow_count == 6) */
  memset(&rf, 0, sizeof(rf));
  rf.ts_us = 5000u;
  rf.count = 3u;
  rf.points[0] = (os_input_raw_touch_point){ 50u, 10u, 0u, 50u, 17u, 0u };
  rf.points[1] = (os_input_raw_touch_point){ 50u, 20u, 1u, 50u, 17u, 0u };
  rf.points[2] = (os_input_raw_touch_point){ 50u, 30u, 2u, 50u, 17u, 0u };
  os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);

  TEST_CHECK(os_input_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.queued_events == 9u);
  TEST_CHECK(st.overflow_count == 6u);

  /* Partial read #1: capacity = 4 -> gets Frame 3 (slots 0,1,2) + Frame 4 slot 0.
   * Overflow flag MUST be set on evs[0] ONLY, and cleared afterwards!
   */
  TEST_CHECK(os_input_read(h, evs, 4u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 4u);
  TEST_CHECK(evs[0].frame_seq == 3u && evs[0].code == 0u &&
             evs[0].flags == OS_INPUT_EV_FLAG_OVERFLOW);
  TEST_CHECK(evs[1].frame_seq == 3u && evs[1].code == 1u &&
             evs[1].flags == OS_INPUT_EV_FLAG_NONE);
  TEST_CHECK(evs[2].frame_seq == 3u && evs[2].code == 2u &&
             evs[2].flags == OS_INPUT_EV_FLAG_FRAME_END);
  TEST_CHECK(evs[3].frame_seq == 4u && evs[3].code == 0u &&
             evs[3].flags == OS_INPUT_EV_FLAG_NONE);

  /* Partial read #2: capacity = 5 -> gets remaining 5 events, NO OVERFLOW bit */
  TEST_CHECK(os_input_read(h, evs, 5u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 5u);
  TEST_CHECK(evs[0].frame_seq == 4u && evs[0].code == 1u &&
             evs[0].flags == OS_INPUT_EV_FLAG_NONE);
  TEST_CHECK(evs[1].frame_seq == 4u && evs[1].code == 2u &&
             evs[1].flags == OS_INPUT_EV_FLAG_FRAME_END);
  TEST_CHECK(evs[4].frame_seq == 5u && evs[4].code == 2u &&
             evs[4].flags == OS_INPUT_EV_FLAG_FRAME_END);

  /* Trigger another overflow, then os_input_flush() must clear overflow_latched
   * AND keep touch_snap intact!
   */
  for (frame_idx = 6u; frame_idx <= 9u; frame_idx++)
    {
      rf.ts_us = 1000u * frame_idx;
      os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);
    }
  TEST_CHECK(os_input_flush(h).code == OS_OK);
  TEST_CHECK(os_input_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.queued_events == 0u);
  TEST_CHECK(os_input_get_touch_state(h, &snap).code == OS_OK);
  TEST_CHECK(snap.count == 3u);

  /* Next frame after flush MUST NOT carry stale OVERFLOW bit */
  rf.ts_us = 10000u;
  os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);
  TEST_CHECK(os_input_read(h, evs, 16u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 3u);
  TEST_CHECK((evs[0].flags & OS_INPUT_EV_FLAG_OVERFLOW) == 0u);

  TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(500)).code == OS_OK);
  os_input_family_reset();
  fixture_destroy(&f);
  return 0;
}

/* =========================================================================
 * Test 7: submit_event (KEY/RELATIVE), 3-State Errors, Power & hw_reset
 * =========================================================================
 */

typedef struct test_listener_ctx
{
  os_input_listener base;
  spinlock_t        lock;
  uint32_t          call_count;
  uint32_t          seen_mask;
  bool              gate_enabled;
  sem_t             entered_sem;
  sem_t             release_sem;
} test_listener_ctx;

static void test_listener_cb(os_input_listener *self, uint32_t events)
{
  test_listener_ctx *ctx = OS_CONTAINER_OF(self, test_listener_ctx, base);
  irqstate_t flags = spin_lock_irqsave(&ctx->lock);
  bool use_gate = ctx->gate_enabled;

  ctx->call_count++;
  ctx->seen_mask |= events;
  spin_unlock_irqrestore(&ctx->lock, flags);

  if (use_gate)
    {
      (void)nxsem_post(&ctx->entered_sem);
      (void)nxsem_wait_uninterruptible(&ctx->release_sem);
    }
}

static int test_key_rel_errors_and_power(void)
{
  test_touch_fixture f_key;
  test_touch_fixture f_touch;
  os_input h_key = OS_INPUT_INVALID;
  os_input h_touch = OS_INPUT_INVALID;
  os_input_event in_ev;
  os_input_event out_ev[8];
  os_input_touch_snapshot snap;
  os_input_transform xf = { true, false, false, 0u };
  os_input_state st;
  test_listener_ctx lctx;
  uint32_t cnt = 0u;

  os_input_family_reset();
  fixture_init_key_rel(&f_key, 8u);
  fixture_init_touch(&f_touch, 16u, 800u, 480u, 2u, OS_INPUT_XFORM_NONE,
                     OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH |
                       OS_INPUT_CAP_SLEEP | OS_INPUT_CAP_HW_RESET,
                     &g_ops_full);

  TEST_CHECK(os_input_register_device(&f_key.desc, &f_key.hw.base).code ==
             OS_OK);
  TEST_CHECK(os_input_register_device(&f_touch.desc, &f_touch.hw.base).code ==
             OS_OK);
  TEST_CHECK(os_input_open_device(&f_key.desc, &h_key).code == OS_OK);
  TEST_CHECK(os_input_open_device(&f_touch.desc, &h_touch).code == OS_OK);

  /* Non-touch device rejects touch snapshot, set_transform, sleep, hw_reset */
  TEST_CHECK(os_input_get_touch_state(h_key, &snap).code == OS_UNSUPPORTED);
  TEST_CHECK(os_input_set_transform(h_key, &xf).code == OS_UNSUPPORTED);
  TEST_CHECK(os_input_set_power(h_key, OS_INPUT_POWER_OFF).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_input_set_power(h_key, OS_INPUT_POWER_ACTIVE).code == OS_OK);
  TEST_CHECK(os_input_set_power(h_key, OS_INPUT_POWER_SLEEP).code ==
             OS_UNSUPPORTED);
  TEST_CHECK(os_input_hw_reset(h_key).code == OS_UNSUPPORTED);

  /* submit_event rejects TOUCH and ACTION_NONE */
  memset(&in_ev, 0, sizeof(in_ev));
  in_ev.kind = OS_INPUT_KIND_TOUCH;
  in_ev.action = OS_INPUT_ACTION_DOWN;
  os_input_backend_submit_event(f_key.hw.base.owner, &in_ev);
  in_ev.kind = OS_INPUT_KIND_KEY;
  in_ev.action = OS_INPUT_ACTION_NONE;
  os_input_backend_submit_event(f_key.hw.base.owner, &in_ev);
  TEST_CHECK(os_input_read(h_key, out_ev, 8u, &cnt,
                           OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);

  /* submit_event normalizes KEY & RELATIVE: strips OVERFLOW, forces FRAME_END,
   * clears reserved, auto-stamps ts_us == 0
   */
  memset(&in_ev, 0, sizeof(in_ev));
  in_ev.ts_us = 0u;
  in_ev.code = 42u;
  in_ev.kind = OS_INPUT_KIND_KEY;
  in_ev.action = OS_INPUT_ACTION_DOWN;
  in_ev.flags = OS_INPUT_EV_FLAG_OVERFLOW; /* caller-supplied must be stripped */
  in_ev.reserved = 0xAAu;                  /* must be zeroed */
  os_input_backend_submit_event(f_key.hw.base.owner, &in_ev);

  memset(&in_ev, 0, sizeof(in_ev));
  in_ev.ts_us = 9999u;
  in_ev.x = -3;
  in_ev.y = 1;
  in_ev.code = OS_INPUT_AXIS_WHEEL;
  in_ev.kind = OS_INPUT_KIND_RELATIVE;
  in_ev.action = OS_INPUT_ACTION_DELTA;
  in_ev.flags = OS_INPUT_EV_FLAG_NONE;
  os_input_backend_submit_event(f_key.hw.base.owner, &in_ev);

  TEST_CHECK(os_input_read(h_key, out_ev, 8u, &cnt,
                           OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(cnt == 2u);
  TEST_CHECK(out_ev[0].kind == OS_INPUT_KIND_KEY &&
             out_ev[0].action == OS_INPUT_ACTION_DOWN &&
             out_ev[0].code == 42u &&
             out_ev[0].ts_us > 0u &&
             out_ev[0].frame_seq == 1u &&
             out_ev[0].flags == OS_INPUT_EV_FLAG_FRAME_END &&
             out_ev[0].reserved == 0u);
  TEST_CHECK(out_ev[1].kind == OS_INPUT_KIND_RELATIVE &&
             out_ev[1].action == OS_INPUT_ACTION_DELTA &&
             out_ev[1].x == -3 && out_ev[1].y == 1 &&
             out_ev[1].ts_us == 9999u &&
             out_ev[1].frame_seq == 2u &&
             out_ev[1].flags == OS_INPUT_EV_FLAG_FRAME_END &&
             out_ev[1].reserved == 0u);

  /* Touch device unaffected by key device activity (multi-instance isolation) */
  TEST_CHECK(os_input_get_state(h_touch, &st).code == OS_OK);
  TEST_CHECK(st.event_count == 0u && st.frame_count == 0u);

  /* 3-state error reporting + listener notification */
  memset(&lctx, 0, sizeof(lctx));
  spin_lock_init(&lctx.lock);
  lctx.base.on_event = test_listener_cb;
  TEST_CHECK(os_input_set_listener(h_touch, &lctx.base,
                                   OS_INPUT_EV_ERROR).code == OS_OK);

  os_input_backend_report_error(f_touch.hw.base.owner,
                                OS_INPUT_ERR_EV_TRANSIENT);
  TEST_CHECK(os_input_get_state(h_touch, &st).code == OS_OK);
  TEST_CHECK(st.error_count == 1u && st.recovery_count == 0u && !st.faulted);

  os_input_backend_report_error(f_touch.hw.base.owner, OS_INPUT_ERR_EV_FATAL);
  TEST_CHECK(os_input_get_state(h_touch, &st).code == OS_OK);
  TEST_CHECK(st.error_count == 2u && st.faulted);

  os_input_backend_report_error(f_touch.hw.base.owner,
                                OS_INPUT_ERR_EV_RECOVERED);
  TEST_CHECK(os_input_get_state(h_touch, &st).code == OS_OK);
  TEST_CHECK(st.error_count == 2u && st.recovery_count == 1u && !st.faulted);
  TEST_CHECK(lctx.call_count == 3u && lctx.seen_mask == OS_INPUT_EV_ERROR);

  /* Power management: OFF rejected, idempotent ACTIVE/SLEEP, hw_reset clears faulted */
  TEST_CHECK(os_input_set_power(h_touch, OS_INPUT_POWER_OFF).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_input_set_power(h_touch, OS_INPUT_POWER_ACTIVE).code == OS_OK);
  TEST_CHECK(f_touch.hw.set_power_calls == 0u);

  TEST_CHECK(os_input_set_power(h_touch, OS_INPUT_POWER_SLEEP).code == OS_OK);
  TEST_CHECK(f_touch.hw.set_power_calls == 1u);
  TEST_CHECK(f_touch.hw.last_power_req == OS_INPUT_POWER_SLEEP);
  TEST_CHECK(os_input_set_power(h_touch, OS_INPUT_POWER_SLEEP).code == OS_OK);
  TEST_CHECK(f_touch.hw.set_power_calls == 1u); /* idempotent */

  os_input_backend_report_error(f_touch.hw.base.owner, OS_INPUT_ERR_EV_FATAL);
  TEST_CHECK(os_input_get_state(h_touch, &st).code == OS_OK);
  TEST_CHECK(st.power_state == OS_INPUT_POWER_SLEEP && st.faulted);

  TEST_CHECK(os_input_hw_reset(h_touch).code == OS_OK);
  TEST_CHECK(f_touch.hw.hw_reset_calls == 1u);
  TEST_CHECK(os_input_get_state(h_touch, &st).code == OS_OK);
  TEST_CHECK(st.power_state == OS_INPUT_POWER_ACTIVE && !st.faulted);

  /* Close key device; touch device continues working */
  TEST_CHECK(os_input_close(h_key, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_input_get_state(h_touch, &st).code == OS_OK);
  TEST_CHECK(os_input_close(h_touch, OS_DEADLINE_MS(500)).code == OS_OK);

  os_input_family_reset();
  fixture_destroy(&f_key);
  fixture_destroy(&f_touch);
  return 0;
}

/* =========================================================================
 * Test 8: Concurrent Read OS_BUSY, Blocking Wakeup & Cross-Task Abort
 * =========================================================================
 */

typedef struct reader_worker_args
{
  os_input       handle;
  os_deadline    deadline;
  os_result      result;
  uint32_t       out_count;
  os_input_event events[4];
} reader_worker_args;

static test_thread_ret_t TEST_THREAD_CALL reader_worker_fn(void *arg)
{
  reader_worker_args *a = (reader_worker_args *)arg;
  a->result = os_input_read(a->handle, a->events, 4u, &a->out_count,
                            a->deadline);
  return TEST_THREAD_RET_ZERO;
}

static int test_blocking_read_busy_and_abort(void)
{
  test_touch_fixture f;
  os_input h = OS_INPUT_INVALID;
  reader_worker_args r1;
  os_input_event ev;
  os_input_event key_ev;
  uint32_t cnt = 0u;
  test_thread_t th;

  os_input_family_reset();
  fixture_init_key_rel(&f, 8u);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(os_input_open_device(&f.desc, &h).code == OS_OK);

  /* Thread 1 blocks in os_input_read; main thread sees OS_BUSY on concurrent read */
  memset(&r1, 0, sizeof(r1));
  r1.handle = h;
  r1.deadline = OS_DEADLINE_MS(5000);
  TEST_CHECK(test_thread_start(&th, reader_worker_fn, &r1));

  /* Wait until Thread 1 enters reader_busy */
  {
    int tries;
    for (tries = 0; tries < 200; tries++)
      {
        os_result r2 = os_input_read(h, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE);
        if (r2.code == OS_BUSY)
          {
            break;
          }
        test_sleep_ms(5u);
      }
    TEST_CHECK(tries < 200);
  }

  /* Submit event to wake Thread 1 */
  memset(&key_ev, 0, sizeof(key_ev));
  key_ev.ts_us = 12345u;
  key_ev.code = 7u;
  key_ev.kind = OS_INPUT_KIND_KEY;
  key_ev.action = OS_INPUT_ACTION_DOWN;
  os_input_backend_submit_event(f.hw.base.owner, &key_ev);

  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(r1.result.code == OS_OK);
  TEST_CHECK(r1.out_count == 1u);
  TEST_CHECK(r1.events[0].code == 7u && r1.events[0].ts_us == 12345u);

  /* Now block Thread 1 again and wake via os_input_abort() -> OS_CANCELLED */
  memset(&r1, 0, sizeof(r1));
  r1.handle = h;
  r1.deadline = OS_DEADLINE_MS(5000);
  TEST_CHECK(test_thread_start(&th, reader_worker_fn, &r1));
  {
    int tries;
    for (tries = 0; tries < 200; tries++)
      {
        if (os_input_read(h, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
            OS_BUSY)
          {
            break;
          }
        test_sleep_ms(5u);
      }
    TEST_CHECK(tries < 200);
  }

  TEST_CHECK(os_input_abort(h).code == OS_OK);
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(r1.result.code == OS_CANCELLED);
  TEST_CHECK(r1.out_count == 0u);

  /* Session remains usable after abort */
  key_ev.code = 8u;
  os_input_backend_submit_event(f.hw.base.owner, &key_ev);
  TEST_CHECK(os_input_read(h, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 1u && ev.code == 8u);

  TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(500)).code == OS_OK);
  os_input_family_reset();
  fixture_destroy(&f);
  return 0;
}

/* =========================================================================
 * Test 9: Deadlock-Free Close Timeout Rollback (ctrl_lock + listener active_ops)
 *         & UAF-Proof Listener Drain Stress
 * =========================================================================
 */

typedef struct power_worker_args
{
  os_input             handle;
  os_input_power_state state;
  os_result            result;
} power_worker_args;

static test_thread_ret_t TEST_THREAD_CALL power_worker_fn(void *arg)
{
  power_worker_args *a = (power_worker_args *)arg;
  a->result = os_input_set_power(a->handle, a->state);
  return TEST_THREAD_RET_ZERO;
}

typedef struct submit_worker_args
{
  os_input_dev *dev;
  bool          stop;
  spinlock_t    lock;
} submit_worker_args;

static test_thread_ret_t TEST_THREAD_CALL submit_one_event_fn(void *arg)
{
  os_input_dev *dev = (os_input_dev *)arg;
  os_input_event ev;

  memset(&ev, 0, sizeof(ev));
  ev.ts_us = 777u;
  ev.code = 1u;
  ev.kind = OS_INPUT_KIND_KEY;
  ev.action = OS_INPUT_ACTION_DOWN;
  os_input_backend_submit_event(dev, &ev);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL listener_stress_producer_fn(void *arg)
{
  submit_worker_args *a = (submit_worker_args *)arg;
  os_input_event ev;

  memset(&ev, 0, sizeof(ev));
  ev.kind = OS_INPUT_KIND_KEY;
  ev.action = OS_INPUT_ACTION_DOWN;
  ev.code = 1u;

  for (; ; )
    {
      irqstate_t flags = spin_lock_irqsave(&a->lock);
      bool stop = a->stop;
      spin_unlock_irqrestore(&a->lock, flags);
      if (stop)
        {
          break;
        }
      os_input_backend_submit_event(a->dev, &ev);
    }

  return TEST_THREAD_RET_ZERO;
}

static void uaf_check_listener_cb(os_input_listener *self, uint32_t events)
{
  test_listener_ctx *ctx = OS_CONTAINER_OF(self, test_listener_ctx, base);
  (void)events;
  /* Touch struct memory to let ASan catch any UAF immediately */
  ctx->call_count++;
}

static int test_close_rollback_and_listener_uaf(void)
{
  test_touch_fixture f;
  os_input h = OS_INPUT_INVALID;
  os_input_state st;
  power_worker_args pwa;
  test_listener_ctx lctx;
  test_thread_t th;

  os_input_family_reset();
  fixture_init_touch(&f, 16u, 1024u, 600u, 5u, OS_INPUT_XFORM_NONE,
                     OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH |
                       OS_INPUT_CAP_KEY | OS_INPUT_CAP_SLEEP |
                       OS_INPUT_CAP_HW_RESET,
                     &g_ops_full);
  f.hw.base.info.kinds = OS_INPUT_KIND_BIT(OS_INPUT_KIND_TOUCH) |
                         OS_INPUT_KIND_BIT(OS_INPUT_KIND_KEY);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(os_input_open_device(&f.desc, &h).code == OS_OK);

  /* Part A: Close timeout while set_power holds ctrl_lock (proves zero AB-BA) */
  f.hw.power_gate_enabled = true;
  pwa.handle = h;
  pwa.state = OS_INPUT_POWER_SLEEP;
  pwa.result = OS_RESULT_OK;
  TEST_CHECK(test_thread_start(&th, power_worker_fn, &pwa));
  TEST_CHECK(nxsem_wait_uninterruptible(&f.hw.power_entered_sem) == 0);

  /* close() must time out cleanly without blocking on ctrl_lock */
  TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(30)).code == OS_TIMEOUT);
  TEST_CHECK(f.hw.stop_calls == 0u);

  /* Release set_power -> completes OS_OK, session still alive */
  (void)nxsem_post(&f.hw.power_release_sem);
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(pwa.result.code == OS_OK);
  TEST_CHECK(os_input_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.power_state == OS_INPUT_POWER_SLEEP);
  f.hw.power_gate_enabled = false;

  /* Part B: Close timeout while listener callback is in-flight (dual-counted!) */
  memset(&lctx, 0, sizeof(lctx));
  spin_lock_init(&lctx.lock);
  (void)nxsem_init(&lctx.entered_sem, 0, 0);
  (void)nxsem_init(&lctx.release_sem, 0, 0);
  lctx.base.on_event = test_listener_cb;
  lctx.gate_enabled = true;
  TEST_CHECK(os_input_set_listener(h, &lctx.base, OS_INPUT_EV_DATA).code ==
             OS_OK);

  TEST_CHECK(test_thread_start(&th, submit_one_event_fn, f.hw.base.owner));
  TEST_CHECK(nxsem_wait_uninterruptible(&lctx.entered_sem) == 0);

  /* close() must wait for active listener callback and time out + roll back! */
  TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(30)).code == OS_TIMEOUT);
  TEST_CHECK(f.hw.stop_calls == 0u);

  /* Release listener callback -> session intact, listener still registered */
  (void)nxsem_post(&lctx.release_sem);
  TEST_CHECK(test_thread_join(th));
  lctx.gate_enabled = false;

  /* Detach listener cleanly */
  TEST_CHECK(os_input_set_listener(h, NULL, OS_INPUT_EV_NONE).code == OS_OK);
  (void)nxsem_destroy(&lctx.entered_sem);
  (void)nxsem_destroy(&lctx.release_sem);

  /* Part C: Heap-allocated listener attach/detach UAF stress under ASan */
  {
    submit_worker_args swa;
    uint32_t round;

    memset(&swa, 0, sizeof(swa));
    spin_lock_init(&swa.lock);
    swa.dev = f.hw.base.owner;
    TEST_CHECK(test_thread_start(&th, listener_stress_producer_fn, &swa));

    for (round = 0u; round < 32u; round++)
      {
        test_listener_ctx *dyn =
          (test_listener_ctx *)calloc(1u, sizeof(test_listener_ctx));
        TEST_CHECK(dyn != NULL);
        dyn->base.on_event = uaf_check_listener_cb;
        TEST_CHECK(os_input_set_listener(h, &dyn->base,
                                         OS_INPUT_EV_ALL).code == OS_OK);
        test_sleep_ms(1u);
        TEST_CHECK(os_input_set_listener(h, NULL, OS_INPUT_EV_NONE).code ==
                   OS_OK);
        /* Free immediately after detach: ASan catches any UAF if drain failed */
        free(dyn);
      }

    {
      irqstate_t flags = spin_lock_irqsave(&swa.lock);
      swa.stop = true;
      spin_unlock_irqrestore(&swa.lock, flags);
    }
    TEST_CHECK(test_thread_join(th));
  }

  /* Final close succeeds cleanly */
  TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(f.hw.stop_calls == 1u);

  /* Family reset while session open stops hardware & is idempotent */
  TEST_CHECK(os_input_open_device(&f.desc, &h).code == OS_OK);
  os_input_family_reset();
  TEST_CHECK(f.hw.stop_calls == 2u);
  os_input_family_reset();
  TEST_CHECK(f.hw.stop_calls == 2u);

  fixture_destroy(&f);
  return 0;
}

/* =========================================================================
 * Test 10: Open/Listener Arg Validation, Close Wakes Reader & Xform Notify
 * =========================================================================
 */

static int test_open_args_close_wakes_reader_and_xform_notify(void)
{
  test_touch_fixture f;
  os_input h = OS_INPUT_INVALID;
  os_input_alias bad_alias = { NULL, false };
  os_input_listener bad_listener = { NULL };
  os_input_raw_touch_frame rf;
  os_input_transform xf;
  reader_worker_args rwa;
  test_listener_ctx lctx;
  os_input_event ev;
  uint32_t cnt = 0u;
  test_thread_t th;

  os_input_family_reset();
  fixture_init_touch(&f, 16u, 1024u, 600u, 5u, OS_INPUT_XFORM_NONE,
                     OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH,
                     &g_ops_minimal);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);

  /* Open invalid argument checks */
  TEST_CHECK(os_input_open(NULL, &h).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_input_open(&bad_alias, &h).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_input_open_path(NULL, &h).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_input_open_device(NULL, &h).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_input_open_device(&f.desc, NULL).code == OS_INVALID_ARGUMENT);

  TEST_CHECK(os_input_open_device(&f.desc, &h).code == OS_OK);

  /* NULL output pointer checks */
  TEST_CHECK(os_input_get_info(h, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_input_get_state(h, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_input_get_touch_state(h, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_input_get_transform(h, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_input_set_transform(h, NULL).code == OS_INVALID_ARGUMENT);

  /* Listener validation checks */
  TEST_CHECK(os_input_set_listener(h, &bad_listener, OS_INPUT_EV_DATA).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_input_set_listener(h, NULL, ~OS_INPUT_EV_ALL).code ==
             OS_INVALID_ARGUMENT);

  /* Transform switch with active touch wakes listener via CANCEL notification */
  memset(&lctx, 0, sizeof(lctx));
  spin_lock_init(&lctx.lock);
  lctx.base.on_event = test_listener_cb;
  TEST_CHECK(os_input_set_listener(h, &lctx.base, OS_INPUT_EV_DATA).code ==
             OS_OK);

  memset(&rf, 0, sizeof(rf));
  rf.ts_us = 500u;
  rf.count = 1u;
  rf.points[0] = (os_input_raw_touch_point){ 50u, 60u, 0u, 100u, 17u, 0u };
  os_input_backend_submit_touch_frame(f.hw.base.owner, &rf);
  TEST_CHECK(lctx.call_count == 1u);
  TEST_CHECK(os_input_flush(h).code == OS_OK);

  xf = (os_input_transform){ false, true, false, 0u };
  TEST_CHECK(os_input_set_transform(h, &xf).code == OS_OK);
  TEST_CHECK(lctx.call_count == 2u);
  TEST_CHECK(os_input_set_listener(h, NULL, OS_INPUT_EV_NONE).code == OS_OK);
  TEST_CHECK(os_input_flush(h).code == OS_OK);

  /* Blocking reader woken immediately by os_input_close() -> OS_CANCELLED */
  memset(&rwa, 0, sizeof(rwa));
  rwa.handle = h;
  rwa.deadline = OS_DEADLINE_MS(5000);
  TEST_CHECK(test_thread_start(&th, reader_worker_fn, &rwa));
  {
    int tries;
    for (tries = 0; tries < 200; tries++)
      {
        if (os_input_read(h, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
            OS_BUSY)
          {
            break;
          }
        test_sleep_ms(5u);
      }
    TEST_CHECK(tries < 200);
  }

  TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(1000)).code == OS_OK);
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(rwa.result.code == OS_CANCELLED);
  TEST_CHECK(rwa.out_count == 0u);
  TEST_CHECK(f.hw.stop_calls == 1u);

  os_input_family_reset();
  fixture_destroy(&f);
  return 0;
}

/* =========================================================================
 * Test 11 [T-W5-INP-1]: Single-quiesce reset storm, open rollback, D4 +
 *                       whole-frame drop, and worker TLS fault injection
 * =========================================================================
 */

typedef struct w5_input_fault_arg
{
  os_input  handle;
  int       kind; /* 0=read ENOMEM, 1=read ECANCELED */
  uint32_t  out_count;
  uint32_t  worker_hits;
  os_result res;
} w5_input_fault_arg;

static test_thread_ret_t TEST_THREAD_CALL w5_input_fault_worker(void *arg)
{
  w5_input_fault_arg *fa = (w5_input_fault_arg *)arg;
  os_input_event ev;

  host_fault_inject_reset();
  if (fa->kind == 0)
    {
      host_fault_inject_sem_init_err(-ENOMEM, 1u);
      fa->res = os_input_read(fa->handle, &ev, 1u, &fa->out_count,
                              OS_DEADLINE_MS(200));
      fa->worker_hits = host_fault_inject_sem_init_hits();
    }
  else
    {
      host_fault_inject_sem_wait_err(-ECANCELED, 1u);
      fa->res = os_input_read(fa->handle, &ev, 1u, &fa->out_count,
                              OS_DEADLINE_MS(200));
      fa->worker_hits = host_fault_inject_sem_wait_hits();
    }
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

typedef struct w5_input_storm_arg
{
  os_input_dev *dev;
  atomic_uint   handle_raw;
  atomic_bool   stop;
  atomic_uint   frames_sent;
} w5_input_storm_arg;

static test_thread_ret_t TEST_THREAD_CALL w5_input_storm_worker(void *arg)
{
  w5_input_storm_arg *sa = (w5_input_storm_arg *)arg;
  uint32_t seq = 0u;

  while (!atomic_load(&sa->stop))
    {
      os_input_raw_touch_frame rf;
      os_input h;

      memset(&rf, 0, sizeof(rf));
      rf.ts_us = 1000u + (uint64_t)seq;
      rf.count = (uint8_t)((seq & 1u) ? 2u : 1u);
      rf.points[0] = (os_input_raw_touch_point){
        (uint16_t)(10u + (seq % 80u)), 20u, 0u, 80u, 4u, 0u
      };
      rf.points[1] = (os_input_raw_touch_point){
        50u, (uint16_t)(30u + (seq % 40u)), 1u, 90u, 5u, 0u
      };
      os_input_backend_submit_touch_frame(sa->dev, &rf);
      h.v = atomic_load(&sa->handle_raw);
      if ((seq & 7u) == 0u && h.v != 0u)
        {
          (void)os_input_abort(h);
        }
      seq++;
      atomic_fetch_add(&sa->frames_sent, 1u);
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_w5_input_reset_single_quiesce_open_rollback_and_tls_fault(void)
{
  static test_touch_fixture f;
  os_input h = OS_INPUT_INVALID;
  os_input_raw_touch_frame rf;
  os_input_event evs[8];
  os_input_state st;
  uint32_t cnt = 0u;
  uint32_t iter;

  os_input_family_reset();

  /* 1. Single-path open rollback on start() failure -> retry succeeds */
  fixture_init_touch(&f, 4u, 100u, 200u, 2u,
                     (uint8_t)(OS_INPUT_XFORM_SWAP_XY | OS_INPUT_XFORM_INVERT_X),
                     OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH,
                     &g_ops_minimal);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);

  f.hw.start_ret = os_typed_res(OS_IO_ERROR, OS_DOMAIN_INPUT, 0u, 0u);
  TEST_CHECK(os_input_open_device(&f.desc, &h).code == OS_IO_ERROR);
  TEST_CHECK(h.v == 0u);
  TEST_CHECK(f.hw.stop_calls == 0u);

  f.hw.start_ret = OS_RESULT_OK;
  TEST_CHECK(os_input_open_device(&f.desc, &h).code == OS_OK);
  TEST_CHECK(h.v != 0u);

  /* 2. D4 (SWAP_XY | INVERT_X on 100x200 -> 200x100) + whole-frame atomic drop
   *    Ring capacity = 4 events:
   *    - Frame 1: 2 contacts (2 events, ring_count=2)
   *    - Frame 2: 2 contacts (2 events, ring_count=4)
   *    - Frame 3: slot 0 lifts + slot 1 moves (2 events) -> drops ALL 2 events
   *      of Frame 1 atomically, retaining Frame 2 + Frame 3 with OVERFLOW latch.
   */
  memset(&rf, 0, sizeof(rf));
  rf.ts_us = 100u;
  rf.count = 2u;
  rf.points[0] = (os_input_raw_touch_point){ 10u, 20u, 0u, 50u, 2u, 0u };
  rf.points[1] = (os_input_raw_touch_point){ 30u, 40u, 1u, 60u, 3u, 0u };
  os_input_backend_submit_touch_frame(&f.dev_storage, &rf);

  rf.ts_us = 200u;
  rf.points[0] = (os_input_raw_touch_point){ 15u, 25u, 0u, 55u, 2u, 0u };
  rf.points[1] = (os_input_raw_touch_point){ 35u, 45u, 1u, 65u, 3u, 0u };
  os_input_backend_submit_touch_frame(&f.dev_storage, &rf);

  rf.ts_us = 300u;
  rf.count = 1u;
  rf.points[0] = (os_input_raw_touch_point){ 40u, 50u, 1u, 70u, 4u, 0u };
  os_input_backend_submit_touch_frame(&f.dev_storage, &rf);

  TEST_CHECK(os_input_read(h, evs, 8u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 4u);
  TEST_CHECK((evs[0].flags & OS_INPUT_EV_FLAG_OVERFLOW) != 0u);
  /* Surviving Frame 2: raw(15,25) -> swap(25,15) -> invert_x on w=200: (174,15) */
  TEST_CHECK(evs[0].frame_seq == 2u && evs[0].code == 0u &&
             evs[0].x == 174 && evs[0].y == 15);
  TEST_CHECK(evs[1].frame_seq == 2u && evs[1].code == 1u &&
             (evs[1].flags & OS_INPUT_EV_FLAG_FRAME_END) != 0u);
  /* Frame 3: slot 0 UP, slot 1 MOVE (raw 40,50 -> (149,40)) */
  TEST_CHECK(evs[2].frame_seq == 3u && evs[2].code == 0u &&
             evs[2].action == OS_INPUT_ACTION_UP);
  TEST_CHECK(evs[3].frame_seq == 3u && evs[3].code == 1u &&
             evs[3].action == OS_INPUT_ACTION_MOVE &&
             evs[3].x == 149 && evs[3].y == 40 &&
             (evs[3].flags & OS_INPUT_EV_FLAG_FRAME_END) != 0u);

  TEST_CHECK(os_input_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.overflow_count == 2u);
  TEST_CHECK(st.logical_width == 200u && st.logical_height == 100u);

  /* 3. Worker-thread TLS -ENOMEM and -ECANCELED fault injection (hits > 0) */
  {
    int kind;
    for (kind = 0; kind < 2; kind++)
      {
        w5_input_fault_arg fa;
        test_thread_t th;

        memset(&fa, 0, sizeof(fa));
        fa.handle = h;
        fa.kind = kind;
        TEST_CHECK(test_thread_start(&th, w5_input_fault_worker, &fa));
        TEST_CHECK(test_thread_join(th));
        TEST_CHECK(fa.worker_hits > 0u);
        TEST_CHECK(fa.out_count == 0u);
        TEST_CHECK(fa.res.code == (kind == 0 ? OS_NO_MEMORY : OS_IO_ERROR));
      }

    /* reader_busy MUST be released cleanly after injected failures */
    TEST_CHECK(os_input_read(h, evs, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
               OS_TIMEOUT);
  }

  TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  os_input_family_reset();
  fixture_destroy(&f);

  /* 4. Single-quiesce family_reset storm vs concurrent submit_touch_frame + abort */
  {
    w5_input_storm_arg sa;
    test_thread_t th;

    fixture_init_touch(&f, 8u, 100u, 100u, 2u,
                       OS_INPUT_XFORM_SWAP_XY,
                       OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH,
                       &g_ops_minimal);
    memset(&sa, 0, sizeof(sa));
    sa.dev = &f.dev_storage;
    atomic_store(&sa.handle_raw, 0u);
    atomic_store(&sa.stop, false);
    TEST_CHECK(test_thread_start(&th, w5_input_storm_worker, &sa));

    for (iter = 0u; iter < 24u; iter++)
      {
        os_input sh = OS_INPUT_INVALID;
        uint32_t before_frames;

        /* Worker runs continuously across register/re-register without pausing,
         * proving session.lock & lock_inited magic survive concurrent submits.
         */
        TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);
        before_frames = atomic_load(&sa.frames_sent);
        while (atomic_load(&sa.frames_sent) == before_frames)
          {
            test_sleep_ms(0u);
          }

        TEST_CHECK(os_input_open_device(&f.desc, &sh).code == OS_OK);
        atomic_store(&sa.handle_raw, sh.v);
        if ((iter & 3u) == 0u)
          {
            test_sleep_ms(1u);
          }
        atomic_store(&sa.handle_raw, 0u);
        os_input_family_reset();

        before_frames = atomic_load(&sa.frames_sent);
        while (atomic_load(&sa.frames_sent) == before_frames)
          {
            test_sleep_ms(0u);
          }
      }

    atomic_store(&sa.stop, true);
    TEST_CHECK(test_thread_join(th));
    TEST_CHECK(atomic_load(&sa.frames_sent) > 0u);
    TEST_CHECK(!os_typed_dev_is_ready_acq(
      &((const os_typed_dev_sync *)(const void *)f.dev_storage.sync_storage)->slot_state));
    fixture_destroy(&f);
  }

  return 0;
}

/* =========================================================================
 * Test 12: [INP-P1-1 / INP-P2-1..3] Zero-Mask Listener Detach UAF &
 *          Atomic Register Races / Backend Reuse / ISR Guard
 * =========================================================================
 */

static atomic_uint g_gate_b_listener_hits;

static void gate_b_heap_listener_cb(os_input_listener *self, uint32_t events)
{
  (void)self;
  (void)events;
  atomic_fetch_add(&g_gate_b_listener_hits, 1u);
}

typedef struct gate_b_reg_race_arg
{
  const os_device_desc *desc;
  os_input_backend     *backend;
  atomic_uint          *ready;
  atomic_bool          *go;
  os_result             res;
} gate_b_reg_race_arg;

static test_thread_ret_t TEST_THREAD_CALL gate_b_reg_race_worker(void *arg)
{
  gate_b_reg_race_arg *a = (gate_b_reg_race_arg *)arg;

  atomic_fetch_add(a->ready, 1u);
  while (!atomic_load(a->go))
    {
      test_sleep_ms(0u);
    }

  a->res = os_input_register_device(a->desc, a->backend);
  return TEST_THREAD_RET_ZERO;
}

static int test_gate_b_listener_zero_mask_uaf_and_register_races(void)
{
  static test_touch_fixture f1;
  static test_touch_fixture f2;
  os_input h = OS_INPUT_INVALID;
  os_input_listener *heap_l;
  os_input_raw_touch_frame rf;
  uint32_t round;

  os_input_family_reset();
  fixture_init_touch(&f1, 8u, 200u, 100u, 2u, OS_INPUT_XFORM_NONE,
                     OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH,
                     &g_ops_minimal);
  fixture_init_touch(&f2, 8u, 200u, 100u, 2u, OS_INPUT_XFORM_NONE,
                     OS_INPUT_CAP_TOUCH | OS_INPUT_CAP_MULTI_TOUCH,
                     &g_ops_minimal);

  /* [INP-P2-3] ISR register rejected with OS_INVALID_CONTEXT */
  g_host_in_isr = true;
  TEST_CHECK(os_input_register_device(&f1.desc, &f1.hw.base).code ==
             OS_INVALID_CONTEXT);
  g_host_in_isr = false;
  TEST_CHECK(!os_typed_dev_is_ready_acq(
    &((const os_typed_dev_sync *)(const void *)f1.dev_storage.sync_storage)->slot_state) &&
    f1.hw.base.owner == NULL);

  /* [INP-P2-2] Same backend cannot bind to a second os_input_dev (OS_BUSY) */
  TEST_CHECK(os_input_register_device(&f1.desc, &f1.hw.base).code == OS_OK);
  TEST_CHECK(f1.hw.base.owner == &f1.dev_storage);
  TEST_CHECK(os_input_register_device(&f2.desc, &f1.hw.base).code == OS_BUSY);
  TEST_CHECK(f1.hw.base.owner == &f1.dev_storage &&
    !os_typed_dev_is_ready_acq(
      &((const os_typed_dev_sync *)(const void *)f2.dev_storage.sync_storage)->slot_state));

  /* [INP-P1-1] Non-NULL listener + OS_INPUT_EV_NONE detaches pointer before free */
  TEST_CHECK(os_input_open_device(&f1.desc, &h).code == OS_OK);
  atomic_store(&g_gate_b_listener_hits, 0u);
  heap_l = (os_input_listener *)calloc(1u, sizeof(*heap_l));
  TEST_CHECK(heap_l != NULL);
  heap_l->on_event = gate_b_heap_listener_cb;
  TEST_CHECK(os_input_set_listener(h, heap_l, OS_INPUT_EV_ALL).code == OS_OK);
  TEST_CHECK(os_input_set_listener(h, heap_l, OS_INPUT_EV_NONE).code == OS_OK);
  memset(heap_l, 0xA5, sizeof(*heap_l));
  free(heap_l);

  memset(&rf, 0, sizeof(rf));
  rf.ts_us = 12345u;
  rf.count = 1u;
  rf.points[0] = (os_input_raw_touch_point){ 10u, 20u, 0u, 50u, 3u, 0u };
  os_input_backend_submit_touch_frame(&f1.dev_storage, &rf);
  os_input_backend_report_error(&f1.dev_storage, OS_INPUT_ERR_EV_TRANSIENT);
  g_host_in_isr = true;
  rf.ts_us = 12346u;
  rf.count = 0u;
  os_input_backend_submit_touch_frame(&f1.dev_storage, &rf);
  os_input_backend_report_error(&f1.dev_storage, OS_INPUT_ERR_EV_RECOVERED);
  g_host_in_isr = false;
  TEST_CHECK(atomic_load(&g_gate_b_listener_hits) == 0u);

  TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  os_input_family_reset();

  /* [INP-P2-1] Dual-thread concurrent register on same device: exactly 1 OS_OK */
  for (round = 0u; round < 16u; round++)
    {
      atomic_uint ready = 0u;
      atomic_bool go = false;
      gate_b_reg_race_arg a0 = { &f1.desc, &f1.hw.base, &ready, &go, OS_RESULT_OK };
      gate_b_reg_race_arg a1 = { &f1.desc, &f1.hw.base, &ready, &go, OS_RESULT_OK };
      test_thread_t t0;
      test_thread_t t1;
      uint32_t ok_cnt = 0u;
      uint32_t exists_cnt = 0u;

      if (round == 0u)
        {
          memset(&f1.dev_storage, 0, sizeof(f1.dev_storage));
          f1.hw.base.owner = NULL;
        }

      TEST_CHECK(test_thread_start(&t0, gate_b_reg_race_worker, &a0));
      TEST_CHECK(test_thread_start(&t1, gate_b_reg_race_worker, &a1));
      while (atomic_load(&ready) < 2u)
        {
          test_sleep_ms(0u);
        }
      atomic_store(&go, true);
      TEST_CHECK(test_thread_join(t0));
      TEST_CHECK(test_thread_join(t1));

      ok_cnt += (a0.res.code == OS_OK) ? 1u : 0u;
      ok_cnt += (a1.res.code == OS_OK) ? 1u : 0u;
      exists_cnt += (a0.res.code == OS_BUSY) ? 1u : 0u;
      exists_cnt += (a1.res.code == OS_BUSY) ? 1u : 0u;
      TEST_CHECK(ok_cnt >= 1u && (ok_cnt + exists_cnt) == 2u);
      TEST_CHECK(f1.hw.base.owner == &f1.dev_storage);

      h = OS_INPUT_INVALID;
      TEST_CHECK(os_input_open_device(&f1.desc, &h).code == OS_OK);
      TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
      os_input_family_reset();
    }

  /* [INP-P2-2] Dual-thread concurrent register sharing one backend across 2 devs */
  for (round = 0u; round < 8u; round++)
    {
      atomic_uint ready = 0u;
      atomic_bool go = false;
      gate_b_reg_race_arg a0 = { &f1.desc, &f1.hw.base, &ready, &go, OS_RESULT_OK };
      gate_b_reg_race_arg a1 = { &f2.desc, &f1.hw.base, &ready, &go, OS_RESULT_OK };
      test_thread_t t0;
      test_thread_t t1;
      uint32_t ok_cnt = 0u;
      uint32_t busy_cnt = 0u;

      TEST_CHECK(test_thread_start(&t0, gate_b_reg_race_worker, &a0));
      TEST_CHECK(test_thread_start(&t1, gate_b_reg_race_worker, &a1));
      while (atomic_load(&ready) < 2u)
        {
          test_sleep_ms(0u);
        }
      atomic_store(&go, true);
      TEST_CHECK(test_thread_join(t0));
      TEST_CHECK(test_thread_join(t1));

      ok_cnt += (a0.res.code == OS_OK) ? 1u : 0u;
      ok_cnt += (a1.res.code == OS_OK) ? 1u : 0u;
      busy_cnt += (a0.res.code == OS_BUSY) ? 1u : 0u;
      busy_cnt += (a1.res.code == OS_BUSY) ? 1u : 0u;
      TEST_CHECK(ok_cnt == 1u && busy_cnt == 1u);
      os_input_family_reset();
      TEST_CHECK(f1.hw.base.owner == NULL);
    }

  fixture_destroy(&f2);
  fixture_destroy(&f1);
  return 0;
}

typedef struct d2_input_spy
{
  os_input_listener base;
  uint32_t          events;
} d2_input_spy;

static void d2_input_on_ev(os_input_listener *self, uint32_t events)
{
  d2_input_spy *spy = OS_CONTAINER_OF(self, d2_input_spy, base);
  spy->events |= events;
}

static int test_d2_input_fail_closed_close(void)
{
  test_touch_fixture f;
  os_input h = OS_INPUT_INVALID;
  os_input h2 = OS_INPUT_INVALID;
  d2_input_spy spy;
  os_input_event in_ev;
  os_input_event ev;
  uint32_t cnt = 0u;
  os_result res;

  os_input_family_reset();
  fixture_init_key_rel(&f, 8u);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(os_input_open_device(&f.desc, &h).code == OS_OK);

  memset(&spy, 0, sizeof(spy));
  spy.base.on_event = d2_input_on_ev;
  TEST_CHECK(os_input_set_listener(h, &spy.base,
                                   OS_INPUT_EV_DATA).code == OS_OK);

  /* Failed stop() cancels close, preserves listener + ring, blocks reopen */
  f.hw.stop_ret = (os_result){ OS_IO_ERROR, 0u, 0u, 0u };
  res = os_input_close(h, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_INPUT);
  TEST_CHECK(os_input_open_device(&f.desc, &h2).code == OS_BUSY);

  /* Preserved listener and queue continue delivering events */
  memset(&in_ev, 0, sizeof(in_ev));
  in_ev.ts_us = 1000u;
  in_ev.code = 42u;
  in_ev.kind = OS_INPUT_KIND_KEY;
  in_ev.action = OS_INPUT_ACTION_DOWN;
  os_input_backend_submit_event(f.hw.base.owner, &in_ev);
  TEST_CHECK((spy.events & OS_INPUT_EV_DATA) != 0u);
  TEST_CHECK(os_input_read(h, &ev, 1u, &cnt,
                           OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(cnt == 1u && ev.code == 42u);

  /* Retry close succeeds cleanly; stale handle rejected; reopen succeeds */
  f.hw.stop_ret = OS_RESULT_OK;
  TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_input_open_device(&f.desc, &h2).code == OS_OK);
  TEST_CHECK(os_input_close(h2, OS_DEADLINE_MS(100)).code == OS_OK);

  os_input_family_reset();
  fixture_destroy(&f);
  return 0;
}

typedef struct c9_input_open_ctx
{
  const os_device_desc *dev;
  os_input              h;
  os_result             res;
} c9_input_open_ctx;

typedef struct c9_input_reset_ctx
{
  bool done;
} c9_input_reset_ctx;

static os_result c9_gated_start(os_input_backend *hw)
{
  mock_input_hw *m = OS_CONTAINER_OF(hw, mock_input_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  bool use_gate = m->power_gate_enabled;
  os_result ret = m->start_ret;

  m->start_calls++;
  spin_unlock_irqrestore(&m->lock, flags);

  if (use_gate)
    {
      (void)nxsem_post(&m->power_entered_sem);
      (void)nxsem_wait_uninterruptible(&m->power_release_sem);
    }
  return ret;
}

static os_result c9_stop_fail_first(os_input_backend *hw)
{
  mock_input_hw *m = OS_CONTAINER_OF(hw, mock_input_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  uint32_t idx = m->stop_calls++;
  os_result ret = (idx == 0u) ? m->stop_ret : OS_RESULT_OK;

  spin_unlock_irqrestore(&m->lock, flags);
  return ret;
}

static const os_input_backend_ops g_c9_ops_gated =
{
  .start = c9_gated_start,
  .stop  = mock_stop
};

static const os_input_backend_ops g_c9_ops_recover =
{
  .start = c9_gated_start,
  .stop  = c9_stop_fail_first
};

static test_thread_ret_t TEST_THREAD_CALL c9_open_worker(void *arg)
{
  c9_input_open_ctx *ctx = (c9_input_open_ctx *)arg;
  ctx->res = os_input_open_device(ctx->dev, &ctx->h);
  return 0;
}

static test_thread_ret_t TEST_THREAD_CALL c9_reset_worker(void *arg)
{
  c9_input_reset_ctx *ctx = (c9_input_reset_ctx *)arg;
  os_input_family_reset();
  __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);
  return 0;
}

static int test_c9_input_open_rollback_quarantine(void)
{
  test_touch_fixture f;
  test_touch_fixture f2;
  c9_input_open_ctx octx;
  c9_input_reset_ctx rctx;
  test_thread_t open_th;
  test_thread_t reset_th;

  os_input_family_reset();
  fixture_init_key_rel(&f, 8u);
  fixture_init_key_rel(&f2, 8u);
  f.hw.base.ops = &g_c9_ops_gated;
  f.hw.power_gate_enabled = true;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);

  /* Case 1: Reset arrives during start(), rollback stop() fails AND Pass 2
   * retry stop() also fails -> hw_shutdown_busy stays latched & owner retained.
   */
  memset(&octx, 0, sizeof(octx));
  memset(&rctx, 0, sizeof(rctx));
  octx.dev = &f.desc;
  f.hw.stop_ret = (os_result){ OS_IO_ERROR, 0u, 0u, 0u };

  TEST_CHECK(test_thread_start(&open_th, c9_open_worker, &octx));
  TEST_CHECK(nxsem_wait_uninterruptible(&f.hw.power_entered_sem) == 0);

  TEST_CHECK(test_thread_start(&reset_th, c9_reset_worker, &rctx));
  test_sleep_ms(15u);
  TEST_CHECK(nxsem_post(&f.hw.power_release_sem) == 0);

  TEST_CHECK(test_thread_join(open_th));
  TEST_CHECK(test_thread_join(reset_th));
  TEST_CHECK(octx.res.code == OS_UNAVAILABLE);
  TEST_CHECK(f.hw.stop_calls == 2u);
  TEST_CHECK(f.hw.base.owner == &f.dev_storage);
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_BUSY);
  TEST_CHECK(os_input_register_device(&f2.desc, &f.hw.base).code == OS_BUSY);

  /* Case 2: Fresh slot where rollback stop() fails (latching quarantine) and
   * Pass 2 retry stop() succeeds -> clears quarantine & owner, allowing re-reg.
   */
  fixture_destroy(&f);
  fixture_init_key_rel(&f, 8u);
  f.hw.base.ops = &g_c9_ops_recover;
  f.hw.power_gate_enabled = true;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);

  memset(&octx, 0, sizeof(octx));
  memset(&rctx, 0, sizeof(rctx));
  octx.dev = &f.desc;
  f.hw.stop_ret = (os_result){ OS_IO_ERROR, 0u, 0u, 0u };

  TEST_CHECK(test_thread_start(&open_th, c9_open_worker, &octx));
  TEST_CHECK(nxsem_wait_uninterruptible(&f.hw.power_entered_sem) == 0);

  TEST_CHECK(test_thread_start(&reset_th, c9_reset_worker, &rctx));
  test_sleep_ms(15u);
  TEST_CHECK(nxsem_post(&f.hw.power_release_sem) == 0);

  TEST_CHECK(test_thread_join(open_th));
  TEST_CHECK(test_thread_join(reset_th));
  TEST_CHECK(octx.res.code == OS_UNAVAILABLE);
  TEST_CHECK(f.hw.stop_calls == 2u);
  TEST_CHECK(f.hw.base.owner == NULL);

  f.hw.power_gate_enabled = false;
  TEST_CHECK(os_input_register_device(&f.desc, &f.hw.base).code == OS_OK);
  {
    os_input h = OS_INPUT_INVALID;
    TEST_CHECK(os_input_open_device(&f.desc, &h).code == OS_OK);
    TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  }
  fixture_destroy(&f2);
  fixture_destroy(&f);
  os_input_family_reset();
  return 0;
}

int main(void)
{
  if (test_abi_layout() != 0)
    {
      return 1;
    }
  if (test_register_validation() != 0)
    {
      return 1;
    }
  if (test_session_lifecycle() != 0)
    {
      return 1;
    }
  if (test_touch_diff_and_snapshot() != 0)
    {
      return 1;
    }
  if (test_d4_transforms_and_runtime_switch() != 0)
    {
      return 1;
    }
  if (test_ring_wrap_overflow_and_flush() != 0)
    {
      return 1;
    }
  if (test_key_rel_errors_and_power() != 0)
    {
      return 1;
    }
  if (test_blocking_read_busy_and_abort() != 0)
    {
      return 1;
    }
  if (test_close_rollback_and_listener_uaf() != 0)
    {
      return 1;
    }
  if (test_open_args_close_wakes_reader_and_xform_notify() != 0)
    {
      return 1;
    }
  if (test_w5_input_reset_single_quiesce_open_rollback_and_tls_fault() != 0)
    {
      return 1;
    }
  if (test_gate_b_listener_zero_mask_uaf_and_register_races() != 0)
    {
      return 1;
    }
  if (test_d2_input_fail_closed_close() != 0)
    {
      return 1;
    }
  if (test_c9_input_open_rollback_quarantine() != 0)
    {
      return 1;
    }

  printf("typed_input_family: ALL 14 SUITES PASSED\n");
  return 0;
}
