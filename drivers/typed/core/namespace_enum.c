#include "drivers/typed/core/internal.h"

#include <string.h>

struct os_namespace_enum
{
  char dir[OS_DEVICE_PATH_MAX];
  uint16_t dir_len;
  uint16_t next_index;
  bool in_use;
};

/* Static streaming cursor pool: 2 * 70 bytes = 140 bytes (< 256B BSS!) */

static spinlock_t g_ns_lock = SP_UNLOCKED;
static struct os_namespace_enum g_cursors[OS_CFG_NAMESPACE_CURSORS];

void os_typed_namespace_reset(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_ns_lock);
  memset(g_cursors, 0, sizeof(g_cursors));
  spin_unlock_irqrestore(&g_ns_lock, flags);
}

static bool extract_child_segment(const char *dir, size_t dir_len,
                                  const char *path, char *out_seg,
                                  bool *out_is_dir)
{
  const char *rest;
  const char *slash;
  size_t seg_len;

  if (path == NULL)
    {
      return false;
    }

  if (dir_len == 1u && dir[0] == '/')
    {
      if (path[0] != '/' || path[1] == '\0')
        {
          return false;
        }

      rest = path + 1u;
    }
  else
    {
      if (strncmp(path, dir, dir_len) != 0 || path[dir_len] != '/')
        {
          return false;
        }

      rest = path + dir_len + 1u;
    }

  if (rest[0] == '\0')
    {
      return false;
    }

  slash = strchr(rest, '/');
  seg_len = slash != NULL ? (size_t)(slash - rest) : strlen(rest);
  if (seg_len == 0u || seg_len >= OS_DEVICE_PATH_MAX)
    {
      return false;
    }

  memcpy(out_seg, rest, seg_len);
  out_seg[seg_len] = '\0';
  *out_is_dir = slash != NULL;
  return true;
}

os_result os_namespace_open_enum(const char *directory,
                                 os_namespace_enum **out)
{
  irqstate_t flags;
  size_t dir_len;
  uint32_t count;
  uint32_t i;
  char seg[OS_DEVICE_PATH_MAX];
  bool is_dir = false;
  bool exists = false;

  if (directory == NULL || out == NULL ||
      !os_typed_registry_path_valid(directory, true))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  dir_len = strlen(directory);
  if (dir_len == 1u && directory[0] == '/')
    {
      exists = true;
    }
  else
    {
      count = os_typed_registry_count();
      for (i = 0u; i < count; i++)
        {
          const os_device_boot_desc *d = os_typed_registry_at(i, NULL);
          if (d != NULL && d->path != NULL)
            {
              if (strcmp(d->path, directory) == 0)
                {
                  /* Leaf typed device is not a directory */
                  return os_core_res(OS_TYPE_MISMATCH);
                }

              if (extract_child_segment(directory, dir_len, d->path, seg,
                                        &is_dir))
                {
                  exists = true;
                  break;
                }
            }
        }
    }

  if (!exists)
    {
      return os_core_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&g_ns_lock);
  for (i = 0u; i < OS_CFG_NAMESPACE_CURSORS; i++)
    {
      if (!g_cursors[i].in_use)
        {
          memset(&g_cursors[i], 0, sizeof(g_cursors[i]));
          memcpy(g_cursors[i].dir, directory, dir_len + 1u);
          g_cursors[i].dir_len = (uint16_t)dir_len;
          g_cursors[i].next_index = 0u;
          g_cursors[i].in_use = true;
          *out = &g_cursors[i];
          spin_unlock_irqrestore(&g_ns_lock, flags);
          return OS_RESULT_OK;
        }
    }

  spin_unlock_irqrestore(&g_ns_lock, flags);
  return os_core_res(OS_NO_MEMORY);
}

os_result os_namespace_read_next(os_namespace_enum *enumerator,
                                 os_namespace_entry *out)
{
  irqstate_t flags;
  char dir[OS_DEVICE_PATH_MAX];
  size_t dir_len;
  uint32_t idx;
  uint32_t count;

  if (enumerator == NULL || out == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_ns_lock);
  if (!enumerator->in_use)
    {
      spin_unlock_irqrestore(&g_ns_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  memcpy(dir, enumerator->dir, enumerator->dir_len + 1u);
  dir_len = enumerator->dir_len;
  idx = enumerator->next_index;
  spin_unlock_irqrestore(&g_ns_lock, flags);

  count = os_typed_registry_count();
  for (; idx < count; idx++)
    {
      uint16_t state = 0u;
      const os_device_boot_desc *d = os_typed_registry_at(idx, &state);
      char seg[OS_DEVICE_PATH_MAX];
      bool is_dir = false;
      bool dup = false;
      uint32_t prev;

      if (d == NULL || d->path == NULL ||
          !extract_child_segment(dir, dir_len, d->path, seg, &is_dir))
        {
          continue;
        }

      if (is_dir)
        {
          for (prev = 0u; prev < idx; prev++)
            {
              const os_device_boot_desc *pd = os_typed_registry_at(prev, NULL);
              char pseg[OS_DEVICE_PATH_MAX];
              bool pdir = false;
              if (pd != NULL && pd->path != NULL &&
                  extract_child_segment(dir, dir_len, pd->path, pseg, &pdir) &&
                  strcmp(seg, pseg) == 0)
                {
                  dup = true;
                  break;
                }
            }

          if (dup)
            {
              continue;
            }
        }

      flags = spin_lock_irqsave(&g_ns_lock);
      if (!enumerator->in_use)
        {
          spin_unlock_irqrestore(&g_ns_lock, flags);
          return os_core_res(OS_INVALID_ARGUMENT);
        }

      enumerator->next_index = (uint16_t)(idx + 1u);
      spin_unlock_irqrestore(&g_ns_lock, flags);

      memset(out, 0, sizeof(*out));
      memcpy(out->name, seg, strlen(seg) + 1u);
      if (is_dir)
        {
          out->entry_kind = OS_NAMESPACE_ENTRY_DIRECTORY;
        }
      else
        {
          out->entry_kind = OS_NAMESPACE_ENTRY_TYPED_DEVICE;
          out->state = state;
          out->family_id = d->family_id;
          out->device_id = d->device_id;
        }

      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&g_ns_lock);
  if (enumerator->in_use)
    {
      enumerator->next_index = (uint16_t)count;
    }

  spin_unlock_irqrestore(&g_ns_lock, flags);
  return os_core_res(OS_NOT_FOUND);
}

os_result os_namespace_close_enum(os_namespace_enum *enumerator)
{
  irqstate_t flags;

  if (enumerator == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_ns_lock);
  if (!enumerator->in_use)
    {
      spin_unlock_irqrestore(&g_ns_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  memset(enumerator, 0, sizeof(*enumerator));
  spin_unlock_irqrestore(&g_ns_lock, flags);
  return OS_RESULT_OK;
}
