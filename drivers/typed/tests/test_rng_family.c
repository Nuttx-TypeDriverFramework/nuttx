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
#include <nuttx/config.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/rng.h>
#include <nuttx/typed/backend/rng_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/rng.h>
#include <nuttx/typed/types.h>

#include <errno.h>
#include <host_fault_inject.h>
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

#define H743_CAPS \
  (OS_RNG_CAP_TRNG | \
   OS_RNG_CAP_HEALTH_MONITOR | \
   OS_RNG_CAP_CLOCK_MONITOR)

#define H723_CAPS \
  (H743_CAPS | OS_RNG_CAP_FIPS_CONDITIONED)

typedef struct mock_rng_hw
{
  os_rng_backend backend;
  uint32_t       session_open_calls;
  uint32_t       session_close_calls;
  uint32_t       generate_calls;
  uint32_t       prng_state;
  bool           fail_session_open;
  os_result      session_open_err;
  uint32_t       fail_on_call; /* 1-based generate call index to fail */
  os_result      fail_result;
  uint32_t       fail_seed_diag;
  uint32_t       fail_clock_diag;
  uint32_t       transient_seed_on_call; /* 1-based call to report recovered seed error */
  uint32_t       transient_seed_count;
  bool           empty_fifo_on_immediate;
  bool           clock_fault_latched;
  bool           seed_fault_latched;
  uint32_t       delay_ms_per_call;
  bool           gate_enabled;
  uint32_t       gate_on_call; /* 0 = every call, else 1-based call index */
  sem_t          entered_sem;
  sem_t          release_sem;
  bool           sems_ready;
} mock_rng_hw;

static os_rng_dev g_dev_storage;
static os_rng_family_config_t g_fam_cfg;
static os_device_desc g_dev_desc;
static mock_rng_hw g_mock;

static uint32_t mock_xorshift32(uint32_t *state)
{
  uint32_t x = *state;
  if (x == 0u)
    {
      x = UINT32_C(0xA5A55A5A);
    }
  x ^= x << 13u;
  x ^= x >> 17u;
  x ^= x << 5u;
  *state = x;
  return x;
}

static bool buf_is_all_zero(const uint8_t *buf, size_t len)
{
  size_t i;

  for (i = 0u; i < len; i++)
    {
      if (buf[i] != 0u)
        {
          return false;
        }
    }
  return true;
}

static bool buf_is_all_byte(const uint8_t *buf, size_t len, uint8_t val)
{
  size_t i;

  for (i = 0u; i < len; i++)
    {
      if (buf[i] != val)
        {
          return false;
        }
    }
  return true;
}

static os_result mock_session_open(os_rng_backend *backend)
{
  mock_rng_hw *m = OS_CONTAINER_OF(backend, mock_rng_hw, backend);
  m->session_open_calls++;
  if (m->fail_session_open)
    {
      return m->session_open_err;
    }
  return OS_RESULT_OK;
}

static void mock_session_close(os_rng_backend *backend)
{
  mock_rng_hw *m = OS_CONTAINER_OF(backend, mock_rng_hw, backend);
  m->session_close_calls++;
}

static os_result mock_generate(os_rng_backend *backend,
                               uint8_t *buf,
                               size_t len,
                               os_deadline deadline,
                               os_rng_slice_diag *diag)
{
  mock_rng_hw *m = OS_CONTAINER_OF(backend, mock_rng_hw, backend);
  uint32_t call_no;
  size_t off = 0u;

  m->generate_calls++;
  call_no = m->generate_calls;

  if (m->gate_enabled && (m->gate_on_call == 0u || m->gate_on_call == call_no))
    {
      (void)nxsem_post(&m->entered_sem);
      (void)nxsem_wait_uninterruptible(&m->release_sem);
    }

  if (m->delay_ms_per_call > 0u)
    {
      test_sleep_ms(m->delay_ms_per_call);
    }

  /* Fault-first ordering contract: clock -> seed -> immediate DRDY/BUSY */
  if (m->clock_fault_latched)
    {
      if (diag != NULL)
        {
          diag->clock_errors++;
        }
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_RNG, 0u, OS_RNG_ERR_CLOCK_ERROR };
    }

  if (m->seed_fault_latched)
    {
      if (diag != NULL)
        {
          diag->seed_errors++;
        }
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_RNG, 0u, OS_RNG_ERR_SEED_ERROR };
    }

  if (deadline.monotonic_ns == 0u && m->empty_fifo_on_immediate)
    {
      return (os_result){ OS_BUSY, OS_DOMAIN_RNG, 0u, 0u };
    }

  if (m->fail_on_call != 0u && m->fail_on_call == call_no)
    {
      /* Deliberately write partial non-zero bytes before failing to verify
       * core rng_zeroize() wipes the entire caller buffer.
       */
      memset(buf, 0x5Au, len);
      if (diag != NULL)
        {
          diag->seed_errors  += m->fail_seed_diag;
          diag->clock_errors += m->fail_clock_diag;
        }
      return m->fail_result;
    }

  if (m->transient_seed_on_call != 0u && m->transient_seed_on_call == call_no)
    {
      if (diag != NULL)
        {
          diag->seed_errors += m->transient_seed_count;
        }
    }

  while (off < len)
    {
      uint32_t w = mock_xorshift32(&m->prng_state);
      size_t take = (len - off >= 4u) ? 4u : (len - off);
      memcpy(buf + off, &w, take);
      off += take;
    }

  return OS_RESULT_OK;
}

static const os_rng_backend_ops g_mock_ops =
{
  .session_open  = mock_session_open,
  .session_close = mock_session_close,
  .generate      = mock_generate
};

static void mock_teardown(void)
{
  os_rng_family_reset();
  if (g_mock.sems_ready)
    {
      (void)nxsem_destroy(&g_mock.entered_sem);
      (void)nxsem_destroy(&g_mock.release_sem);
      g_mock.sems_ready = false;
    }
}

