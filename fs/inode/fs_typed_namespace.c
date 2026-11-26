/****************************************************************************
 * fs/inode/fs_typed_namespace.c
 *
 * SPDX-License-Identifier: Apache-2.0
 ****************************************************************************/

#include <nuttx/config.h>

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>

#include <nuttx/fs/fs.h>

#include "inode/inode.h"
#include "inode/fs_typed_namespace.h"

/* Provided by drivers/typed/core/device_registry.c when linked. */

extern bool os_typed_registry_path_overlaps(FAR const char *path) weak_function;

bool os_typed_namespace_blocks_vfs_path(FAR const char *path)
{
  if (path == NULL || path[0] == '\0' || os_typed_registry_path_overlaps == NULL)
    {
      return false;
    }

  return os_typed_registry_path_overlaps(path);
}

bool os_typed_namespace_vfs_conflicts(FAR const char *path)
{
  struct inode_search_s desc;
  bool conflict = false;
  int ret;

  if (path == NULL || path[0] != '/')
    {
      return true;
    }

  inode_rlock();
  SETUP_SEARCH(&desc, path, true);
  ret = inode_search(&desc);
  if (ret >= 0)
    {
      conflict = true;
    }
  else if (ret != -ENOENT)
    {
      conflict = true;
    }
  else if (desc.parent != NULL && !INODE_IS_PSEUDODIR(desc.parent))
    {
      conflict = true;
    }

  RELEASE_SEARCH(&desc);
  inode_runlock();
  return conflict;
}
