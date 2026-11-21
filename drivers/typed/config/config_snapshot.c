/* Snapshot ownership is independent of the caller's source buffer. */
#include <nuttx/kmalloc.h>
#include <nuttx/mutex.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/adc.h>
#include <nuttx/typed/platform_provider.h>
#include <nuttx/typed/resource.h>
#include <nuttx/typed/memory.h>
#include <nuttx/typed/backend/soc_clock_binding.h>
#include <nuttx/irq.h>
#include <generated/typed/product_profile.h>
#include <generated/typed/product_source_extension.h>

#include <stddef.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "internal.h"
#include "snapshot_layout.h"
#include "../core/publication_internal.h"
#include "../platform/memory_internal.h"

static mutex_t g_snapshot_lock = NXMUTEX_INITIALIZER;
static struct os_platform_snapshot *g_snapshots;
static uint32_t g_snapshot_count;

static os_result free_snapshot_storage(os_platform_snapshot *snapshot)
{
  uint32_t i;
  os_result cleanup = { OS_OK, OS_DOMAIN_PLATFORM, 0, 0 };
  for (i = 0; i < snapshot->clock_attachment_count; i++)
    {
      if (snapshot->clock_attachments[i].config != NULL)
        {
          os_result released = os_clock_private_config_release(
              snapshot->clock_attachments[i].config);
          if (cleanup.code == OS_OK && released.code != OS_OK)
            {
              cleanup = released;
            }
        }
    }
  kmm_free(snapshot->bytes);
  kmm_free(snapshot);
  return cleanup;
}

static bool carve_snapshot(size_t *cursor, size_t alignment, size_t bytes,
                           size_t limit, size_t *at)
{
  size_t aligned;
  if (alignment == 0 || (alignment & (alignment - 1)) != 0 ||
      *cursor > SIZE_MAX - (alignment - 1))
    {
      return false;
    }
  aligned = (*cursor + alignment - 1) & ~(alignment - 1);
  if (aligned > limit || bytes > limit - aligned)
    {
      return false;
    }
  *at = aligned;
  *cursor = aligned + bytes;
  return true;
}

static const os_platform_device *find_device(
    const os_platform_snapshot *snapshot, os_device_id device_id);

static bool typed_view_inside(const os_platform_snapshot *snapshot,
    const void *view, uint32_t view_bytes)
{
  uintptr_t start = (uintptr_t)view;
  uintptr_t arena = (uintptr_t)snapshot->arena;
  return snapshot->arena != NULL && start >= arena &&
      start - arena <= snapshot->arena_used &&
      view_bytes <= snapshot->arena_used - (start - arena);
}

static os_result config_result(uint32_t code, uint32_t detail)
{
  os_result result = { code, OS_DOMAIN_PLATFORM, 0, detail };
  return result;
}

static int template_key_compare(
    const struct os_compiled_interface_template_index *left,
    const struct os_compiled_interface_template_index *right)
{
  if (left->module_id != right->module_id)
    {
      return left->module_id < right->module_id ? -1 : 1;
    }
  if (left->primary_binding_id != right->primary_binding_id)
    {
      return left->primary_binding_id < right->primary_binding_id ? -1 : 1;
    }
  if (left->primary_family_id != right->primary_family_id)
    {
      return left->primary_family_id < right->primary_family_id ? -1 : 1;
    }
  if (left->primary_role != right->primary_role)
    {
      return left->primary_role < right->primary_role ? -1 : 1;
    }
  return 0;
}

static os_result selected_interface_rom(
    const struct os_compiled_interface_entry **rows,
    uint32_t *row_count,
    const struct os_compiled_interface_template_index **indices,
    uint32_t *index_count)
{
  uint32_t i;
  uint32_t next_first = 0;
  *rows = os_typed_product_interface_entries(row_count);
  *indices = os_typed_product_interface_template_indices(index_count);
  if (*rows == NULL || *indices == NULL || *row_count == UINT32_MAX ||
      *index_count == 0 || *index_count == UINT32_MAX)
    {
      return config_result(OS_CONFIG_CONFLICT, 4);
    }
  for (i = 0; i < *index_count; i++)
    {
      const struct os_compiled_interface_template_index *index = &(*indices)[i];
      uint32_t j;
      bool has_primary = false;
      if (index->module_id == 0 || index->primary_binding_id == 0 ||
          index->primary_family_id == 0 || index->primary_role == 0 ||
          index->first != next_first || index->first > *row_count ||
          index->count > *row_count - index->first ||
          (i != 0 && template_key_compare(&(*indices)[i - 1], index) >= 0))
        {
          return config_result(OS_CONFIG_CONFLICT, 4);
        }
      for (j = 0; j < i; j++)
        {
          if ((*indices)[j].primary_binding_id ==
                  index->primary_binding_id &&
              (*indices)[j].primary_family_id ==
                  index->primary_family_id)
            {
              return config_result(OS_CONFIG_CONFLICT, 4);
            }
        }
      for (j = 0; j < index->count; j++)
        {
          const struct os_compiled_interface_entry *row =
              &(*rows)[index->first + j];
          if (row->interface_major == 0 || row->family_id == 0 ||
              row->binding_id == 0 || row->binding_role == 0 ||
              row->adapter_module_id != index->module_id ||
              row->adapter_binding_id != index->primary_binding_id ||
              ((row->profile_binding_id == 0) !=
               (row->profile_role == 0 &&
                row->profile_namespace_binding_id == 0 &&
                row->profile_record_id == 0)) ||
              (row->profile_binding_id != 0 &&
               (row->profile_role == 0 || row->profile_record_id == 0)) ||
              (j != 0 && memcmp(&(*rows)[index->first + j - 1].interface_id,
                  &row->interface_id, sizeof(row->interface_id)) >= 0))
            {
              return config_result(OS_CONFIG_CONFLICT, 4);
            }
          if (row->family_id == index->primary_family_id &&
              row->binding_id == index->primary_binding_id &&
              row->binding_role == index->primary_role)
            {
              has_primary = true;
            }
        }
      if (index->count != 0 && !has_primary)
        {
          return config_result(OS_CONFIG_CONFLICT, 4);
        }
      next_first += index->count;
    }
  if (next_first != *row_count)
    {
      return config_result(OS_CONFIG_CONFLICT, 4);
    }
  return config_result(OS_OK, 0);
}

static const struct os_compiled_interface_template_index *
template_for_device(const os_platform_device *device,
    const struct os_compiled_interface_template_index *indices,
    uint32_t count)
{
  const struct os_compiled_interface_template_index *matched = NULL;
  uint32_t i;
  for (i = 0; i < count; i++)
    {
      if (indices[i].primary_binding_id == device->binding_id &&
          indices[i].primary_family_id == device->family_id)
        {
          if (matched != NULL)
            {
              return NULL;
            }
          matched = &indices[i];
        }
    }
  return matched;
}

static bool known_locked(const os_platform_snapshot *candidate)
{
  const os_platform_snapshot *item;
  for (item = g_snapshots; item != NULL; item = item->next)
    {
      if (item == candidate)
        {
          return true;
        }
    }

  return false;
}

static bool known_binding_handle_locked(
    const os_platform_binding_options *candidate)
{
  const os_platform_snapshot *snapshot;
  uint32_t i;
  for (snapshot = g_snapshots; snapshot != NULL; snapshot = snapshot->next)
    {
      for (i = 0; i < snapshot->binding_handle_count; i++)
        {
          if (&snapshot->binding_handles[i] == candidate)
            {
              return candidate->used && candidate->snapshot == snapshot;
            }
        }
    }
  return false;
}

os_result os_platform_snapshot_get_binding_options(
    const os_platform_snapshot *snapshot, uint32_t default_index,
    os_platform_binding_options **out)
{
  const os_platform_description *root;
  const os_platform_default *defaults;
  const os_platform_resource_ref *resource_refs;
  const os_platform_default *entry;
  os_platform_binding_entry binding;
  os_platform_binding_options *handle = NULL;
  uint32_t i;
  os_result result;
  if (out == NULL || snapshot == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  *out = NULL;
  if (nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_BUSY, 7);
    }
  if (!known_locked(snapshot) || default_index >= snapshot->default_slot_count)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  root = (const os_platform_description *)snapshot->bytes;
  defaults = (const os_platform_default *)(snapshot->bytes +
                                             root->defaults.offset);
  entry = &defaults[default_index];
  if ((entry->option_binding_id & UINT32_C(0x80000000)) == 0)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_TYPE_MISMATCH, 4);
    }
  for (i = 0; i < snapshot->binding_handle_count; i++)
    {
      if (snapshot->binding_handles[i].default_index == default_index)
        {
          handle = &snapshot->binding_handles[i];
          break;
        }
    }
  if (handle == NULL || handle->used || snapshot->refs == UINT32_MAX)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NO_MEMORY, 7);
    }
  memset(&binding, 0, sizeof(binding));
  binding.abi.abi_size = sizeof(binding);
  binding.abi.abi_major = 1;
  nxmutex_unlock(&g_snapshot_lock);
  result = os_platform_binding_get(entry->option_binding_id, &binding);
  if (result.code != OS_OK)
    {
      return result;
    }
  if (binding.binding_id != entry->option_binding_id ||
      binding.option_kind != OS_OPTION_KIND_PORT_PRIVATE ||
      entry->option_major != binding.binding_major ||
      entry->option_minor > binding.binding_minor)
    {
      return config_result(OS_VERSION_MISMATCH, 4);
    }
  if (nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_BUSY, 7);
    }
  if (!known_locked(snapshot) || handle->used ||
      snapshot->refs == UINT32_MAX)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NO_MEMORY, 7);
    }
  handle->snapshot = snapshot;
  handle->bytes = snapshot->bytes + entry->option_offset;
  handle->byte_length = entry->option_size;
  handle->binding_id = entry->option_binding_id;
  handle->major = entry->option_major;
  handle->minor = entry->option_minor;
  handle->used = true;
  ((os_platform_snapshot *)snapshot)->refs++;
  *out = handle;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_platform_binding_options_get_identity(
    const os_platform_binding_options *options,
    os_platform_binding_identity *out)
{
  os_platform_binding_identity identity;
  if (options == NULL || out == NULL ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_binding_handle_locked(options))
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  memset(&identity, 0, sizeof(identity));
  identity.abi.abi_size = sizeof(identity);
  identity.abi.abi_major = 1;
  identity.binding_id = options->binding_id;
  identity.schema_major = options->major;
  identity.schema_minor = options->minor;
  identity.byte_length = options->byte_length;
  identity.source_default_index = options->default_index;
  *out = identity;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_platform_binding_options_get_bytes(
    const os_platform_binding_options *options,
    const uint8_t **out, uint32_t *out_length)
{
  if (options == NULL || out == NULL || out_length == NULL ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_binding_handle_locked(options))
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  *out = options->bytes;
  *out_length = options->byte_length;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_platform_binding_options_release(os_platform_binding_options *options)
{
  os_platform_snapshot *snapshot;
  int locked;
  if (options == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  do
    {
      locked = nxmutex_lock(&g_snapshot_lock);
    }
  while (locked == -EINTR);
  if (locked < 0)
    {
      return config_result(OS_BUSY, 7);
    }
  if (!known_binding_handle_locked(options))
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  snapshot = (os_platform_snapshot *)options->snapshot;
  options->used = false;
  options->snapshot = NULL;
  options->bytes = NULL;
  nxmutex_unlock(&g_snapshot_lock);
  return os_platform_snapshot_release(snapshot);
}

os_result os_typed_config_snapshot_clock_attach(
    os_platform_snapshot *snapshot, uint32_t default_index,
    os_clock_private_config *config)
{
  const os_platform_description *root;
  const os_platform_default *defaults;
  const os_platform_resource_ref *refs;
  uint32_t original_count;
  uint32_t matches = 0;
  uint32_t i;
  uint32_t j;
  os_result result;
  if (snapshot == NULL || config == NULL ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(snapshot) || snapshot->sealed ||
      default_index >= snapshot->default_slot_count)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  root = (const os_platform_description *)snapshot->bytes;
  defaults = (const os_platform_default *)(snapshot->bytes +
                                             root->defaults.offset);
  refs = (const os_platform_resource_ref *)(snapshot->bytes +
                                             root->resource_refs.offset);
  if ((defaults[default_index].option_binding_id &
       UINT32_C(0x80000000)) == 0)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_TYPE_MISMATCH, 4);
    }
  for (i = 0; i < root->resource_refs.count; i++)
    {
      if (refs[i].device_id != defaults[default_index].device_id ||
          refs[i].kind != OS_RESOURCE_CLOCK)
        {
          continue;
        }
      if (refs[i].resource_id == 0)
        {
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_CONFIG_CONFLICT, 2);
        }
      for (j = 0; j < snapshot->clock_attachment_count; j++)
        {
          if (snapshot->clock_attachments[j].clock_node_id ==
              refs[i].resource_id ||
              snapshot->clock_attachments[j].default_index == default_index)
            {
              nxmutex_unlock(&g_snapshot_lock);
              return config_result(OS_CONFIG_CONFLICT, 2);
            }
        }
      for (j = 0; j < i; j++)
        {
          if (refs[j].device_id == refs[i].device_id &&
              refs[j].kind == OS_RESOURCE_CLOCK &&
              refs[j].resource_id == refs[i].resource_id)
            {
              nxmutex_unlock(&g_snapshot_lock);
              return config_result(OS_CONFIG_CONFLICT, 2);
            }
        }
      matches++;
    }
  if (matches == 0 || matches > snapshot->clock_attachment_capacity -
      snapshot->clock_attachment_count)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(matches == 0 ? OS_CONFIG_CONFLICT : OS_NO_MEMORY,
                           7);
    }
  original_count = snapshot->clock_attachment_count;
  for (i = 0; i < root->resource_refs.count; i++)
    {
      os_platform_clock_attachment *entry;
      os_clock_private_config *owned = config;
      if (refs[i].device_id != defaults[default_index].device_id ||
          refs[i].kind != OS_RESOURCE_CLOCK)
        {
          continue;
        }
      if (snapshot->clock_attachment_count != original_count)
        {
          result = os_clock_private_config_acquire(config, &owned);
          if (result.code != OS_OK)
            {
              while (snapshot->clock_attachment_count > original_count + 1)
                {
                  entry = &snapshot->clock_attachments[
                      --snapshot->clock_attachment_count];
                  os_clock_private_config_release(entry->config);
                  memset(entry, 0, sizeof(*entry));
                }
              memset(&snapshot->clock_attachments[original_count], 0,
                     sizeof(os_platform_clock_attachment));
              snapshot->clock_attachment_count = original_count;
              nxmutex_unlock(&g_snapshot_lock);
              return result;
            }
        }
      entry = &snapshot->clock_attachments[snapshot->clock_attachment_count++];
      entry->clock_node_id = refs[i].resource_id;
      entry->default_index = default_index;
      entry->config = owned;
    }
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_clock_attachment_get(
    const os_platform_snapshot *snapshot, os_resource_id clock_node_id,
    uint32_t *default_index, const os_clock_private_config **config)
{
  uint32_t i;
  if (snapshot == NULL || clock_node_id == 0 || default_index == NULL ||
      config == NULL || nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  for (i = 0; i < snapshot->clock_attachment_count; i++)
    {
      if (snapshot->clock_attachments[i].clock_node_id == clock_node_id)
        {
          *default_index = snapshot->clock_attachments[i].default_index;
          *config = snapshot->clock_attachments[i].config;
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_OK, 0);
        }
    }
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_NOT_FOUND, 2);
}

