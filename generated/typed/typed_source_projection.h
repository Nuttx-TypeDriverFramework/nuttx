/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __GENERATED_TYPED_SOURCE_PROJECTION_H
#define __GENERATED_TYPED_SOURCE_PROJECTION_H
#include <stdint.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/platform_provider.h>

typedef struct os_typed_pin_pair_view
{
  os_pin_state_descriptor active;
  uint32_t has_sleep;
  os_pin_state_descriptor sleep;
} os_typed_pin_pair_view;

typedef struct os_typed_source_key
{
  uint32_t namespace_binding_id;
  uint32_t record_id;
} os_typed_source_key;
typedef os_result (*os_typed_arena_alloc_fn)(void *context,
    uint32_t bytes, uint32_t alignment, void **out);

struct os_typed_source_field
{
  uint32_t field_id;
  uint32_t runtime_offset;
  uint32_t runtime_width;
  uint32_t canonical_offset;
  uint32_t canonical_width;
  uint32_t canonical_count_offset;
  uint32_t value_kind;
  uint32_t paired_count_field_id;
  uint32_t paired_count_runtime_offset;
  uint32_t element_namespace_binding_id;
  uint32_t element_record_id;
  uint32_t element_size;
  uint32_t element_alignment;
  uint32_t element_value_kind;
  const char *element_dtb_property;
  uint32_t array_length;
  uint32_t maximum_count;
  uint32_t pointer_class;
  uint32_t list_storage;
  uint32_t dtb_mode;
  const char *dtb_property;
  uint32_t must_zero;
  uint32_t presence_field_id;
  uint32_t present_value;
  uint32_t absent_all_zero;
  uint32_t span_base;
  uint32_t flags;
};

struct os_typed_source_record
{
  uint32_t namespace_binding_id;
  uint32_t record_id;
  uint32_t runtime_size;
  uint32_t runtime_alignment;
  uint32_t canonical_size;
  uint32_t canonical_alignment;
  uint32_t field_first;
  uint32_t field_count;
  uint32_t input_kind;
};

struct os_typed_source_root
{
  uint32_t namespace_binding_id;
  uint32_t record_id;
  uint32_t binding_id;
  uint32_t transport_local_id;
  uint32_t option_kind;
  uint16_t schema_major;
  uint16_t schema_minor;
  uint32_t view_size;
  uint32_t view_alignment;
  uint32_t selector_kind;
  uint32_t materialize_mode;
  uint32_t fixed_size_only;
};

struct os_typed_claim_role
{
  uint32_t binding_id;
  uint16_t schema_major;
  uint16_t schema_minor;
  uint32_t wire_role;
  uint32_t resource_kind;
  uint32_t phase;
  uint32_t claim_use;
  uint32_t constraint_source;
};

#define OS_TYPED_INPUT_ROOT 1u
#define OS_TYPED_INPUT_NESTED 2u
#define OS_TYPED_INPUT_PLATFORM_WIRE 3u
#define OS_TYPED_FIELD_REQUIRED 1u
#define OS_TYPED_FIELD_OPTIONAL 2u
#define OS_TYPED_FIELD_INPUT_DEFAULT 4u
#define OS_TYPED_LIST_OPTION_PAYLOAD 1u
#define OS_TYPED_LIST_SNAPSHOT_TABLE 2u
#define OS_TYPED_DTB_ABI 1u
#define OS_TYPED_DTB_DERIVED 2u
#define OS_TYPED_DTB_NODE 3u
#define OS_TYPED_DTB_PROPERTY 4u
#define OS_TYPED_VALUE_UNSIGNED 1u
#define OS_TYPED_VALUE_SIGNED 2u
#define OS_TYPED_VALUE_BOOL 3u
#define OS_TYPED_VALUE_ENUM 4u
#define OS_TYPED_VALUE_RECORD 5u
#define OS_TYPED_VALUE_FIXED_ARRAY 6u
#define OS_TYPED_VALUE_LIST 7u
#define OS_TYPED_VALUE_UTF8 8u
#define OS_TYPED_VALUE_COUNT_ALIAS 9u
#define OS_TYPED_VALUE_RUNTIME_ONLY 10u
#define OS_TYPED_POINTER_NONE 0u
#define OS_TYPED_POINTER_BORROWED 1u
#define OS_TYPED_POINTER_OWNED 2u
#define OS_TYPED_POINTER_OPAQUE_HANDLE 3u
#define OS_TYPED_POINTER_CONTEXT 4u
#define OS_TYPED_POINTER_FUNCTION 5u
#define OS_TYPED_POINTER_NESTED 6u
#define OS_TYPED_SPAN_RECORD 0u
#define OS_TYPED_SPAN_WHOLE_OPTION_BLOCK 1u
#define OS_TYPED_CLAIM_PHASE_SESSION 1u
#define OS_TYPED_CLAIM_PHASE_RX_PRODUCER 2u
#define OS_TYPED_CLAIM_PHASE_TX_REQUEST 3u
#define OS_TYPED_CLAIM_PHASE_PROVIDER_ACTIVE 4u
#define OS_TYPED_CLAIM_USE_RUN OS_RESOURCE_USE_RUN
#define OS_TYPED_CLAIM_USE_RETENTION OS_RESOURCE_USE_RETENTION
#define OS_TYPED_CLAIM_SOURCE_FRAME_TARGET 1u
#define OS_TYPED_CLAIM_SOURCE_DMA_SELECTED_POLICY 2u

extern const struct os_typed_source_record os_typed_source_records[];
extern const uint32_t os_typed_source_record_count;
extern const struct os_typed_source_field os_typed_source_fields[];
extern const uint32_t os_typed_source_field_count;
extern const struct os_typed_source_root os_typed_source_roots[];
extern const uint32_t os_typed_source_root_count;
extern const struct os_typed_claim_role os_typed_claim_roles[];
extern const uint32_t os_typed_claim_role_count;
const struct os_typed_claim_role *
os_typed_claim_role_find(uint32_t binding_id, uint32_t wire_role);
const struct os_typed_source_record *
os_typed_source_record_find(uint32_t namespace_binding_id, uint32_t record_id);
os_result os_typed_generated_default_root(uint32_t binding_id,
    uint32_t option_kind, os_typed_source_key *out_key);
os_result os_typed_generated_wire_table(const char *name,
    os_typed_source_key *out_key, uint32_t *out_root_span_offset);
os_result os_typed_generated_root_binding_info(uint32_t binding_id,
    uint32_t *out_option_kind, uint16_t *out_major,
    uint16_t *out_minor);
os_result os_typed_generated_resource_binding(uint32_t resource_kind,
    uint32_t *out_binding_id);
os_result os_typed_generated_materialize(uint32_t binding_id,
    os_typed_source_key key, const void *canonical_block,
    uint32_t byte_length, os_typed_arena_alloc_fn alloc,
    void *alloc_context, const void **out_view,
    uint32_t *out_view_bytes);
os_result os_typed_generated_validate(uint32_t binding_id,
    os_typed_source_key key, const void *view,
    uint32_t view_bytes);
os_result os_typed_generated_pin_state_view(const void *view,
    uint32_t view_bytes, uint32_t state,
    const os_pin_state_descriptor **out);
#endif
