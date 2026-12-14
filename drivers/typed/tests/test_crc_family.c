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
#include <nuttx/typed/backend/crc.h>
#include <nuttx/typed/backend/crc_storage.h>
#include <nuttx/typed/crc.h>
#include <nuttx/typed/platform.h>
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

#define H7_WIDTH_MASK \
  (OS_CRC_WIDTH_BIT(7) | \
   OS_CRC_WIDTH_BIT(8) | \
   OS_CRC_WIDTH_BIT(16) | \
   OS_CRC_WIDTH_BIT(32))

#define FULL_CAPS \
  (OS_CRC_CAP_CUSTOM_POLY | \
   OS_CRC_CAP_CUSTOM_INIT | \
   OS_CRC_CAP_REFLECT_IN)

/* =========================================================================
 * Software Reference CRC Backend (Un-reflected LFSR state invariant)
 * =========================================================================
 */

typedef struct mock_crc_hw
{
  os_crc_backend backend;
  uint32_t       session_open_calls;
  uint32_t       session_close_calls;
  uint32_t       accumulate_calls;
  bool           fail_session_open;
  uint32_t       fail_on_call;      /* 1-based call index to return OS_IO_ERROR */
  uint32_t       delay_ms_per_call; /* artificial sleep inside accumulate() */
  bool           gate_enabled;      /* synchronize test threads inside accumulate */
  uint32_t       gate_on_call;      /* 0 = every call, else 1-based call index */
  sem_t          entered_sem;
  sem_t          release_sem;
  bool           sems_ready;
} mock_crc_hw;

static os_crc_dev g_dev_storage;
static os_crc_family_config_t g_fam_cfg;
static os_device_desc g_dev_desc;
static mock_crc_hw g_mock;

static uint8_t bitrev8(uint8_t b)
{
  uint8_t r = 0u;
  uint32_t i;

  for (i = 0u; i < 8u; i++)
    {
      r = (uint8_t)((r << 1u) | ((b >> i) & 1u));
    }
  return r;
}

static uint32_t sw_crc_lfsr_accumulate(const os_crc_config *cfg,
                                       uint32_t init_state,
                                       const uint8_t *data,
                                       size_t len)
{
  uint32_t mask = (cfg->width_bits == 32u)
                    ? UINT32_MAX
                    : ((UINT32_C(1) << (uint32_t)cfg->width_bits) - 1u);
  uint32_t state = init_state & mask;
  uint32_t top_shift = (uint32_t)cfg->width_bits - 1u;
  size_t idx;

  for (idx = 0u; idx < len; idx++)
    {
      uint8_t b = cfg->reflect_in ? bitrev8(data[idx]) : data[idx];
      int bit;

      for (bit = 7; bit >= 0; bit--)
        {
          uint32_t in_bit = ((uint32_t)b >> (uint32_t)bit) & 1u;
          uint32_t top_bit = (state >> top_shift) & 1u;
          state = (state << 1u) & mask;
          if ((top_bit ^ in_bit) != 0u)
            {
              state ^= cfg->poly;
            }
        }
    }

  return state & mask;
}

static os_result mock_session_open(os_crc_backend *backend)
{
  mock_crc_hw *m = OS_CONTAINER_OF(backend, mock_crc_hw, backend);
  m->session_open_calls++;
  if (m->fail_session_open)
    {
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_CRC, 0u, OS_CRC_ERR_HW_FAILURE };
    }
  return OS_RESULT_OK;
}

static void mock_session_close(os_crc_backend *backend)
{
  mock_crc_hw *m = OS_CONTAINER_OF(backend, mock_crc_hw, backend);
  m->session_close_calls++;
}

static os_result mock_accumulate(os_crc_backend *backend,
                                 const os_crc_config *cfg,
                                 uint32_t init_state,
                                 const uint8_t *data,
                                 size_t len,
                                 uint32_t *out_state)
{
  mock_crc_hw *m = OS_CONTAINER_OF(backend, mock_crc_hw, backend);
  uint32_t call_no;

  m->accumulate_calls++;
  call_no = m->accumulate_calls;

  if (m->gate_enabled && (m->gate_on_call == 0u || m->gate_on_call == call_no))
    {
      (void)nxsem_post(&m->entered_sem);
      (void)nxsem_wait_uninterruptible(&m->release_sem);
    }

  if (m->delay_ms_per_call > 0u)
    {
      test_sleep_ms(m->delay_ms_per_call);
    }

  if (m->fail_on_call != 0u && m->fail_on_call == call_no)
    {
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_CRC, 0u, OS_CRC_ERR_HW_FAILURE };
    }

  *out_state = sw_crc_lfsr_accumulate(cfg, init_state, data, len);
  return OS_RESULT_OK;
}

static const os_crc_backend_ops g_mock_ops =
{
  .session_open  = mock_session_open,
  .session_close = mock_session_close,
  .accumulate    = mock_accumulate
};

static void mock_teardown(void)
{
  os_crc_family_reset();
  if (g_mock.sems_ready)
    {
      (void)nxsem_destroy(&g_mock.entered_sem);
      (void)nxsem_destroy(&g_mock.release_sem);
      g_mock.sems_ready = false;
    }
}

static int mock_setup(uint32_t width_mask,
                      uint32_t caps,
                      uint32_t default_poly,
                      uint32_t default_init)
{
  os_crc_family_reset();
  memset(&g_dev_storage, 0, sizeof(g_dev_storage));
  memset(&g_fam_cfg, 0, sizeof(g_fam_cfg));
  memset(&g_dev_desc, 0, sizeof(g_dev_desc));
  memset(&g_mock, 0, sizeof(g_mock));

  TEST_CHECK(nxsem_init(&g_mock.entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_mock.release_sem, 0, 0) == 0);
  g_mock.sems_ready = true;

  g_dev_desc.name          = "crc0";
  g_dev_desc.family        = OS_FAMILY_CRC;
  g_dev_desc.state         = OS_DEVICE_STATE_READY;
  g_dev_desc.runtime       = (uint8_t *)&g_dev_storage;
  g_dev_desc.family_config = (uint8_t *)&g_fam_cfg;

  g_mock.backend.ops               = &g_mock_ops;
  g_mock.backend.info.width_mask   = width_mask;
  g_mock.backend.info.caps         = caps;
  g_mock.backend.info.default_poly = default_poly;
  g_mock.backend.info.default_init = default_init;
  g_mock.backend.info.clock_hz     = UINT32_C(240000000);

  TEST_CHECK(os_crc_register_device(&g_dev_desc, &g_mock.backend).code == OS_OK);
  return 0;
}

/* =========================================================================
 * 1. Standard Presets, CRC-16/A (Non-Palindromic Init), Empty Strings
 * =========================================================================
 */

