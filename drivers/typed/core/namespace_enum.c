#include "session_private.h"
#include "namespace_layout.h"
#include "publication_internal.h"
#include "../../../fs/inode/fs_typed_namespace.h"
#include "../platform/memory_internal.h"

#include <errno.h>
#include <string.h>
#include <nuttx/irq.h>
#include <nuttx/typed/namespace.h>
#include <generated/typed/product_profile.h>

static struct os_namespace_enum g_cursors[OS_CFG_CORE_NAMESPACE_CURSORS];
#define TYPED_CURSOR_ALLOC(n) ((n) == 0 ? 1 : (n))
static os_namespace_entry g_cursor_entries[OS_CFG_CORE_NAMESPACE_CURSORS]
    [TYPED_CURSOR_ALLOC(OS_CFG_CORE_ENTRIES_PER_CURSOR)];
static uint32_t g_cursor_order[OS_CFG_CORE_NAMESPACE_CURSORS]
    [TYPED_CURSOR_ALLOC(OS_CFG_CORE_ENTRIES_PER_CURSOR)];
static uint32_t g_cursor_interface_first[OS_CFG_CORE_NAMESPACE_CURSORS]
    [TYPED_CURSOR_ALLOC(OS_CFG_CORE_ENTRIES_PER_CURSOR)];
static os_device_interface_info
    g_cursor_interfaces[OS_CFG_CORE_NAMESPACE_CURSORS]
        [TYPED_CURSOR_ALLOC(OS_CFG_CORE_INTERFACES_PER_CURSOR)];

os_result os_typed_namespace_pool_placement_check(void)
{
  os_result result = os_typed_internal_range_check(g_cursors,
                                                   sizeof(g_cursors));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(g_cursor_entries,
                                          sizeof(g_cursor_entries));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(g_cursor_order,
                                          sizeof(g_cursor_order));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(g_cursor_interface_first,
                                          sizeof(g_cursor_interface_first));
  if (result.code != OS_OK)
    {
      return result;
    }

  return os_typed_internal_range_check(g_cursor_interfaces,
                                        sizeof(g_cursor_interfaces));
}

static void typed_normalize_directory(char *out, const char *input)
{
  uint32_t written = 0;
  while (*input != '\0')
    {
      if (*input != '/' || written == 0 || out[written - 1] != '/')
        {
          out[written++] = *input;
        }

      input++;
    }

  out[written] = '\0';
}

static void typed_sort_cursor(os_namespace_enum *cursor)
{
  uint32_t i;
  uint32_t j;
  uint32_t candidate;

  for (i = 0; i < cursor->count; i++)
    {
      cursor->order[i] = i;
    }

  for (i = 1; i < cursor->count; i++)
    {
      candidate = cursor->order[i];
      j = i;
      while (j > 0 && strcmp(cursor->entries[candidate].name,
                            cursor->entries[cursor->order[j - 1]].name) < 0)
        {
          cursor->order[j] = cursor->order[j - 1];
          j--;
        }

      cursor->order[j] = candidate;
    }
}

static void typed_cursor_drop(os_namespace_enum *cursor)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  cursor->used = false;
  cursor->closed = false;
  cursor->count = 0;
  cursor->next = 0;
  cursor->last = -1;
  cursor->interface_count = 0;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
}