static int mock_setup(uint32_t caps, uint32_t word_bytes, uint32_t clock_hz)
{
  os_rng_family_reset();
  memset(&g_dev_storage, 0, sizeof(g_dev_storage));
  memset(&g_fam_cfg, 0, sizeof(g_fam_cfg));
  memset(&g_dev_desc, 0, sizeof(g_dev_desc));
  memset(&g_mock, 0, sizeof(g_mock));

  TEST_CHECK(nxsem_init(&g_mock.entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_mock.release_sem, 0, 0) == 0);
  g_mock.sems_ready = true;
  g_mock.prng_state = UINT32_C(0x13579BDF);

  g_dev_desc.name          = "rng0";
  g_dev_desc.family        = OS_FAMILY_RNG;
  g_dev_desc.state         = OS_DEVICE_STATE_READY;
  g_dev_desc.runtime       = (uint8_t *)&g_dev_storage;
  g_dev_desc.family_config = (uint8_t *)&g_fam_cfg;

  g_mock.backend.ops             = &g_mock_ops;
  g_mock.backend.info.caps       = caps;
  g_mock.backend.info.clock_hz   = clock_hz;
  g_mock.backend.info.word_bytes = word_bytes;

  TEST_CHECK(os_rng_register_device(&g_dev_desc, &g_mock.backend).code == OS_OK);
  return 0;
}

/* =========================================================================
 * 1. Lifecycle, Parking (0->1 / 1->0), Entry *out Zeroing & Stale Handles
 * =========================================================================
 */

