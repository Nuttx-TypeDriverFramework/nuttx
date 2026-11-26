#include "tests/typed/core_uart/host_compat.h"

#include <stdbool.h>
#include <string.h>

#include "fs/inode/fs_typed_namespace.h"
#include "drivers/typed/core/internal.h"

static const char *g_conflict_path;

void n1_host_set_vfs_conflict(const char *path)
{
  g_conflict_path = path;
}

bool os_typed_namespace_blocks_vfs_path(const char *path)
{
  if (path == NULL || path[0] == '\0')
    {
      return false;
    }

  return os_typed_registry_path_overlaps(path);
}

bool os_typed_namespace_vfs_conflicts(const char *path)
{
  if (path == NULL || path[0] != '/')
    {
      return true;
    }

  if (strcmp(path, "/") == 0 || strcmp(path, "/dev") == 0)
    {
      return true;
    }

  if (g_conflict_path != NULL && strcmp(path, g_conflict_path) == 0)
    {
      return true;
    }

  return false;
}