os_result os_namespace_open_enum(const char *directory,
                                  const os_namespace_enum_options *options,
                                  os_namespace_enum **out)
{
  os_namespace_enum *cursor = NULL;
  os_typed_publication_frame *frame;
  os_epoch epoch;
  irqstate_t flags;
  os_result result;
  uint32_t i;
  uint32_t j;
  int ret;

  if (out == NULL || options == NULL ||
      !os_typed_registry_lookup_path_valid(directory, true))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  if (options->maximum_entries == 0 ||
      options->maximum_entries > OS_CFG_CORE_ENTRIES_PER_CURSOR ||
      options->reserved != 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_NAMESPACE_CURSORS; i++)
    {
      if (!g_cursors[i].used)
        {
          cursor = &g_cursors[i];
          cursor->used = true;
          cursor->closed = false;
          cursor->count = 0;
          cursor->next = 0;
          cursor->last = -1;
          cursor->interface_count = 0;
          cursor->entries = g_cursor_entries[i];
          cursor->order = g_cursor_order[i];
          cursor->interface_first = g_cursor_interface_first[i];
          cursor->interfaces = g_cursor_interfaces[i];
          break;
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (cursor == NULL)
    {
      return os_typed_result(OS_NO_MEMORY);
    }

  typed_normalize_directory(cursor->directory, directory);
  directory = cursor->directory;
  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      typed_cursor_drop(cursor);
      return result;
    }

  epoch = os_typed_publication_epoch(frame);
  ret = os_typed_namespace_snapshot_begin(directory);
#ifndef CONFIG_DISABLE_MOUNTPOINT
  if (ret == -EXDEV)
    {
      ret = os_typed_namespace_collect_mount(
          directory, cursor->entries, options->maximum_entries,
          &cursor->count, epoch, &cursor->mount_workspace);
      if (ret < 0)
        {
          os_typed_publication_release(frame);
          typed_cursor_drop(cursor);
          return os_typed_result(ret == -ENOMEM ? OS_NO_MEMORY :
                                 OS_IO_ERROR);
        }
    }
  else
#endif
  if (ret < 0)
    {
      os_typed_publication_release(frame);
      typed_cursor_drop(cursor);
      return os_typed_result(ret == -ENOTDIR ? OS_TYPE_MISMATCH :
                             OS_NOT_FOUND);
    }
  else
    {
      ret = os_typed_namespace_collect_pseudo_locked(
          directory, cursor->entries, options->maximum_entries,
          &cursor->count, epoch);
      result = ret < 0 ? os_typed_result(ret == -ENOMEM ? OS_NO_MEMORY :
                                         OS_IO_ERROR) :
               os_typed_registry_collect_namespace_locked(
                   frame, directory, cursor->entries,
                   options->maximum_entries, &cursor->count);
      if (result.code == OS_OK)
        {
          for (i = 0; i < cursor->count; i++)
            {
              cursor->interface_first[i] = cursor->interface_count;
              if (cursor->entries[i].device_id == 0)
                {
                  continue;
                }

              if (cursor->interface_count +
                  cursor->entries[i].interface_count >
                  OS_CFG_CORE_INTERFACES_PER_CURSOR)
                {
                  result = os_typed_result(OS_NO_MEMORY);
                  break;
                }

              for (j = 0; j < cursor->entries[i].interface_count; j++)
                {
                  os_device_interface_info *info =
                      &cursor->interfaces[cursor->interface_count];
                  info->abi.abi_size = sizeof(*info);
                  info->abi.abi_major = 1;
                  info->abi.abi_minor = 0;
                  result = os_typed_registry_get_interface_epoch(
                      cursor->entries[i].device_id,
                      cursor->entries[i].generation, epoch, j, info);
                  if (result.code != OS_OK)
                    {
                      break;
                    }

                  cursor->interface_count++;
                }

              if (result.code != OS_OK)
                {
                  break;
                }
            }
        }

      os_typed_namespace_snapshot_end();
      if (result.code != OS_OK)
        {
          os_typed_publication_release(frame);
          typed_cursor_drop(cursor);
          return result;
        }
    }

  os_typed_publication_release(frame);
  typed_sort_cursor(cursor);
  *out = cursor;
  return os_typed_result(OS_OK);
}

os_result os_namespace_read_next(os_namespace_enum *cursor,
                                  os_namespace_entry *out,
                                  uint32_t *out_has_entry)
{
  if (cursor == NULL || out == NULL || out_has_entry == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  if (!cursor->used || cursor->closed)
    {
      return os_typed_result(OS_UNAVAILABLE);
    }

  if (cursor->next == cursor->count)
    {
      cursor->last = -1;
      *out_has_entry = 0;
      return os_typed_result(OS_OK);
    }

  cursor->last = cursor->order[cursor->next++];
  *out = cursor->entries[cursor->last];
  *out_has_entry = 1;
  return os_typed_result(OS_OK);
}

os_result os_namespace_enum_get_interface(os_namespace_enum *cursor,
                                           uint32_t index,
                                           os_device_interface_info *out)
{
  uint32_t entry;

  if (cursor == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  if (!cursor->used || cursor->closed)
    {
      return os_typed_result(OS_UNAVAILABLE);
    }

  if (cursor->last < 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  entry = cursor->last;
  if (index >= cursor->entries[entry].interface_count)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = cursor->interfaces[cursor->interface_first[entry] + index];
  return os_typed_result(OS_OK);
}

os_result os_namespace_close_enum(os_namespace_enum *cursor)
{
  if (cursor == NULL || !cursor->used)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  cursor->closed = true;
  return os_typed_result(OS_OK);
}

os_result os_namespace_enum_release(os_namespace_enum *cursor)
{
  if (cursor == NULL || !cursor->used)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (!cursor->closed)
    {
      return os_typed_result(OS_BUSY);
    }

  typed_cursor_drop(cursor);
  return os_typed_result(OS_OK);
}
