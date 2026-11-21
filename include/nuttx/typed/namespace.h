/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_NAMESPACE_H
#define __INCLUDE_NUTTX_TYPED_NAMESPACE_H

typedef struct os_device_interface_info os_device_interface_info;
typedef struct os_namespace_entry os_namespace_entry;
typedef struct os_namespace_enum os_namespace_enum;
typedef struct os_namespace_enum_options os_namespace_enum_options;

#include <nuttx/typed/device.h>
#include <nuttx/typed/types.h>

#define OS_NAMESPACE_NODE_ALIAS 4u
#define OS_NAMESPACE_NODE_DIRECTORY 1u
#define OS_NAMESPACE_NODE_FILE 2u
#define OS_NAMESPACE_NODE_TYPED_DEVICE 3u
#ifdef __cplusplus
extern "C" {
#define OS_TYPED_HEADER_ASSERT(e, m) static_assert(e, m)
#define OS_TYPED_HEADER_ALIGNOF(t) alignof(t)
#define OS_TYPED_HEADER_ALIGNAS(n) alignas(n)
#else
#define OS_TYPED_HEADER_ASSERT(e, m) _Static_assert(e, m)
#define OS_TYPED_HEADER_ALIGNOF(t) _Alignof(t)
#define OS_TYPED_HEADER_ALIGNAS(n) _Alignas(n)
#endif

typedef struct os_namespace_entry { os_abi_header abi; os_device_id device_id; uint64_t generation; os_epoch snapshot_epoch; uint32_t node_kind; uint16_t state; uint16_t family_domain; uint32_t interface_count; uint32_t reserved; char name[256]; char path[256]; } os_namespace_entry;
typedef struct os_namespace_enum os_namespace_enum;
typedef struct os_namespace_enum_options { os_abi_header abi; uint32_t maximum_entries; uint32_t reserved; } os_namespace_enum_options;

os_result os_namespace_close_enum(os_namespace_enum *cursor);
os_result os_namespace_enum_get_interface(os_namespace_enum *cursor, uint32_t index, os_device_interface_info *out);
os_result os_namespace_enum_release(os_namespace_enum *cursor);
os_result os_namespace_open_enum(const char *directory, const os_namespace_enum_options *options, os_namespace_enum **out);
os_result os_namespace_read_next(os_namespace_enum *cursor, os_namespace_entry *out, uint32_t *out_has_entry);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
