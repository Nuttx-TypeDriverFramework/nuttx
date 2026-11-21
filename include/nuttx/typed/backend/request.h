/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_REQUEST_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_REQUEST_H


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

typedef void (*os_backend_drain_resume)(void *context);

os_result os_backend_request_release_on_drain(os_request **owned_parent, os_backend_drain_resume resume, void *context);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
