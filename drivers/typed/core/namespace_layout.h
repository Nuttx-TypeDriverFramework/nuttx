/* Fixed-shape namespace cursor; product entry/interface pools are separate. */
#ifndef __DRIVERS_TYPED_CORE_NAMESPACE_LAYOUT_H
#define __DRIVERS_TYPED_CORE_NAMESPACE_LAYOUT_H

#include <nuttx/typed/namespace.h>
#include <stdbool.h>
#include "../../../fs/inode/fs_typed_namespace.h"

struct os_namespace_enum
{
  bool used;
  bool closed;
  uint32_t count;
  uint32_t next;
  int32_t last;
  uint32_t interface_count;
  char directory[256];
  os_namespace_entry *entries;
  uint32_t *order;
  uint32_t *interface_first;
  os_device_interface_info *interfaces;
#ifndef CONFIG_DISABLE_MOUNTPOINT
  struct os_typed_mount_workspace mount_workspace;
#endif
};

#endif