static int test_lifecycle_parking_and_out_zeroing(void)
{
  os_rng h1 = OS_RNG_INVALID;
  os_rng h2 = OS_RNG_INVALID;
  os_rng stale;
  os_rng_info info;
  os_rng_state state;
  os_rng_alias bad_alias = { "nonexistent_rng", true };
  os_result res;
  uint32_t u32_val;
  uint64_t u64_val;

  TEST_CHECK(mock_setup(H723_CAPS, 4u, UINT32_C(48000000)) == 0);

  /* session_open failure rolls back and leaves *out == OS_RNG_INVALID */
  g_mock.fail_session_open = true;
  g_mock.session_open_err = (os_result){ OS_IO_ERROR, 0u, 0u, OS_RNG_ERR_CLOCK_ERROR };
  h1.v = UINT32_C(0xDEADBEEF);
  res = os_rng_open_device(&g_dev_desc, &h1);
  TEST_CHECK(res.code == OS_IO_ERROR &&
             res.domain == OS_DOMAIN_RNG &&
             os_rng_result_detail(res) == OS_RNG_ERR_CLOCK_ERROR &&
             h1.v == 0u);
  TEST_CHECK(g_mock.session_open_calls == 1u);
  TEST_CHECK(g_mock.session_close_calls == 0u);
  g_mock.fail_session_open = false;

  /* open_alias / open_path fail cleanly (OS_UNAVAILABLE when unbooted) and zero *out on entry */
  h1.v = UINT32_C(0xCAFEBABE);
  TEST_CHECK(os_rng_open(&bad_alias, &h1).code == OS_UNAVAILABLE && h1.v == 0u);
  h1.v = UINT32_C(0xCAFEBABE);
  TEST_CHECK(os_rng_open(NULL, &h1).code == OS_INVALID_ARGUMENT && h1.v == 0u);
  h1.v = UINT32_C(0xCAFEBABE);
  TEST_CHECK(os_rng_open_path("/dev/typed/no_such_rng", &h1).code == OS_UNAVAILABLE && h1.v == 0u);
  h1.v = UINT32_C(0xCAFEBABE);
  TEST_CHECK(os_rng_open_path(NULL, &h1).code == OS_INVALID_ARGUMENT && h1.v == 0u);

  /* First open triggers 0->1 session_open; second open does NOT */
  TEST_CHECK(os_rng_open_device(&g_dev_desc, &h1).code == OS_OK && h1.v != 0u);
  TEST_CHECK(g_mock.session_open_calls == 2u);
  TEST_CHECK(os_rng_open_device(&g_dev_desc, &h2).code == OS_OK && h2.v != 0u && h2.v != h1.v);
  TEST_CHECK(g_mock.session_open_calls == 2u);

  /* Info & state snapshots */
  TEST_CHECK(os_rng_get_info(h1, &info).code == OS_OK);
  TEST_CHECK(info.caps == H723_CAPS &&
             info.clock_hz == UINT32_C(48000000) &&
             info.word_bytes == 4u &&
             info.slice_bytes == (uint32_t)CONFIG_OS_RNG_SLICE_BYTES);

  TEST_CHECK(os_rng_get_state(h2, &state).code == OS_OK);
  TEST_CHECK(state.open_sessions == 2u && state.total_bytes == 0u);

  /* Close h1 -> still 1 open session, session_close NOT called */
  stale = h1;
  TEST_CHECK(os_rng_close(h1, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_mock.session_close_calls == 0u);

  /* Stale handle rejected everywhere, including len == 0, and *out zeroed */
  memset(&info, 0xFF, sizeof(info));
  TEST_CHECK(os_rng_get_info(stale, &info).code == OS_NOT_FOUND && info.caps == 0u);
  memset(&state, 0xFF, sizeof(state));
  TEST_CHECK(os_rng_get_state(stale, &state).code == OS_NOT_FOUND && state.open_sessions == 0u);
  TEST_CHECK(os_rng_fill(stale, NULL, 0u, OS_DEADLINE_INFINITE).code == OS_NOT_FOUND);
  u32_val = UINT32_C(0x11223344);
  TEST_CHECK(os_rng_read_u32(stale, &u32_val, OS_DEADLINE_INFINITE).code == OS_NOT_FOUND && u32_val == 0u);
  u64_val = UINT64_C(0x1122334455667788);
  TEST_CHECK(os_rng_read_u64(stale, &u64_val, OS_DEADLINE_INFINITE).code == OS_NOT_FOUND && u64_val == 0u);

  /* Close h2 -> 1->0 triggers session_close */
  TEST_CHECK(os_rng_close(h2, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_mock.session_close_calls == 1u);

  /* Re-open triggers 0->1 again with a fresh generation */
  TEST_CHECK(os_rng_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(g_mock.session_open_calls == 3u);
  TEST_CHECK(h1.v != stale.v);
  TEST_CHECK(os_rng_close(h1, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_mock.session_close_calls == 2u);

  mock_teardown();
  return 0;
}

/* =========================================================================
 * 2. Odd Lengths, Unaligned Buffers, Multi-Slice & read_u32 / read_u64
 * =========================================================================
 */

static int test_lengths_unaligned_and_words(void)
{
  static const size_t k_lens[] =
  {
    0u, 1u, 2u, 3u, 4u, 5u, 7u, 255u, 256u, 257u, 1024u
  };
  os_rng h = OS_RNG_INVALID;
  os_rng_state st;
  uint8_t raw_buf[1040];
  size_t i;
  size_t align_off;
  uint64_t expected_bytes = 0u;
  uint64_t expected_ops = 0u;
  uint64_t expected_slices = 0u;

  TEST_CHECK(mock_setup(H743_CAPS, 4u, UINT32_C(48000000)) == 0);
  TEST_CHECK(os_rng_open_device(&g_dev_desc, &h).code == OS_OK);

  for (i = 0u; i < sizeof(k_lens) / sizeof(k_lens[0]); i++)
    {
      size_t len = k_lens[i];

      for (align_off = 0u; align_off < 4u; align_off++)
        {
          uint8_t *dst = raw_buf + 4u + align_off;
          uint8_t guard_before = 0xA5u;
          uint8_t guard_after  = 0x5Au;

          memset(raw_buf, 0xCC, sizeof(raw_buf));
          dst[-1]  = guard_before;
          dst[len] = guard_after;

          TEST_CHECK(os_rng_fill(h, dst, len, OS_DEADLINE_INFINITE).code == OS_OK);
          TEST_CHECK(dst[-1] == guard_before);
          TEST_CHECK(dst[len] == guard_after);

          if (len > 0u)
            {
              size_t slices = (len + (size_t)CONFIG_OS_RNG_SLICE_BYTES - 1u) /
                              (size_t)CONFIG_OS_RNG_SLICE_BYTES;
              TEST_CHECK(!buf_is_all_byte(dst, len, 0xCCu));
              expected_bytes += (uint64_t)len;
              expected_ops++;
              expected_slices += (uint64_t)slices;
            }
        }
    }

  /* Verify read_u32 & read_u64 match backend byte stream deterministically */
  {
    uint32_t seed_snap = g_mock.prng_state;
    uint32_t w32 = 0u;
    uint64_t w64 = 0u;
    uint32_t exp0 = mock_xorshift32(&seed_snap);
    uint32_t exp1 = mock_xorshift32(&seed_snap);
    uint32_t exp2 = mock_xorshift32(&seed_snap);
    uint8_t exp64_bytes[8];
    uint64_t exp64 = 0u;

    memcpy(exp64_bytes, &exp1, 4u);
    memcpy(exp64_bytes + 4u, &exp2, 4u);
    memcpy(&exp64, exp64_bytes, 8u);

    TEST_CHECK(os_rng_read_u32(h, &w32, OS_DEADLINE_INFINITE).code == OS_OK);
    TEST_CHECK(w32 == exp0);
    expected_bytes += 4u;
    expected_ops++;
    expected_slices++;

    TEST_CHECK(os_rng_read_u64(h, &w64, OS_DEADLINE_INFINITE).code == OS_OK);
    TEST_CHECK(w64 == exp64);
    expected_bytes += 8u;
    expected_ops++;
    expected_slices++;
  }

  /* NULL out argument checks in thread context */
  TEST_CHECK(os_rng_read_u32(h, NULL, OS_DEADLINE_INFINITE).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_rng_read_u64(h, NULL, OS_DEADLINE_INFINITE).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_rng_fill(h, NULL, 16u, OS_DEADLINE_INFINITE).code == OS_INVALID_ARGUMENT);

  TEST_CHECK(os_rng_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.total_bytes == expected_bytes &&
             st.op_count == expected_ops &&
             st.slice_count == expected_slices &&
             st.error_count == 0u &&
             st.seed_error_count == 0u &&
             st.clock_error_count == 0u);

  TEST_CHECK(os_rng_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 3. Strong Atomic Failure Zeroize, Diagnostics & Transient Recovery
 * =========================================================================
 */

static int test_zeroize_and_diagnostics(void)
{
  os_rng h = OS_RNG_INVALID;
  os_rng_state st;
  uint8_t buf[600]; /* > 2 slices of 256 B */
  os_result res;

  TEST_CHECK(mock_setup(H723_CAPS, 4u, UINT32_C(48000000)) == 0);
  TEST_CHECK(os_rng_open_device(&g_dev_desc, &h).code == OS_OK);

  /* 3a. Thread-context invalid handle MUST still zeroize entire buf */
  memset(buf, 0xEE, sizeof(buf));
  res = os_rng_fill(OS_RNG_INVALID, buf, sizeof(buf), OS_DEADLINE_INFINITE);
  TEST_CHECK(res.code == OS_NOT_FOUND && buf_is_all_zero(buf, sizeof(buf)));

  /* 3b. ISR call to os_rng_fill MUST return OS_INVALID_CONTEXT and NOT touch buf */
  memset(buf, 0x77, sizeof(buf));
  g_host_in_isr = true;
  res = os_rng_fill(h, buf, sizeof(buf), OS_DEADLINE_INFINITE);
  g_host_in_isr = false;
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && buf_is_all_byte(buf, sizeof(buf), 0x77u));

  /* 3c. Mid-slice SEED_ERROR on slice #2: slice #1 wrote entropy, slice #2 wrote 0x5A
   *     and failed; ENTIRE buf[0..599] MUST be zeroized and total_bytes/op_count == 0.
   *     Also test domain normalization (domain=0 -> OS_DOMAIN_RNG) and fallback +1 when diag==0.
   */
  memset(buf, 0xAA, sizeof(buf));
  g_mock.generate_calls = 0u;
  g_mock.fail_on_call = 2u;
  g_mock.fail_result = (os_result){ OS_IO_ERROR, 0u, 0u, OS_RNG_ERR_SEED_ERROR };
  g_mock.fail_seed_diag = 0u;
  g_mock.fail_clock_diag = 0u;

  res = os_rng_fill(h, buf, sizeof(buf), OS_DEADLINE_INFINITE);
  TEST_CHECK(res.code == OS_IO_ERROR &&
             res.domain == OS_DOMAIN_RNG &&
             os_rng_result_detail(res) == OS_RNG_ERR_SEED_ERROR);
  TEST_CHECK(buf_is_all_zero(buf, sizeof(buf)));

  TEST_CHECK(os_rng_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.total_bytes == 0u &&
             st.op_count == 0u &&
             st.slice_count == 2u &&
             st.seed_error_count == 1u &&
             st.clock_error_count == 0u &&
             st.error_count == 1u);

  /* 3d. Mid-slice CLOCK_ERROR with explicit diag->clock_errors = 2 */
  memset(buf, 0xBB, sizeof(buf));
  g_mock.generate_calls = 0u;
  g_mock.fail_on_call = 2u;
  g_mock.fail_result = (os_result){ OS_IO_ERROR, OS_DOMAIN_RNG, 0u, OS_RNG_ERR_CLOCK_ERROR };
  g_mock.fail_seed_diag = 0u;
  g_mock.fail_clock_diag = 2u;

  res = os_rng_fill(h, buf, sizeof(buf), OS_DEADLINE_INFINITE);
  TEST_CHECK(res.code == OS_IO_ERROR &&
             os_rng_result_detail(res) == OS_RNG_ERR_CLOCK_ERROR);
  TEST_CHECK(buf_is_all_zero(buf, sizeof(buf)));

  TEST_CHECK(os_rng_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.clock_error_count == 2u && st.error_count == 2u);

  /* 3e. Mid-slice HW_FAULT */
  memset(buf, 0xCC, sizeof(buf));
  g_mock.generate_calls = 0u;
  g_mock.fail_on_call = 1u;
  g_mock.fail_result = (os_result){ OS_IO_ERROR, OS_DOMAIN_RNG, 0u, OS_RNG_ERR_HW_FAULT };
  g_mock.fail_clock_diag = 0u;

  res = os_rng_fill(h, buf, 64u, OS_DEADLINE_INFINITE);
  TEST_CHECK(res.code == OS_IO_ERROR &&
             os_rng_result_detail(res) == OS_RNG_ERR_HW_FAULT);
  TEST_CHECK(buf_is_all_zero(buf, 64u));

  /* 3f. Transient recoverable seed error: backend sets diag->seed_errors=3 & returns OS_OK.
   *     seed_error_count increases by 3, error_count MUST stay unchanged!
   */
  g_mock.fail_on_call = 0u;
  g_mock.generate_calls = 0u;
  g_mock.transient_seed_on_call = 1u;
  g_mock.transient_seed_count = 3u;
  TEST_CHECK(os_rng_fill(h, buf, 128u, OS_DEADLINE_INFINITE).code == OS_OK);
  g_mock.transient_seed_on_call = 0u;

  TEST_CHECK(os_rng_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.total_bytes == 128u &&
             st.op_count == 1u &&
             st.seed_error_count == 4u &&
             st.error_count == 3u);

  /* 3g. Fault-first under OS_DEADLINE_IMMEDIATE: clock/seed faults beat empty FIFO */
  g_mock.empty_fifo_on_immediate = true;
  g_mock.clock_fault_latched = true;
  memset(buf, 0xDD, 32u);
  res = os_rng_fill(h, buf, 32u, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_IO_ERROR &&
             os_rng_result_detail(res) == OS_RNG_ERR_CLOCK_ERROR &&
             buf_is_all_zero(buf, 32u));
  g_mock.clock_fault_latched = false;

  g_mock.seed_fault_latched = true;
  memset(buf, 0xDD, 32u);
  res = os_rng_fill(h, buf, 32u, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_IO_ERROR &&
             os_rng_result_detail(res) == OS_RNG_ERR_SEED_ERROR &&
             buf_is_all_zero(buf, 32u));
  g_mock.seed_fault_latched = false;

  /* 3h. Pure empty FIFO under OS_DEADLINE_IMMEDIATE -> OS_BUSY, zeroize buf,
   *     and MUST NOT increment error_count or timeout_count!
   */
  {
    os_rng_state before;
    os_rng_state after;

    TEST_CHECK(os_rng_get_state(h, &before).code == OS_OK);
    memset(buf, 0xEE, 32u);
    res = os_rng_fill(h, buf, 32u, OS_DEADLINE_IMMEDIATE);
    TEST_CHECK(res.code == OS_BUSY && buf_is_all_zero(buf, 32u));
    TEST_CHECK(os_rng_get_state(h, &after).code == OS_OK);
    TEST_CHECK(after.error_count == before.error_count &&
               after.timeout_count == before.timeout_count);
  }
  g_mock.empty_fifo_on_immediate = false;

  /* 3i. Already-expired finite deadline -> OS_TIMEOUT + zeroize + timeout_count++ */
  {
    os_rng_state before;
    os_rng_state after;
    os_deadline past = { 1u };

    TEST_CHECK(os_rng_get_state(h, &before).code == OS_OK);
    memset(buf, 0xFF, 64u);
    res = os_rng_fill(h, buf, 64u, past);
    TEST_CHECK(res.code == OS_TIMEOUT && buf_is_all_zero(buf, 64u));
    TEST_CHECK(os_rng_get_state(h, &after).code == OS_OK);
    TEST_CHECK(after.timeout_count == before.timeout_count + 1u &&
               after.error_count == before.error_count);
  }

  TEST_CHECK(os_rng_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 4. Contention (OS_BUSY / OS_TIMEOUT on hw_lock), Cross-Task Abort & Close
 * =========================================================================
 */

typedef struct fill_worker_arg
{
  os_rng      handle;
  uint8_t    *buf;
  size_t      len;
  os_deadline deadline;
  os_result   result;
} fill_worker_arg;

static test_thread_ret_t TEST_THREAD_CALL fill_worker_fn(void *p)
{
  fill_worker_arg *a = (fill_worker_arg *)p;
  a->result = os_rng_fill(a->handle, a->buf, a->len, a->deadline);
  return TEST_THREAD_RET_ZERO;
}

typedef struct close_worker_arg
{
  os_rng      handle;
  os_deadline deadline;
  os_result   result;
} close_worker_arg;

static test_thread_ret_t TEST_THREAD_CALL close_worker_fn(void *p)
{
  close_worker_arg *a = (close_worker_arg *)p;
  a->result = os_rng_close(a->handle, a->deadline);
  return TEST_THREAD_RET_ZERO;
}

static int test_contention_abort_and_close_drain(void)
{
  os_rng h1 = OS_RNG_INVALID;
  os_rng h2 = OS_RNG_INVALID;
  os_rng h3 = OS_RNG_INVALID;
  os_rng_state st_before;
  os_rng_state st_after;
  uint8_t buf1[512]; /* 2 slices */
  uint8_t buf2[64];
  fill_worker_arg w1;
  close_worker_arg cw1;
  test_thread_t t1;
  test_thread_t tc;
  os_result res;

  TEST_CHECK(mock_setup(H743_CAPS, 4u, UINT32_C(48000000)) == 0);
  TEST_CHECK(os_rng_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(os_rng_open_device(&g_dev_desc, &h2).code == OS_OK);

  /* Gate slice #1 of h1 inside backend generate() while holding hw_lock */
  g_mock.gate_enabled = true;
  g_mock.gate_on_call = 1u;
  g_mock.generate_calls = 0u;
  memset(buf1, 0xAA, sizeof(buf1));

  w1.handle   = h1;
  w1.buf      = buf1;
  w1.len      = sizeof(buf1);
  w1.deadline = OS_DEADLINE_INFINITE;
  TEST_CHECK(test_thread_start(&t1, fill_worker_fn, &w1));
  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.entered_sem) == 0);

  /* 4a. h2 with OS_DEADLINE_IMMEDIATE hits hw_lock contention -> OS_BUSY,
   *     buf2 zeroized, error_count & timeout_count unchanged!
   */
  TEST_CHECK(os_rng_get_state(h2, &st_before).code == OS_OK);
  memset(buf2, 0x99, sizeof(buf2));
  res = os_rng_fill(h2, buf2, sizeof(buf2), OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_BUSY && buf_is_all_zero(buf2, sizeof(buf2)));
  TEST_CHECK(os_rng_get_state(h2, &st_after).code == OS_OK);
  TEST_CHECK(st_after.error_count == st_before.error_count &&
             st_after.timeout_count == st_before.timeout_count);

  /* 4b. h2 with short finite deadline hits hw_lock timeout -> OS_TIMEOUT,
   *     buf2 zeroized, timeout_count incremented!
   */
  memset(buf2, 0x88, sizeof(buf2));
  res = os_rng_fill(h2, buf2, sizeof(buf2), OS_DEADLINE_MS(25u));
  TEST_CHECK(res.code == OS_TIMEOUT && buf_is_all_zero(buf2, sizeof(buf2)));
  TEST_CHECK(os_rng_get_state(h2, &st_after).code == OS_OK);
  TEST_CHECK(st_after.timeout_count == st_before.timeout_count + 1u);

  /* 4c. Cross-task os_rng_abort(h1) while h1 is in slice #1 -> cancels before slice #2
   *     and zeroizes ALL of buf1!
   */
  TEST_CHECK(os_rng_abort(h1).code == OS_OK);
  g_mock.gate_enabled = false;
  (void)nxsem_post(&g_mock.release_sem);
  TEST_CHECK(test_thread_join(t1));
  TEST_CHECK(w1.result.code == OS_CANCELLED && buf_is_all_zero(buf1, sizeof(buf1)));

  TEST_CHECK(os_rng_get_state(h1, &st_after).code == OS_OK);
  TEST_CHECK(st_after.cancel_count >= 1u);

  /* 4d. Close drain OUTSIDE lifecycle_lock:
   *     Gate h1 in slice #1, start close(h1, INFINITE) on thread tc, verify:
   *     - concurrent second close(h1) returns OS_BUSY,
   *     - sibling open(h3) succeeds immediately (lifecycle_lock NOT held during drain!),
   *     - releasing h1 unblocks tc and completes close cleanly.
   */
  g_mock.gate_enabled = true;
  g_mock.gate_on_call = 1u;
  g_mock.generate_calls = 0u;
  w1.handle   = h1;
  w1.buf      = buf1;
  w1.len      = sizeof(buf1);
  w1.deadline = OS_DEADLINE_INFINITE;
  TEST_CHECK(test_thread_start(&t1, fill_worker_fn, &w1));
  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.entered_sem) == 0);

  /* First try close(h1) with short timeout -> OS_TIMEOUT (keeps closing=true) */
  res = os_rng_close(h1, OS_DEADLINE_MS(20u));
  TEST_CHECK(res.code == OS_TIMEOUT);

  /* Start blocking close(h1) on tc */
  cw1.handle   = h1;
  cw1.deadline = OS_DEADLINE_INFINITE;
  TEST_CHECK(test_thread_start(&tc, close_worker_fn, &cw1));
  test_sleep_ms(20u);

  /* Concurrent second close returns OS_NOT_FOUND under unified
   * os_typed_msess_close() contract.
   */
  TEST_CHECK(os_rng_close(h1, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);

  /* Sibling open MUST NOT stall while h1 is draining */
  TEST_CHECK(os_rng_open_device(&g_dev_desc, &h3).code == OS_OK && h3.v != 0u);

  /* Release h1 -> w1 cancels (closing=true), tc finishes close(h1) */
  g_mock.gate_enabled = false;
  (void)nxsem_post(&g_mock.release_sem);
  TEST_CHECK(test_thread_join(t1));
  TEST_CHECK(test_thread_join(tc));
  TEST_CHECK(w1.result.code == OS_CANCELLED && buf_is_all_zero(buf1, sizeof(buf1)));
  TEST_CHECK(cw1.result.code == OS_OK);

  TEST_CHECK(os_rng_close(h3, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(os_rng_close(h2, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_mock.session_close_calls == 1u);

  mock_teardown();
  return 0;
}

/* =========================================================================
 * 5. Dual-Thread Concurrent Extraction & Family Reset Zero-Leak Cleanup
 * =========================================================================
 */

typedef struct stress_worker_arg
{
  os_rng   handle;
  uint32_t rounds;
  bool     ok;
} stress_worker_arg;

static test_thread_ret_t TEST_THREAD_CALL stress_worker_fn(void *p)
{
  stress_worker_arg *a = (stress_worker_arg *)p;
  uint8_t local_buf[600];
  uint32_t r;

  a->ok = true;
  for (r = 0u; r < a->rounds; r++)
    {
      if (os_rng_fill(a->handle, local_buf, sizeof(local_buf), OS_DEADLINE_INFINITE).code != OS_OK)
        {
          a->ok = false;
          break;
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_dual_thread_and_family_reset_leak_free(void)
{
  os_rng h1 = OS_RNG_INVALID;
  os_rng h2 = OS_RNG_INVALID;
  os_rng_state st;
  stress_worker_arg a1;
  stress_worker_arg a2;
  test_thread_t t1;
  test_thread_t t2;

  TEST_CHECK(mock_setup(H723_CAPS, 4u, UINT32_C(48000000)) == 0);
  TEST_CHECK(os_rng_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(os_rng_open_device(&g_dev_desc, &h2).code == OS_OK);

  a1.handle = h1;
  a1.rounds = 32u;
  a1.ok = false;
  a2.handle = h2;
  a2.rounds = 32u;
  a2.ok = false;

  TEST_CHECK(test_thread_start(&t1, stress_worker_fn, &a1));
  TEST_CHECK(test_thread_start(&t2, stress_worker_fn, &a2));
  TEST_CHECK(test_thread_join(t1));
  TEST_CHECK(test_thread_join(t2));
  TEST_CHECK(a1.ok && a2.ok);

  TEST_CHECK(os_rng_get_state(h1, &st).code == OS_OK);
  TEST_CHECK(st.op_count == 64u &&
             st.total_bytes == 64u * 600u &&
             st.open_sessions == 2u &&
             st.error_count == 0u);

  /* Deliberately leak both open sessions into os_rng_family_reset():
   * ASan MUST report zero leaks, and session_close MUST be invoked once!
   */
  TEST_CHECK(g_mock.session_close_calls == 0u);
  os_rng_family_reset();
  TEST_CHECK(g_mock.session_close_calls == 1u);
  TEST_CHECK(g_mock.backend.owner == NULL);

  mock_teardown();
  return 0;
}

/* =========================================================================
 * 6. Fail-Closed Registration & Complete ISR Context Guard Matrix
 * =========================================================================
 */

static int test_registration_and_isr_guards(void)
{
  os_rng_dev bad_dev;
  os_rng_family_config_t bad_fcfg;
  os_device_desc bad_desc;
  os_rng_backend bad_be;
  os_rng h = OS_RNG_INVALID;
  os_rng tmp;
  os_rng_info info;
  os_rng_state state;
  uint32_t u32_out;
  uint64_t u64_out;
  uint8_t buf[16];

  os_rng_family_reset();
  memset(&bad_dev, 0, sizeof(bad_dev));
  memset(&bad_fcfg, 0, sizeof(bad_fcfg));
  memset(&bad_desc, 0, sizeof(bad_desc));
  memset(&bad_be, 0, sizeof(bad_be));

  /* NULL / wrong family / missing generate op -> OS_INVALID_ARGUMENT */
  TEST_CHECK(os_rng_register_device(NULL, &bad_be).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_rng_register_device(&bad_desc, NULL).code == OS_INVALID_ARGUMENT);
  bad_desc.family        = OS_FAMILY_CRC;
  bad_desc.runtime       = (uint8_t *)&bad_dev;
  bad_desc.family_config = (uint8_t *)&bad_fcfg;
  bad_be.ops             = &g_mock_ops;
  bad_be.info.word_bytes = 4u;
  TEST_CHECK(os_rng_register_device(&bad_desc, &bad_be).code == OS_TYPE_MISMATCH);

  /* Bad family flags / unknown caps / invalid word_bytes -> OS_CONFIG_CONFLICT */
  bad_desc.family = OS_FAMILY_RNG;
  bad_fcfg.flags = 1u;
  TEST_CHECK(os_rng_register_device(&bad_desc, &bad_be).code == OS_CONFIG_CONFLICT);
  bad_fcfg.flags = 0u;

  bad_be.info.caps = UINT32_C(1) << 12;
  TEST_CHECK(os_rng_register_device(&bad_desc, &bad_be).code == OS_CONFIG_CONFLICT);
  bad_be.info.caps = H743_CAPS;

  bad_be.info.word_bytes = 0u;
  TEST_CHECK(os_rng_register_device(&bad_desc, &bad_be).code == OS_CONFIG_CONFLICT);
  bad_be.info.word_bytes = 17u;
  TEST_CHECK(os_rng_register_device(&bad_desc, &bad_be).code == OS_CONFIG_CONFLICT);
  bad_be.info.word_bytes = 4u;

  /* Valid setup, then busy re-registration & owner collision -> OS_BUSY */
  TEST_CHECK(mock_setup(H743_CAPS, 4u, UINT32_C(48000000)) == 0);
  TEST_CHECK(os_rng_register_device(&bad_desc, &g_mock.backend).code == OS_BUSY);

  TEST_CHECK(os_rng_open_device(&g_dev_desc, &h).code == OS_OK);
  TEST_CHECK(os_rng_register_device(&g_dev_desc, &g_mock.backend).code == OS_BUSY);

  /* Full ISR context guard matrix:
   *   - os_rng_abort IS allowed in ISR
   *   - open*, close, get_info, get_state, fill, read_u32, read_u64 -> OS_INVALID_CONTEXT
   *   - read_u32/u64 check ISR BEFORE out == NULL!
   */
  g_host_in_isr = true;
  TEST_CHECK(os_rng_abort(h).code == OS_OK);

  tmp.v = UINT32_C(0x12345678);
  TEST_CHECK(os_rng_open_device(&g_dev_desc, &tmp).code == OS_INVALID_CONTEXT && tmp.v == 0u);
  tmp.v = UINT32_C(0x12345678);
  TEST_CHECK(os_rng_open_path("/dev/typed/rng0", &tmp).code == OS_INVALID_CONTEXT && tmp.v == 0u);
  {
    os_rng_alias a = { "rng", true };
    tmp.v = UINT32_C(0x12345678);
    TEST_CHECK(os_rng_open(&a, &tmp).code == OS_INVALID_CONTEXT && tmp.v == 0u);
  }
  TEST_CHECK(os_rng_close(h, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);

  memset(&info, 0xFF, sizeof(info));
  TEST_CHECK(os_rng_get_info(h, &info).code == OS_INVALID_CONTEXT && info.caps == 0u);
  memset(&state, 0xFF, sizeof(state));
  TEST_CHECK(os_rng_get_state(h, &state).code == OS_INVALID_CONTEXT && state.open_sessions == 0u);

  memset(buf, 0x55, sizeof(buf));
  TEST_CHECK(os_rng_fill(h, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT &&
             buf_is_all_byte(buf, sizeof(buf), 0x55u));

  u32_out = UINT32_C(0xABCDEF01);
  TEST_CHECK(os_rng_read_u32(h, &u32_out, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT && u32_out == 0u);
  TEST_CHECK(os_rng_read_u32(h, NULL, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);

  u64_out = UINT64_C(0xABCDEF0123456789);
  TEST_CHECK(os_rng_read_u64(h, &u64_out, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT && u64_out == 0u);
  TEST_CHECK(os_rng_read_u64(h, NULL, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  TEST_CHECK(os_rng_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 7. Wave 2A Regressions: Spurious OS_OK Reset, Re-Register & Word Zeroize
 * =========================================================================
 */

_Static_assert(CONFIG_OS_RNG_SLICE_BYTES > 0u,
               "CONFIG_OS_RNG_SLICE_BYTES must be positive");

typedef struct rng_reset_fault_ctx
{
  int         inject_err;
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  atomic_bool done;
} rng_reset_fault_ctx;

static test_thread_ret_t TEST_THREAD_CALL rng_reset_fault_worker(void *p)
{
  rng_reset_fault_ctx *ctx = (rng_reset_fault_ctx *)p;

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(ctx->inject_err, ctx->inject_count);
  atomic_store(&ctx->started, true);
  os_rng_family_reset();
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  atomic_store(&ctx->done, true);
  return TEST_THREAD_RET_ZERO;
}

static int test_wave2a_multisession_reset_spurious_wakeup(void)
{
  static const int k_errs[2] = { 0, -ECANCELED };
  uint8_t buf1[CONFIG_OS_RNG_SLICE_BYTES * 2u];
  uint8_t buf2[CONFIG_OS_RNG_SLICE_BYTES * 2u];
  size_t round;

  for (round = 0u; round < 2u; round++)
    {
      os_rng h1 = OS_RNG_INVALID;
      os_rng h2 = OS_RNG_INVALID;
      fill_worker_arg w1;
      fill_worker_arg w2;
      rng_reset_fault_ctx rctx;
      test_thread_t t1;
      test_thread_t t2;
      test_thread_t tr;

      TEST_CHECK(mock_setup(H723_CAPS, 4u, UINT32_C(48000000)) == 0);
      TEST_CHECK(os_rng_open_device(&g_dev_desc, &h1).code == OS_OK);
      TEST_CHECK(os_rng_open_device(&g_dev_desc, &h2).code == OS_OK);

      memset(buf1, 0xA5, sizeof(buf1));
      memset(buf2, 0x5A, sizeof(buf2));
      g_mock.generate_calls = 0u;
      g_mock.gate_enabled = true;
      g_mock.gate_on_call = 1u;

      w1.handle = h1;
      w1.buf = buf1;
      w1.len = sizeof(buf1);
      w1.deadline = OS_DEADLINE_INFINITE;

      w2.handle = h2;
      w2.buf = buf2;
      w2.len = sizeof(buf2);
      w2.deadline = OS_DEADLINE_INFINITE;

      TEST_CHECK(test_thread_start(&t1, fill_worker_fn, &w1));
      TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.entered_sem) == 0);
      TEST_CHECK(test_thread_start(&t2, fill_worker_fn, &w2));
      test_sleep_ms(10u);

      memset(&rctx, 0, sizeof(rctx));
      rctx.inject_err = k_errs[round];
      rctx.inject_count = 3u;
      atomic_store(&rctx.started, false);
      atomic_store(&rctx.done, false);

      TEST_CHECK(test_thread_start(&tr, rng_reset_fault_worker, &rctx));
      while (!atomic_load(&rctx.started))
        {
          test_sleep_ms(1u);
        }
      test_sleep_ms(15u);
      TEST_CHECK(!atomic_load(&rctx.done));

      g_mock.gate_enabled = false;
      (void)nxsem_post(&g_mock.release_sem);
      TEST_CHECK(test_thread_join(t1));
      TEST_CHECK(test_thread_join(t2));
      TEST_CHECK(test_thread_join(tr));

      TEST_CHECK(rctx.worker_hits == 3u);
      TEST_CHECK(w1.result.code == OS_CANCELLED &&
                 buf_is_all_zero(buf1, sizeof(buf1)));
      TEST_CHECK(w2.result.code == OS_CANCELLED &&
                 buf_is_all_zero(buf2, sizeof(buf2)));
      TEST_CHECK(g_mock.session_close_calls == 1u);
      TEST_CHECK(g_mock.backend.owner == NULL);
      mock_teardown();
    }

  return 0;
}

static int test_wave2a_reregister_bounds_and_word_zeroize(void)
{
  enum { k_sess_cnt = 72 };
  os_rng handles[k_sess_cnt];
  mock_rng_hw alt_hw;
  os_rng_info info;
  os_rng h = OS_RNG_INVALID;
  uint32_t u32_out;
  uint64_t u64_out;
  os_deadline expired = { 1u };
  size_t i;
  size_t j;

  TEST_CHECK(mock_setup(H743_CAPS, 4u, UINT32_C(48000000)) == 0);

  memset(&alt_hw, 0, sizeof(alt_hw));
  alt_hw.backend.ops = &g_mock_ops;
  alt_hw.backend.info.caps = H723_CAPS;
  alt_hw.backend.info.clock_hz = UINT32_C(64000000);
  alt_hw.backend.info.word_bytes = 8u;

  /* Active session rejects re-registration without mutating hw/info */
  TEST_CHECK(os_rng_open_device(&g_dev_desc, &h).code == OS_OK);
  TEST_CHECK(os_rng_register_device(&g_dev_desc, &alt_hw.backend).code == OS_BUSY);
  TEST_CHECK(alt_hw.backend.owner == NULL);
  TEST_CHECK(g_mock.backend.owner == &g_dev_storage);
  TEST_CHECK(os_rng_get_info(h, &info).code == OS_OK);
  TEST_CHECK(info.caps == H743_CAPS &&
             info.clock_hz == UINT32_C(48000000) &&
             info.word_bytes == 4u);

  /* read_u32 / read_u64 error paths must always zero *out */
  g_mock.empty_fifo_on_immediate = true;
  u32_out = UINT32_C(0xDEADBEEF);
  TEST_CHECK(os_rng_read_u32(h, &u32_out, OS_DEADLINE_IMMEDIATE).code == OS_BUSY &&
             u32_out == 0u);
  u64_out = UINT64_C(0xDEADBEEFCAFEBABE);
  TEST_CHECK(os_rng_read_u64(h, &u64_out, OS_DEADLINE_IMMEDIATE).code == OS_BUSY &&
             u64_out == 0u);
  g_mock.empty_fifo_on_immediate = false;

  u32_out = UINT32_C(0x12345678);
  TEST_CHECK(os_rng_read_u32(h, &u32_out, expired).code == OS_TIMEOUT &&
             u32_out == 0u);
  u64_out = UINT64_C(0x123456789ABCDEF0);
  TEST_CHECK(os_rng_read_u64(h, &u64_out, expired).code == OS_TIMEOUT &&
             u64_out == 0u);

  g_mock.seed_fault_latched = true;
  u32_out = UINT32_C(0xCAFEBABE);
  TEST_CHECK(os_rng_read_u32(h, &u32_out, OS_DEADLINE_INFINITE).code == OS_IO_ERROR &&
             u32_out == 0u);
  u64_out = UINT64_C(0xCAFEBABE01020304);
  TEST_CHECK(os_rng_read_u64(h, &u64_out, OS_DEADLINE_INFINITE).code == OS_IO_ERROR &&
             u64_out == 0u);
  g_mock.seed_fault_latched = false;

  TEST_CHECK(os_rng_close(h, OS_DEADLINE_INFINITE).code == OS_OK);

  /* Idle re-registration swaps backend atomically, clears old owner, and skips nxsem_init */
  host_fault_inject_reset();
  host_fault_inject_sem_init_err(-ENOMEM, 1u);
  TEST_CHECK(os_rng_register_device(&g_dev_desc, &alt_hw.backend).code == OS_OK);
  TEST_CHECK(host_fault_inject_sem_init_hits() == 0u);
  host_fault_inject_reset();
  TEST_CHECK(g_mock.backend.owner == NULL &&
             alt_hw.backend.owner == &g_dev_storage);
  TEST_CHECK(os_rng_open_device(&g_dev_desc, &h).code == OS_OK);
  TEST_CHECK(os_rng_get_info(h, &info).code == OS_OK);
  TEST_CHECK(info.caps == H723_CAPS &&
             info.clock_hz == UINT32_C(64000000) &&
             info.word_bytes == 8u);
  TEST_CHECK(os_rng_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(alt_hw.session_open_calls == 1u &&
             alt_hw.session_close_calls == 1u);

  /* Restore primary backend and test dynamic slot table expansion (72) */
  TEST_CHECK(os_rng_register_device(&g_dev_desc, &g_mock.backend).code == OS_OK);
  for (i = 0u; i < (size_t)k_sess_cnt; i++)
    {
      TEST_CHECK(os_rng_open_device(&g_dev_desc, &handles[i]).code == OS_OK);
      TEST_CHECK((handles[i].v & 0xFFFFu) != 0u);
      for (j = 0u; j < i; j++)
        {
          TEST_CHECK((handles[i].v & 0xFFFFu) != (handles[j].v & 0xFFFFu));
        }
    }

  for (i = 0u; i < (size_t)k_sess_cnt; i++)
    {
      TEST_CHECK(os_rng_close(handles[i], OS_DEADLINE_INFINITE).code == OS_OK);
      TEST_CHECK(os_rng_close(handles[i], OS_DEADLINE_IMMEDIATE).code ==
                 OS_NOT_FOUND);
    }

  mock_teardown();
  return 0;
}

static os_result v3_rng_gen(os_rng_backend *b, uint8_t *buf, size_t len,
                            os_deadline dl, os_rng_slice_diag *diag)
{
  (void)b;
  (void)dl;
  if (diag != NULL)
    {
      memset(diag, 0, sizeof(*diag));
    }
  memset(buf, 0xA5, len);
  return OS_RESULT_OK;
}

static int test_v3_rng_immutable_info_and_swap_stats_reset(void)
{
  static const os_rng_backend_ops k_ops = { .generate = v3_rng_gen };
  os_rng_dev rt;
  os_rng_family_config_t fcfg;
  os_device_desc desc;
  os_rng_backend hw1;
  os_rng_backend hw2;
  os_rng h = OS_RNG_INVALID;
  os_rng_info info;
  os_rng_state st;
  uint8_t buf[16];

  os_rng_family_reset();
  memset(&rt, 0, sizeof(rt));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&desc, 0, sizeof(desc));
  memset(&hw1, 0, sizeof(hw1));
  memset(&hw2, 0, sizeof(hw2));
  hw1.ops = &k_ops;
  hw1.info.word_bytes = 4u;
  hw1.info.slice_bytes = 0u;
  hw1.info.clock_hz = 48000000u;
  hw2 = hw1;
  desc.name = "v3_rng";
  desc.family = OS_FAMILY_RNG;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&rt;
  desc.family_config = (uint8_t *)&fcfg;

  TEST_CHECK(os_rng_register_device(&desc, &hw1).code == OS_OK);
  TEST_CHECK(hw1.info.slice_bytes == 0u);
  TEST_CHECK(os_rng_open_device(&desc, &h).code == OS_OK);
  TEST_CHECK(os_rng_get_info(h, &info).code == OS_OK &&
             info.slice_bytes == (uint32_t)CONFIG_OS_RNG_SLICE_BYTES);
  TEST_CHECK(os_rng_fill(h, buf, sizeof(buf), OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_rng_get_state(h, &st).code == OS_OK && st.total_bytes == 16u);
  TEST_CHECK(os_rng_close(h, OS_DEADLINE_MS(100)).code == OS_OK);

  TEST_CHECK(os_rng_register_device(&desc, &hw2).code == OS_OK);
  TEST_CHECK(hw2.info.slice_bytes == 0u);
  TEST_CHECK(os_rng_open_device(&desc, &h).code == OS_OK);
  TEST_CHECK(os_rng_get_state(h, &st).code == OS_OK &&
             st.total_bytes == 0u && st.op_count == 0u && st.slice_count == 0u);
  TEST_CHECK(os_rng_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  os_rng_family_reset();
  return 0;
}

int main(void)
{
  TEST_CHECK(test_lifecycle_parking_and_out_zeroing() == 0);
  TEST_CHECK(test_lengths_unaligned_and_words() == 0);
  TEST_CHECK(test_zeroize_and_diagnostics() == 0);
  TEST_CHECK(test_contention_abort_and_close_drain() == 0);
  TEST_CHECK(test_dual_thread_and_family_reset_leak_free() == 0);
  TEST_CHECK(test_registration_and_isr_guards() == 0);
  TEST_CHECK(test_wave2a_multisession_reset_spurious_wakeup() == 0);
  TEST_CHECK(test_wave2a_reregister_bounds_and_word_zeroize() == 0);
  TEST_CHECK(test_v3_rng_immutable_info_and_swap_stats_reset() == 0);

  printf("PASS: test_rng_family (all 9 suites passed)\n");
  return 0;
}
