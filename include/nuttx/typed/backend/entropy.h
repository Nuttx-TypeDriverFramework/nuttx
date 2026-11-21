/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_ENTROPY_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_ENTROPY_H

typedef struct os_entropy_backend_ops os_entropy_backend_ops;
typedef struct os_entropy_capabilities os_entropy_capabilities;
typedef struct os_entropy_state os_entropy_state;

#include <nuttx/typed/entropy.h>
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

typedef struct os_entropy_backend_ops { os_abi_header abi; os_result (*get_capabilities)(void *, os_entropy_capabilities *); os_result (*get_state)(void *, os_entropy_state *); os_result (*start)(void *); os_result (*read_word)(void *, uint32_t *word, uint64_t *health_generation); os_result (*quiesce)(void *, os_deadline); } os_entropy_backend_ops;

os_result os_entropy_backend_register(os_descriptor_id, const os_entropy_backend_ops *, void *);
os_result os_entropy_backend_report_state(os_descriptor_id, const os_entropy_state *);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