static int test_presets_and_vectors(void)
{
  static const uint8_t k_check[9] =
  {
    '1', '2', '3', '4', '5', '6', '7', '8', '9'
  };
  static const struct
  {
    os_crc_preset preset;
    uint32_t      expected_check;
    uint32_t      expected_empty;
  } k_presets[8] =
  {
    { OS_CRC_PRESET_CRC32_IEEE,        UINT32_C(0xCBF43926), UINT32_C(0x00000000) },
    { OS_CRC_PRESET_CRC32C_CASTAGNOLI, UINT32_C(0xE3069283), UINT32_C(0x00000000) },
    { OS_CRC_PRESET_CRC32_MPEG2,       UINT32_C(0x0376E6E7), UINT32_C(0xFFFFFFFF) },
    { OS_CRC_PRESET_CRC16_MODBUS,      UINT32_C(0x4B37),     UINT32_C(0xFFFF) },
    { OS_CRC_PRESET_CRC16_CCITT_FALSE, UINT32_C(0x29B1),     UINT32_C(0xFFFF) },
    { OS_CRC_PRESET_CRC16_XMODEM,      UINT32_C(0x31C3),     UINT32_C(0x0000) },
    { OS_CRC_PRESET_CRC8_SMBUS,        UINT32_C(0xF4),       UINT32_C(0x00) },
    { OS_CRC_PRESET_CRC7_MMC,          UINT32_C(0x75),       UINT32_C(0x00) }
  };

  os_crc h = OS_CRC_INVALID;
  os_crc_info info;
  os_crc_config cfg;
  os_crc_stream st;
  uint32_t out = 0u;
  size_t i;

  TEST_CHECK(mock_setup(H7_WIDTH_MASK, FULL_CAPS,
                        UINT32_C(0x04C11DB7), UINT32_C(0xFFFFFFFF)) == 0);
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &h).code == OS_OK);
  TEST_CHECK(h.v != 0u);
  TEST_CHECK(g_mock.session_open_calls == 1u);

  TEST_CHECK(os_crc_get_info(h, &info).code == OS_OK);
  TEST_CHECK(info.width_mask == H7_WIDTH_MASK);
  TEST_CHECK(info.caps == FULL_CAPS);
  TEST_CHECK(info.default_poly == UINT32_C(0x04C11DB7));
  TEST_CHECK(info.default_init == UINT32_C(0xFFFFFFFF));
  TEST_CHECK(info.clock_hz == UINT32_C(240000000));
  TEST_CHECK(info.slice_bytes == (uint32_t)CONFIG_OS_CRC_SLICE_BYTES);

  for (i = 0u; i < 8u; i++)
    {
      TEST_CHECK(os_crc_config_from_preset(k_presets[i].preset, &cfg).code == OS_OK);

      /* One-shot "123456789" */
      TEST_CHECK(os_crc_compute(h, &cfg, k_check, sizeof(k_check), &out).code == OS_OK);
      TEST_CHECK(out == k_presets[i].expected_check);

      /* Empty string: stream_init -> finish, stream_init -> update(0) -> finish, compute(0) */
      TEST_CHECK(os_crc_stream_init(&st, &cfg).code == OS_OK);
      TEST_CHECK(os_crc_stream_finish(&st, &out).code == OS_OK);
      TEST_CHECK(out == k_presets[i].expected_empty);

      TEST_CHECK(os_crc_stream_update(h, &st, NULL, 0u).code == OS_OK);
      TEST_CHECK(st.bytes == 0u);
      TEST_CHECK(os_crc_stream_finish(&st, &out).code == OS_OK);
      TEST_CHECK(out == k_presets[i].expected_empty);

      TEST_CHECK(os_crc_compute(h, &cfg, NULL, 0u, &out).code == OS_OK);
      TEST_CHECK(out == k_presets[i].expected_empty);
    }

  /* Non-palindromic init CRC-16/A (ISO/IEC 14443-3 Type A):
   * init = 0xC6C6, refIn=true, refOut=true -> empty=0x6363, "123456789"=0xBF05.
   */
  memset(&cfg, 0, sizeof(cfg));
  cfg.width_bits  = 16u;
  cfg.poly        = UINT32_C(0x1021);
  cfg.init        = UINT32_C(0xC6C6);
  cfg.xor_out     = UINT32_C(0x0000);
  cfg.reflect_in  = true;
  cfg.reflect_out = true;

  TEST_CHECK(os_crc_compute(h, &cfg, NULL, 0u, &out).code == OS_OK);
  TEST_CHECK(out == UINT32_C(0x6363));

  TEST_CHECK(os_crc_compute(h, &cfg, k_check, sizeof(k_check), &out).code == OS_OK);
  TEST_CHECK(out == UINT32_C(0xBF05));

  /* Verify exact intermediate un-reflected state R_1 after "1234" (§2.2 proof) */
  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC32_IEEE, &cfg).code == OS_OK);
  TEST_CHECK(os_crc_stream_init(&st, &cfg).code == OS_OK);
  TEST_CHECK(os_crc_stream_update(h, &st, k_check, 4u).code == OS_OK);
  TEST_CHECK(st.state == UINT32_C(0x3AF83826));
  /* Non-destructive mid-stream snapshot does not perturb subsequent update */
  TEST_CHECK(os_crc_stream_finish(&st, &out).code == OS_OK);
  TEST_CHECK(os_crc_stream_update(h, &st, k_check + 4u, 5u).code == OS_OK);
  TEST_CHECK(st.bytes == 9u);
  TEST_CHECK(os_crc_stream_finish(&st, &out).code == OS_OK);
  TEST_CHECK(out == UINT32_C(0xCBF43926));

  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC16_MODBUS, &cfg).code == OS_OK);
  TEST_CHECK(os_crc_stream_init(&st, &cfg).code == OS_OK);
  TEST_CHECK(os_crc_stream_update(h, &st, k_check, 4u).code == OS_OK);
  TEST_CHECK(st.state == UINT32_C(0x5D0C));
  TEST_CHECK(os_crc_stream_update(h, &st, k_check + 4u, 5u).code == OS_OK);
  TEST_CHECK(os_crc_stream_finish(&st, &out).code == OS_OK);
  TEST_CHECK(out == UINT32_C(0x4B37));

  TEST_CHECK(os_crc_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_mock.session_close_calls == 1u);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 2. Odd Lengths, Unaligned Pointers, Cross-Slice Streaming Equivalence
 * =========================================================================
 */