os_result os_platform_snapshot_get_clock_private_config(
    const os_platform_snapshot *snapshot, uint32_t default_index,
    const os_clock_private_config **out)
{
  uint32_t i;
  if (snapshot == NULL || out == NULL || nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(snapshot) || !snapshot->sealed ||
      default_index >= snapshot->default_slot_count)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  for (i = 0; i < snapshot->clock_attachment_count; i++)
    {
      if (snapshot->clock_attachments[i].default_index == default_index)
        {
          *out = snapshot->clock_attachments[i].config;
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_OK, 0);
        }
    }
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_NOT_FOUND, 2);
}

os_result os_typed_config_snapshot_create(
    struct os_typed_config_image *image, os_platform_snapshot **out)
{
  os_platform_snapshot *snapshot;
  const os_platform_description *root;
  const os_platform_device *devices;
  const os_platform_default *defaults;
  const os_platform_alias *aliases;
  const os_platform_resource_ref *resource_refs;
  const struct os_compiled_interface_entry *rom_rows;
  const struct os_compiled_interface_template_index *rom_indices;
  size_t slab_bytes;
  size_t alias_bytes;
  size_t index_bytes;
  size_t slot_bytes;
  size_t handle_bytes;
  size_t attachment_bytes;
  size_t interface_index_bytes;
  size_t interface_entry_bytes;
  size_t arena_bytes;
  size_t cursor;
  size_t alias_at;
  size_t index_at;
  size_t slot_at;
  size_t handle_at;
  size_t attachment_at;
  size_t interface_index_at;
  size_t interface_entry_at;
  size_t arena_at;
  uint32_t i;
  uint32_t j;
  uint32_t placed = 0;
  uint32_t private_count = 0;
  uint32_t attachment_capacity = 0;
  uint32_t rom_row_count;
  uint32_t rom_index_count;
  uint32_t interface_index_count = 0;
  uint32_t interface_entry_count = 0;
  os_result result;

