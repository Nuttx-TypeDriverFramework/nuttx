/* Load creates an immutable candidate; no report, epoch or hardware action. */
#include <nuttx/typed/platform.h>
#include <nuttx/typed/platform_provider.h>
#include <nuttx/typed/resource.h>
#include <nuttx/typed/backend/soc_clock_binding.h>
#include <generated/typed/typed_source_projection.h>
#if defined(__has_include)
#  if __has_include(<generated/typed/product_source_extension.h>)
#    include <generated/typed/product_source_extension.h>
#    define OS_TYPED_PRODUCT_SOURCE_PRESENT 1
#  endif
#endif

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "internal.h"
#include "snapshot_layout.h"

static os_result load_result(uint32_t code, uint32_t detail)
{
  os_result result = { code, OS_DOMAIN_PLATFORM, 0, detail };
  return result;
}

static const struct os_typed_source_catalog_view g_core_catalog =
{
  os_typed_source_records, &os_typed_source_record_count,
  os_typed_source_fields, &os_typed_source_field_count,
  os_typed_source_roots, &os_typed_source_root_count,
  os_typed_generated_materialize, os_typed_generated_validate
};

const struct os_typed_source_catalog_view *os_typed_source_core_catalog(void)
{
  return &g_core_catalog;
}

os_result os_typed_source_catalog_for_binding(uint32_t binding_id,
    const struct os_typed_source_catalog_view **out)
{
  os_platform_binding_entry binding;
  uint32_t kind;
  uint16_t major;
  uint16_t minor;
  os_result result;
  if (binding_id == 0 || out == NULL)
    {
      return load_result(OS_INVALID_ARGUMENT, 1);
    }
  memset(&binding, 0, sizeof(binding));
  binding.abi.abi_size = sizeof(binding);
  binding.abi.abi_major = 1u;
  result = os_platform_binding_get(binding_id, &binding);
  if (result.code != OS_OK)
    {
      return result.code == OS_NOT_FOUND ?
          load_result(OS_UNSUPPORTED, binding_id) : result;
    }
  if (binding.binding_id != binding_id)
    {
      return load_result(OS_CONFIG_CONFLICT, 4);
    }
#ifdef OS_TYPED_PRODUCT_SOURCE_PRESENT
  result = os_typed_product_catalog_for_binding(binding_id, out);
  if (result.code == OS_OK)
    {
      const struct os_typed_source_root *root;
      if (*out == NULL || (*out)->record_count == NULL ||
          (*out)->field_count == NULL ||
          binding.projection_record_count == 0 ||
          binding.projection_field_count == 0 ||
          binding.projection_record_first > *(*out)->record_count ||
          binding.projection_record_count > *(*out)->record_count -
                                            binding.projection_record_first ||
          binding.projection_field_first > *(*out)->field_count ||
          binding.projection_field_count > *(*out)->field_count -
                                           binding.projection_field_first)
        {
          return load_result(OS_CONFIG_CONFLICT, binding_id);
        }
      root = os_typed_source_root_find_in(*out, binding_id,
                                           binding.option_kind);
      if (root == NULL || binding.binding_major != root->schema_major ||
          binding.binding_minor < root->schema_minor ||
          binding.record_size != root->view_size ||
          binding.record_alignment != root->view_alignment)
        {
          return load_result(OS_CONFIG_CONFLICT, binding_id);
        }
      return result;
    }
  if (result.code != OS_NOT_FOUND)
    {
      return result;
    }
#endif
  result = os_typed_generated_root_binding_info(binding_id, &kind,
                                                 &major, &minor);
  if (result.code != OS_OK)
    {
      return load_result(OS_UNSUPPORTED, binding_id);
    }
  *out = &g_core_catalog;
  return load_result(OS_OK, 0);
}

const struct os_typed_source_record *os_typed_source_record_find_in(
    const struct os_typed_source_catalog_view *catalog, os_typed_source_key key)
{
  uint32_t i;
  if (catalog == NULL || catalog->records == NULL ||
      catalog->record_count == NULL)
    {
      return NULL;
    }
  for (i = 0; i < *catalog->record_count; i++)
    {
      const struct os_typed_source_record *record = &catalog->records[i];
      if (record->namespace_binding_id == key.namespace_binding_id &&
          record->record_id == key.record_id)
        {
          return record;
        }
    }
  return NULL;
}

const struct os_typed_source_field *os_typed_source_field_at(
    const struct os_typed_source_catalog_view *catalog,
    const struct os_typed_source_record *record, uint32_t ordinal)
{
  uint32_t i;
  if (catalog == NULL || record == NULL || catalog->records == NULL ||
      catalog->fields == NULL || catalog->record_count == NULL ||
      catalog->field_count == NULL || ordinal >= record->field_count ||
      record->field_first > *catalog->field_count ||
      record->field_count > *catalog->field_count - record->field_first)
    {
      return NULL;
    }
  for (i = 0; i < *catalog->record_count; i++)
    {
      if (&catalog->records[i] == record)
        {
          return &catalog->fields[record->field_first + ordinal];
        }
    }
  return NULL;
}

