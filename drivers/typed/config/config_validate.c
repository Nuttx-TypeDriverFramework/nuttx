/* Source-independent structural validation before option decoders run. */
#include <nuttx/typed/resource.h>
#include <nuttx/kmalloc.h>
#include <generated/typed/product_profile.h>

#include <stdint.h>
#include <string.h>

#include "internal.h"

static os_result invalid(uint32_t detail)
{
  os_result result = { OS_CONFIG_CONFLICT, OS_DOMAIN_PLATFORM, 0, detail };
  return result;
}

static os_result ok(void)
{
  os_result result = { OS_OK, OS_DOMAIN_PLATFORM, 0, 0 };
  return result;
}

static bool utf8_ok(const uint8_t *value, uint32_t length)
{
  uint32_t i = 0;
  while (i < length)
    {
      uint8_t lead = value[i++];
      uint32_t code;
      uint32_t trailing;
      uint32_t j;
      if (lead < 0x80)
        {
          continue;
        }
      else if (lead >= 0xc2 && lead <= 0xdf)
        {
          code = lead & 0x1f;
          trailing = 1;
        }
      else if (lead >= 0xe0 && lead <= 0xef)
        {
          code = lead & 0x0f;
          trailing = 2;
        }
      else if (lead >= 0xf0 && lead <= 0xf4)
        {
          code = lead & 0x07;
          trailing = 3;
        }
      else
        {
          return false;
        }

      if (trailing > length - i)
        {
          return false;
        }

      for (j = 0; j < trailing; j++)
        {
          uint8_t continuation = value[i++];
          if ((continuation & 0xc0) != 0x80)
            {
              return false;
            }
          code = (code << 6) | (continuation & 0x3f);
        }

      if ((trailing == 1 && code < 0x80) ||
          (trailing == 2 && code < 0x800) ||
          (trailing == 3 && code < 0x10000) ||
          (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff)
        {
          return false;
        }
    }

  return true;
}

static bool string_ok(const uint8_t *bytes,
                      const os_platform_description *root,
                      os_platform_string value, bool required)
{
  uint64_t end;
  uint64_t table_end;
  uint32_t i;
  if (value.offset == 0 && value.length == 0)
    {
      return !required;
    }

  table_end = (uint64_t)root->strings.offset + root->strings.count;
  end = (uint64_t)value.offset + value.length;
  if (value.length == 0 || value.offset < root->strings.offset ||
      end >= table_end || bytes[end] != 0 ||
      (value.offset != root->strings.offset && bytes[value.offset - 1] != 0))
    {
      return false;
    }

  for (i = 0; i < value.length; i++)
    {
      if (bytes[value.offset + i] == 0)
        {
          return false;
        }
    }

  return utf8_ok(bytes + value.offset, value.length);
}

static bool string_table_ok(const uint8_t *bytes,
                            const os_platform_description *root)
{
  uint64_t cursor = root->strings.offset;
  uint64_t end = cursor + root->strings.count;
  if (root->strings.count == 0)
    {
      return true;
    }

  while (cursor < end)
    {
      uint64_t start = cursor;
      while (cursor < end && bytes[cursor] != 0)
        {
          cursor++;
        }
      if (cursor == end || !utf8_ok(bytes + start, (uint32_t)(cursor - start)))
        {
          return false;
        }
      cursor++;
    }

  return true;
}

static bool same_string(const uint8_t *bytes, os_platform_string left,
                        os_platform_string right)
{
  return left.length == right.length &&
         memcmp(bytes + left.offset, bytes + right.offset, left.length) == 0;
}

static bool has_device(const os_platform_device *devices, uint32_t count,
                       os_device_id id)
{
  uint32_t i;
  for (i = 0; i < count; i++)
    {
      if (devices[i].device_id == id)
        {
          return true;
        }
    }

  return false;
}

static bool has_resource(const os_platform_resource *resources, uint32_t count,
                         uint32_t kind, os_platform_id id)
{
  uint32_t i;
  for (i = 0; i < count; i++)
    {
      if (resources[i].kind == kind && resources[i].id == id)
        {
          return true;
        }
    }

  return false;
}

static int endpoint_index(const os_platform_device *devices,
                          uint32_t device_count,
                          const os_platform_resource *resources,
                          uint32_t resource_count, uint32_t kind,
                          os_platform_id resource_id, os_device_id device_id)
{
  uint32_t i;
  if (kind == 0)
    {
      for (i = 0; i < device_count; i++)
        {
          if (devices[i].device_id == device_id)
            {
              return (int)i;
            }
        }
    }
  else
    {
      for (i = 0; i < resource_count; i++)
        {
          if (resources[i].kind == kind && resources[i].id == resource_id)
            {
              return (int)(device_count + i);
            }
        }
    }

  return -1;
}

static os_result graph_acyclic(const os_platform_device *devices,
                          uint32_t device_count,
                          const os_platform_resource *resources,
                          uint32_t resource_count,
                          const os_platform_resource_ref *refs,
                          uint32_t ref_count,
                          const os_platform_dependency *edges,
                          uint32_t edge_count)
{
  uint32_t total;
  uint32_t *scratch;
  uint32_t *indegree;
  uint32_t *queue;
  uint32_t front = 0;
  uint32_t back = 0;
  uint32_t i;
  if ((uint64_t)device_count + resource_count > INT32_MAX)
    {
      return invalid(7);
    }

  total = device_count + resource_count;
  if (total == 0)
    {
      return ok();
    }

  if ((uint64_t)total * 2 * sizeof(uint32_t) >
      OS_CFG_PLATFORM_PARSER_BYTES)
    {
      return invalid(7);
    }

  scratch = kmm_zalloc((size_t)total * 2 * sizeof(uint32_t));
  if (scratch == NULL)
    {
      os_result result = { OS_NO_MEMORY, OS_DOMAIN_PLATFORM, 0, 7 };
      return result;
    }

  indegree = scratch;
  queue = scratch + total;
  for (i = 0; i < device_count; i++)
    {
      if (devices[i].parent_device_id != 0)
        {
          indegree[i]++;
        }
    }

  for (i = 0; i < resource_count; i++)
    {
      if (resources[i].provider_device_id != 0)
        {
          indegree[device_count + i]++;
        }
    }

  for (i = 0; i < ref_count; i++)
    {
      int consumer = endpoint_index(devices, device_count, resources,
          resource_count, 0, 0, refs[i].device_id);
      if (consumer < 0)
        {
          kmm_free(scratch);
          return invalid(2);
        }
      indegree[consumer]++;
    }

  for (i = 0; i < edge_count; i++)
    {
      int consumer = endpoint_index(devices, device_count, resources,
          resource_count, edges[i].consumer_kind,
          edges[i].consumer_resource_id, edges[i].consumer_device_id);
      if (consumer < 0)
        {
          kmm_free(scratch);
          return invalid(2);
        }
      indegree[consumer]++;
    }

  for (i = 0; i < total; i++)
    {
      if (indegree[i] == 0)
        {
          queue[back++] = i;
        }
    }

  while (front < back)
    {
      uint32_t ready = queue[front++];
      for (i = 0; i < device_count; i++)
        {
          if (devices[i].parent_device_id != 0 &&
              endpoint_index(devices, device_count, resources,
                  resource_count, 0, 0,
                  devices[i].parent_device_id) == (int)ready &&
              --indegree[i] == 0)
            {
              queue[back++] = i;
            }
        }
      for (i = 0; i < resource_count; i++)
        {
          if (resources[i].provider_device_id != 0 &&
              endpoint_index(devices, device_count, resources,
                  resource_count, 0, 0,
                  resources[i].provider_device_id) == (int)ready &&
              --indegree[device_count + i] == 0)
            {
              queue[back++] = device_count + i;
            }
        }
      for (i = 0; i < ref_count; i++)
        {
          int provider = endpoint_index(devices, device_count, resources,
              resource_count, refs[i].kind, refs[i].resource_id, 0);
          if (provider == (int)ready)
            {
              int consumer = endpoint_index(devices, device_count,
                  resources, resource_count, 0, 0, refs[i].device_id);
              if (--indegree[consumer] == 0)
                {
                  queue[back++] = (uint32_t)consumer;
                }
            }
        }
      for (i = 0; i < edge_count; i++)
        {
          int provider = endpoint_index(devices, device_count, resources,
              resource_count, edges[i].provider_kind,
              edges[i].provider_resource_id, edges[i].provider_device_id);
          if (provider == (int)ready)
            {
              int consumer = endpoint_index(devices, device_count,
                  resources, resource_count, edges[i].consumer_kind,
                  edges[i].consumer_resource_id, edges[i].consumer_device_id);
              if (--indegree[consumer] == 0)
                {
                  queue[back++] = (uint32_t)consumer;
                }
            }
        }
    }

  kmm_free(scratch);
  return front == total ? ok() : invalid(3);
}

os_result os_typed_config_validate_image(
    const struct os_typed_config_image *image)
{
  const os_platform_description *root;
  const os_platform_device *devices;
  const os_platform_resource *resources;
  const os_platform_resource_ref *refs;
  const os_platform_dependency *dependencies;
  const os_platform_alias *aliases;
  const os_platform_default *defaults;
  uint32_t i;
  uint32_t j;

  if (image == NULL || !image->bounded || image->bytes == NULL ||
      image->length < sizeof(os_platform_description))
    {
      os_result result = { OS_INVALID_ARGUMENT, OS_DOMAIN_PLATFORM, 0, 1 };
      return result;
    }

  root = (const os_platform_description *)image->bytes;
  if (root->devices.count > OS_CFG_CORE_STATIC_DEVICES ||
      root->resources.count > OS_CFG_RESOURCES_NODES ||
      root->dependencies.count > OS_CFG_RESOURCES_EDGES ||
      !string_table_ok(image->bytes, root))
    {
      return invalid(7);
    }

  devices = (const os_platform_device *)(image->bytes + root->devices.offset);
  resources = (const os_platform_resource *)(image->bytes + root->resources.offset);
  refs = (const os_platform_resource_ref *)(image->bytes + root->resource_refs.offset);
  dependencies = (const os_platform_dependency *)(image->bytes + root->dependencies.offset);
  aliases = (const os_platform_alias *)(image->bytes + root->aliases.offset);
  defaults = (const os_platform_default *)(image->bytes + root->defaults.offset);

  for (i = 0; i < root->devices.count; i++)
    {
      const os_platform_device *device = &devices[i];
      if (device->device_id == 0 || device->device_id >> 63 != 0 ||
          device->descriptor_id == 0 || device->descriptor_id > 0x7fffffffu ||
          device->descriptor_reserved != 0 || device->enabled > 1 ||
          !string_ok(image->bytes, root, device->path, true) ||
          !string_ok(image->bytes, root, device->compatible, true) ||
          image->bytes[device->path.offset] != '/' ||
          (device->parent_device_id != 0 &&
           !has_device(devices, root->devices.count, device->parent_device_id)) ||
          device->parent_device_id == device->device_id ||
          device->resource_first > root->resource_refs.count ||
          device->resource_count > root->resource_refs.count -
                                   device->resource_first ||
          device->default_first > root->defaults.count ||
          device->default_count > root->defaults.count -
                                  device->default_first)
        {
          return invalid(2);
        }

      for (j = 0; j < i; j++)
        {
          if (devices[j].device_id == device->device_id ||
              devices[j].descriptor_id == device->descriptor_id ||
              same_string(image->bytes, devices[j].path, device->path))
            {
              return invalid(2);
            }
        }

      {
        os_device_id parent = device->parent_device_id;
        uint32_t hops = 0;
        while (parent != 0)
          {
            uint32_t k;
            if (++hops > root->devices.count)
              {
                return invalid(3);
              }
            for (k = 0; k < root->devices.count; k++)
              {
                if (devices[k].device_id == parent)
                  {
                    parent = devices[k].parent_device_id;
                    break;
                  }
              }
            if (k == root->devices.count)
              {
                return invalid(2);
              }
          }
      }
    }

  for (i = 0; i < root->resources.count; i++)
    {
      const os_platform_resource *resource = &resources[i];
      if (resource->id == 0 || resource->kind < OS_RESOURCE_CLOCK ||
          resource->kind > OS_RESOURCE_REGULATOR || resource->reserved != 0 ||
          (resource->option_binding_id == 0 ?
              (resource->option_offset != 0 || resource->option_size != 0 ||
               resource->option_major != 0 || resource->option_minor != 0) :
              (resource->option_size == 0 ||
               resource->option_offset < root->option_bytes.offset ||
               (uint64_t)resource->option_offset + resource->option_size >
                   (uint64_t)root->option_bytes.offset +
                   root->option_bytes.count)) ||
          (resource->provider_device_id != 0 &&
           !has_device(devices, root->devices.count,
                       resource->provider_device_id)))
        {
          return invalid(2);
        }

      for (j = 0; j < i; j++)
        {
          if (resources[j].kind == resource->kind &&
              resources[j].id == resource->id)
            {
              return invalid(2);
            }
        }
    }

  for (i = 0; i < root->resource_refs.count; i++)
    {
      if (!has_device(devices, root->devices.count, refs[i].device_id) ||
          !has_resource(resources, root->resources.count, refs[i].kind,
                        refs[i].resource_id))
        {
          return invalid(2);
        }
    }

  for (i = 0; i < root->devices.count; i++)
    {
      for (j = 0; j < devices[i].resource_count; j++)
        {
          if (refs[devices[i].resource_first + j].device_id !=
              devices[i].device_id)
            {
              return invalid(2);
            }
        }
    }

  for (i = 0; i < root->dependencies.count; i++)
    {
      const os_platform_dependency *edge = &dependencies[i];
      if (edge->flags != 0 ||
          (edge->consumer_kind == 0 ?
              (edge->consumer_resource_id != 0 ||
               !has_device(devices, root->devices.count,
                           edge->consumer_device_id)) :
              (edge->consumer_device_id != 0 ||
               !has_resource(resources, root->resources.count,
                             edge->consumer_kind,
                             edge->consumer_resource_id))) ||
          (edge->provider_kind == 0 ?
              (edge->provider_resource_id != 0 ||
               !has_device(devices, root->devices.count,
                           edge->provider_device_id)) :
              (edge->provider_device_id != 0 ||
               !has_resource(resources, root->resources.count,
                             edge->provider_kind,
                             edge->provider_resource_id))))
        {
          return invalid(2);
        }
    }

  for (i = 0; i < root->aliases.count; i++)
    {
      if (!has_device(devices, root->devices.count, aliases[i].device_id) ||
          !string_ok(image->bytes, root, aliases[i].path, true) ||
          image->bytes[aliases[i].path.offset] != '/')
        {
          return invalid(2);
        }

      for (j = 0; j < root->devices.count; j++)
        {
          if (same_string(image->bytes, aliases[i].path, devices[j].path))
            {
              return invalid(2);
            }
        }

      for (j = 0; j < i; j++)
        {
          if (same_string(image->bytes, aliases[i].path, aliases[j].path))
            {
              return invalid(2);
            }
        }
    }

  for (i = 0; i < root->defaults.count; i++)
    {
      if (!has_device(devices, root->devices.count, defaults[i].device_id) ||
          defaults[i].option_binding_id == 0 || defaults[i].option_size == 0 ||
          defaults[i].reserved != 0 ||
          defaults[i].option_offset < root->option_bytes.offset ||
          (uint64_t)defaults[i].option_offset + defaults[i].option_size >
          (uint64_t)root->option_bytes.offset + root->option_bytes.count)
        {
          return invalid(2);
        }
      for (j = 0; j < i; j++)
        {
          if (defaults[j].device_id == defaults[i].device_id &&
              defaults[j].option_binding_id ==
                  defaults[i].option_binding_id &&
              defaults[j].role == defaults[i].role)
            {
              return invalid(2);
            }
        }
    }
  for (i = 0; i < root->devices.count; i++)
    {
      for (j = 0; j < devices[i].default_count; j++)
        {
          if (defaults[devices[i].default_first + j].device_id !=
              devices[i].device_id)
            {
              return invalid(2);
            }
        }
    }

  {
    os_result cycle = graph_acyclic(devices, root->devices.count, resources,
        root->resources.count, refs, root->resource_refs.count,
        dependencies, root->dependencies.count);
    if (cycle.code != OS_OK)
      {
        return cycle;
      }
  }

  return ok();
}
