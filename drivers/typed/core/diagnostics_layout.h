/* Fixed-shape compiled module row for target ABI layout probing. */
#ifndef __DRIVERS_TYPED_CORE_DIAGNOSTICS_LAYOUT_H
#define __DRIVERS_TYPED_CORE_DIAGNOSTICS_LAYOUT_H

#include <nuttx/typed/diagnostics.h>

struct typed_compiled_module
{
  os_module_id id;
  uint16_t major;
  uint16_t minor;
  uint64_t capabilities;
};

#define OS_TYPED_BOOTSTRAP_MODULE_ROWS(X) \
  X(OS_MODULE_C_API, 1, 0, 0) \
  X(OS_MODULE_DEVICE_NAMESPACE, 1, 0, 0) \
  X(OS_MODULE_BSP_PORTING, 1, 0, 0) \
  X(OS_MODULE_RUNTIME_SERVICES, 1, 0, 0) \
  X(OS_MODULE_REQUEST_LIFECYCLE, 1, 0, 0)

#define OS_TYPED_BOOTSTRAP_COUNT_ROW(id, major, minor, capabilities) + 1u
enum
{
  OS_TYPED_BOOTSTRAP_MODULE_COUNT =
    0u OS_TYPED_BOOTSTRAP_MODULE_ROWS(OS_TYPED_BOOTSTRAP_COUNT_ROW)
};
#undef OS_TYPED_BOOTSTRAP_COUNT_ROW

#endif