  if (out == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  *out = NULL;
  if (image == NULL || !image->bounded || image->bytes == NULL ||
      image->length < sizeof(os_platform_description) ||
      image->length > OS_CFG_PLATFORM_SNAPSHOT_BYTES)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  {
    os_result checked = os_typed_config_validate_image(image);
    if (checked.code != OS_OK)
      {
        return checked;
      }
  }

  root = (const os_platform_description *)image->bytes;
  devices = (const os_platform_device *)(image->bytes + root->devices.offset);
  result = selected_interface_rom(&rom_rows, &rom_row_count,
                                   &rom_indices, &rom_index_count);
  if (result.code != OS_OK)
    {
      return result;
    }
  for (i = 0; i < root->devices.count; i++)
    {
      const struct os_compiled_interface_template_index *matched;
      if (devices[i].enabled == 0)
        {
          continue;
        }
      if (interface_index_count == UINT32_MAX)
        {
          return config_result(OS_CONFIG_CONFLICT, 7);
        }
      interface_index_count++;
      if (devices[i].family_id == 0)
        {
          continue;
        }
      matched = template_for_device(&devices[i], rom_indices,
                                     rom_index_count);
      if (matched == NULL ||
          interface_entry_count > UINT32_MAX - matched->count)
        {
          return config_result(OS_CONFIG_CONFLICT, 4);
        }
      interface_entry_count += matched->count;
    }
  if (interface_index_count > OS_CFG_CORE_STATIC_DEVICES ||
      interface_index_count > SIZE_MAX /
          sizeof(struct os_epoch_descriptor_interfaces) ||
      interface_entry_count > SIZE_MAX /
          sizeof(struct os_epoch_interface_entry))
    {
      return config_result(OS_CONFIG_CONFLICT, 7);
    }
  defaults = (const os_platform_default *)(image->bytes + root->defaults.offset);
  resource_refs = (const os_platform_resource_ref *)(image->bytes +
                                                       root->resource_refs.offset);
  for (i = 0; i < root->defaults.count; i++)
    {
      if ((defaults[i].option_binding_id & UINT32_C(0x80000000)) != 0)
        {
          private_count++;
          for (j = 0; j < root->resource_refs.count; j++)
            {
              if (resource_refs[j].device_id == defaults[i].device_id &&
                  resource_refs[j].kind == OS_RESOURCE_CLOCK)
                {
                  if (attachment_capacity == UINT32_MAX)
                    {
                      return config_result(OS_CONFIG_CONFLICT, 7);
                    }
                  attachment_capacity++;
                }
            }
        }
    }
  if ((uint64_t)root->defaults.count + root->resources.count >
      SIZE_MAX / sizeof(struct typed_slot))
    {
      return config_result(OS_CONFIG_CONFLICT, 7);
    }
  alias_bytes = (size_t)root->aliases.count * sizeof(char *);
  index_bytes = (size_t)root->devices.count * sizeof(struct alias_owner_index);
  slot_bytes = ((size_t)root->defaults.count + root->resources.count) *
      sizeof(struct typed_slot);
  handle_bytes = (size_t)private_count *
      sizeof(struct os_platform_binding_options);
  attachment_bytes = (size_t)attachment_capacity *
      sizeof(os_platform_clock_attachment);
  interface_index_bytes = (size_t)interface_index_count *
      sizeof(struct os_epoch_descriptor_interfaces);
  interface_entry_bytes = (size_t)interface_entry_count *
      sizeof(struct os_epoch_interface_entry);
  if ((root->aliases.count != 0 && alias_bytes / sizeof(char *) != root->aliases.count) ||
      root->devices.count != 0 && index_bytes / sizeof(struct alias_owner_index) != root->devices.count ||
      slot_bytes / sizeof(struct typed_slot) !=
          (size_t)root->defaults.count + root->resources.count ||
      (private_count != 0 && handle_bytes /
          sizeof(struct os_platform_binding_options) != private_count) ||
      (attachment_capacity != 0 && attachment_bytes /
          sizeof(os_platform_clock_attachment) != attachment_capacity) ||
      (interface_index_count != 0 && interface_index_bytes /
          sizeof(struct os_epoch_descriptor_interfaces) !=
          interface_index_count) ||
      (interface_entry_count != 0 && interface_entry_bytes /
          sizeof(struct os_epoch_interface_entry) !=
          interface_entry_count) ||
      private_count > OS_CFG_PLATFORM_PRIVATE_CLOCK_DEFAULTS ||
      attachment_capacity > OS_CFG_RESOURCES_NODES)
    {
      return config_result(OS_CONFIG_CONFLICT, 7);
    }
  slab_bytes = OS_CFG_PLATFORM_SNAPSHOT_BYTES - image->length;
  cursor = sizeof(*snapshot);
  if (!carve_snapshot(&cursor, _Alignof(char *), alias_bytes,
                      slab_bytes, &alias_at) ||
      !carve_snapshot(&cursor, _Alignof(struct alias_owner_index),
                      index_bytes, slab_bytes, &index_at) ||
      !carve_snapshot(&cursor, _Alignof(struct typed_slot), slot_bytes,
                      slab_bytes, &slot_at) ||
      !carve_snapshot(&cursor, _Alignof(struct os_platform_binding_options),
                      handle_bytes, slab_bytes, &handle_at) ||
      !carve_snapshot(&cursor, _Alignof(os_platform_clock_attachment),
                      attachment_bytes, slab_bytes, &attachment_at) ||
      !carve_snapshot(&cursor,
                      _Alignof(struct os_epoch_descriptor_interfaces),
                      interface_index_bytes, slab_bytes, &interface_index_at) ||
      !carve_snapshot(&cursor, _Alignof(struct os_epoch_interface_entry),
                      interface_entry_bytes, slab_bytes, &interface_entry_at) ||
      !carve_snapshot(&cursor, _Alignof(max_align_t), 0,
                      slab_bytes, &arena_at))
    {
      return config_result(OS_CONFIG_CONFLICT, 7);
    }
  arena_bytes = slab_bytes - arena_at;

  snapshot = kmm_malloc(slab_bytes);
  if (snapshot == NULL)
    {
      return config_result(OS_NO_MEMORY, 7);
    }

  memset(snapshot, 0, sizeof(*snapshot));
  snapshot->length = image->length;
  snapshot->refs = 1;
  snapshot->alias_count = root->aliases.count;
  snapshot->device_count = root->devices.count;
  snapshot->default_slot_count = root->defaults.count;
  snapshot->resource_slot_count = root->resources.count;
  snapshot->binding_handle_count = private_count;
  snapshot->clock_attachment_capacity = attachment_capacity;
  snapshot->interface_index_count = interface_index_count;
  snapshot->interface_entry_count = interface_entry_count;
  snapshot->arena_bytes = (uint32_t)arena_bytes;
  snapshot->alias_paths = alias_bytes == 0 ? NULL :
      (const char **)((uint8_t *)snapshot + alias_at);
  snapshot->alias_index = index_bytes == 0 ? NULL :
      (struct alias_owner_index *)((uint8_t *)snapshot + index_at);
  snapshot->typed_slots = slot_bytes == 0 ? NULL :
      (struct typed_slot *)((uint8_t *)snapshot + slot_at);
  snapshot->binding_handles = handle_bytes == 0 ? NULL :
      (struct os_platform_binding_options *)((uint8_t *)snapshot +
                                             handle_at);
  snapshot->clock_attachments = attachment_bytes == 0 ? NULL :
      (os_platform_clock_attachment *)((uint8_t *)snapshot + attachment_at);
  snapshot->interface_index = interface_index_bytes == 0 ? NULL :
      (struct os_epoch_descriptor_interfaces *)((uint8_t *)snapshot +
                                                interface_index_at);
  snapshot->interface_entries = interface_entry_bytes == 0 ? NULL :
      (struct os_epoch_interface_entry *)((uint8_t *)snapshot +
                                         interface_entry_at);
  snapshot->arena = arena_bytes == 0 ? NULL :
      (uint8_t *)snapshot + arena_at;
  if (slot_bytes != 0)
    {
      memset(snapshot->typed_slots, 0, slot_bytes);
    }
  if (handle_bytes != 0)
    {
      uint32_t handle_index = 0;
      memset(snapshot->binding_handles, 0, handle_bytes);
      for (i = 0; i < root->defaults.count; i++)
        {
          if ((defaults[i].option_binding_id & UINT32_C(0x80000000)) != 0)
            {
              snapshot->binding_handles[handle_index++].default_index = i;
            }
        }
    }
  if (attachment_bytes != 0)
    {
      memset(snapshot->clock_attachments, 0, attachment_bytes);
    }
#if OS_CFG_CONSOLES_COUNT > 0
  snapshot->console_rows = os_cfg_console_capacities;
  snapshot->console_count = OS_CFG_CONSOLES_COUNT;
#endif
#if OS_CFG_DEVICES_COUNT > 0
  snapshot->device_capacity_rows = os_cfg_device_capacities;
  snapshot->device_capacity_count = OS_CFG_DEVICES_COUNT;
#endif
#if OS_CFG_UARTS_COUNT > 0
  snapshot->uart_rows = os_cfg_uart_capacities;
  snapshot->uart_count = OS_CFG_UARTS_COUNT;
#endif
  devices = (const os_platform_device *)(image->bytes + root->devices.offset);
  aliases = (const os_platform_alias *)(image->bytes + root->aliases.offset);
  for (i = 0; i < root->devices.count; i++)
    {
      snapshot->alias_index[i].device_id = devices[i].device_id;
      snapshot->alias_index[i].first = placed;
      for (j = 0; j < root->aliases.count; j++)
        {
          if (aliases[j].device_id == devices[i].device_id)
            {
              snapshot->alias_paths[placed++] =
                  (const char *)(image->bytes + aliases[j].path.offset);
            }
        }
      snapshot->alias_index[i].count = placed -
                                       snapshot->alias_index[i].first;
    }

  if (placed != root->aliases.count)
    {
      free_snapshot_storage(snapshot);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  if (nxmutex_lock(&g_snapshot_lock) < 0)
    {
      free_snapshot_storage(snapshot);
      return config_result(OS_BUSY, 7);
    }

  if (g_snapshot_count >= OS_CFG_PLATFORM_SNAPSHOT_COUNT)
    {
      nxmutex_unlock(&g_snapshot_lock);
      free_snapshot_storage(snapshot);
      return config_result(OS_NO_MEMORY, 7);
    }

  snapshot->next = g_snapshots;
  snapshot->bytes = image->bytes;
  image->bytes = NULL;
  image->length = 0;
  image->bounded = false;
  g_snapshots = snapshot;
  g_snapshot_count++;
  nxmutex_unlock(&g_snapshot_lock);
  *out = snapshot;
  return config_result(OS_OK, 0);
}

static os_result candidate_profile_default(
    const os_platform_snapshot *candidate,
    const os_platform_device *device,
    const struct os_compiled_interface_entry *row,
    uint32_t *out_index)
{
  const os_platform_description *root =
      (const os_platform_description *)candidate->bytes;
  const os_platform_default *defaults =
      (const os_platform_default *)(candidate->bytes + root->defaults.offset);
  const struct os_typed_source_catalog_view *catalog;
  const struct os_typed_source_root *source_root;
  const struct typed_slot *slot;
  os_typed_source_key key;
  uint32_t found = UINT32_MAX;
  uint32_t i;
  os_result result;

  if (row->profile_binding_id == 0)
    {
      *out_index = UINT32_MAX;
      return config_result(OS_OK, 0);
    }
  if (device->default_first > root->defaults.count ||
      device->default_count > root->defaults.count - device->default_first)
    {
      return config_result(OS_CONFIG_CONFLICT, 4);
    }
  for (i = 0; i < device->default_count; i++)
    {
      uint32_t index = device->default_first + i;
      const os_platform_default *item = &defaults[index];
      if (item->device_id == device->device_id &&
          item->option_binding_id == row->profile_binding_id &&
          item->role == row->profile_role)
        {
          if (found != UINT32_MAX)
            {
              return config_result(OS_CONFIG_CONFLICT, 4);
            }
          found = index;
        }
    }
  if (found == UINT32_MAX || found >= candidate->default_slot_count)
    {
      return config_result(OS_CONFIG_CONFLICT, 4);
    }
  result = os_typed_source_catalog_for_binding(row->profile_binding_id,
                                               &catalog);
  if (result.code != OS_OK)
    {
      return result;
    }
  source_root = os_typed_source_root_find_in(catalog,
      row->profile_binding_id, OS_OPTION_KIND_DEVICE_DEFAULT);
  if (source_root == NULL || catalog->validate == NULL ||
      source_root->namespace_binding_id !=
          row->profile_namespace_binding_id ||
      source_root->record_id != row->profile_record_id ||
      defaults[found].option_major != source_root->schema_major ||
      defaults[found].option_minor > source_root->schema_minor)
    {
      return config_result(OS_CONFIG_CONFLICT, 4);
    }
  slot = &candidate->typed_slots[found];
  if (!slot->filled || slot->binding_id != row->profile_binding_id ||
      slot->namespace_binding_id != row->profile_namespace_binding_id ||
      slot->record_id != row->profile_record_id ||
      slot->view_bytes < source_root->view_size ||
      (source_root->fixed_size_only != 0 &&
       slot->view_bytes != source_root->view_size) ||
      !typed_view_inside(candidate, slot->view, slot->view_bytes))
    {
      return config_result(OS_CONFIG_CONFLICT, 4);
    }
  key.namespace_binding_id = row->profile_namespace_binding_id;
  key.record_id = row->profile_record_id;
  result = catalog->validate(row->profile_binding_id, key,
                             slot->view, slot->view_bytes);
  if (result.code == OS_OK)
    {
      *out_index = found;
    }
  return result;
}

os_result os_typed_config_snapshot_interfaces_build(
    os_platform_snapshot *candidate)
{
  const os_platform_description *root;
  const os_platform_device *devices;
  const struct os_compiled_interface_entry *rows;
  const struct os_compiled_interface_template_index *indices;
  uint32_t row_count;
  uint32_t index_count;
  uint32_t next_index = 0;
  uint32_t next_entry = 0;
  uint32_t i;
  os_result result;
  if (candidate == NULL || nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(candidate) || candidate->sealed ||
      candidate->interfaces_ready)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  nxmutex_unlock(&g_snapshot_lock);

  result = selected_interface_rom(&rows, &row_count, &indices, &index_count);
  if (result.code != OS_OK)
    {
      return result;
    }
  root = (const os_platform_description *)candidate->bytes;
  devices = (const os_platform_device *)(candidate->bytes + root->devices.offset);
  for (i = 0; i < root->devices.count; i++)
    {
      const os_platform_device *device = &devices[i];
      const os_platform_device *parent = device->parent_device_id == 0 ?
          NULL : find_device(candidate, device->parent_device_id);
      const struct os_compiled_interface_template_index *matched = NULL;
      struct os_epoch_descriptor_interfaces *index;
      os_platform_binding_entry binding;
      uint32_t j;
      if (device->enabled == 0)
        {
          continue;
        }
      if (next_index >= candidate->interface_index_count ||
          device->descriptor_id == 0)
        {
          return config_result(OS_CONFIG_CONFLICT, 4);
        }
      index = &candidate->interface_index[next_index++];
      index->descriptor_id = device->descriptor_id;
      index->first = next_entry;
      index->count = 0;
      if (device->family_id == 0)
        {
          continue;
        }
      matched = template_for_device(device, indices, index_count);
      if (matched == NULL ||
          matched->count > candidate->interface_entry_count - next_entry)
        {
          return config_result(OS_CONFIG_CONFLICT, 4);
        }
      memset(&binding, 0, sizeof(binding));
      binding.abi.abi_size = sizeof(binding);
      binding.abi.abi_major = 1u;
      result = os_platform_binding_get(device->binding_id, &binding);
      if (result.code != OS_OK)
        {
          return result;
        }
      if (binding.binding_id != device->binding_id ||
          binding.family_id != device->family_id ||
          matched->primary_role == 0 ||
          (device->parent_device_id != 0 &&
           (parent == NULL || parent->enabled == 0)))
        {
          return config_result(OS_CONFIG_CONFLICT, 4);
        }
      {
        uint32_t expected_family;
        uint32_t expected_binding;
        uint32_t expected_role;
        result = os_typed_product_parent_constraint_get(device->binding_id,
            &expected_family, &expected_binding, &expected_role);
        if (result.code == OS_OK)
          {
            const struct os_compiled_interface_template_index *parent_template;
            if (parent == NULL || parent->family_id != expected_family ||
                parent->binding_id != expected_binding)
              {
                return config_result(OS_CONFIG_CONFLICT, 4);
              }
            parent_template = template_for_device(parent, indices,
                                                   index_count);
            if (parent_template == NULL ||
                parent_template->primary_role != expected_role)
              {
                return config_result(OS_CONFIG_CONFLICT, 4);
              }
          }
        else if (result.code != OS_NOT_FOUND)
          {
            return result;
          }
      }
      for (j = 0; j < matched->count; j++)
        {
          const struct os_compiled_interface_entry *row =
              &rows[matched->first + j];
          struct os_epoch_interface_entry *entry =
              &candidate->interface_entries[next_entry + j];
          result = candidate_profile_default(candidate, device, row,
                                             &entry->profile_default_index);
          if (result.code != OS_OK)
            {
              return result;
            }
          entry->template_index = matched->first + j;
        }
      index->count = matched->count;
      next_entry += matched->count;
    }
  if (next_index != candidate->interface_index_count ||
      next_entry != candidate->interface_entry_count)
    {
      return config_result(OS_CONFIG_CONFLICT, 4);
    }
  for (i = 1; i < next_index; i++)
    {
      struct os_epoch_descriptor_interfaces row =
          candidate->interface_index[i];
      uint32_t position = i;
      while (position != 0 &&
             candidate->interface_index[position - 1].descriptor_id >
                 row.descriptor_id)
        {
          candidate->interface_index[position] =
              candidate->interface_index[position - 1];
          position--;
        }
      candidate->interface_index[position] = row;
      if (position != 0 &&
          candidate->interface_index[position - 1].descriptor_id ==
              row.descriptor_id)
        {
          return config_result(OS_CONFIG_CONFLICT, 4);
        }
    }
  candidate->interfaces_ready = true;
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_interfaces_get(
    const os_platform_snapshot *snapshot, os_descriptor_id descriptor,
    const struct os_epoch_interface_entry **out_entries,
    uint32_t *out_count,
    const struct os_compiled_interface_entry **out_rom_rows,
    uint32_t *out_rom_count)
{
  const struct os_compiled_interface_entry *rows;
  const struct os_compiled_interface_template_index *indices;
  uint32_t row_count;
  uint32_t index_count;
  uint32_t low;
  uint32_t high;
  os_result result;
  if (snapshot == NULL || descriptor == 0 || out_entries == NULL ||
      out_count == NULL || out_rom_rows == NULL || out_rom_count == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  result = selected_interface_rom(&rows, &row_count, &indices, &index_count);
  if (result.code != OS_OK)
    {
      return result;
    }
  if (nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_BUSY, 7);
    }
  if (!known_locked(snapshot) || !snapshot->sealed ||
      !snapshot->interfaces_ready)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  low = 0;
  high = snapshot->interface_index_count;
  while (low < high)
    {
      uint32_t middle = low + (high - low) / 2;
      const struct os_epoch_descriptor_interfaces *index =
          &snapshot->interface_index[middle];
      if (index->descriptor_id < descriptor)
        {
          low = middle + 1;
        }
      else
        {
          high = middle;
        }
    }
  if (low >= snapshot->interface_index_count ||
      snapshot->interface_index[low].descriptor_id != descriptor)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NOT_FOUND, 2);
    }
  {
    const struct os_epoch_descriptor_interfaces *index =
        &snapshot->interface_index[low];
    if (index->first > snapshot->interface_entry_count ||
        index->count > snapshot->interface_entry_count - index->first)
      {
        nxmutex_unlock(&g_snapshot_lock);
        return config_result(OS_CONFIG_CONFLICT, 4);
      }
    *out_entries = index->count == 0 ? NULL :
        &snapshot->interface_entries[index->first];
    *out_count = index->count;
    *out_rom_rows = rows;
    *out_rom_count = row_count;
  }
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_seal(os_platform_snapshot *snapshot)
{
  uint32_t i;
  if (snapshot == NULL || nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (!known_locked(snapshot) || snapshot->sealed ||
      !snapshot->interfaces_ready)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  for (i = 0; i < snapshot->default_slot_count; i++)
    {
      if (!snapshot->typed_slots[i].filled)
        {
          const os_platform_description *root =
              (const os_platform_description *)snapshot->bytes;
          const os_platform_default *defaults =
              (const os_platform_default *)(snapshot->bytes +
                                             root->defaults.offset);
          uint32_t j;
          bool attached = false;
          if ((defaults[i].option_binding_id & UINT32_C(0x80000000)) != 0)
            {
              for (j = 0; j < snapshot->clock_attachment_count; j++)
                {
                  if (snapshot->clock_attachments[j].default_index == i &&
                      snapshot->clock_attachments[j].config != NULL)
                    {
                      attached = true;
                      break;
                    }
                }
            }
          if (!attached)
            {
              nxmutex_unlock(&g_snapshot_lock);
              return config_result(OS_CONFIG_CONFLICT, 4);
            }
        }
    }
  {
    const os_platform_description *root =
        (const os_platform_description *)snapshot->bytes;
    const os_platform_resource *resources =
        (const os_platform_resource *)(snapshot->bytes + root->resources.offset);
    for (i = 0; i < snapshot->resource_slot_count; i++)
      {
        if (resources[i].option_binding_id != 0 &&
            !snapshot->typed_slots[snapshot->default_slot_count + i].filled)
          {
            nxmutex_unlock(&g_snapshot_lock);
            return config_result(OS_CONFIG_CONFLICT, 4);
          }
      }
  }

  snapshot->sealed = true;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_arena_alloc(void *snapshot_context,
    uint32_t bytes, uint32_t alignment, void **out)
{
  os_platform_snapshot *snapshot = snapshot_context;
  uintptr_t cursor;
  uintptr_t aligned;
  uint64_t used;
  if (out == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  *out = NULL;
  if (snapshot == NULL || bytes == 0 || alignment == 0 ||
      (alignment & (alignment - 1)) != 0 ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (!known_locked(snapshot) || snapshot->sealed || snapshot->arena == NULL ||
      UINTPTR_MAX - (uintptr_t)snapshot->arena < snapshot->arena_used)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  cursor = (uintptr_t)snapshot->arena + snapshot->arena_used;
  if (UINTPTR_MAX - cursor < alignment - 1)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NO_MEMORY, 7);
    }
  aligned = (cursor + alignment - 1) & ~((uintptr_t)alignment - 1);
  used = (uint64_t)(aligned - (uintptr_t)snapshot->arena) + bytes;
  if (used > snapshot->arena_bytes)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NO_MEMORY, 7);
    }
  snapshot->arena_used = (uint32_t)used;
  *out = (void *)aligned;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_typed_store(os_platform_snapshot *snapshot,
    uint32_t default_index, uint32_t binding_id, os_typed_source_key key,
    const void *view, uint32_t view_bytes)
{
  const os_platform_description *root;
  const os_platform_default *defaults;
  struct typed_slot *slot;
  if (snapshot == NULL || view == NULL || view_bytes == 0 ||
      binding_id == 0 || key.record_id == 0 ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (!known_locked(snapshot) || snapshot->sealed ||
      default_index >= snapshot->default_slot_count || snapshot->arena == NULL)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  root = (const os_platform_description *)snapshot->bytes;
  defaults = (const os_platform_default *)(snapshot->bytes + root->defaults.offset);
  slot = &snapshot->typed_slots[default_index];
  if (slot->filled || defaults[default_index].option_binding_id != binding_id ||
      !typed_view_inside(snapshot, view, view_bytes))
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  slot->binding_id = binding_id;
  slot->namespace_binding_id = key.namespace_binding_id;
  slot->record_id = key.record_id;
  slot->view = view;
  slot->view_bytes = view_bytes;
  slot->filled = true;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_resource_typed_store(
    os_platform_snapshot *snapshot, uint32_t resource_index,
    uint32_t binding_id, os_typed_source_key key,
    const void *view, uint32_t view_bytes)
{
  const os_platform_description *root;
  const os_platform_resource *resources;
  struct typed_slot *slot;
  if (snapshot == NULL || view == NULL || view_bytes == 0 ||
      binding_id == 0 || key.record_id == 0 ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(snapshot) || snapshot->sealed ||
      resource_index >= snapshot->resource_slot_count)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  root = (const os_platform_description *)snapshot->bytes;
  resources = (const os_platform_resource *)(snapshot->bytes +
              root->resources.offset);
  slot = &snapshot->typed_slots[snapshot->default_slot_count +
                                resource_index];
  if (slot->filled || resources[resource_index].option_binding_id !=
      binding_id || !typed_view_inside(snapshot, view, view_bytes))
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  slot->binding_id = binding_id;
  slot->namespace_binding_id = key.namespace_binding_id;
  slot->record_id = key.record_id;
  slot->view = view;
  slot->view_bytes = view_bytes;
  slot->filled = true;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_resource_typed_get(
    const os_platform_snapshot *snapshot, uint32_t kind,
    os_platform_id resource_id, uint32_t binding_id,
    os_typed_source_key key, const void **out_view,
    uint32_t *out_view_bytes)
{
  const os_platform_description *root;
  const os_platform_resource *resources;
  const struct typed_slot *slot;
  uint32_t i;
  if (out_view == NULL || out_view_bytes == NULL || snapshot == NULL ||
      kind == 0 || resource_id == 0 || binding_id == 0 ||
      key.record_id == 0 || nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  root = (const os_platform_description *)snapshot->bytes;
  resources = (const os_platform_resource *)(snapshot->bytes +
              root->resources.offset);
  for (i = 0; i < snapshot->resource_slot_count; i++)
    {
      if (resources[i].kind == kind && resources[i].id == resource_id)
        {
          slot = &snapshot->typed_slots[snapshot->default_slot_count + i];
          if (!slot->filled || slot->binding_id != binding_id ||
              slot->namespace_binding_id != key.namespace_binding_id ||
              slot->record_id != key.record_id)
            {
              nxmutex_unlock(&g_snapshot_lock);
              return config_result(OS_TYPE_MISMATCH, 4);
            }
          *out_view = slot->view;
          *out_view_bytes = slot->view_bytes;
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_OK, 0);
        }
    }
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_NOT_FOUND, 2);
}

static os_result snapshot_root_key(uint32_t binding_id,
    uint32_t option_kind, os_typed_source_key *key)
{
  const struct os_typed_source_catalog_view *catalog;
  const struct os_typed_source_root *root;
  os_result result = os_typed_source_catalog_for_binding(binding_id,
                                                          &catalog);
  if (result.code != OS_OK)
    {
      return result;
    }
  root = os_typed_source_root_find_in(catalog, binding_id, option_kind);
  if (root == NULL || catalog->materialize == NULL ||
      catalog->validate == NULL)
    {
      return config_result(OS_UNSUPPORTED, 4);
    }
  key->namespace_binding_id = root->namespace_binding_id;
  key->record_id = root->record_id;
  return config_result(OS_OK, 0);
}

static os_result resource_root_get(const os_platform_snapshot *snapshot,
    uint32_t kind, os_platform_id resource_id, uint32_t binding_id,
    uint32_t minimum_bytes, const void **out)
{
  os_typed_source_key key;
  const void *view;
  uint32_t view_bytes;
  os_result result;
  if (out == NULL || snapshot == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  result = snapshot_root_key(binding_id, OS_OPTION_KIND_RESOURCE, &key);
  if (result.code != OS_OK)
    {
      return result;
    }
  result = os_typed_config_snapshot_resource_typed_get(snapshot, kind,
      resource_id, binding_id, key, &view, &view_bytes);
  if (result.code != OS_OK)
    {
      return result;
    }
  if (view_bytes < minimum_bytes)
    {
      return config_result(OS_TYPE_MISMATCH, 4);
    }
  *out = view;
  return config_result(OS_OK, 0);
}

os_result os_platform_snapshot_get_dma_route(
    const os_platform_snapshot *snapshot, os_platform_id resource_id,
    const os_dma_route_options **out)
{
  const void *view;
  os_result result = resource_root_get(snapshot, OS_RESOURCE_DMA_ROUTE,
      resource_id, OS_BINDING_DMA_ROUTE, sizeof(os_dma_route_options), &view);
  if (result.code == OS_OK) *out = view;
  return result;
}

os_result os_platform_snapshot_get_memory_domain(
    const os_platform_snapshot *snapshot, os_platform_id resource_id,
    const os_memory_domain_options **out)
{
  const void *view;
  os_result result = resource_root_get(snapshot, OS_RESOURCE_MEMORY_DOMAIN,
      resource_id, OS_BINDING_MEMORY_DOMAIN,
      sizeof(os_memory_domain_options), &view);
  if (result.code == OS_OK) *out = view;
  return result;
}

os_result os_platform_snapshot_get_irq(
    const os_platform_snapshot *snapshot, os_platform_id resource_id,
    const os_irq_descriptor **out)
{
  const void *view;
  os_result result = resource_root_get(snapshot, OS_RESOURCE_IRQ, resource_id,
      OS_BINDING_IRQ, sizeof(os_irq_descriptor), &view);
  if (result.code == OS_OK) *out = view;
  return result;
}

os_result os_platform_snapshot_get_pin_state(
    const os_platform_snapshot *snapshot, os_platform_id resource_id,
    const os_pin_state_descriptor **out)
{
  return os_typed_config_snapshot_pin_state_get(snapshot, resource_id,
                                                 OS_PIN_STATE_ACTIVE, out);
}

os_result os_typed_config_snapshot_pin_state_get(
    const os_platform_snapshot *snapshot, os_platform_id resource_id,
    uint32_t state, const os_pin_state_descriptor **out)
{
  os_typed_source_key key;
  const void *view;
  uint32_t view_bytes;
  os_result result;
  if (snapshot == NULL || resource_id == 0 || out == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  result = snapshot_root_key(OS_BINDING_PIN_STATE,
                             OS_OPTION_KIND_RESOURCE, &key);
  if (result.code != OS_OK)
    {
      return result;
    }
  result = os_typed_config_snapshot_resource_typed_get(snapshot,
      OS_RESOURCE_PIN_STATE, resource_id, OS_BINDING_PIN_STATE, key,
      &view, &view_bytes);
  if (result.code != OS_OK)
    {
      return result;
    }
  return os_typed_generated_pin_state_view(view, view_bytes, state, out);
}

os_result os_platform_snapshot_get_power(
    const os_platform_snapshot *snapshot, os_platform_id resource_id,
    const os_power_domain_descriptor **out)
{
  const void *view;
  os_result result = resource_root_get(snapshot, OS_RESOURCE_POWER,
      resource_id, OS_BINDING_POWER_DOMAIN,
      sizeof(os_power_domain_descriptor), &view);
  if (result.code == OS_OK) *out = view;
  return result;
}

os_result os_platform_snapshot_get_regulator(
    const os_platform_snapshot *snapshot, os_platform_id resource_id,
    const os_regulator_descriptor **out)
{
  const void *view;
  os_result result = resource_root_get(snapshot, OS_RESOURCE_REGULATOR,
      resource_id, OS_BINDING_REGULATOR, sizeof(os_regulator_descriptor),
      &view);
  if (result.code == OS_OK) *out = view;
  return result;
}

os_result os_platform_snapshot_get_reset(
    const os_platform_snapshot *snapshot, os_platform_id resource_id,
    const os_reset_descriptor **out)
{
  const void *view;
  os_result result = resource_root_get(snapshot, OS_RESOURCE_RESET,
      resource_id, OS_BINDING_RESET, sizeof(os_reset_descriptor), &view);
  if (result.code == OS_OK) *out = view;
  return result;
}

os_result os_platform_snapshot_get_bus(
    const os_platform_snapshot *snapshot, os_platform_id resource_id,
    const os_platform_bus_descriptor **out)
{
  const void *view;
  os_result result = resource_root_get(snapshot, OS_RESOURCE_BUS,
      resource_id, OS_BINDING_BUS, sizeof(os_platform_bus_descriptor), &view);
  if (result.code == OS_OK) *out = view;
  return result;
}

os_result os_platform_snapshot_get_adc_config(
    const os_platform_snapshot *snapshot, uint32_t default_index,
    const os_adc_config **out)
{
  const void *view;
  os_typed_source_key key;
  uint32_t binding_id = OS_BINDING_FAMILY_BASE + OS_FAMILY_ADC;
  uint32_t view_bytes;
  os_result result;
  if (out == NULL || snapshot == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  result = snapshot_root_key(binding_id,
                             OS_OPTION_KIND_DEVICE_DEFAULT, &key);
  if (result.code != OS_OK)
    {
      return result;
    }
  result = os_typed_config_snapshot_typed_get(snapshot, default_index,
      binding_id, key, &view, &view_bytes);
  if (result.code != OS_OK)
    {
      return result;
    }
  if (view_bytes < sizeof(os_adc_config))
    {
      return config_result(OS_TYPE_MISMATCH, 4);
    }
  *out = view;
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_typed_get(
    const os_platform_snapshot *snapshot, uint32_t default_index,
    uint32_t binding_id, os_typed_source_key key,
    const void **out_view, uint32_t *out_view_bytes)
{
  const struct typed_slot *slot;
  os_typed_source_key expected;
  os_result result;
  if (out_view == NULL || out_view_bytes == NULL || snapshot == NULL ||
      binding_id == 0 || key.record_id == 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  result = snapshot_root_key(binding_id, OS_OPTION_KIND_DEVICE_DEFAULT,
                             &expected);
  if (result.code != OS_OK)
    {
      return result;
    }
  if (key.namespace_binding_id != expected.namespace_binding_id ||
      key.record_id != expected.record_id)
    {
      return config_result(OS_TYPE_MISMATCH, 4);
    }

  if (nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (!known_locked(snapshot) || !snapshot->sealed ||
      default_index >= snapshot->default_slot_count)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  slot = &snapshot->typed_slots[default_index];
  if (!slot->filled || slot->binding_id != binding_id ||
      slot->namespace_binding_id != key.namespace_binding_id ||
      slot->record_id != key.record_id)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_TYPE_MISMATCH, 4);
    }

  *out_view = slot->view;
  *out_view_bytes = slot->view_bytes;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_default_find(
    const os_platform_snapshot *snapshot, os_device_id device_id,
    uint32_t binding_id, uint32_t role, uint32_t *default_index)
{
  const os_platform_description *root;
  const os_platform_device *device;
  const os_platform_default *defaults;
  uint32_t found = UINT32_MAX;
  uint32_t i;
  if (default_index == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (snapshot == NULL || device_id == 0 || binding_id == 0 ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  root = (const os_platform_description *)snapshot->bytes;
  device = find_device(snapshot, device_id);
  if (device == NULL)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NOT_FOUND, 2);
    }
  defaults = (const os_platform_default *)(snapshot->bytes + root->defaults.offset);
  for (i = 0; i < device->default_count; i++)
    {
      uint32_t index = device->default_first + i;
      if (defaults[index].device_id == device_id &&
          defaults[index].option_binding_id == binding_id &&
          defaults[index].role == role)
        {
          if (found != UINT32_MAX)
            {
              nxmutex_unlock(&g_snapshot_lock);
              return config_result(OS_CONFIG_CONFLICT, 2);
            }
          found = index;
        }
    }
  if (found == UINT32_MAX)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NOT_FOUND, 2);
    }
  *default_index = found;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

static os_result transport_view_get(const os_platform_snapshot *snapshot,
    os_descriptor_id descriptor, const os_transport_policy_options **out,
    uint32_t *out_bytes)
{
  const os_platform_resource *resources;
  const os_platform_dependency *dependencies;
  const os_platform_device *devices;
  const os_platform_device *device = NULL;
  const void *view;
  os_typed_source_key key;
  uint32_t resource_count;
  uint32_t dependency_count;
  uint32_t device_count;
  uint32_t binding_id;
  uint32_t default_index;
  uint32_t view_bytes;
  uint32_t i;
  os_result result;

  result = os_typed_config_snapshot_tables(snapshot, &resources,
      &resource_count, &dependencies, &dependency_count, &devices,
      &device_count);
  if (result.code != OS_OK)
    {
      return result;
    }
  for (i = 0; i < device_count; i++)
    {
      if (devices[i].descriptor_id == descriptor)
        {
          if (device != NULL)
            {
              return config_result(OS_CONFIG_CONFLICT, 2);
            }
          device = &devices[i];
        }
    }
  if (device == NULL || device->enabled == 0 ||
      device->family_id == 0 || OS_BINDING_FAMILY_STRIDE == 0 ||
      device->family_id >
          (UINT32_MAX - OS_BINDING_SUBBINDING_BASE -
           OS_BINDING_TRANSPORT_POLICY_LOCAL_ID) /
          OS_BINDING_FAMILY_STRIDE)
    {
      return config_result(OS_NOT_FOUND, 2);
    }

  binding_id = OS_BINDING_SUBBINDING_BASE +
      device->family_id * OS_BINDING_FAMILY_STRIDE +
      OS_BINDING_TRANSPORT_POLICY_LOCAL_ID;
  result = os_typed_config_snapshot_default_find(snapshot, device->device_id,
      binding_id, OS_DEVICE_ROLE_PRIMARY, &default_index);
  if (result.code != OS_OK)
    {
      return result;
    }
  result = snapshot_root_key(binding_id,
                             OS_OPTION_KIND_DEVICE_DEFAULT, &key);
  if (result.code != OS_OK)
    {
      return result;
    }
  result = os_typed_config_snapshot_typed_get(snapshot, default_index,
      binding_id, key, &view, &view_bytes);
  if (result.code != OS_OK)
    {
      return result;
    }
  if (view_bytes < sizeof(os_transport_policy_options) ||
      ((const os_transport_policy_options *)view)->entries_count == 0 ||
      ((const os_transport_policy_options *)view)->entries_offset !=
          sizeof(os_transport_policy_options) ||
      (uint64_t)((const os_transport_policy_options *)view)->entries_count *
          sizeof(os_transport_policy_entry) !=
          view_bytes - sizeof(os_transport_policy_options))
    {
      return config_result(OS_CONFIG_CONFLICT, 4);
    }
  *out = view;
  *out_bytes = view_bytes;
  return config_result(OS_OK, 0);
}

os_result os_typed_snapshot_transport_policy_get(
    const os_platform_snapshot *snapshot, os_descriptor_id descriptor,
    const os_transport_policy_options **out)
{
  const os_transport_policy_options *view;
  uint32_t view_bytes;
  os_result result;
  if (out == NULL || snapshot == NULL || descriptor == 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  result = transport_view_get(snapshot, descriptor, &view, &view_bytes);
  if (result.code == OS_OK)
    {
      *out = view;
    }
  return result;
}

os_result os_typed_snapshot_transport_entry_get(
    const os_platform_snapshot *snapshot, os_descriptor_id descriptor,
    uint32_t operation_class, uint32_t direction,
    const os_transport_policy_entry **out)
{
  const os_transport_policy_options *view;
  const os_transport_policy_entry *entries;
  const os_transport_policy_entry *found = NULL;
  uint32_t view_bytes;
  uint32_t i;
  os_result result;
  if (out == NULL || snapshot == NULL || descriptor == 0 ||
      direction > OS_TRANSPORT_DIRECTION_BOTH)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  result = transport_view_get(snapshot, descriptor, &view, &view_bytes);
  if (result.code != OS_OK)
    {
      return result;
    }
  entries = (const os_transport_policy_entry *)
      ((const uint8_t *)view + view->entries_offset);
  for (i = 0; i < view->entries_count; i++)
    {
      bool covers = entries[i].direction == direction ||
          (entries[i].direction == OS_TRANSPORT_DIRECTION_BOTH &&
           direction != OS_TRANSPORT_DIRECTION_NONE);
      if (entries[i].operation_class == operation_class && covers)
        {
          if (found != NULL)
            {
              return config_result(OS_CONFIG_CONFLICT, 4);
            }
          found = &entries[i];
        }
    }
  if (found == NULL)
    {
      return config_result(OS_NOT_FOUND, 4);
    }
  *out = found;
  return config_result(OS_OK, 0);
}

os_result os_typed_transport_get(os_descriptor_id descriptor,
                                 uint32_t operation_class,
                                 uint32_t direction, os_epoch epoch,
                                 os_transport_policy_entry *out,
                                 uint32_t *constraint_index)
{
  os_typed_publication_frame *frame;
  const os_transport_policy_entry *selected;
  os_transport_policy_entry copy;
  os_result result;
  os_result released;

  if (descriptor == 0 || epoch == 0 || out == NULL ||
      constraint_index == NULL || up_interrupt_context())
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_epoch(frame) == epoch ?
      os_typed_snapshot_transport_entry_get(
          os_typed_publication_snapshot(frame), descriptor,
          operation_class, direction, &selected) :
      config_result(OS_REMOVED, 2);
  if (result.code == OS_OK)
    {
      copy = *selected;
      if (copy.mode == OS_TRANSPORT_MODE_DMA)
        {
          os_transport_path_desc path;
          const os_dma_route_options *route;
          os_master_id cpu;
          if (copy.path_id == 0)
            {
              result = config_result(OS_CONFIG_CONFLICT, 4);
            }
          else
            {
              memset(&path, 0, sizeof(path));
              result = os_typed_transport_path_get(copy.path_id, epoch,
                                                    &path, &cpu);
              if (result.code == OS_OK)
                {
                  result = os_platform_snapshot_get_dma_route(
                      os_typed_publication_snapshot(frame),
                      path.channel_group_id, &route);
                }
              if (result.code == OS_OK &&
                  (cpu == 0 || path.id != copy.path_id ||
                   route->path_id != copy.path_id ||
                   route->channel_group != path.channel_group_id ||
                   route->channel_ids_count != 1u))
                {
                  result = config_result(OS_UNSUPPORTED, 4);
                }
            }
        }
    }

  released = os_typed_publication_release(frame);
  if (result.code == OS_OK && released.code == OS_OK)
    {
      *out = copy;
      *constraint_index = 0;
      return result;
    }

  return result.code == OS_OK ? released : result;
}

os_result os_typed_snapshot_spi_target_connection_get(
    const os_platform_snapshot *snapshot, os_descriptor_id descriptor,
    const os_spi_target_connection **out)
{
  const os_platform_resource *resources;
  const os_platform_dependency *dependencies;
  const os_platform_device *devices;
  const os_platform_device *target = NULL;
  const os_platform_device *controller = NULL;
  const void *view;
  os_typed_source_key key;
  uint32_t resource_count;
  uint32_t dependency_count;
  uint32_t device_count;
  uint32_t default_index;
  uint32_t view_bytes;
  uint32_t i;
  os_result result;

  if (out == NULL || snapshot == NULL || descriptor == 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  result = os_typed_config_snapshot_tables(snapshot, &resources,
      &resource_count, &dependencies, &dependency_count, &devices,
      &device_count);
  if (result.code != OS_OK)
    {
      return result;
    }

  for (i = 0; i < device_count; i++)
    {
      if (devices[i].descriptor_id == descriptor)
        {
          if (target != NULL)
            {
              return config_result(OS_CONFIG_CONFLICT, 2);
            }
          target = &devices[i];
        }
    }

  if (target == NULL || target->enabled == 0 ||
      target->family_id != OS_FAMILY_SPI ||
      target->binding_id != OS_BINDING_SPI_TARGET ||
      target->parent_device_id == 0)
    {
      return config_result(OS_NOT_FOUND, 2);
    }

  for (i = 0; i < device_count; i++)
    {
      if (devices[i].device_id == target->parent_device_id)
        {
          controller = &devices[i];
          break;
        }
    }
  if (controller == NULL || controller->enabled == 0 ||
      controller->family_id != OS_FAMILY_SPI)
    {
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  result = os_typed_config_snapshot_default_find(snapshot, target->device_id,
      OS_BINDING_SPI_TARGET, OS_DEVICE_ROLE_PRIMARY, &default_index);
  if (result.code != OS_OK)
    {
      return result;
    }
  result = snapshot_root_key(OS_BINDING_SPI_TARGET,
                             OS_OPTION_KIND_DEVICE_DEFAULT, &key);
  if (result.code != OS_OK)
    {
      return result;
    }
  result = os_typed_config_snapshot_typed_get(snapshot, default_index,
      OS_BINDING_SPI_TARGET, key, &view, &view_bytes);
  if (result.code != OS_OK)
    {
      return result;
    }
  if (view_bytes < sizeof(os_spi_target_connection) ||
      ((const os_spi_target_connection *)view)->controller_device_id !=
          controller->device_id ||
      ((const os_spi_target_connection *)view)->chip_select_id == 0)
    {
      return config_result(OS_CONFIG_CONFLICT, 4);
    }

  *out = view;
  return config_result(OS_OK, 0);
}

os_result os_typed_spi_target_get(os_descriptor_id descriptor,
                                  os_epoch epoch,
                                  os_spi_target_connection *out)
{
  os_typed_publication_frame *frame;
  const os_spi_target_connection *connection;
  os_spi_target_connection copy;
  os_result result;
  os_result released;

  if (descriptor == 0 || epoch == 0 || out == NULL ||
      out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1 ||
      up_interrupt_context())
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_epoch(frame) == epoch ?
      os_typed_snapshot_spi_target_connection_get(
          os_typed_publication_snapshot(frame), descriptor, &connection) :
      config_result(OS_REMOVED, 2);
  if (result.code == OS_OK)
    {
      copy = *connection;
    }

  released = os_typed_publication_release(frame);
  if (result.code == OS_OK && released.code == OS_OK)
    {
      *out = copy;
      return result;
    }

  return result.code == OS_OK ? released : result;
}

os_result os_typed_snapshot_retain(const os_platform_snapshot *snapshot)
{
  if (snapshot == NULL || nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (!known_locked(snapshot) || !snapshot->sealed || snapshot->refs == UINT32_MAX)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  ((os_platform_snapshot *)snapshot)->refs++;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_candidate_retain(
    const os_platform_snapshot *snapshot)
{
  if (snapshot == NULL || nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(snapshot) || snapshot->sealed ||
      snapshot->refs == UINT32_MAX)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  ((os_platform_snapshot *)snapshot)->refs++;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_snapshot_pin_span(const void *pointer, uint32_t byte_length,
                                     const os_platform_snapshot **out)
{
  os_platform_snapshot *item;
  uintptr_t begin;
  uintptr_t end;

  if (out == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  *out = NULL;
  if (pointer == NULL || byte_length == 0 ||
      UINTPTR_MAX - (uintptr_t)pointer < byte_length ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  begin = (uintptr_t)pointer;
  end = begin + byte_length;
  for (item = g_snapshots; item != NULL; item = item->next)
    {
      uintptr_t owned = (uintptr_t)item->bytes;
      uintptr_t typed = (uintptr_t)item->arena;
      if (item->sealed && item->refs != UINT32_MAX &&
          ((UINTPTR_MAX - owned >= item->length && begin >= owned &&
            end <= owned + item->length) ||
           (item->arena != NULL && UINTPTR_MAX - typed >= item->arena_used &&
            begin >= typed && end <= typed + item->arena_used)))
        {
          item->refs++;
          *out = item;
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_OK, 0);
        }
    }

  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_INVALID_ARGUMENT, 2);
}

os_result os_platform_snapshot_release(os_platform_snapshot *snapshot)
{
  os_platform_snapshot **slot;
  int locked;

  if (snapshot == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  do
    {
      locked = nxmutex_lock(&g_snapshot_lock);
    }
  while (locked == -EINTR);
  if (locked < 0)
    {
      return config_result(OS_BUSY, 7);
    }

  for (slot = &g_snapshots; *slot != NULL && *slot != snapshot;
       slot = &(*slot)->next);
  if (*slot == NULL || snapshot->refs == 0)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (--snapshot->refs == 0)
    {
      *slot = snapshot->next;
      g_snapshot_count--;
      nxmutex_unlock(&g_snapshot_lock);
      return free_snapshot_storage(snapshot);
    }

  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_tables(
    const os_platform_snapshot *snapshot,
    const os_platform_resource **resources, uint32_t *resource_count,
    const os_platform_dependency **dependencies, uint32_t *dependency_count,
    const os_platform_device **devices, uint32_t *device_count)
{
  const os_platform_description *root;

  if (snapshot == NULL || resources == NULL || resource_count == NULL ||
      dependencies == NULL || dependency_count == NULL || devices == NULL ||
      device_count == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  *resources = NULL;
  *resource_count = 0;
  *dependencies = NULL;
  *dependency_count = 0;
  *devices = NULL;
  *device_count = 0;
  if (nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_BUSY, 7);
    }

  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  root = (const os_platform_description *)snapshot->bytes;
  if (root->resources.count != 0)
    {
      *resources = (const os_platform_resource *)(snapshot->bytes +
                    root->resources.offset);
    }

  if (root->dependencies.count != 0)
    {
      *dependencies = (const os_platform_dependency *)(snapshot->bytes +
                      root->dependencies.offset);
    }

  if (root->devices.count != 0)
    {
      *devices = (const os_platform_device *)(snapshot->bytes +
                 root->devices.offset);
    }

  *resource_count = root->resources.count;
  *dependency_count = root->dependencies.count;
  *device_count = root->devices.count;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_platform_snapshot_get_clock_plan(
    const os_platform_snapshot *snapshot, os_platform_id clock_node_id,
    const os_clock_switch_plan **out)
{
  const os_platform_description *root;
  const os_clock_switch_plan *plans;
  const os_clock_switch_plan *found = NULL;
  uint32_t i;
  if (out == NULL || snapshot == NULL || clock_node_id == 0 ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  root = (const os_platform_description *)snapshot->bytes;
  plans = (const os_clock_switch_plan *)(snapshot->bytes +
          root->clocks.offset);
  for (i = 0; i < root->clocks.count; i++)
    {
      if (plans[i].resource_id == clock_node_id)
        {
          if (found != NULL)
            {
              nxmutex_unlock(&g_snapshot_lock);
              return config_result(OS_CONFIG_CONFLICT, 2);
            }
          found = &plans[i];
        }
    }
  if (found == NULL)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NOT_FOUND, 2);
    }
  *out = found;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_clock_outputs_get(
    const os_platform_snapshot *snapshot,
    const os_clock_switch_plan *goal,
    const os_clock_output_desc **outputs, uint32_t *count)
{
  const os_platform_description *root;
  const os_clock_switch_plan *plans;
  uint32_t i;
  if (snapshot == NULL || goal == NULL || outputs == NULL || count == NULL ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  root = (const os_platform_description *)snapshot->bytes;
  plans = (const os_clock_switch_plan *)(snapshot->bytes +
                                         root->clocks.offset);
  for (i = 0; i < root->clocks.count; i++)
    {
      if (&plans[i] == goal)
        {
          if (goal->output_first > root->clock_outputs.count ||
              goal->output_count > root->clock_outputs.count -
                                   goal->output_first)
            {
              nxmutex_unlock(&g_snapshot_lock);
              return config_result(OS_CONFIG_CONFLICT, 4);
            }
          *outputs = goal->output_count == 0 ? NULL :
              (const os_clock_output_desc *)(snapshot->bytes +
                  root->clock_outputs.offset) + goal->output_first;
          *count = goal->output_count;
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_OK, 0);
        }
    }
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_INVALID_ARGUMENT, 2);
}

os_result os_typed_config_snapshot_clock_goal_at(
    const os_platform_snapshot *snapshot, uint32_t goal_index,
    const os_clock_switch_plan **out)
{
  const os_platform_description *root;
  const os_clock_switch_plan *plans;
  if (snapshot == NULL || out == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_BUSY, 7);
    }
  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  root = (const os_platform_description *)snapshot->bytes;
  if (goal_index >= root->clocks.count)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NOT_FOUND, 2);
    }
  plans = (const os_clock_switch_plan *)(snapshot->bytes +
                                         root->clocks.offset);
  *out = &plans[goal_index];
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_build_owner_resolve(
    const os_platform_snapshot *snapshot, uint32_t owner_id,
    os_device_id *out)
{
  const os_platform_description *root;
  const os_platform_device *devices;
  os_device_id found = 0;
  uint32_t i;
  if (snapshot == NULL || out == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_BUSY, 7);
    }
  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  if (owner_id == 0)
    {
      *out = 0;
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_OK, 0);
    }
  root = (const os_platform_description *)snapshot->bytes;
  devices = (const os_platform_device *)(snapshot->bytes +
                                         root->devices.offset);
  for (i = 0; i < root->devices.count; i++)
    {
      if (devices[i].descriptor_id != owner_id)
        {
          continue;
        }
      if (devices[i].device_id == 0 || found != 0)
        {
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_CONFIG_CONFLICT, 3);
        }
      found = devices[i].device_id;
    }
  if (found == 0)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 4);
    }
  *out = found;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_platform_snapshot_get_clock_output(
    const os_platform_snapshot *snapshot, os_clock_output_id output_id,
    const os_clock_output_desc **out)
{
  const os_platform_description *root;
  const os_clock_output_desc *outputs;
  const os_clock_output_desc *found = NULL;
  uint32_t i;
  if (out == NULL || snapshot == NULL || output_id == 0 ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  root = (const os_platform_description *)snapshot->bytes;
  outputs = (const os_clock_output_desc *)(snapshot->bytes +
            root->clock_outputs.offset);
  for (i = 0; i < root->clock_outputs.count; i++)
    {
      if (outputs[i].output_id == output_id)
        {
          if (found != NULL)
            {
              nxmutex_unlock(&g_snapshot_lock);
              return config_result(OS_CONFIG_CONFLICT, 2);
            }
          found = &outputs[i];
        }
    }
  if (found == NULL)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NOT_FOUND, 2);
    }
  *out = found;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_aliases(
    const os_platform_snapshot *snapshot,
    const os_platform_alias **aliases, uint32_t *alias_count)
{
  const os_platform_description *root;
  if (aliases == NULL || alias_count == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  *aliases = NULL;
  *alias_count = 0;
  if (snapshot == NULL || nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  root = (const os_platform_description *)snapshot->bytes;
  if (root->aliases.count != 0)
    {
      *aliases = (const os_platform_alias *)(snapshot->bytes +
                 root->aliases.offset);
    }

  *alias_count = root->aliases.count;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_alias_paths(
    const os_platform_snapshot *snapshot, os_device_id device_id,
    const char *const **paths, uint32_t *path_count)
{
  uint32_t i;
  if (paths == NULL || path_count == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  *paths = NULL;
  *path_count = 0;
  if (snapshot == NULL || device_id == 0 ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  for (i = 0; i < snapshot->device_count; i++)
    {
      if (snapshot->alias_index[i].device_id == device_id)
        {
          *path_count = snapshot->alias_index[i].count;
          if (*path_count != 0)
            {
              *paths = snapshot->alias_paths +
                       snapshot->alias_index[i].first;
            }
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_OK, 0);
        }
    }

  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_NOT_FOUND, 2);
}

os_result os_typed_config_console_capacity(
    const os_platform_snapshot *snapshot, os_device_id device_id,
    const os_cfg_console_capacity **out)
{
  const os_platform_device *device;
  uint32_t i;
  if (out == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  *out = NULL;
  if (snapshot == NULL || device_id == 0 ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  device = find_device(snapshot, device_id);
  if (device == NULL || device->enabled == 0 ||
      device->family_id != OS_FAMILY_UART)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NOT_FOUND, 2);
    }

  for (i = 0; i < snapshot->console_count; i++)
    {
      if (((const os_cfg_console_capacity *)snapshot->console_rows)[i].device_id ==
          device_id)
        {
          *out = &((const os_cfg_console_capacity *)snapshot->console_rows)[i];
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_OK, 0);
        }
    }

  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_NOT_FOUND, 2);
}

os_result os_typed_config_device_capacity(
    const os_platform_snapshot *snapshot, os_device_id device_id,
    const os_cfg_device_capacity **out)
{
  const os_platform_device *device;
  uint32_t i;
  if (out == NULL || snapshot == NULL || device_id == 0 ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  device = find_device(snapshot, device_id);
  if (device == NULL || device->enabled == 0)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NOT_FOUND, 2);
    }
  for (i = 0; i < snapshot->device_capacity_count; i++)
    {
      const os_cfg_device_capacity *row =
          &((const os_cfg_device_capacity *)snapshot->device_capacity_rows)[i];
      if (row->device_id == device_id)
        {
          *out = row;
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_OK, 0);
        }
    }
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_NOT_FOUND, 2);
}

os_result os_typed_config_uart_capacity(
    const os_platform_snapshot *snapshot, os_device_id device_id,
    const os_cfg_uart_capacity **out)
{
  const os_platform_device *device;
  uint32_t i;
  if (out == NULL || snapshot == NULL || device_id == 0 ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  device = find_device(snapshot, device_id);
  if (device == NULL || device->enabled == 0 ||
      device->family_id != OS_FAMILY_UART)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NOT_FOUND, 2);
    }
  for (i = 0; i < snapshot->uart_count; i++)
    {
      const os_cfg_uart_capacity *row =
          &((const os_cfg_uart_capacity *)snapshot->uart_rows)[i];
      if (row->device_id == device_id)
        {
          *out = row;
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_OK, 0);
        }
    }
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_NOT_FOUND, 2);
}

os_result os_typed_config_snapshot_resource_refs(
    const os_platform_snapshot *snapshot,
    const os_platform_resource_ref **refs, uint32_t *ref_count)
{
  const os_platform_description *root;
  if (refs == NULL || ref_count == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  *refs = NULL;
  *ref_count = 0;
  if (snapshot == NULL || nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  root = (const os_platform_description *)snapshot->bytes;
  if (root->resource_refs.count != 0)
    {
      *refs = (const os_platform_resource_ref *)(snapshot->bytes +
              root->resource_refs.offset);
    }

  *ref_count = root->resource_refs.count;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_device_claim_refs(
    const os_platform_snapshot *snapshot, os_descriptor_id descriptor,
    const os_platform_resource_ref **refs, uint32_t *count,
    uint32_t *binding_id)
{
  const os_platform_description *root;
  const os_platform_device *devices;
  const os_platform_device *found = NULL;
  const os_platform_resource_ref *all;
  const struct os_typed_claim_role *role;
  uint32_t i;
  if (snapshot == NULL || descriptor == 0 || refs == NULL ||
      count == NULL || binding_id == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_BUSY, 7);
    }
  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  root = (const os_platform_description *)snapshot->bytes;
  devices = (const os_platform_device *)(snapshot->bytes +
                                         root->devices.offset);
  all = (const os_platform_resource_ref *)(snapshot->bytes +
                                            root->resource_refs.offset);
  for (i = 0; i < root->devices.count; i++)
    {
      if (devices[i].descriptor_id != descriptor)
        {
          continue;
        }
      if (found != NULL)
        {
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_CONFIG_CONFLICT, 3);
        }
      found = &devices[i];
    }
  if (found == NULL || found->enabled == 0 || found->binding_id == 0)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_NOT_FOUND, 2);
    }
  if (found->resource_first > root->resource_refs.count ||
      found->resource_count > root->resource_refs.count -
                              found->resource_first)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 4);
    }
  for (i = 0; i < found->resource_count; i++)
    {
      const os_platform_resource_ref *ref =
          &all[found->resource_first + i];
      role = os_typed_claim_role_find(found->binding_id, ref->role);
      if (ref->device_id != found->device_id || role == NULL ||
          role->resource_kind != ref->kind ||
          role->schema_major != found->binding_major ||
          role->schema_minor > found->binding_minor)
        {
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_CONFIG_CONFLICT, 5);
        }
    }
  *refs = found->resource_count == 0 ? NULL :
      &all[found->resource_first];
  *count = found->resource_count;
  *binding_id = found->binding_id;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_snapshot_frame_target_index(
    const os_platform_snapshot *snapshot, os_resource_key key,
    uint32_t use, uint32_t parameter, uint32_t *out_index)
{
  os_result result;
  if (snapshot == NULL || key.kind == 0 || key.id == 0 ||
      out_index == NULL ||
      (use != OS_RESOURCE_USE_RUN && use != OS_RESOURCE_USE_RETENTION))
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (key.kind == OS_RESOURCE_CLOCK)
    {
      const os_clock_switch_plan *goal;
      const os_clock_output_desc *outputs;
      uint32_t count;
      uint32_t i;
      uint32_t matched = 0;
      uint32_t selected = 0;
      if (use != OS_RESOURCE_USE_RUN)
        {
          return config_result(OS_UNSUPPORTED, 2);
        }
      result = os_platform_snapshot_get_clock_plan(snapshot, key.id, &goal);
      if (result.code != OS_OK)
        {
          return result;
        }
      result = os_typed_config_snapshot_clock_outputs_get(snapshot, goal,
                                                            &outputs, &count);
      if (result.code != OS_OK)
        {
          return result;
        }
      for (i = 0; i < count; i++)
        {
          if (outputs[i].clock_id == key.id && outputs[i].enabled != 0 &&
              (parameter == 0 || outputs[i].output_id == parameter))
            {
              selected = i;
              matched++;
            }
        }
      if (matched != 1)
        {
          return config_result(OS_CONFIG_CONFLICT, 3);
        }
      *out_index = selected;
      return config_result(OS_OK, 0);
    }
  if (parameter != 0)
    {
      /* Only a generated stable target selector may resolve a nonzero
       * parameter.  No scalar resource row may be treated as that selector.
       */
      return config_result(OS_UNSUPPORTED, 3);
    }
  if (key.kind == OS_RESOURCE_PIN_STATE)
    {
      const os_pin_state_descriptor *view;
      result = os_typed_config_snapshot_pin_state_get(snapshot, key.id,
          use == OS_RESOURCE_USE_RUN ? OS_PIN_STATE_ACTIVE :
                                       OS_PIN_STATE_SLEEP, &view);
      if (result.code != OS_OK)
        {
          return result;
        }
      if (view->resource_id != key.id ||
          view->state != (use == OS_RESOURCE_USE_RUN ?
                          OS_PIN_STATE_ACTIVE : OS_PIN_STATE_SLEEP))
        {
          return config_result(OS_CONFIG_CONFLICT, 4);
        }
    }
  else if (key.kind == OS_RESOURCE_RESET && use == OS_RESOURCE_USE_RUN)
    {
      const os_reset_descriptor *view;
      result = os_platform_snapshot_get_reset(snapshot, key.id, &view);
      if (result.code != OS_OK)
        {
          return result;
        }
      if (view->resource_id != key.id)
        {
          return config_result(OS_CONFIG_CONFLICT, 4);
        }
    }
  else if (key.kind == OS_RESOURCE_POWER)
    {
      const os_power_domain_descriptor *view;
      result = os_platform_snapshot_get_power(snapshot, key.id, &view);
      if (result.code != OS_OK)
        {
          return result;
        }
      if (view->resource_id != key.id ||
          (use == OS_RESOURCE_USE_RETENTION &&
           view->retention_required == 0))
        {
          return config_result(OS_CONFIG_CONFLICT, 4);
        }
    }
  else if (key.kind == OS_RESOURCE_IRQ && use == OS_RESOURCE_USE_RUN)
    {
      const os_irq_descriptor *view;
      result = os_platform_snapshot_get_irq(snapshot, key.id, &view);
      if (result.code != OS_OK)
        {
          return result;
        }
      if (view->resource_id != key.id)
        {
          return config_result(OS_CONFIG_CONFLICT, 4);
        }
    }
  else
    {
      /* DMA_SELECTED_POLICY and any multirow family projection are resolved
       * by their selected policy owner, never from ref.parameter directly.
       */
      return config_result(OS_UNSUPPORTED, 5);
    }
  *out_index = 0;
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_boot_actions(
    const os_platform_snapshot *snapshot,
    const os_platform_boot_action **actions, uint32_t *action_count)
{
  const os_platform_description *root;
  const os_platform_boot_action *view = NULL;
  uint32_t count;
  if (actions == NULL || action_count == NULL || snapshot == NULL ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  root = (const os_platform_description *)snapshot->bytes;
  count = root->boot_actions.count;
  if (count != 0)
    {
      view = (const os_platform_boot_action *)(snapshot->bytes +
             root->boot_actions.offset);
    }
  *actions = view;
  *action_count = count;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_placements(
    const os_platform_snapshot *snapshot,
    const os_platform_placement **placements, uint32_t *placement_count)
{
  const os_platform_description *root;
  const os_platform_placement *view = NULL;
  uint32_t count;
  if (placements == NULL || placement_count == NULL || snapshot == NULL ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }
  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }
  root = (const os_platform_description *)snapshot->bytes;
  count = root->placements.count;
  if (count != 0)
    {
      view = (const os_platform_placement *)(snapshot->bytes +
             root->placements.offset);
    }
  *placements = view;
  *placement_count = count;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

os_result os_typed_config_snapshot_string(
    const os_platform_snapshot *snapshot, os_platform_string span,
    const char **out)
{
  const os_platform_description *root;
  uint64_t first;
  uint64_t last;

  if (out == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  *out = NULL;
  if (snapshot == NULL || nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (!known_locked(snapshot) || !snapshot->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  root = (const os_platform_description *)snapshot->bytes;
  first = root->strings.offset;
  last = first + root->strings.count;
  if (span.offset == 0 && span.length == 0)
    {
      *out = "";
    }
  else if (root->strings.count == 0 || span.offset < first ||
           (uint64_t)span.offset + span.length >= last ||
           snapshot->bytes[span.offset + span.length] != 0)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 1);
    }
  else
    {
      *out = (const char *)(snapshot->bytes + span.offset);
    }

  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}

static const os_platform_device *find_device(const os_platform_snapshot *snapshot,
                                             os_device_id device_id)
{
  const os_platform_description *root =
      (const os_platform_description *)snapshot->bytes;
  const os_platform_device *devices =
      (const os_platform_device *)(snapshot->bytes + root->devices.offset);
  uint32_t i;
  for (i = 0; i < root->devices.count; i++)
    {
      if (devices[i].device_id == device_id)
        {
          return &devices[i];
        }
    }

  return NULL;
}

static const os_platform_resource *find_resource(
    const os_platform_snapshot *snapshot, uint32_t kind, os_platform_id id)
{
  const os_platform_description *root =
      (const os_platform_description *)snapshot->bytes;
  const os_platform_resource *resources =
      (const os_platform_resource *)(snapshot->bytes + root->resources.offset);
  uint32_t i;
  for (i = 0; i < root->resources.count; i++)
    {
      if (resources[i].kind == kind && resources[i].id == id)
        {
          return &resources[i];
        }
    }

  return NULL;
}

static bool semantic_string_equal(const os_platform_snapshot *source,
                                  os_platform_string old_span,
                                  const os_platform_snapshot *candidate,
                                  os_platform_string new_span)
{
  if (old_span.length != new_span.length)
    {
      return false;
    }
  if (old_span.length == 0)
    {
      return true;
    }
  return memcmp(source->bytes + old_span.offset,
                candidate->bytes + new_span.offset,
                old_span.length) == 0;
}

static os_result semantic_option_equal(const os_platform_snapshot *source,
                                       uint32_t old_offset,
                                       uint32_t old_size,
                                       const os_platform_snapshot *candidate,
                                       uint32_t new_offset,
                                       uint32_t new_size,
                                       bool *equal)
{
  *equal = false;
  if (old_offset > source->length ||
      new_offset > candidate->length ||
      old_size > source->length - old_offset ||
      new_size > candidate->length - new_offset)
    {
      return config_result(OS_CONFIG_CONFLICT, 1);
    }
  if (old_size == new_size)
    {
      *equal = old_size == 0 ||
          memcmp(source->bytes + old_offset,
                 candidate->bytes + new_offset, old_size) == 0;
    }
  return config_result(OS_OK, 0);
}

static os_result semantic_resource_equal(
    const os_platform_snapshot *source,
    const os_platform_resource *old_resource,
    const os_platform_snapshot *candidate,
    const os_platform_resource *new_resource, bool *equal)
{
  *equal = false;
  if (old_resource == NULL || new_resource == NULL ||
      old_resource->id != new_resource->id ||
      old_resource->kind != new_resource->kind ||
      old_resource->provider_device_id !=
          new_resource->provider_device_id ||
      old_resource->provider_index != new_resource->provider_index ||
      old_resource->flags != new_resource->flags ||
      old_resource->option_binding_id != new_resource->option_binding_id ||
      old_resource->option_major != new_resource->option_major ||
      old_resource->option_minor != new_resource->option_minor)
    {
      return config_result(OS_OK, 0);
    }
  return semantic_option_equal(source, old_resource->option_offset,
      old_resource->option_size, candidate,
      new_resource->option_offset, new_resource->option_size, equal);
}

os_result os_typed_config_resource_semantic_equal(
    const os_platform_snapshot *source, const os_platform_snapshot *candidate,
    uint32_t kind, os_platform_id resource_id, bool *equal)
{
  const os_platform_resource *old_resource;
  const os_platform_resource *new_resource;
  os_result result;
  if (equal == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  *equal = false;
  if (source == NULL || candidate == NULL || kind == 0 || resource_id == 0 ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (!known_locked(source) || !known_locked(candidate) ||
      !source->sealed || !candidate->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  old_resource = find_resource(source, kind, resource_id);
  new_resource = find_resource(candidate, kind, resource_id);
  result = semantic_resource_equal(source, old_resource, candidate,
                                   new_resource, equal);
  nxmutex_unlock(&g_snapshot_lock);
  return result;
}

os_result os_typed_config_device_semantic_equal(
    const os_platform_snapshot *source, const os_platform_snapshot *candidate,
    os_device_id device_id, bool *equal)
{
  const os_platform_device *old_device;
  const os_platform_device *new_device;
  const os_platform_description *old_root;
  const os_platform_description *new_root;
  const os_platform_resource_ref *old_refs;
  const os_platform_resource_ref *new_refs;
  const os_platform_default *old_defaults;
  const os_platform_default *new_defaults;
  os_result result;
  bool same;
  uint32_t i;

  if (equal == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  *equal = false;
  if (source == NULL || candidate == NULL || device_id == 0 ||
      nxmutex_lock(&g_snapshot_lock) < 0)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  if (!known_locked(source) || !known_locked(candidate) ||
      !source->sealed || !candidate->sealed)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 2);
    }

  old_root = (const os_platform_description *)source->bytes;
  new_root = (const os_platform_description *)candidate->bytes;
  old_device = find_device(source, device_id);
  new_device = find_device(candidate, device_id);
  if (old_device == NULL || new_device == NULL ||
      old_device->device_id != new_device->device_id ||
      old_device->parent_device_id != new_device->parent_device_id ||
      old_device->family_id != new_device->family_id ||
      old_device->binding_id != new_device->binding_id ||
      old_device->binding_major != new_device->binding_major ||
      old_device->binding_minor != new_device->binding_minor ||
      old_device->enabled != new_device->enabled ||
      old_device->descriptor_id != new_device->descriptor_id ||
      old_device->register_base != new_device->register_base ||
      old_device->register_length != new_device->register_length ||
      old_device->resource_count != new_device->resource_count ||
      old_device->default_count != new_device->default_count ||
      !semantic_string_equal(source, old_device->path, candidate,
                             new_device->path) ||
      !semantic_string_equal(source, old_device->compatible, candidate,
                             new_device->compatible))
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_OK, 0);
    }

  if (old_device->resource_first > old_root->resource_refs.count ||
      new_device->resource_first > new_root->resource_refs.count ||
      old_device->resource_count > old_root->resource_refs.count -
                                   old_device->resource_first ||
      new_device->resource_count > new_root->resource_refs.count -
                                   new_device->resource_first ||
      old_device->default_first > old_root->defaults.count ||
      new_device->default_first > new_root->defaults.count ||
      old_device->default_count > old_root->defaults.count -
                                  old_device->default_first ||
      new_device->default_count > new_root->defaults.count -
                                  new_device->default_first)
    {
      nxmutex_unlock(&g_snapshot_lock);
      return config_result(OS_CONFIG_CONFLICT, 1);
    }

  old_refs = old_root->resource_refs.count == 0 ? NULL :
      (const os_platform_resource_ref *)(source->bytes +
       old_root->resource_refs.offset);
  new_refs = new_root->resource_refs.count == 0 ? NULL :
      (const os_platform_resource_ref *)(candidate->bytes +
       new_root->resource_refs.offset);
  for (i = 0; i < old_device->resource_count; i++)
    {
      const os_platform_resource_ref *old_ref =
          &old_refs[old_device->resource_first + i];
      const os_platform_resource_ref *new_ref =
          &new_refs[new_device->resource_first + i];
      const os_platform_resource *old_resource =
          find_resource(source, old_ref->kind, old_ref->resource_id);
      const os_platform_resource *new_resource =
          find_resource(candidate, new_ref->kind, new_ref->resource_id);
      if (old_ref->device_id != new_ref->device_id ||
          old_ref->kind != new_ref->kind ||
          old_ref->resource_id != new_ref->resource_id ||
          old_ref->role != new_ref->role ||
          old_ref->parameter != new_ref->parameter)
        {
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_OK, 0);
        }
      result = semantic_resource_equal(source, old_resource, candidate,
                                       new_resource, &same);
      if (result.code != OS_OK || !same)
        {
          nxmutex_unlock(&g_snapshot_lock);
          return result;
        }
    }

  old_defaults = old_root->defaults.count == 0 ? NULL :
      (const os_platform_default *)(source->bytes +
       old_root->defaults.offset);
  new_defaults = new_root->defaults.count == 0 ? NULL :
      (const os_platform_default *)(candidate->bytes +
       new_root->defaults.offset);
  for (i = 0; i < old_device->default_count; i++)
    {
      const os_platform_default *old_item =
          &old_defaults[old_device->default_first + i];
      const os_platform_default *new_item =
          &new_defaults[new_device->default_first + i];
      if (old_item->device_id != new_item->device_id ||
          old_item->role != new_item->role ||
          old_item->option_binding_id != new_item->option_binding_id ||
          old_item->option_major != new_item->option_major ||
          old_item->option_minor != new_item->option_minor)
        {
          nxmutex_unlock(&g_snapshot_lock);
          return config_result(OS_OK, 0);
        }
      result = semantic_option_equal(source, old_item->option_offset,
          old_item->option_size, candidate, new_item->option_offset,
          new_item->option_size, &same);
      if (result.code != OS_OK || !same)
        {
          nxmutex_unlock(&g_snapshot_lock);
          return result;
        }
    }

  {
    const os_platform_alias *old_aliases =
        (const os_platform_alias *)(source->bytes + old_root->aliases.offset);
    const os_platform_alias *new_aliases =
        (const os_platform_alias *)(candidate->bytes + new_root->aliases.offset);
    uint32_t old_index = 0;
    uint32_t new_index = 0;
    while (true)
      {
        while (old_index < old_root->aliases.count &&
               old_aliases[old_index].device_id != device_id) old_index++;
        while (new_index < new_root->aliases.count &&
               new_aliases[new_index].device_id != device_id) new_index++;
        if (old_index == old_root->aliases.count ||
            new_index == new_root->aliases.count)
          {
            if (old_index != old_root->aliases.count ||
                new_index != new_root->aliases.count)
              {
                nxmutex_unlock(&g_snapshot_lock);
                return config_result(OS_OK, 0);
              }

            break;
          }

        if (old_aliases[old_index].device_id !=
                new_aliases[new_index].device_id ||
            !semantic_string_equal(source, old_aliases[old_index].path,
                candidate, new_aliases[new_index].path))
          {
            nxmutex_unlock(&g_snapshot_lock);
            return config_result(OS_OK, 0);
          }

        old_index++;
        new_index++;
      }
  }

  *equal = true;
  nxmutex_unlock(&g_snapshot_lock);
  return config_result(OS_OK, 0);
}
