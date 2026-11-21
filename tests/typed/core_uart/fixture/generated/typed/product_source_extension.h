/* Generated from the selected module.json and package/core C schema. */
#ifndef __GENERATED_PRODUCT_SOURCE_EXTENSION_H
#define __GENERATED_PRODUCT_SOURCE_EXTENSION_H

#include <nuttx/typed/platform.h>
#include <generated/typed/typed_source_projection.h>



struct os_typed_source_catalog_view;
struct os_compiled_interface_entry;
struct os_compiled_interface_template_index;

os_result os_typed_product_binding_get(uint32_t binding_id,
                                       os_platform_binding_entry *out);
os_result os_typed_product_catalog_for_binding(uint32_t binding_id,
    const struct os_typed_source_catalog_view **out);
os_result os_typed_product_parent_constraint_get(uint32_t binding_id,
    uint32_t *out_family, uint32_t *out_binding, uint32_t *out_role);
const struct os_compiled_interface_entry *
os_typed_product_interface_entries(uint32_t *count);
const struct os_compiled_interface_template_index *
os_typed_product_interface_template_indices(uint32_t *count);


#endif