const struct os_typed_source_root *os_typed_source_root_find_in(
    const struct os_typed_source_catalog_view *catalog,
    uint32_t binding_id, uint32_t option_kind)
{
  os_typed_source_key key;
  uint32_t i;
  if (catalog == NULL || catalog->root_count == NULL ||
      catalog->roots == NULL)
    {
      return NULL;
    }
  if (catalog == &g_core_catalog)
    {
      if (os_typed_generated_default_root(binding_id, option_kind,
                                          &key).code != OS_OK)
        {
          return NULL;
        }
    }
  else
    {
      key.namespace_binding_id = 0;
      key.record_id = 0;
    }
  for (i = 0; i < *catalog->root_count; i++)
    {
      const struct os_typed_source_root *root = &catalog->roots[i];
      if (root->option_kind == option_kind &&
          (root->binding_id == binding_id ||
           (catalog == &g_core_catalog &&
            root->namespace_binding_id == key.namespace_binding_id &&
            root->record_id == key.record_id)))
        {
          return root;
        }
    }
  return NULL;
}

static os_result validate_inline_roots(uint32_t binding_id,
    uint32_t expected_kind, const void *rows, uint32_t count,
    uint32_t stride)
{
  os_platform_binding_entry binding;
  const struct os_typed_source_catalog_view *catalog;
  const struct os_typed_source_root *root;
  os_typed_source_key key;
  uint32_t i;
  os_result result;
  if (count == 0)
    {
      return load_result(OS_OK, 0);
    }
  memset(&binding, 0, sizeof(binding));
  binding.abi.abi_size = sizeof(binding);
  binding.abi.abi_major = 1;
  result = os_platform_binding_get(binding_id, &binding);
  if (result.code != OS_OK)
    {
      return result;
    }
  result = os_typed_source_catalog_for_binding(binding_id, &catalog);
  if (result.code != OS_OK)
    {
      return result;
    }
  root = os_typed_source_root_find_in(catalog, binding_id, expected_kind);
  if (root == NULL || catalog->validate == NULL)
    {
      return load_result(OS_UNSUPPORTED, binding_id);
    }
  if (binding.binding_id != binding_id ||
      binding.option_kind != expected_kind ||
      binding.binding_major != root->schema_major ||
      binding.binding_minor < root->schema_minor)
    {
      return load_result(OS_VERSION_MISMATCH, 4);
    }
  key.namespace_binding_id = root->namespace_binding_id;
  key.record_id = root->record_id;
  for (i = 0; i < count; i++)
    {
      result = catalog->validate(binding_id, key,
          (const uint8_t *)rows + (size_t)i * stride, stride);
      if (result.code != OS_OK)
        {
          return result;
        }
    }
  return load_result(OS_OK, 0);
}

os_result os_typed_config_load_bounded_image(
    struct os_typed_config_image *image, os_platform_snapshot **out)
{
  os_platform_snapshot *snapshot = NULL;
  const os_platform_description *root;
  const os_platform_default *defaults;
  const os_platform_resource *resources;
  os_result result;
  uint32_t i;

  if (out == NULL)
    {
      return load_result(OS_INVALID_ARGUMENT, 1);
    }

  *out = NULL;
  result = os_typed_config_snapshot_create(image, &snapshot);
  if (result.code != OS_OK)
    {
      return result;
    }

