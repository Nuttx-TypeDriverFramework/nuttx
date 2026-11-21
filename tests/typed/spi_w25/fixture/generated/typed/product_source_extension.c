/* Generated from the selected core interface manifest. */
#include <generated/typed/product_source_extension.h>
#include <drivers/typed/core/internal.h>

static os_result product_result(uint32_t code)
{
  os_result result = { code, OS_DOMAIN_PLATFORM, 0u, 0u };
  return result;
}
os_result os_typed_product_binding_get(uint32_t binding_id,
                                       os_platform_binding_entry *out)
{
  (void)binding_id;
  return product_result(out == NULL ? OS_INVALID_ARGUMENT : OS_NOT_FOUND);
}
os_result os_typed_product_catalog_for_binding(uint32_t binding_id,
    const struct os_typed_source_catalog_view **out)
{
  (void)binding_id;
  return product_result(out == NULL ? OS_INVALID_ARGUMENT : OS_NOT_FOUND);
}
os_result os_typed_product_parent_constraint_get(uint32_t binding_id,
    uint32_t *out_family, uint32_t *out_binding, uint32_t *out_role)
{
  (void)binding_id;
  return product_result(out_family == NULL || out_binding == NULL ||
                        out_role == NULL ? OS_INVALID_ARGUMENT : OS_NOT_FOUND);
}
static const struct os_compiled_interface_entry product_interfaces[] =
{
  { { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x02 } }, 1u, 0u, 2u, 268435969u, 1u, 65538u, 1u, 0u, 1292u, 11u, 268435969u },
  { { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x04 } }, 1u, 0u, 4u, 65540u, 1u, 65540u, 1u, 0u, 2003u, 13u, 65540u },
};
static const struct os_compiled_interface_template_index product_templates[] =
{
  { 11u, 65538u, 2u, 1u, 0u, 0u },
  { 11u, 268435969u, 2u, 1u, 0u, 1u },
  { 13u, 65540u, 4u, 1u, 1u, 1u },
};
const struct os_compiled_interface_entry *
os_typed_product_interface_entries(uint32_t *count)
{
  if (count != NULL)
    {
      *count = sizeof(product_interfaces) / sizeof(product_interfaces[0]);
    }
  return product_interfaces;
}
const struct os_compiled_interface_template_index *
os_typed_product_interface_template_indices(uint32_t *count)
{
  if (count != NULL)
    {
      *count = sizeof(product_templates) / sizeof(product_templates[0]);
    }
  return product_templates;
}
