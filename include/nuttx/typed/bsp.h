/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BSP_H
#define __INCLUDE_NUTTX_TYPED_BSP_H

typedef struct os_bsp_boot_ops os_bsp_boot_ops;

#include <nuttx/typed/types.h>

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

typedef struct os_bsp_boot_ops { os_abi_header abi; os_result (*initialize_internal_memory)(void *context); os_result (*register_providers)(void *context); os_result (*register_family_backends)(void *context); os_result (*initialize_boot_external_memory)(void *context, os_descriptor_id target, os_deadline deadline); } os_bsp_boot_ops;

os_result os_bsp_register_boot_ops(const os_bsp_boot_ops *ops, void *context);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
