#include "root_validators.h"

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define PLATFORM_RESULT(code) \
  ((os_result){(code), OS_DOMAIN_PLATFORM, 0, 0})

static bool option_abi(const os_abi_header *abi, uint32_t bytes,
                       size_t expected)
{
  return abi != NULL && bytes >= expected &&
         abi->abi_size == expected && abi->abi_major == 1 &&
         abi->abi_minor == 0;
}

os_result os_dma_validate_route_options(const os_dma_route_options *view,
                                         uint32_t view_bytes)
{
  const uint32_t *channels;
  uint32_t i;
  uint32_t j;
  if (view == NULL ||
      !option_abi(&view->abi, view_bytes, sizeof(*view)))
    {
      return PLATFORM_RESULT(OS_INVALID_ARGUMENT);
    }

  if (view->path_id == 0 || view->channel_group == 0 ||
      view->master_id == 0 || view->route_id == 0 ||
      view->direction_mask == 0 || (view->direction_mask & ~3u) != 0 ||
      view->width_mask == 0 || (view->width_mask & ~15u) != 0 ||
      view->burst_bytes == 0 || view->channel_ids_count == 0 ||
      view->channel_ids_offset < sizeof(*view) ||
      (view->channel_ids_offset & 3u) != 0 ||
      view->channel_ids_offset > view_bytes ||
      view->channel_ids_count >
          (view_bytes - view->channel_ids_offset) / sizeof(uint32_t))
    {
      return PLATFORM_RESULT(OS_CONFIG_CONFLICT);
    }

  channels = (const uint32_t *)((const uint8_t *)view +
                                 view->channel_ids_offset);
  for (i = 0; i < view->channel_ids_count; i++)
    {
      if (channels[i] == 0)
        {
          return PLATFORM_RESULT(OS_CONFIG_CONFLICT);
        }

      for (j = 0; j < i; j++)
        {
          if (channels[j] == channels[i])
            {
              return PLATFORM_RESULT(OS_CONFIG_CONFLICT);
            }
        }
    }

  return PLATFORM_RESULT(OS_OK);
}

os_result os_memory_domain_validate_options(
    const os_memory_domain_options *view, uint32_t view_bytes)
{
  if (view == NULL ||
      !option_abi(&view->abi, view_bytes, sizeof(*view)))
    {
      return PLATFORM_RESULT(OS_INVALID_ARGUMENT);
    }

  if (view->backing_id == 0 || view->require_ready > 1 ||
      view->retention_required > 1 ||
      (view->runtime_change_mask & ~7u) != 0)
    {
      return PLATFORM_RESULT(OS_CONFIG_CONFLICT);
    }

  return PLATFORM_RESULT(OS_OK);
}

os_result os_typed_transport_validate_policy(
    const os_transport_policy_options *view, uint32_t view_bytes)
{
  const os_transport_policy_entry *entries;
  uint32_t i;
  uint32_t j;
  if (view == NULL ||
      !option_abi(&view->abi, view_bytes, sizeof(*view)))
    {
      return PLATFORM_RESULT(OS_INVALID_ARGUMENT);
    }

  if (view->entries_count == 0 ||
      view->entries_offset != sizeof(*view) ||
      view->entries_count >
          (view_bytes - view->entries_offset) /
          sizeof(os_transport_policy_entry))
    {
      return PLATFORM_RESULT(OS_CONFIG_CONFLICT);
    }

  entries = (const os_transport_policy_entry *)
      ((const uint8_t *)view + view->entries_offset);
  for (i = 0; i < view->entries_count; i++)
    {
      const os_transport_policy_entry *entry = &entries[i];
      if (entry->direction > OS_TRANSPORT_DIRECTION_BOTH ||
          entry->mode < OS_TRANSPORT_MODE_PIO ||
          entry->mode > OS_TRANSPORT_MODE_DMA ||
          entry->reserved != 0 ||
          (entry->mode == OS_TRANSPORT_MODE_DMA &&
           (entry->path_id == 0 || entry->allow_bounce > 1)) ||
          (entry->mode != OS_TRANSPORT_MODE_DMA &&
           (entry->path_id != 0 || entry->allow_bounce != 0)))
        {
          return PLATFORM_RESULT(OS_CONFIG_CONFLICT);
        }

      for (j = 0; j < i; j++)
        {
          if (entries[j].operation_class == entry->operation_class &&
              (entries[j].direction == entry->direction ||
               (entries[j].direction != OS_TRANSPORT_DIRECTION_NONE &&
                entry->direction != OS_TRANSPORT_DIRECTION_NONE &&
                (entries[j].direction & entry->direction) != 0)))
            {
              return PLATFORM_RESULT(OS_CONFIG_CONFLICT);
            }
        }
    }

  return PLATFORM_RESULT(OS_OK);
}

os_result os_bus_validate_descriptor(
    const os_platform_bus_descriptor *view, uint32_t view_bytes)
{
  if (view == NULL ||
      !option_abi(&view->abi, view_bytes, sizeof(*view)))
    {
      return PLATFORM_RESULT(OS_INVALID_ARGUMENT);
    }

  if (view->id == 0 || view->id == view->parent_bus_id ||
      view->address_cells < 1 || view->address_cells > 2 ||
      view->size_cells < 1 || view->size_cells > 2 ||
      view->maximum_targets == 0 || view->address_length == 0 ||
      view->address_base > UINT64_MAX - view->address_length)
    {
      return PLATFORM_RESULT(OS_CONFIG_CONFLICT);
    }

  return PLATFORM_RESULT(OS_OK);
}
