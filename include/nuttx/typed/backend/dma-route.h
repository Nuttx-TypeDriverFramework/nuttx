/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_DMA_ROUTE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_DMA_ROUTE_H

#include <stdbool.h>
typedef struct os_dma_channel_info os_dma_channel_info;
typedef struct os_dma_route_backend_ops os_dma_route_backend_ops;
typedef struct os_dma_route_options os_dma_route_options;

#include <nuttx/typed/memory.h>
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

typedef struct os_dma_route_backend_ops { os_abi_header abi; os_result (*reserve)(void *context, const os_dma_route_options *selected, uint32_t constraint_index, os_epoch epoch, os_dma_channel_info *out_info, void **out_token); os_result (*observe_idle)(void *context, void *token, bool *out_idle); os_result (*release)(void *context, void *token); } os_dma_route_backend_ops;

os_result os_dma_route_provider_register(os_resource_id channel_group, const os_dma_route_backend_ops *ops, void *context);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