  root = (const os_platform_description *)snapshot->bytes;
  defaults = root->defaults.count == 0 ? NULL :
      (const os_platform_default *)(snapshot->bytes + root->defaults.offset);
  resources = root->resources.count == 0 ? NULL :
      (const os_platform_resource *)(snapshot->bytes + root->resources.offset);
  for (i = 0; i < root->defaults.count; i++)
    {
      os_platform_binding_entry binding;
      const struct os_typed_source_catalog_view *catalog;
      const struct os_typed_source_root *source_root;
      os_typed_source_key key;
      const void *view = NULL;
      uint32_t view_bytes = 0;
      if ((defaults[i].option_binding_id & UINT32_C(0x80000000)) != 0)
        {
          os_platform_binding_options *options = NULL;
          os_clock_private_config *private_config = NULL;
          os_result released;
          result = os_platform_snapshot_get_binding_options(snapshot, i,
                                                              &options);
          if (result.code != OS_OK)
            {
              goto fail;
            }
          result = os_clock_private_config_decode(options,
                                                   &private_config);
          released = os_platform_binding_options_release(options);
          if (result.code != OS_OK || released.code != OS_OK)
            {
              if (private_config != NULL)
                {
                  os_result cleanup =
                      os_clock_private_config_release(private_config);
                  if (cleanup.code != OS_OK)
                    {
                      result = cleanup;
                      goto fail;
                    }
                }
              if (result.code == OS_OK)
                {
                  result = released;
                }
              goto fail;
            }
          result = os_typed_config_snapshot_clock_attach(snapshot, i,
                                                          private_config);
          if (result.code != OS_OK)
            {
              os_result cleanup =
                  os_clock_private_config_release(private_config);
              if (cleanup.code != OS_OK)
                {
                  result = cleanup;
                }
              goto fail;
            }
          continue;
        }
      memset(&binding, 0, sizeof(binding));
      binding.abi.abi_size = sizeof(binding);
      binding.abi.abi_major = 1;
      binding.abi.abi_minor = 0;
      result = os_platform_binding_get(defaults[i].option_binding_id,
                                       &binding);
      if (result.code != OS_OK)
        {
          goto fail;
        }
      result = os_typed_source_catalog_for_binding(binding.binding_id,
                                                   &catalog);
      if (result.code != OS_OK)
        {
          goto fail;
        }
      source_root = os_typed_source_root_find_in(catalog,
          binding.binding_id, OS_OPTION_KIND_DEVICE_DEFAULT);
      if (source_root == NULL)
        {
          result = load_result(OS_UNSUPPORTED, binding.binding_id);
          goto fail;
        }
      if (binding.binding_id != defaults[i].option_binding_id ||
          binding.option_kind != OS_OPTION_KIND_DEVICE_DEFAULT ||
          binding.binding_major != defaults[i].option_major ||
          defaults[i].option_minor > binding.binding_minor ||
          defaults[i].option_major != source_root->schema_major ||
          defaults[i].option_minor > source_root->schema_minor)
        {
          result = load_result(OS_VERSION_MISMATCH, 4);
          goto fail;
        }
      if (catalog->materialize == NULL || catalog->validate == NULL)
        {
          result = load_result(OS_UNSUPPORTED, binding.binding_id);
          goto fail;
        }
      key.namespace_binding_id = source_root->namespace_binding_id;
      key.record_id = source_root->record_id;
      result = catalog->materialize(
          binding.binding_id, key,
          snapshot->bytes + defaults[i].option_offset,
          defaults[i].option_size,
          os_typed_config_snapshot_arena_alloc, snapshot,
          &view, &view_bytes);
      if (result.code != OS_OK)
        {
          goto fail;
        }
      result = catalog->validate(binding.binding_id, key, view, view_bytes);
      if (result.code != OS_OK)
        {
          goto fail;
        }
      result = os_typed_config_snapshot_typed_store(snapshot, i,
          binding.binding_id, key, view, view_bytes);
      if (result.code != OS_OK)
        {
          goto fail;
        }
    }

  for (i = 0; i < root->resources.count; i++)
    {
      os_platform_binding_entry binding;
      const struct os_typed_source_catalog_view *catalog;
      const struct os_typed_source_root *source_root;
      os_typed_source_key key;
      const void *view = NULL;
      uint32_t view_bytes = 0;
      uint32_t expected_binding;
      if (resources[i].kind == OS_RESOURCE_CLOCK)
        {
          if (resources[i].option_binding_id != 0 ||
              resources[i].option_offset != 0 ||
              resources[i].option_size != 0)
            {
              result = load_result(OS_CONFIG_CONFLICT, 4);
              goto fail;
            }
          continue;
        }
      result = os_typed_generated_resource_binding(resources[i].kind,
                                                    &expected_binding);
      if (result.code != OS_OK)
        {
          goto fail;
        }
      if (resources[i].option_binding_id != expected_binding)
        {
          result = load_result(OS_CONFIG_CONFLICT, 4);
          goto fail;
        }
      memset(&binding, 0, sizeof(binding));
      binding.abi.abi_size = sizeof(binding);
      binding.abi.abi_major = 1;
      result = os_platform_binding_get(resources[i].option_binding_id,
                                       &binding);
      if (result.code != OS_OK)
        {
          goto fail;
        }
      result = os_typed_source_catalog_for_binding(binding.binding_id,
                                                   &catalog);
      if (result.code != OS_OK)
        {
          goto fail;
        }
      source_root = os_typed_source_root_find_in(catalog,
          binding.binding_id, OS_OPTION_KIND_RESOURCE);
      if (source_root == NULL)
        {
          result = load_result(OS_UNSUPPORTED, binding.binding_id);
          goto fail;
        }
      if (binding.binding_id != resources[i].option_binding_id ||
          binding.option_kind != OS_OPTION_KIND_RESOURCE ||
          binding.binding_major != resources[i].option_major ||
          resources[i].option_minor > binding.binding_minor ||
          resources[i].option_major != source_root->schema_major ||
          resources[i].option_minor > source_root->schema_minor)
        {
          result = load_result(OS_VERSION_MISMATCH, 4);
          goto fail;
        }
      if (resources[i].option_size == 0 ||
          resources[i].option_offset < root->option_bytes.offset ||
          (uint64_t)resources[i].option_offset + resources[i].option_size >
              (uint64_t)root->option_bytes.offset +
              root->option_bytes.count)
        {
          result = load_result(OS_CONFIG_CONFLICT, 4);
          goto fail;
        }
      if (catalog->materialize == NULL || catalog->validate == NULL)
        {
          result = load_result(OS_UNSUPPORTED, binding.binding_id);
          goto fail;
        }
      key.namespace_binding_id = source_root->namespace_binding_id;
      key.record_id = source_root->record_id;
      result = catalog->materialize(binding.binding_id, key,
          snapshot->bytes + resources[i].option_offset,
          resources[i].option_size,
          os_typed_config_snapshot_arena_alloc, snapshot,
          &view, &view_bytes);
      if (result.code != OS_OK)
        {
          goto fail;
        }
      result = catalog->validate(binding.binding_id, key, view, view_bytes);
      if (result.code != OS_OK)
        {
          goto fail;
        }
      result = os_typed_config_snapshot_resource_typed_store(snapshot, i,
          binding.binding_id, key, view, view_bytes);
      if (result.code != OS_OK)
        {
          goto fail;
        }
    }

