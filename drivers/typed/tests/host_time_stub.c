#include <drivers/typed/tests/host_runtime.h>

#include <nuttx/typed/types.h>
#ifdef _WIN32
#  include <windows.h>
#else
#  include <time.h>
#endif

uint64_t os_typed_now_ns(void)
{
  return host_qpc_now_ns();
}

void os_typed_sleep_us(uint32_t us)
{
  uint64_t target_ns;

  if (us == 0u)
    {
      return;
    }

#ifdef _WIN32
  if (us >= 2000u)
    {
      Sleep(us / 1000u);
      return;
    }

  target_ns = host_qpc_now_ns() + (uint64_t)us * UINT64_C(1000);
  SwitchToThread();
  while (host_qpc_now_ns() < target_ns)
    {
      YieldProcessor();
    }
#else
  target_ns = (uint64_t)us * UINT64_C(1000);
  struct timespec req;
  req.tv_sec = (time_t)(target_ns / UINT64_C(1000000000));
  req.tv_nsec = (long)(target_ns % UINT64_C(1000000000));
  (void)nanosleep(&req, NULL);
#endif
}
