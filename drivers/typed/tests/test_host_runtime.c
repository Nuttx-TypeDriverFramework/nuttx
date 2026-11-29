#include <drivers/typed/tests/host_runtime.h>

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static void expect_timeout(const char *label,
                           const struct timespec *abstime,
                           uint64_t now_ns,
                           uint32_t expected)
{
  uint32_t actual = host_abstime_to_timeout_ms_at(abstime, now_ns);
  if (actual != expected)
    {
      fprintf(stderr,
              "FAIL [%s]: expected %u ms, got %u ms\n",
              label, expected, actual);
      exit(1);
    }
}

int main(void)
{
  const uint32_t max_ms = UINT32_MAX - 1u;
  const uint64_t u64_sec_limit = UINT64_MAX / UINT64_C(1000000000);
  const uint64_t u64_nsec_limit = UINT64_MAX % UINT64_C(1000000000);
  struct timespec ts;

  /* 1. Invalid / NULL inputs -> 0 */
  expect_timeout("null abstime at 0", NULL, UINT64_C(0), 0u);
  expect_timeout("null abstime at nonzero", NULL, UINT64_C(123456789), 0u);

  ts = (struct timespec){ .tv_sec = (time_t)-1, .tv_nsec = 0L };
  expect_timeout("negative tv_sec -1", &ts, UINT64_C(0), 0u);

  ts = (struct timespec){ .tv_sec = (time_t)INT64_MIN, .tv_nsec = 0L };
  expect_timeout("negative tv_sec INT64_MIN", &ts, UINT64_C(0), 0u);

  ts = (struct timespec){ .tv_sec = (time_t)10, .tv_nsec = -1L };
  expect_timeout("negative tv_nsec", &ts, UINT64_C(0), 0u);

  ts = (struct timespec){ .tv_sec = (time_t)10, .tv_nsec = 1000000000L };
  expect_timeout("tv_nsec == 1e9", &ts, UINT64_C(0), 0u);

  /* 2. Past and exact equal deadlines -> 0 */
  ts = (struct timespec){ .tv_sec = (time_t)0, .tv_nsec = 0L };
  expect_timeout("epoch equal 0", &ts, UINT64_C(0), 0u);
  expect_timeout("epoch past", &ts, UINT64_C(1), 0u);

  ts = (struct timespec){ .tv_sec = (time_t)10, .tv_nsec = 500000000L };
  expect_timeout("exact equal 10.5s", &ts, UINT64_C(10500000000), 0u);
  expect_timeout("1ns in past", &ts, UINT64_C(10500000001), 0u);

  ts = (struct timespec){ .tv_sec = (time_t)9, .tv_nsec = 999999999L };
  expect_timeout("subsecond past", &ts, UINT64_C(10000000000), 0u);

  /* 3. Sub-millisecond ceil rounding and second-borrow arithmetic */
  ts = (struct timespec){ .tv_sec = (time_t)10, .tv_nsec = 1L };
  expect_timeout("diff 1ns -> 1ms", &ts, UINT64_C(10000000000), 1u);

  ts = (struct timespec){ .tv_sec = (time_t)10, .tv_nsec = 999999L };
  expect_timeout("diff 999999ns -> 1ms", &ts, UINT64_C(10000000000), 1u);

  ts = (struct timespec){ .tv_sec = (time_t)10, .tv_nsec = 1000000L };
  expect_timeout("diff 1000000ns -> 1ms", &ts, UINT64_C(10000000000), 1u);

  ts = (struct timespec){ .tv_sec = (time_t)10, .tv_nsec = 1000001L };
  expect_timeout("diff 1000001ns -> 2ms", &ts, UINT64_C(10000000000), 2u);

  ts = (struct timespec){ .tv_sec = (time_t)11, .tv_nsec = 100000000L };
  expect_timeout("borrow 200ms", &ts, UINT64_C(10900000000), 200u);

  ts = (struct timespec){ .tv_sec = (time_t)11, .tv_nsec = 100000001L };
  expect_timeout("borrow 200ms + 1ns -> 201ms", &ts, UINT64_C(10900000000), 201u);

  ts = (struct timespec){ .tv_sec = (time_t)(u64_sec_limit + UINT64_C(1)), .tv_nsec = 500000000L };
  expect_timeout("relative delta above UINT64_MAX",
                 &ts, u64_sec_limit * UINT64_C(1000000000), 1500u);

  /* 4. Saturation boundary around UINT32_MAX - 1 (must never return INFINITE) */
  ts = (struct timespec){ .tv_sec = (time_t)4294967, .tv_nsec = 293000000L };
  expect_timeout("UINT32_MAX - 2 exact", &ts, UINT64_C(0), UINT32_MAX - 2u);

  ts = (struct timespec){ .tv_sec = (time_t)4294967, .tv_nsec = 293000001L };
  expect_timeout("UINT32_MAX - 2 + 1ns -> max_ms", &ts, UINT64_C(0), max_ms);

  ts = (struct timespec){ .tv_sec = (time_t)4294967, .tv_nsec = 294000000L };
  expect_timeout("UINT32_MAX - 1 exact", &ts, UINT64_C(0), max_ms);

  ts = (struct timespec){ .tv_sec = (time_t)4294967, .tv_nsec = 294000001L };
  expect_timeout("INFINITE boundary saturates", &ts, UINT64_C(0), max_ms);

  ts = (struct timespec){ .tv_sec = (time_t)4294968, .tv_nsec = 0L };
  expect_timeout("4294968s saturates", &ts, UINT64_C(0), max_ms);

  /* 5. UINT64_MAX / 1e9, diff_ns near UINT64_MAX, and INT64_MAX */
  ts = (struct timespec){ .tv_sec = (time_t)u64_sec_limit, .tv_nsec = (long)u64_nsec_limit };
  expect_timeout("target_ns == UINT64_MAX", &ts, UINT64_C(0), max_ms);
  expect_timeout("diff_ns == UINT64_MAX - 500000", &ts, UINT64_C(500000), max_ms);
  expect_timeout("diff_ns == UINT64_MAX - 999998", &ts, UINT64_C(999998), max_ms);
  expect_timeout("target_ns == UINT64_MAX equal now_ns", &ts, UINT64_MAX, 0u);

  ts = (struct timespec){ .tv_sec = (time_t)u64_sec_limit, .tv_nsec = (long)(u64_nsec_limit + UINT64_C(1)) };
  expect_timeout("target_ns == UINT64_MAX + 1", &ts, UINT64_C(0), max_ms);

  ts = (struct timespec){ .tv_sec = (time_t)(u64_sec_limit + UINT64_C(1)), .tv_nsec = 0L };
  expect_timeout("tv_sec == UINT64_MAX/1e9 + 1", &ts, UINT64_C(0), max_ms);

  ts = (struct timespec){ .tv_sec = (time_t)INT64_MAX, .tv_nsec = 0L };
  expect_timeout("INT64_MAX sec at 0", &ts, UINT64_C(0), max_ms);

  ts = (struct timespec){ .tv_sec = (time_t)INT64_MAX, .tv_nsec = 999999999L };
  expect_timeout("INT64_MAX max at 0", &ts, UINT64_C(0), max_ms);
  expect_timeout("INT64_MAX max at UINT64_MAX", &ts, UINT64_MAX, max_ms);

  printf("test_host_runtime: PASS\n");
  return 0;
}