  result = validate_inline_roots(OS_BINDING_CLOCK_PLAN,
      OS_OPTION_KIND_CLOCK_PLAN,
      root->clocks.count == 0 ? NULL :
      snapshot->bytes + root->clocks.offset,
      root->clocks.count, sizeof(os_clock_switch_plan));
  if (result.code != OS_OK)
    {
      goto fail;
    }
  {
    const os_clock_switch_plan *plans = root->clocks.count == 0 ? NULL :
        (const os_clock_switch_plan *)(snapshot->bytes +
                                       root->clocks.offset);
    for (i = 0; i < root->clocks.count; i++)
      {
        uint32_t j;
        if (plans[i].resource_id == 0 ||
            plans[i].output_first > root->clock_outputs.count ||
            plans[i].output_count > root->clock_outputs.count -
                                    plans[i].output_first)
          {
            result = load_result(OS_CONFIG_CONFLICT, 4);
            goto fail;
          }
        for (j = 0; j < i; j++)
          {
            if (plans[j].resource_id == plans[i].resource_id)
              {
                result = load_result(OS_CONFIG_CONFLICT, 4);
                goto fail;
              }
          }
      }
  }
  result = validate_inline_roots(OS_BINDING_CLOCK_OUTPUT,
      OS_OPTION_KIND_CLOCK_OUTPUT,
      root->clock_outputs.count == 0 ? NULL :
      snapshot->bytes + root->clock_outputs.offset,
      root->clock_outputs.count, sizeof(os_clock_output_desc));
  if (result.code != OS_OK)
    {
      goto fail;
    }
  {
    const os_clock_output_desc *outputs =
        root->clock_outputs.count == 0 ? NULL :
        (const os_clock_output_desc *)(snapshot->bytes +
                                       root->clock_outputs.offset);
    for (i = 0; i < root->clock_outputs.count; i++)
      {
        uint32_t j;
        if (outputs[i].output_id == 0)
          {
            result = load_result(OS_CONFIG_CONFLICT, 4);
            goto fail;
          }
        for (j = 0; j < i; j++)
          {
            if (outputs[j].output_id == outputs[i].output_id)
              {
                result = load_result(OS_CONFIG_CONFLICT, 4);
                goto fail;
              }
          }
      }
  }

  result = os_typed_config_snapshot_interfaces_build(snapshot);
  if (result.code != OS_OK)
    {
      goto fail;
    }
  result = os_typed_config_snapshot_seal(snapshot);
  if (result.code != OS_OK)
    {
      goto fail;
    }
  *out = snapshot;
  return result;

fail:
  {
    os_result released = os_platform_snapshot_release(snapshot);
    if (released.code != OS_OK)
      {
        return released;
      }
  }
  return result;
}

os_result os_platform_description_load_static(
    const os_platform_description *description, uint32_t byte_length,
    os_platform_snapshot **out)
{
  struct os_typed_config_image image;
  os_result result;
  if (out == NULL)
    {
      return load_result(OS_INVALID_ARGUMENT, 1);
    }
  *out = NULL;
  memset(&image, 0, sizeof(image));
  result = os_typed_config_bound_static(description, byte_length, &image);
  if (result.code == OS_OK)
    {
      result = os_typed_config_load_bounded_image(&image, out);
    }
  os_typed_config_image_release(&image);
  return result;
}
