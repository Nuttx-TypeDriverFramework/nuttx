#include "drivers/typed/tests/host_runtime.h"

#include <nuttx/typed/types.h>

uint64_t os_typed_now_ns(void)
{
  return host_qpc_now_ns();
}