static int test_odd_unaligned_and_cross_slice(void)
{
  static const size_t k_test_lens[] =
  {
    1u, 2u, 3u, 5u, 7u, 13u, 4095u, 4096u, 4097u, 8192u + 13u
  };
  static const size_t k_chunk_plan[] = { 1u, 2u, 3u, 5u, 7u, 17u, 513u, 4095u, 4097u };
  uint8_t *buf = NULL;
  os_crc h = OS_CRC_INVALID;
  os_crc_config cfg;
  os_crc_state state;
  size_t i;
  size_t align_off;

  TEST_CHECK(mock_setup(H7_WIDTH_MASK, FULL_CAPS,
                        UINT32_C(0x04C11DB7), UINT32_C(0xFFFFFFFF)) == 0);
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &h).code == OS_OK);

  buf = (uint8_t *)malloc(9000u);
  TEST_CHECK(buf != NULL);
  for (i = 0u; i < 9000u; i++)
    {
      buf[i] = (uint8_t)((i * 73u + 19u) & 0xFFu);
    }

  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC32_IEEE, &cfg).code == OS_OK);

  for (i = 0u; i < sizeof(k_test_lens) / sizeof(k_test_lens[0]); i++)
    {
      size_t len = k_test_lens[i];
      uint32_t expected = 0u;

      TEST_CHECK(os_crc_compute(h, &cfg, buf, len, &expected).code == OS_OK);

      /* Check unaligned base offsets +1, +2, +3 */
      for (align_off = 1u; align_off <= 3u; align_off++)
        {
          uint32_t got = 0u;
          memmove(buf + align_off, buf, len);
          TEST_CHECK(os_crc_compute(h, &cfg, buf + align_off, len, &got).code == OS_OK);
          TEST_CHECK(got == expected);
          memmove(buf, buf + align_off, len);
        }

      /* Streamed in irregular odd chunks */
      {
        os_crc_stream st;
        size_t pos = 0u;
        size_t plan_idx = 0u;
        uint32_t got = 0u;

        TEST_CHECK(os_crc_stream_init(&st, &cfg).code == OS_OK);
        while (pos < len)
          {
            size_t step = k_chunk_plan[plan_idx % (sizeof(k_chunk_plan) / sizeof(k_chunk_plan[0]))];
            if (step > len - pos)
              {
                step = len - pos;
              }
            TEST_CHECK(os_crc_stream_update(h, &st, buf + pos, step).code == OS_OK);
            pos += step;
            plan_idx++;
          }
        TEST_CHECK(st.bytes == (uint64_t)len);
        TEST_CHECK(os_crc_stream_finish(&st, &got).code == OS_OK);
        TEST_CHECK(got == expected);
      }
    }

  /* Verify 8192 + 13 bytes produced >= 3 slices */
  TEST_CHECK(os_crc_get_state(h, &state).code == OS_OK);
  TEST_CHECK(state.slice_count >= 3u);
  TEST_CHECK(state.error_count == 0u);
  TEST_CHECK(state.cancel_count == 0u);
  TEST_CHECK(state.timeout_count == 0u);

  free(buf);
  TEST_CHECK(os_crc_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 3. Dual-Stream Interleaved Concurrency (REV_OUT Domain Invariant)
 * =========================================================================
 */

typedef struct interleave_worker_arg
{
  os_crc         handle;
  os_crc_config  cfg;
  const uint8_t *data;
  size_t         len;
  size_t         chunk_size;
  uint32_t       iterations;
  uint32_t       expected_crc;
  bool           ok;
} interleave_worker_arg;

static test_thread_ret_t TEST_THREAD_CALL interleave_worker_fn(void *p)
{
  interleave_worker_arg *a = (interleave_worker_arg *)p;
  uint32_t it;

  a->ok = true;
  for (it = 0u; it < a->iterations; it++)
    {
      os_crc_stream st;
      size_t off = 0u;
      uint32_t got = 0u;

      if (os_crc_stream_init(&st, &a->cfg).code != OS_OK)
        {
          a->ok = false;
          break;
        }
      while (off < a->len)
        {
          size_t step = a->len - off;
          if (step > a->chunk_size)
            {
              step = a->chunk_size;
            }
          if (os_crc_stream_update(a->handle, &st, a->data + off, step).code != OS_OK)
            {
              a->ok = false;
              break;
            }
          off += step;
        }
      if (!a->ok ||
          os_crc_stream_finish(&st, &got).code != OS_OK ||
          got != a->expected_crc)
        {
          a->ok = false;
          break;
        }
    }

  return TEST_THREAD_RET_ZERO;
}

static int test_dual_stream_interleaved_concurrency(void)
{
  uint8_t *buf_a = NULL;
  uint8_t *buf_b = NULL;
  os_crc ha = OS_CRC_INVALID;
  os_crc hb = OS_CRC_INVALID;
  os_crc_config cfg_ieee;
  os_crc_config cfg_modbus;
  uint32_t exp_a = 0u;
  uint32_t exp_b = 0u;
  interleave_worker_arg wa;
  interleave_worker_arg wb;
  test_thread_t ta;
  test_thread_t tb;
  size_t i;

  TEST_CHECK(mock_setup(H7_WIDTH_MASK, FULL_CAPS,
                        UINT32_C(0x04C11DB7), UINT32_C(0xFFFFFFFF)) == 0);
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &ha).code == OS_OK);
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &hb).code == OS_OK);
  TEST_CHECK(g_mock.session_open_calls == 1u);

  buf_a = (uint8_t *)malloc(10000u);
  buf_b = (uint8_t *)malloc(9500u);
  TEST_CHECK(buf_a != NULL && buf_b != NULL);
  for (i = 0u; i < 10000u; i++)
    {
      buf_a[i] = (uint8_t)((i * 31u + 7u) & 0xFFu);
    }
  for (i = 0u; i < 9500u; i++)
    {
      buf_b[i] = (uint8_t)((i * 53u + 11u) & 0xFFu);
    }

  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC32_IEEE, &cfg_ieee).code == OS_OK);
  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC16_MODBUS, &cfg_modbus).code == OS_OK);
  TEST_CHECK(os_crc_compute(ha, &cfg_ieee, buf_a, 10000u, &exp_a).code == OS_OK);
  TEST_CHECK(os_crc_compute(hb, &cfg_modbus, buf_b, 9500u, &exp_b).code == OS_OK);

  /* Run two sessions concurrently with small chunks forcing heavy interleaving */
  memset(&wa, 0, sizeof(wa));
  wa.handle       = ha;
  wa.cfg          = cfg_ieee;
  wa.data         = buf_a;
  wa.len          = 10000u;
  wa.chunk_size   = 137u;
  wa.iterations   = 8u;
  wa.expected_crc = exp_a;

  memset(&wb, 0, sizeof(wb));
  wb.handle       = hb;
  wb.cfg          = cfg_modbus;
  wb.data         = buf_b;
  wb.len          = 9500u;
  wb.chunk_size   = 113u;
  wb.iterations   = 8u;
  wb.expected_crc = exp_b;

  TEST_CHECK(test_thread_start(&ta, interleave_worker_fn, &wa));
  TEST_CHECK(test_thread_start(&tb, interleave_worker_fn, &wb));
  TEST_CHECK(test_thread_join(ta));
  TEST_CHECK(test_thread_join(tb));
  TEST_CHECK(wa.ok && wb.ok);

  /* Also test two independent streams sharing the SAME os_crc handle */
  wb.handle = ha;
  wb.iterations = 4u;
  wa.iterations = 4u;
  TEST_CHECK(test_thread_start(&ta, interleave_worker_fn, &wa));
  TEST_CHECK(test_thread_start(&tb, interleave_worker_fn, &wb));
  TEST_CHECK(test_thread_join(ta));
  TEST_CHECK(test_thread_join(tb));
  TEST_CHECK(wa.ok && wb.ok);

  free(buf_a);
  free(buf_b);
  TEST_CHECK(os_crc_close(ha, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_mock.session_close_calls == 0u);
  TEST_CHECK(os_crc_close(hb, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_mock.session_close_calls == 1u);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 4. Per-Slice Deadline, OS_DEADLINE_IMMEDIATE (OS_BUSY), Abort & Atomic Rollback
 * =========================================================================
 */

typedef struct update_worker_arg
{
  os_crc         handle;
  os_crc_stream *stream;
  const uint8_t *data;
  size_t         len;
  os_deadline    deadline;
  os_result      res;
} update_worker_arg;

static test_thread_ret_t TEST_THREAD_CALL update_worker_fn(void *p)
{
  update_worker_arg *a = (update_worker_arg *)p;
  a->res = os_crc_stream_update_timed(a->handle, a->stream, a->data, a->len, a->deadline);
  return TEST_THREAD_RET_ZERO;
}

static int test_deadline_busy_abort_and_atomic_rollback(void)
{
  uint8_t *buf = NULL;
  os_crc h1 = OS_CRC_INVALID;
  os_crc h2 = OS_CRC_INVALID;
  os_crc_config cfg;
  os_crc_stream st;
  os_crc_stream st2;
  os_crc_state stats;
  uint32_t saved_state;
  uint64_t saved_bytes;
  uint32_t expected_full = 0u;
  uint32_t got_full = 0u;
  update_worker_arg wa;
  test_thread_t tw;
  os_result res;
  size_t i;

  TEST_CHECK(mock_setup(H7_WIDTH_MASK, FULL_CAPS,
                        UINT32_C(0x04C11DB7), UINT32_C(0xFFFFFFFF)) == 0);
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &h2).code == OS_OK);

  buf = (uint8_t *)malloc(12288u); /* 3 x 4096 slices */
  TEST_CHECK(buf != NULL);
  for (i = 0u; i < 12288u; i++)
    {
      buf[i] = (uint8_t)(i & 0xFFu);
    }

  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC32_IEEE, &cfg).code == OS_OK);
  TEST_CHECK(os_crc_compute(h1, &cfg, buf, 12288u, &expected_full).code == OS_OK);

  /* Seed stream with first 16 bytes */
  TEST_CHECK(os_crc_stream_init(&st, &cfg).code == OS_OK);
  TEST_CHECK(os_crc_stream_update(h1, &st, buf, 16u).code == OS_OK);
  saved_state = st.state;
  saved_bytes = st.bytes;

  /* 4a. Slice-0 pre-expired finite deadline -> OS_TIMEOUT + rollback + timeout_count++ */
  {
    os_deadline expired_dl = { 1u }; /* 1 ns < now_ns() */
    res = os_crc_stream_update_timed(h1, &st, buf + 16u, 8192u, expired_dl);
    TEST_CHECK(res.code == OS_TIMEOUT);
    TEST_CHECK(st.state == saved_state && st.bytes == saved_bytes);
    TEST_CHECK(os_crc_get_state(h1, &stats).code == OS_OK);
    TEST_CHECK(stats.timeout_count == 1u && stats.error_count == 0u);
  }

  /* 4b. Mid-stream finite deadline expiration between slices -> OS_TIMEOUT + rollback */
  g_mock.delay_ms_per_call = 25u;
  res = os_crc_stream_update_timed(h1, &st, buf + 16u, 12272u, OS_DEADLINE_MS(30u));
  g_mock.delay_ms_per_call = 0u;
  TEST_CHECK(res.code == OS_TIMEOUT);
  TEST_CHECK(st.state == saved_state && st.bytes == saved_bytes);
  TEST_CHECK(os_crc_get_state(h1, &stats).code == OS_OK);
  TEST_CHECK(stats.timeout_count == 2u);

  /* 4c. Backend OS_IO_ERROR on slice 2 -> OS_IO_ERROR + rollback + error_count++ */
  g_mock.accumulate_calls = 0u;
  g_mock.fail_on_call = 2u;
  res = os_crc_stream_update(h1, &st, buf + 16u, 12272u);
  g_mock.fail_on_call = 0u;
  TEST_CHECK(res.code == OS_IO_ERROR);
  TEST_CHECK(os_crc_result_detail(res) == OS_CRC_ERR_HW_FAILURE);
  TEST_CHECK(st.state == saved_state && st.bytes == saved_bytes);
  TEST_CHECK(os_crc_get_state(h1, &stats).code == OS_OK);
  TEST_CHECK(stats.error_count == 1u);

  /* 4d. OS_DEADLINE_IMMEDIATE contention -> OS_BUSY + rollback (no error/timeout bump) */
  g_mock.accumulate_calls = 0u;
  g_mock.gate_enabled = true;
  g_mock.gate_on_call = 1u;

  TEST_CHECK(os_crc_stream_init(&st2, &cfg).code == OS_OK);
  memset(&wa, 0, sizeof(wa));
  wa.handle   = h1;
  wa.stream   = &st2;
  wa.data     = buf;
  wa.len      = 8192u; /* 2 slices */
  wa.deadline = OS_DEADLINE_INFINITE;

  TEST_CHECK(test_thread_start(&tw, update_worker_fn, &wa));
  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.entered_sem) == 0);

  /* h1 holds hw_lock inside slice 1; h2 tries OS_DEADLINE_IMMEDIATE -> OS_BUSY */
  res = os_crc_stream_update_timed(h2, &st, buf + 16u, 128u, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_BUSY);
  TEST_CHECK(st.state == saved_state && st.bytes == saved_bytes);
  TEST_CHECK(os_crc_get_state(h2, &stats).code == OS_OK);
  TEST_CHECK(stats.error_count == 1u && stats.timeout_count == 2u);

  /* 4e. Cross-task abort on h1 before slice 2 -> OS_CANCELLED + rollback + cancel_count++ */
  TEST_CHECK(os_crc_abort(h1).code == OS_OK);
  g_mock.gate_enabled = false;
  (void)nxsem_post(&g_mock.release_sem);
  TEST_CHECK(test_thread_join(tw));
  TEST_CHECK(wa.res.code == OS_CANCELLED);
  TEST_CHECK(st2.bytes == 0u && st2.state == cfg.init);
  TEST_CHECK(os_crc_get_state(h1, &stats).code == OS_OK);
  TEST_CHECK(stats.cancel_count == 1u);

  /* Verify st remained uncorrupted after all rollbacks and finishes cleanly! */
  TEST_CHECK(os_crc_stream_update(h1, &st, buf + 16u, 12272u).code == OS_OK);
  TEST_CHECK(st.bytes == 12288u);
  TEST_CHECK(os_crc_stream_finish(&st, &got_full).code == OS_OK);
  TEST_CHECK(got_full == expected_full);

  free(buf);
  TEST_CHECK(os_crc_close(h1, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(os_crc_close(h2, OS_DEADLINE_INFINITE).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 5. Close Concurrency (OS_BUSY), Drain Outside lifecycle_lock, Timeout Retry,
 *    and Family Reset Leaked-Session Cleanup
 * =========================================================================
 */

typedef struct close_worker_arg
{
  os_crc      handle;
  os_deadline deadline;
  os_result   res;
} close_worker_arg;

static test_thread_ret_t TEST_THREAD_CALL close_worker_fn(void *p)
{
  close_worker_arg *a = (close_worker_arg *)p;
  a->res = os_crc_close(a->handle, a->deadline);
  return TEST_THREAD_RET_ZERO;
}

static int test_close_lifecycle_and_family_reset(void)
{
  uint8_t buf[8192];
  os_crc h1 = OS_CRC_INVALID;
  os_crc sib = OS_CRC_INVALID;
  os_crc_config cfg;
  os_crc_stream st;
  update_worker_arg wa;
  close_worker_arg ca;
  test_thread_t tu;
  test_thread_t tc;

  memset(buf, 0x5Au, sizeof(buf));
  TEST_CHECK(mock_setup(H7_WIDTH_MASK, FULL_CAPS,
                        UINT32_C(0x04C11DB7), UINT32_C(0xFFFFFFFF)) == 0);
  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC32_IEEE, &cfg).code == OS_OK);

  /* 5a. session_open failure rolls back cleanly */
  g_mock.fail_session_open = true;
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &h1).code == OS_IO_ERROR);
  TEST_CHECK(h1.v == 0u);
  g_mock.fail_session_open = false;

  /* 5b. Concurrent close -> OS_BUSY, sibling open/close unblocked during drain */
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(os_crc_stream_init(&st, &cfg).code == OS_OK);

  g_mock.accumulate_calls = 0u;
  g_mock.gate_enabled = true;
  g_mock.gate_on_call = 1u;

  memset(&wa, 0, sizeof(wa));
  wa.handle   = h1;
  wa.stream   = &st;
  wa.data     = buf;
  wa.len      = sizeof(buf);
  wa.deadline = OS_DEADLINE_INFINITE;
  TEST_CHECK(test_thread_start(&tu, update_worker_fn, &wa));
  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.entered_sem) == 0);

  memset(&ca, 0, sizeof(ca));
  ca.handle   = h1;
  ca.deadline = OS_DEADLINE_MS(5000u);
  TEST_CHECK(test_thread_start(&tc, close_worker_fn, &ca));
  test_sleep_ms(20u);

  /* Duplicate concurrent close returns OS_NOT_FOUND under unified
   * os_typed_msess_close() contract.
   */
  TEST_CHECK(os_crc_close(h1, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);

  /* Sibling open & close must NOT stall while h1 drains active_ops */
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &sib).code == OS_OK);
  TEST_CHECK(os_crc_close(sib, OS_DEADLINE_MS(200u)).code == OS_OK);

  /* Release worker -> slice 2 sees sess->closing -> OS_CANCELLED -> close completes */
  g_mock.gate_enabled = false;
  (void)nxsem_post(&g_mock.release_sem);
  TEST_CHECK(test_thread_join(tu));
  TEST_CHECK(test_thread_join(tc));
  TEST_CHECK(wa.res.code == OS_CANCELLED);
  TEST_CHECK(ca.res.code == OS_OK);

  /* 5c. close() timeout leaves closing==true; subsequent retry succeeds */
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(os_crc_stream_init(&st, &cfg).code == OS_OK);
  wa.handle = h1;
  g_mock.accumulate_calls = 0u;
  g_mock.gate_enabled = true;
  g_mock.gate_on_call = 1u;
  TEST_CHECK(test_thread_start(&tu, update_worker_fn, &wa));
  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.entered_sem) == 0);

  TEST_CHECK(os_crc_close(h1, OS_DEADLINE_MS(15u)).code == OS_TIMEOUT);
  /* Closing handle rejects new ops */
  TEST_CHECK(os_crc_stream_update(h1, &st, buf, 4u).code == OS_NOT_FOUND);
  TEST_CHECK(os_crc_abort(h1).code == OS_NOT_FOUND);

  g_mock.gate_enabled = false;
  (void)nxsem_post(&g_mock.release_sem);
  TEST_CHECK(test_thread_join(tu));
  TEST_CHECK(wa.res.code == OS_CANCELLED);

  /* Retry close succeeds cleanly */
  TEST_CHECK(os_crc_close(h1, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_crc_close(h1, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);

  /* 5d. os_crc_family_reset() frees leaked sessions & calls session_close */
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &sib).code == OS_OK);
  {
    uint32_t before_closes = g_mock.session_close_calls;
    os_crc_family_reset();
    TEST_CHECK(g_mock.session_close_calls == before_closes + 1u);
    TEST_CHECK(g_mock.backend.owner == NULL);
    TEST_CHECK(os_crc_close(h1, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);
  }

  mock_teardown();
  return 0;
}

