/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_RESOURCE_H
#define __INCLUDE_NUTTX_TYPED_RESOURCE_H

typedef struct os_provider os_provider;
typedef struct os_provider_lifecycle_ops os_provider_lifecycle_ops;
typedef struct os_resource_claim os_resource_claim;
typedef struct os_resource_group os_resource_group;
typedef struct os_resource_group_description os_resource_group_description;
typedef struct os_resource_lease os_resource_lease;

#include <nuttx/typed/types.h>

#define OS_RESOURCE_BUS 8u
#define OS_RESOURCE_CLOCK 1u
#define OS_RESOURCE_DMA_ROUTE 6u
#define OS_RESOURCE_IRQ 5u
#define OS_RESOURCE_MEMORY_DOMAIN 7u
#define OS_RESOURCE_PIN_STATE 4u
#define OS_RESOURCE_POWER 3u
#define OS_RESOURCE_REGULATOR 9u
#define OS_RESOURCE_RESET 2u
#define OS_RESOURCE_USE_RETENTION 2u
#define OS_RESOURCE_USE_RUN 1u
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

typedef struct os_provider os_provider;
typedef struct os_provider_lifecycle_ops { os_abi_header abi; os_result (*initialize)(os_provider *provider); os_result (*enable)(os_provider *provider); os_result (*disable)(os_provider *provider); os_result (*shutdown)(os_provider *provider); } os_provider_lifecycle_ops;
typedef struct os_resource_claim { os_abi_header abi; os_device_id consumer; os_epoch epoch; os_resource_key resource; uint32_t use; uint32_t constraint_index; } os_resource_claim;
typedef struct os_resource_group os_resource_group;
typedef struct os_resource_group_description { os_abi_header abi; const os_resource_claim *claims; uint32_t claim_count; uint32_t reserved2; } os_resource_group_description;
typedef struct os_resource_lease os_resource_lease;

os_result os_resource_group_acquire( const os_resource_group_description *description, os_deadline deadline, os_resource_group **out);
os_result os_resource_group_release(os_resource_group *group);
os_result os_resource_lease_acquire(const os_resource_claim *claim, os_deadline deadline, os_resource_lease **out);
os_result os_resource_lease_release(os_resource_lease *lease);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
