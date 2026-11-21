/* Exact byte extent and physical span checks precede canonical decode. */
#include <nuttx/kmalloc.h>
#include <generated/typed/product_profile.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "internal.h"

struct span_rule
{
  size_t root_offset;
  uint32_t stride;
  uint32_t alignment;
};

static const struct span_rule g_rules[] =
{
  { offsetof(os_platform_description, strings), 1, 1 },
  { offsetof(os_platform_description, cpus), sizeof(os_platform_cpu), 8 },
  { offsetof(os_platform_description, devices), sizeof(os_platform_device), 8 },
  { offsetof(os_platform_description, clocks), sizeof(os_clock_switch_plan), 8 },
  { offsetof(os_platform_description, clock_outputs), sizeof(os_clock_output_desc), 8 },
  { offsetof(os_platform_description, resources), sizeof(os_platform_resource), 8 },
  { offsetof(os_platform_description, resource_refs), sizeof(os_platform_resource_ref), 8 },
  { offsetof(os_platform_description, dependencies), sizeof(os_platform_dependency), 8 },
  { offsetof(os_platform_description, aliases), sizeof(os_platform_alias), 8 },
  { offsetof(os_platform_description, defaults), sizeof(os_platform_default), 8 },
  { offsetof(os_platform_description, option_bytes), 1, 1 },
  { offsetof(os_platform_description, memory_intents), sizeof(os_platform_memory_intent), 8 },
  { offsetof(os_platform_description, placements), sizeof(os_platform_placement), 8 },
  { offsetof(os_platform_description, external_memories), sizeof(os_platform_external_memory), 8 },
  { offsetof(os_platform_description, boot_actions), sizeof(os_platform_boot_action), 8 }
};

static os_result config_result(uint32_t code, uint32_t detail)
{
  os_result result = { code, OS_DOMAIN_PLATFORM, 0, detail };
  return result;
}

os_result os_typed_config_bound_static(const os_platform_description *description,
                                       uint32_t byte_length,
                                       struct os_typed_config_image *out)
{
  os_platform_description root;
  uint64_t starts[sizeof(g_rules) / sizeof(g_rules[0])];
  uint64_t ends[sizeof(g_rules) / sizeof(g_rules[0])];
  size_t i;
  size_t j;
  uint8_t *copy;

  if (out == NULL)
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  out->bytes = NULL;
  out->length = 0;
  out->bounded = false;
  if (description == NULL || byte_length < sizeof(root))
    {
      return config_result(OS_INVALID_ARGUMENT, 1);
    }

  memcpy(&root, description, sizeof(root));
  if (root.abi.abi_size != sizeof(root) || root.abi.abi_major != 1 ||
      root.abi.abi_minor != 0 || root.schema_id != 1 ||
      root.total_size < sizeof(root) || root.total_size > byte_length ||
      root.total_size > OS_CFG_PLATFORM_SNAPSHOT_BYTES ||
      root.product_id == 0 || root.revision == 0 || root.flags != 0 ||
      root.reserved != 0)
    {
      return config_result(OS_CONFIG_CONFLICT, 1);
    }

  for (i = 0; i < sizeof(g_rules) / sizeof(g_rules[0]); i++)
    {
      os_platform_span span;
      uint64_t size;

      memcpy(&span, (const uint8_t *)&root + g_rules[i].root_offset,
             sizeof(span));
      if (span.count == 0)
        {
          if (span.offset != 0)
            {
              return config_result(OS_CONFIG_CONFLICT, 1);
            }

          starts[i] = ends[i] = 0;
          continue;
        }

      size = (uint64_t)span.count * g_rules[i].stride;
      if (span.offset < sizeof(root) ||
          span.offset % g_rules[i].alignment != 0 ||
          size > root.total_size ||
          (uint64_t)span.offset + size > root.total_size)
        {
          return config_result(OS_CONFIG_CONFLICT, 1);
        }

      starts[i] = span.offset;
      ends[i] = (uint64_t)span.offset + size;
      for (j = 0; j < i; j++)
        {
          if (starts[j] != ends[j] && starts[i] < ends[j] &&
              starts[j] < ends[i])
            {
              return config_result(OS_CONFIG_CONFLICT, 1);
            }
        }
    }

  /* Layout extent is now bounded; semantic references are checked by decode. */
  copy = kmm_malloc(root.total_size);
  if (copy == NULL)
    {
      return config_result(OS_NO_MEMORY, 7);
    }

  memcpy(copy, description, root.total_size);
  out->bytes = copy;
  out->length = root.total_size;
  out->bounded = true;
  return config_result(OS_OK, 0);
}

void os_typed_config_image_release(struct os_typed_config_image *image)
{
  if (image != NULL)
    {
      kmm_free(image->bytes);
      image->bytes = NULL;
      image->length = 0;
      image->bounded = false;
    }
}
