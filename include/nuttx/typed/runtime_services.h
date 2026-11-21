/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_RUNTIME_SERVICES_H
#define __INCLUDE_NUTTX_TYPED_RUNTIME_SERVICES_H

typedef struct os_runtime_service_cookie os_runtime_service_cookie;
typedef struct os_runtime_service_desc os_runtime_service_desc;
typedef struct os_runtime_service_ops os_runtime_service_ops;
typedef struct os_runtime_service_options os_runtime_service_options;
typedef struct os_runtime_service_result os_runtime_service_result;
typedef struct os_runtime_service_transition os_runtime_service_transition;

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

typedef struct os_runtime_service_cookie os_runtime_service_cookie;
typedef uint32_t os_runtime_service_id;
typedef struct os_runtime_service_desc { os_abi_header abi; os_runtime_service_id service_id; uint32_t kind; const os_device_id *consumers; uint32_t consumer_count; uint32_t capabilities; uint32_t reserved; } os_runtime_service_desc;
typedef struct os_runtime_service_ops { os_abi_header abi; os_result (*prepare)(void *context, const os_runtime_service_options *options, os_runtime_service_cookie **out); os_result (*freeze)(void *context, os_runtime_service_cookie *cookie, os_deadline deadline); os_result (*commit)(void *context, os_runtime_service_cookie *cookie, os_epoch applied_epoch); os_result (*restore)(void *context, os_runtime_service_cookie *cookie, os_epoch actual_epoch); os_result (*release)(void *context, os_runtime_service_cookie *cookie); } os_runtime_service_ops;
typedef struct os_runtime_service_options { os_abi_header abi; os_epoch source_epoch; const os_device_id *affected_devices; uint32_t affected_count; uint32_t action; os_deadline deadline; } os_runtime_service_options;
typedef struct os_runtime_service_result { os_abi_header abi; os_result result; os_epoch effective_epoch; os_runtime_service_id failed_service; uint32_t phase; } os_runtime_service_result;
typedef struct os_runtime_service_transition os_runtime_service_transition;

os_result os_runtime_service_register(const os_runtime_service_desc *desc, const os_runtime_service_ops *ops, void *context);
os_result os_runtime_services_commit(os_runtime_service_transition *transition, os_epoch applied_epoch, os_runtime_service_result *out);
os_result os_runtime_services_freeze(os_runtime_service_transition *transition, os_deadline deadline, os_runtime_service_result *out);
os_result os_runtime_services_prepare(const os_runtime_service_options *options, os_runtime_service_transition **out);
os_result os_runtime_services_release(os_runtime_service_transition *transition);
os_result os_runtime_services_restore(os_runtime_service_transition *transition, os_epoch actual_epoch, os_runtime_service_result *out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
