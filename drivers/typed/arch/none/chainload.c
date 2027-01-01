#include <drivers/typed/platform/platform_internal.h>
#include <nuttx/typed/platform.h>

const os_platform_chainload_ops *os_platform_arch_default_chainload_ops(void)
{
  return NULL;
}

bool os_platform_mem_range_accessible(uintptr_t start, size_t len, bool write)
{
  (void)write;
  return len != 0u && start <= UINTPTR_MAX - (len - 1u);
}
