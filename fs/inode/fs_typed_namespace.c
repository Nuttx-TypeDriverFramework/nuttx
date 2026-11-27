/****************************************************************************
 * fs/inode/fs_typed_namespace.c
 *
 * SPDX-License-Identifier: Apache-2.0
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdbool.h>
#include <stddef.h>

#include "inode/fs_typed_namespace.h"

bool os_typed_namespace_blocks_vfs_path(FAR const char *path)
{
  if (path == NULL)
    {
      return false;
    }

  while (*path == '/')
    {
      path++;
    }

  if (path[0] != 'd' || path[1] != 'e' || path[2] != 'v' || path[3] != '/')
    {
      return false;
    }

  path += 4;
  while (*path == '/')
    {
      path++;
    }

  if (path[0] != 't' || path[1] != 'y' || path[2] != 'p' ||
      path[3] != 'e' || path[4] != 'd')
    {
      return false;
    }

  return path[5] == '\0' || path[5] == '/';
}
