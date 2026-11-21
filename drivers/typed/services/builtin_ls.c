#include <nuttx/config.h>
#include <generated/typed/product_profile.h>

#if defined(CONFIG_TYPED_DRIVER_FRAMEWORK) && OS_CFG_CONSOLES_COUNT > 0
#include <stdio.h>
#include <string.h>
#include "private.h"

static os_result ls_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_CORE, 0, 0};
  return result;
}

static os_result ls_write(os_shell_invocation *invocation,
                          const char *text, uint32_t length)
{
  uint32_t written = 0;
  os_result result = os_shell_reply_write(invocation,
                                           (const uint8_t *)text,
                                           length, &written);
  if (result.code == OS_OK && written != length)
    {
      return ls_result(OS_IO_ERROR);
    }

  return result;
}

static const char *ls_kind(uint32_t kind)
{
  switch (kind)
    {
      case OS_NAMESPACE_NODE_DIRECTORY: return "Directory";
      case OS_NAMESPACE_NODE_FILE: return "File";
      case OS_NAMESPACE_NODE_TYPED_DEVICE: return "Device";
      case OS_NAMESPACE_NODE_ALIAS: return "Alias";
      default: return NULL;
    }
}

static const char *ls_state(uint16_t state)
{
  switch (state)
    {
      case OS_DEVICE_STATE_REGISTERED: return "REGISTERED";
      case OS_DEVICE_STATE_INITIALIZING: return "INITIALIZING";
      case OS_DEVICE_STATE_READY: return "READY";
      case OS_DEVICE_STATE_SUSPENDED: return "SUSPENDED";
      case OS_DEVICE_STATE_REMOVING: return "REMOVING";
      case OS_DEVICE_STATE_REMOVED: return "REMOVED";
      case OS_DEVICE_STATE_FAILED: return "FAILED";
      case OS_DEVICE_STATE_RECONFIGURING: return "RECONFIGURING";
      default: return NULL;
    }
}

static os_result ls_interface(os_shell_invocation *invocation,
                              os_namespace_enum *cursor,
                              struct os_shell_ls_scratch *scratch,
                              uint32_t index)
{
  static const char hex[] = "0123456789abcdef";
  os_device_interface_info info;
  os_result result;
  int n;
  uint32_t i;

  info.abi.abi_size = sizeof(info);
  info.abi.abi_major = 1;
  info.abi.abi_minor = 0;
  result = os_namespace_enum_get_interface(cursor, index, &info);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (index != 0)
    {
      result = ls_write(invocation, ",", 1);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  for (i = 0; i < sizeof(info.interface_id.bytes); i++)
    {
      uint8_t value = info.interface_id.bytes[i];
      scratch->segment[2 * i] = hex[value >> 4];
      scratch->segment[2 * i + 1] = hex[value & 15];
    }

  n = snprintf(scratch->segment + 32, sizeof(scratch->segment) - 32,
               "@%u.%u", info.interface_major,
               info.interface_minor);
  if (n < 0 || n >= (int)(sizeof(scratch->segment) - 32))
    {
      return ls_result(OS_IO_ERROR);
    }

  return ls_write(invocation, scratch->segment, 32 + n);
}

os_result os_shell_run_builtin_ls(os_shell_invocation *invocation,
                                  struct os_shell_ls_scratch *scratch)
{
  static const char heading[] =
      "Name\tPath\tKind\tDeviceState\tInterfaces\r\n";
  const os_shell_argument *arguments;
  os_namespace_enum_options options;
  os_namespace_enum *cursor = NULL;
  const char *kind;
  const char *state;
  os_result result;
  os_result cleanup;
  uint32_t argument_count;
  uint32_t has_entry;
  uint32_t cancelled;
  uint32_t i;

  if (invocation == NULL || scratch == NULL)
    {
      return ls_result(OS_INVALID_ARGUMENT);
    }

  if (invocation->retained_cursor != NULL)
    {
      return ls_result(OS_BUSY);
    }

  result = os_shell_invocation_get_arguments(invocation, &arguments,
                                              &argument_count);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (argument_count == 1)
    {
      memcpy(scratch->path, "/dev", 5);
    }
  else if (argument_count == 2 &&
           arguments[1].length > 0 &&
           arguments[1].length < sizeof(scratch->path) &&
           memchr(arguments[1].bytes, '\0', arguments[1].length) == NULL)
    {
      memcpy(scratch->path, arguments[1].bytes, arguments[1].length);
      scratch->path[arguments[1].length] = '\0';
    }
  else
    {
      return ls_result(OS_INVALID_ARGUMENT);
    }

  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.abi.abi_minor = 0;
  options.maximum_entries = OS_CFG_CORE_ENTRIES_PER_CURSOR;
  options.reserved = 0;
  result = os_namespace_open_enum(scratch->path, &options, &cursor);
  if (result.code != OS_OK)
    {
      return result;
    }

  invocation->retained_cursor = cursor;

  result = ls_write(invocation, heading, sizeof(heading) - 1);
  while (result.code == OS_OK)
    {
      result = os_shell_invocation_is_cancelled(invocation, &cancelled);
      if (result.code != OS_OK || cancelled)
        {
          if (result.code == OS_OK)
            {
              result = ls_result(OS_CANCELLED);
            }

          break;
        }

      scratch->entry.abi.abi_size = sizeof(scratch->entry);
      scratch->entry.abi.abi_major = 1;
      scratch->entry.abi.abi_minor = 0;
      result = os_namespace_read_next(cursor, &scratch->entry, &has_entry);
      if (result.code != OS_OK || !has_entry)
        {
          break;
        }

      kind = ls_kind(scratch->entry.node_kind);
      state = scratch->entry.device_id == 0 ? "-" :
              ls_state(scratch->entry.state);
      if (kind == NULL || state == NULL)
        {
          result = ls_result(OS_IO_ERROR);
          break;
        }

      result = ls_write(invocation, scratch->entry.name,
                        strlen(scratch->entry.name));
      if (result.code == OS_OK)
        {
          result = ls_write(invocation, "\t", 1);
        }

      if (result.code == OS_OK)
        {
          result = ls_write(invocation, scratch->entry.path,
                            strlen(scratch->entry.path));
        }

      if (result.code == OS_OK)
        {
          int n = snprintf(scratch->segment, sizeof(scratch->segment),
                           "\t%s\t%s\t", kind, state);
          result = n < 0 || n >= (int)sizeof(scratch->segment) ?
                   ls_result(OS_IO_ERROR) :
                   ls_write(invocation, scratch->segment, n);
        }

      if (result.code != OS_OK)
        {
          break;
        }

      if (scratch->entry.interface_count == 0)
        {
          result = ls_write(invocation, "-", 1);
        }
      else
        {
          for (i = 0; i < scratch->entry.interface_count; i++)
            {
              result = ls_interface(invocation, cursor, scratch, i);
              if (result.code != OS_OK)
                {
                  break;
                }
            }
        }

      if (result.code == OS_OK)
        {
          result = ls_write(invocation, "\r\n", 2);
        }
    }

  cleanup = os_namespace_close_enum(cursor);
  if (cleanup.code != OS_OK)
    {
      return cleanup;
    }

  cleanup = os_namespace_enum_release(cursor);
  if (cleanup.code == OS_OK)
    {
      invocation->retained_cursor = NULL;
    }

  return cleanup.code == OS_OK ? result : cleanup;
}
#endif