/* =========================================================================
 * 6. Validation, Capability Gates (!CUSTOM_INIT, Widths), Tamper & ISR Context
 * =========================================================================
 */

static int test_validation_caps_tamper_and_isr(void)
{
  uint8_t buf[64];
  uint8_t big_buf[CONFIG_OS_CRC_SLICE_BYTES + 16u];
  os_crc h = OS_CRC_INVALID;
  os_crc_config cfg;
  os_crc_stream st;
  os_crc_info info;
  os_crc_state state;
  uint32_t out = UINT32_C(0xDEADBEEF);
  os_result res;

  memset(buf, 0x42u, sizeof(buf));
  memset(big_buf, 0x33u, sizeof(big_buf));

  /* 6a. Registration fail-closed checks */
  {
    os_crc_dev bad_dev;
    os_crc_family_config_t bad_fcfg;
    os_device_desc bad_desc;
    os_crc_backend bad_be;

    memset(&bad_dev, 0, sizeof(bad_dev));
    memset(&bad_fcfg, 0, sizeof(bad_fcfg));
    memset(&bad_desc, 0, sizeof(bad_desc));
    memset(&bad_be, 0, sizeof(bad_be));

    bad_desc.family        = OS_FAMILY_UART; /* wrong family */
    bad_desc.runtime       = (uint8_t *)&bad_dev;
    bad_desc.family_config = (uint8_t *)&bad_fcfg;
    bad_be.ops             = &g_mock_ops;
    bad_be.info.width_mask = H7_WIDTH_MASK;
    TEST_CHECK(os_crc_register_device(&bad_desc, &bad_be).code == OS_TYPE_MISMATCH);

    bad_desc.family = OS_FAMILY_CRC;
    bad_fcfg.flags = 1u; /* non-zero reserved flags */
    TEST_CHECK(os_crc_register_device(&bad_desc, &bad_be).code == OS_CONFIG_CONFLICT);
    bad_fcfg.flags = 0u;

    bad_be.info.width_mask = 0u; /* empty width_mask */
    TEST_CHECK(os_crc_register_device(&bad_desc, &bad_be).code == OS_CONFIG_CONFLICT);
    bad_be.info.width_mask = OS_CRC_WIDTH_BIT(8);

    bad_be.info.caps = UINT32_C(1) << 10; /* unknown cap bit */
    TEST_CHECK(os_crc_register_device(&bad_desc, &bad_be).code == OS_CONFIG_CONFLICT);

    /* !CUSTOM_POLY requires valid odd default_poly fitting width_mask */
    bad_be.info.caps = OS_CRC_CAP_NONE;
    bad_be.info.default_poly = UINT32_C(0x06); /* even */
    TEST_CHECK(os_crc_register_device(&bad_desc, &bad_be).code == OS_CONFIG_CONFLICT);
    bad_be.info.default_poly = UINT32_C(0x1021); /* exceeds 8-bit width_mask */
    TEST_CHECK(os_crc_register_device(&bad_desc, &bad_be).code == OS_CONFIG_CONFLICT);
  }

  /* 6b. Config validation & stream_init failure clears prior magic */
  TEST_CHECK(mock_setup(H7_WIDTH_MASK, FULL_CAPS,
                        UINT32_C(0x04C11DB7), UINT32_C(0xFFFFFFFF)) == 0);
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &h).code == OS_OK);

  /* Invalid preset clears out_cfg and returns OS_CRC_ERR_INVALID_PRESET */
  memset(&cfg, 0xFF, sizeof(cfg));
  res = os_crc_config_from_preset((os_crc_preset)0u, &cfg);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_crc_result_detail(res) == OS_CRC_ERR_INVALID_PRESET &&
             cfg.poly == 0u && cfg.width_bits == 0u);
  res = os_crc_config_from_preset((os_crc_preset)99u, &cfg);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_crc_result_detail(res) == OS_CRC_ERR_INVALID_PRESET);

  /* Valid stream_init, then failing stream_init MUST erase prior magic */
  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC32_IEEE, &cfg).code == OS_OK);
  TEST_CHECK(os_crc_stream_init(&st, &cfg).code == OS_OK);

  /* Invalid width 0 & 33 -> OS_INVALID_ARGUMENT / OS_CRC_ERR_INVALID_WIDTH */
  cfg.width_bits = 0u;
  res = os_crc_stream_init(&st, &cfg);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_crc_result_detail(res) == OS_CRC_ERR_INVALID_WIDTH);
  /* Prior magic must be wiped */
  res = os_crc_stream_finish(&st, &out);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_crc_result_detail(res) == OS_CRC_ERR_UNINITIALIZED_STREAM &&
             out == 0u);
  res = os_crc_stream_update(h, &st, buf, 4u);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_crc_result_detail(res) == OS_CRC_ERR_UNINITIALIZED_STREAM);

  cfg.width_bits = 33u;
  res = os_crc_stream_init(&st, &cfg);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_crc_result_detail(res) == OS_CRC_ERR_INVALID_WIDTH);

  /* Even poly -> OS_CRC_ERR_EVEN_POLY */
  memset(&cfg, 0, sizeof(cfg));
  cfg.width_bits = 16u;
  cfg.poly = UINT32_C(0x1020);
  res = os_crc_stream_init(&st, &cfg);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_crc_result_detail(res) == OS_CRC_ERR_EVEN_POLY);

  /* Out-of-range poly (including bit-31 set on 7-bit!) -> OS_CRC_ERR_POLY_RANGE */
  cfg.width_bits = 7u;
  cfg.poly = UINT32_C(0x80000009);
  res = os_crc_stream_init(&st, &cfg);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_crc_result_detail(res) == OS_CRC_ERR_POLY_RANGE);

  /* Out-of-range init & xor_out -> OS_CRC_ERR_VALUE_RANGE */
  cfg.poly = UINT32_C(0x09);
  cfg.init = UINT32_C(0x80);
  res = os_crc_stream_init(&st, &cfg);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_crc_result_detail(res) == OS_CRC_ERR_VALUE_RANGE);
  cfg.init = 0u;
  cfg.xor_out = UINT32_C(0x100);
  res = os_crc_stream_init(&st, &cfg);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_crc_result_detail(res) == OS_CRC_ERR_VALUE_RANGE);

  /* Tampered stream->state high bits rejected by BOTH finish & update */
  cfg.xor_out = 0u;
  TEST_CHECK(os_crc_stream_init(&st, &cfg).code == OS_OK);
  st.state = UINT32_C(0x80); /* bit 7 invalid for 7-bit CRC */
  res = os_crc_stream_finish(&st, &out);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_crc_result_detail(res) == OS_CRC_ERR_VALUE_RANGE);
  res = os_crc_stream_update(h, &st, buf, 4u);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_crc_result_detail(res) == OS_CRC_ERR_VALUE_RANGE);

  /* Valid width 12 NOT in hardware width_mask -> OS_UNSUPPORTED (even when len==0) */
  memset(&cfg, 0, sizeof(cfg));
  cfg.width_bits = 12u;
  cfg.poly = UINT32_C(0x80F);
  TEST_CHECK(os_crc_stream_init(&st, &cfg).code == OS_OK);
  res = os_crc_stream_update(h, &st, NULL, 0u);
  TEST_CHECK(res.code == OS_UNSUPPORTED &&
             os_crc_result_detail(res) == OS_CRC_ERR_UNSUPPORTED_FEATURE);
  res = os_crc_compute(h, &cfg, buf, 4u, &out);
  TEST_CHECK(res.code == OS_UNSUPPORTED &&
             os_crc_result_detail(res) == OS_CRC_ERR_UNSUPPORTED_FEATURE);

  /* Invalid handle + len == 0 -> OS_NOT_FOUND */
  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC32_IEEE, &cfg).code == OS_OK);
  TEST_CHECK(os_crc_stream_init(&st, &cfg).code == OS_OK);
  TEST_CHECK(os_crc_stream_update(OS_CRC_INVALID, &st, NULL, 0u).code == OS_NOT_FOUND);
  TEST_CHECK(os_crc_compute(OS_CRC_INVALID, &cfg, NULL, 0u, &out).code == OS_NOT_FOUND);

  /* 6c. ISR safety contract (§3.3) */
  g_host_in_isr = true;
  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC32_IEEE, &cfg).code == OS_OK);
  TEST_CHECK(os_crc_stream_init(&st, &cfg).code == OS_OK);
  TEST_CHECK(os_crc_stream_finish(&st, &out).code == OS_OK && out == 0u);
  TEST_CHECK(os_crc_abort(h).code == OS_OK);
  {
    os_crc tmp = OS_CRC_INVALID;
    TEST_CHECK(os_crc_open_device(&g_dev_desc, &tmp).code == OS_INVALID_CONTEXT);
    TEST_CHECK(os_crc_close(h, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
    TEST_CHECK(os_crc_get_info(h, &info).code == OS_INVALID_CONTEXT);
    TEST_CHECK(os_crc_get_state(h, &state).code == OS_INVALID_CONTEXT);
    TEST_CHECK(os_crc_stream_update(h, &st, buf, 4u).code == OS_INVALID_CONTEXT);
    TEST_CHECK(os_crc_compute(h, &cfg, buf, 4u, &out).code == OS_INVALID_CONTEXT);
  }
  g_host_in_isr = false;

  TEST_CHECK(os_crc_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  mock_teardown();

  /* 6d. Restricted backend lacking CUSTOM_INIT / CUSTOM_POLY / REFLECT_IN */
  TEST_CHECK(mock_setup(OS_CRC_WIDTH_BIT(32),
                        OS_CRC_CAP_NONE,
                        UINT32_C(0x04C11DB7),
                        UINT32_C(0xFFFFFFFF)) == 0);
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &h).code == OS_OK);

  /* MPEG-2 matches default_poly/default_init with reflect_in=false */
  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC32_MPEG2, &cfg).code == OS_OK);

  /* One-shot <= slice_bytes succeeds */
  TEST_CHECK(os_crc_compute(h, &cfg, buf, sizeof(buf), &out).code == OS_OK);

  /* Multi-slice (> slice_bytes) rejected when !CUSTOM_INIT */
  res = os_crc_compute(h, &cfg, big_buf, sizeof(big_buf), &out);
  TEST_CHECK(res.code == OS_UNSUPPORTED &&
             os_crc_result_detail(res) == OS_CRC_ERR_UNSUPPORTED_FEATURE);

  /* Second update on non-zero bytes stream rejected when !CUSTOM_INIT */
  TEST_CHECK(os_crc_stream_init(&st, &cfg).code == OS_OK);
  TEST_CHECK(os_crc_stream_update(h, &st, buf, 8u).code == OS_OK);
  res = os_crc_stream_update(h, &st, buf, 8u);
  TEST_CHECK(res.code == OS_UNSUPPORTED &&
             os_crc_result_detail(res) == OS_CRC_ERR_UNSUPPORTED_FEATURE);

  /* Custom init != default_init rejected when !CUSTOM_INIT */
  cfg.init = UINT32_C(0x12345678);
  res = os_crc_compute(h, &cfg, buf, 8u, &out);
  TEST_CHECK(res.code == OS_UNSUPPORTED &&
             os_crc_result_detail(res) == OS_CRC_ERR_UNSUPPORTED_FEATURE);

  /* Custom poly != default_poly rejected when !CUSTOM_POLY */
  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC32_MPEG2, &cfg).code == OS_OK);
  cfg.poly = UINT32_C(0x1EDC6F41);
  res = os_crc_compute(h, &cfg, buf, 8u, &out);
  TEST_CHECK(res.code == OS_UNSUPPORTED &&
             os_crc_result_detail(res) == OS_CRC_ERR_UNSUPPORTED_FEATURE);

  /* reflect_in == true rejected when !REFLECT_IN */
  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC32_IEEE, &cfg).code == OS_OK);
  res = os_crc_compute(h, &cfg, buf, 8u, &out);
  TEST_CHECK(res.code == OS_UNSUPPORTED &&
             os_crc_result_detail(res) == OS_CRC_ERR_UNSUPPORTED_FEATURE);

  TEST_CHECK(os_crc_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 7. Wave 2A Regressions: Spurious OS_OK Reset, Atomic Re-Register & Bounds
 * =========================================================================
 */

_Static_assert(CONFIG_OS_CRC_SLICE_BYTES > 0u,
               "CONFIG_OS_CRC_SLICE_BYTES must be positive");

typedef struct crc_reset_fault_ctx
{
  int         inject_err;
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  atomic_bool done;
} crc_reset_fault_ctx;

static test_thread_ret_t TEST_THREAD_CALL crc_reset_fault_worker(void *p)
{
  crc_reset_fault_ctx *ctx = (crc_reset_fault_ctx *)p;

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(ctx->inject_err, ctx->inject_count);
  atomic_store(&ctx->started, true);
  os_crc_family_reset();
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  atomic_store(&ctx->done, true);
  return TEST_THREAD_RET_ZERO;
}

static int test_wave2a_multisession_reset_spurious_wakeup(void)
{
  static const int k_errs[2] = { 0, -ECANCELED };
  uint8_t buf[CONFIG_OS_CRC_SLICE_BYTES * 2u];
  size_t round;

  memset(buf, 0x3Cu, sizeof(buf));

  for (round = 0u; round < 2u; round++)
    {
      os_crc h1 = OS_CRC_INVALID;
      os_crc h2 = OS_CRC_INVALID;
      os_crc_config cfg;
      os_crc_stream st1;
      os_crc_stream st2;
      update_worker_arg w1;
      update_worker_arg w2;
      crc_reset_fault_ctx rctx;
      test_thread_t t1;
      test_thread_t t2;
      test_thread_t tr;

      TEST_CHECK(mock_setup(H7_WIDTH_MASK, FULL_CAPS,
                            UINT32_C(0x04C11DB7), UINT32_C(0xFFFFFFFF)) == 0);
      TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC32_IEEE,
                                           &cfg).code == OS_OK);
      TEST_CHECK(os_crc_open_device(&g_dev_desc, &h1).code == OS_OK);
      TEST_CHECK(os_crc_open_device(&g_dev_desc, &h2).code == OS_OK);
      TEST_CHECK(os_crc_stream_init(&st1, &cfg).code == OS_OK);
      TEST_CHECK(os_crc_stream_init(&st2, &cfg).code == OS_OK);

      g_mock.accumulate_calls = 0u;
      g_mock.gate_enabled = true;
      g_mock.gate_on_call = 1u;

      memset(&w1, 0, sizeof(w1));
      w1.handle = h1;
      w1.stream = &st1;
      w1.data = buf;
      w1.len = sizeof(buf);
      w1.deadline = OS_DEADLINE_INFINITE;

      memset(&w2, 0, sizeof(w2));
      w2.handle = h2;
      w2.stream = &st2;
      w2.data = buf;
      w2.len = sizeof(buf);
      w2.deadline = OS_DEADLINE_INFINITE;

      TEST_CHECK(test_thread_start(&t1, update_worker_fn, &w1));
      TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.entered_sem) == 0);
      TEST_CHECK(test_thread_start(&t2, update_worker_fn, &w2));
      test_sleep_ms(10u);

      memset(&rctx, 0, sizeof(rctx));
      rctx.inject_err = k_errs[round];
      rctx.inject_count = 3u;
      atomic_store(&rctx.started, false);
      atomic_store(&rctx.done, false);

      TEST_CHECK(test_thread_start(&tr, crc_reset_fault_worker, &rctx));
      while (!atomic_load(&rctx.started))
        {
          test_sleep_ms(1u);
        }
      test_sleep_ms(15u);
      /* Must stay blocked in Phase B despite spurious OS_OK / -ECANCELED */
      TEST_CHECK(!atomic_load(&rctx.done));

      g_mock.gate_enabled = false;
      (void)nxsem_post(&g_mock.release_sem);
      TEST_CHECK(test_thread_join(t1));
      TEST_CHECK(test_thread_join(t2));
      TEST_CHECK(test_thread_join(tr));

      TEST_CHECK(rctx.worker_hits == 3u);
      TEST_CHECK(w1.res.code == OS_CANCELLED);
      TEST_CHECK(w2.res.code == OS_CANCELLED);
      TEST_CHECK(st1.bytes == 0u && st1.state == cfg.init);
      TEST_CHECK(st2.bytes == 0u && st2.state == cfg.init);
      TEST_CHECK(g_mock.session_close_calls == 1u);
      TEST_CHECK(g_mock.backend.owner == NULL);
      mock_teardown();
    }

  return 0;
}

