#include <nuttx/typed/types.h>

#include <assert.h>
#include <errno.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define TEST_CHECK(cond) \
  do \
    { \
      bool _test_ok = (cond); \
      assert(_test_ok); \
      if (!_test_ok) \
        { \
          fprintf(stderr, "FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__); \
          return 1; \
        } \
    } \
  while (0)

static os_result helper_return_ok(void)
{
  return OS_RESULT_OK;
}

static os_result helper_return_busy(void)
{
  os_result res = { OS_BUSY, OS_DOMAIN_CORE, 0u, 42u };
  return res;
}

static os_result helper_try_ok(bool *continued)
{
  OS_TRY(helper_return_ok());
  *continued = true;
  return OS_RESULT_OK;
}

static os_result helper_try_fail(bool *continued)
{
  OS_TRY(helper_return_busy());
  *continued = true;
  return OS_RESULT_OK;
}

int main(void)
{
  os_result ok = OS_RESULT_OK;
  os_deadline imm = OS_DEADLINE_IMMEDIATE;
  os_deadline inf = OS_DEADLINE_INFINITE;
  uint64_t t0;
  uint64_t t1;
  os_deadline dl_ms;
  bool continued = false;
  os_result try_res;
  spinlock_t lock = SP_UNLOCKED;
  irqstate_t flags;
  sem_t sem;
  mutex_t mtx;

  TEST_CHECK(ok.code == OS_OK);
  TEST_CHECK(ok.domain == 0u);
  TEST_CHECK(ok.flags == 0u);
  TEST_CHECK(ok.detail == 0u);

  TEST_CHECK(imm.monotonic_ns == 0u);
  TEST_CHECK(inf.monotonic_ns == UINT64_MAX);

  t0 = os_typed_now_ns();
  dl_ms = OS_DEADLINE_MS(10);
  t1 = os_typed_now_ns();
  TEST_CHECK(t1 >= t0);
  TEST_CHECK(dl_ms.monotonic_ns >= t0 + UINT64_C(10000000));

  try_res = helper_try_ok(&continued);
  TEST_CHECK(try_res.code == OS_OK);
  TEST_CHECK(continued);

  continued = false;
  try_res = helper_try_fail(&continued);
  TEST_CHECK(try_res.code == OS_BUSY);
  TEST_CHECK(try_res.detail == 42u);
  TEST_CHECK(!continued);

  TEST_CHECK(!up_interrupt_context());
  g_host_in_isr = true;
  TEST_CHECK(up_interrupt_context());
  g_host_in_isr = false;
  TEST_CHECK(!up_interrupt_context());

  flags = spin_lock_irqsave(&lock);
  spin_unlock_irqrestore(&lock, flags);
  spin_lock_init(&lock);
  flags = spin_lock_irqsave(&lock);
  spin_unlock_irqrestore(&lock, flags);

  TEST_CHECK(nxsem_init(&sem, 0, 1) == 0);
  TEST_CHECK(nxsem_trywait(&sem) == 0);
  TEST_CHECK(nxsem_trywait(&sem) == -EAGAIN);
  {
    struct timespec past = { 0, 0 };
    TEST_CHECK(nxsem_clockwait_uninterruptible(&sem, 0, &past) == -ETIMEDOUT);
  }
  TEST_CHECK(nxsem_post(&sem) == 0);
  TEST_CHECK(nxsem_wait_uninterruptible(&sem) == 0);
  TEST_CHECK(nxsem_destroy(&sem) == 0);

  TEST_CHECK(nxmutex_init(&mtx) == 0);
  TEST_CHECK(!nxmutex_is_locked(&mtx));
  TEST_CHECK(nxmutex_lock(&mtx) == 0);
  TEST_CHECK(nxmutex_is_locked(&mtx));
  TEST_CHECK(nxmutex_trylock(&mtx) == -EAGAIN);
  TEST_CHECK(nxmutex_unlock(&mtx) == 0);
  TEST_CHECK(!nxmutex_is_locked(&mtx));
  TEST_CHECK(nxmutex_destroy(&mtx) == 0);

  printf("typed_smoke: PASS\n");
  return 0;
}
