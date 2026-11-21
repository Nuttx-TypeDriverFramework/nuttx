/* TargetAbi pointer slot used by the frozen memory-hook registry. */
#ifndef __DRIVERS_TYPED_PLATFORM_MEMORY_HOOKS_LAYOUT_H
#define __DRIVERS_TYPED_PLATFORM_MEMORY_HOOKS_LAYOUT_H

#include <nuttx/typed/memory.h>

typedef const os_memory_hook_ops *os_typed_memory_hook_slot;

#endif