static int test_wave2a_reregister_and_session_bounds(void)
{
  enum { k_sess_cnt = 72 };
  os_crc handles[k_sess_cnt];
  mock_crc_hw alt_hw;
  os_crc_dev other_dev;
  os_crc_family_config_t other_fcfg;
  os_device_desc other_desc;
  os_crc_info info;
  os_crc_config cfg;
  os_crc h = OS_CRC_INVALID;
  os_crc h_reopen = OS_CRC_INVALID;
  uint32_t out = 0u;
  size_t i;
  size_t j;

  TEST_CHECK(mock_setup(H7_WIDTH_MASK, FULL_CAPS,
                        UINT32_C(0x04C11DB7), UINT32_C(0xFFFFFFFF)) == 0);

  memset(&alt_hw, 0, sizeof(alt_hw));
  alt_hw.backend.ops = &g_mock_ops;
  alt_hw.backend.info.width_mask = OS_CRC_WIDTH_BIT(32);
  alt_hw.backend.info.caps = OS_CRC_CAP_CUSTOM_POLY;
  alt_hw.backend.info.default_poly = UINT32_C(0x1EDC6F41);
  alt_hw.backend.info.default_init = UINT32_C(0x12345678);
  alt_hw.backend.info.clock_hz = UINT32_C(120000000);

  /* Cross-device reuse of an already owned backend -> OS_BUSY */
  memset(&other_dev, 0, sizeof(other_dev));
  memset(&other_fcfg, 0, sizeof(other_fcfg));
  memset(&other_desc, 0, sizeof(other_desc));
  other_desc.name = "crc1";
  other_desc.family = OS_FAMILY_CRC;
  other_desc.state = OS_DEVICE_STATE_READY;
  other_desc.runtime = (uint8_t *)&other_dev;
  other_desc.family_config = (uint8_t *)&other_fcfg;
  TEST_CHECK(os_crc_register_device(&other_desc, &g_mock.backend).code == OS_BUSY);

  /* Active session blocks re-registration atomically without mutating hw/info */
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &h).code == OS_OK);
  TEST_CHECK(os_crc_register_device(&g_dev_desc, &alt_hw.backend).code == OS_BUSY);
  TEST_CHECK(alt_hw.backend.owner == NULL);
  TEST_CHECK(g_mock.backend.owner == &g_dev_storage);
  TEST_CHECK(os_crc_get_info(h, &info).code == OS_OK);
  TEST_CHECK(info.width_mask == H7_WIDTH_MASK &&
             info.caps == FULL_CAPS &&
             info.clock_hz == UINT32_C(240000000));
  TEST_CHECK(os_crc_config_from_preset(OS_CRC_PRESET_CRC32_IEEE,
                                       &cfg).code == OS_OK);
  TEST_CHECK(os_crc_compute(h, &cfg, (const uint8_t *)"123456789", 9u,
                            &out).code == OS_OK);
  TEST_CHECK(out == UINT32_C(0xCBF43926));
  TEST_CHECK(os_crc_close(h, OS_DEADLINE_INFINITE).code == OS_OK);

  /* Idle re-registration swaps backend atomically, clears old owner, and skips nxsem_init */
  host_fault_inject_reset();
  host_fault_inject_sem_init_err(-ENOMEM, 1u);
  TEST_CHECK(os_crc_register_device(&g_dev_desc, &alt_hw.backend).code == OS_OK);
  TEST_CHECK(host_fault_inject_sem_init_hits() == 0u);
  host_fault_inject_reset();
  TEST_CHECK(g_mock.backend.owner == NULL);
  TEST_CHECK(alt_hw.backend.owner == &g_dev_storage);
  TEST_CHECK(alt_hw.backend.info.slice_bytes == 0u);
  TEST_CHECK(os_crc_open_device(&g_dev_desc, &h_reopen).code == OS_OK);
  TEST_CHECK(os_crc_get_info(h_reopen, &info).code == OS_OK);
  TEST_CHECK(info.slice_bytes == (uint32_t)CONFIG_OS_CRC_SLICE_BYTES);
  TEST_CHECK(info.clock_hz == UINT32_C(120000000) &&
             info.default_poly == UINT32_C(0x1EDC6F41));
  TEST_CHECK(os_crc_close(h_reopen, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(alt_hw.session_open_calls == 1u &&
             alt_hw.session_close_calls == 1u);

  /* Restore primary mock backend and exercise dynamic slot expansion (72) */
  TEST_CHECK(os_crc_register_device(&g_dev_desc, &g_mock.backend).code == OS_OK);
  for (i = 0u; i < (size_t)k_sess_cnt; i++)
    {
      TEST_CHECK(os_crc_open_device(&g_dev_desc, &handles[i]).code == OS_OK);
      TEST_CHECK((handles[i].v & 0xFFFFu) != 0u);
      TEST_CHECK((handles[i].v >> 16) != 0u);
      for (j = 0u; j < i; j++)
        {
          TEST_CHECK((handles[i].v & 0xFFFFu) != (handles[j].v & 0xFFFFu));
        }
    }

  for (i = 0u; i < (size_t)k_sess_cnt; i++)
    {
      TEST_CHECK(os_crc_close(handles[i], OS_DEADLINE_INFINITE).code == OS_OK);
      TEST_CHECK(os_crc_close(handles[i], OS_DEADLINE_IMMEDIATE).code ==
                 OS_NOT_FOUND);
    }

  /* Full preset boundary checks */
  TEST_CHECK(os_crc_config_from_preset((os_crc_preset)0u, &cfg).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_crc_config_from_preset((os_crc_preset)9u, &cfg).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_crc_config_from_preset((os_crc_preset)UINT32_MAX, &cfg).code ==
             OS_INVALID_ARGUMENT);

  mock_teardown();
  return 0;
}

static os_result v3_crc_accum(os_crc_backend *b, const os_crc_config *cfg,
                              uint32_t init_state, const uint8_t *data,
                              size_t len, uint32_t *out_state)
{
  (void)b;
  (void)cfg;
  (void)data;
  *out_state = init_state ^ (uint32_t)len;
  return OS_RESULT_OK;
}

static int test_v3_crc_zero_update_and_swap_stats_reset(void)
{
  static const os_crc_backend_ops k_ops = { .accumulate = v3_crc_accum };
  os_crc_dev rt;
  os_crc_family_config_t fcfg;
  os_device_desc desc;
  os_crc_backend hw1;
  os_crc_backend hw2;
  os_crc h = OS_CRC_INVALID;
  os_crc_config cfg;
  os_crc_stream stream;
  os_crc_state st;
  uint8_t buf[8];
  uint32_t val = 0u;

  os_crc_family_reset();
  memset(&rt, 0, sizeof(rt));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&desc, 0, sizeof(desc));
  memset(&hw1, 0, sizeof(hw1));
  memset(&hw2, 0, sizeof(hw2));
  memset(buf, 0x11, sizeof(buf));
  hw1.ops = &k_ops;
  hw1.info.width_mask = OS_CRC_WIDTH_BIT(32u);
  hw1.info.default_poly = UINT32_C(0x04C11DB7);
  hw1.info.default_init = UINT32_C(0xFFFFFFFF);
  hw1.info.slice_bytes = 8u;
  hw1.info.clock_hz = 1000000u;
  hw2 = hw1;
  hw2.info.slice_bytes = 0u;
  desc.name = "v3_crc";
  desc.family = OS_FAMILY_CRC;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&rt;
  desc.family_config = (uint8_t *)&fcfg;

  TEST_CHECK(os_crc_register_device(&desc, &hw1).code == OS_OK);
  TEST_CHECK(os_crc_open_device(&desc, &h).code == OS_OK);
  memset(&cfg, 0, sizeof(cfg));
  cfg.width_bits = 32u;
  cfg.poly = UINT32_C(0x04C11DB7);
  cfg.init = UINT32_C(0xFFFFFFFF);
  TEST_CHECK(os_crc_stream_init(&stream, &cfg).code == OS_OK);
  TEST_CHECK(os_crc_stream_update_timed(h, &stream, buf, 8u,
                                        OS_DEADLINE_MS(100)).code == OS_OK);
  /* C3-P3-8: trailing 0-byte update on fixed-init stream must succeed */
  TEST_CHECK(os_crc_stream_update_timed(h, &stream, buf, 0u,
                                        OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_crc_stream_finish(&stream, &val).code == OS_OK);
  TEST_CHECK(os_crc_get_state(h, &st).code == OS_OK && st.total_bytes == 8u);
  TEST_CHECK(os_crc_close(h, OS_DEADLINE_MS(100)).code == OS_OK);

  /* C3-P3-8: swapping to distinct backend resets telemetry & preserves info.slice_bytes */
  TEST_CHECK(os_crc_register_device(&desc, &hw2).code == OS_OK);
  TEST_CHECK(hw2.info.slice_bytes == 0u);
  TEST_CHECK(os_crc_open_device(&desc, &h).code == OS_OK);
  TEST_CHECK(os_crc_get_state(h, &st).code == OS_OK &&
             st.total_bytes == 0u && st.op_count == 0u && st.slice_count == 0u);
  TEST_CHECK(os_crc_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  os_crc_family_reset();
  return 0;
}

int main(void)
{
  TEST_CHECK(test_presets_and_vectors() == 0);
  TEST_CHECK(test_odd_unaligned_and_cross_slice() == 0);
  TEST_CHECK(test_dual_stream_interleaved_concurrency() == 0);
  TEST_CHECK(test_deadline_busy_abort_and_atomic_rollback() == 0);
  TEST_CHECK(test_close_lifecycle_and_family_reset() == 0);
  TEST_CHECK(test_validation_caps_tamper_and_isr() == 0);
  TEST_CHECK(test_wave2a_multisession_reset_spurious_wakeup() == 0);
  TEST_CHECK(test_wave2a_reregister_and_session_bounds() == 0);
  TEST_CHECK(test_v3_crc_zero_update_and_swap_stats_reset() == 0);

  printf("PASS: test_crc_family (all 9 suites passed)\n");
  return 0;
}
