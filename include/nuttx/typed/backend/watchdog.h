/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_WATCHDOG_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_WATCHDOG_H

typedef struct os_watchdog_backend_ops os_watchdog_backend_ops;
typedef struct os_watchdog_capabilities os_watchdog_capabilities;
typedef struct os_watchdog_config os_watchdog_config;
typedef struct os_watchdog_state os_watchdog_state;

#include <nuttx/typed/types.h>
#include <nuttx/typed/watchdog.h>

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

typedef struct os_watchdog_backend_ops { os_abi_header abi; os_result (*get_capabilities)(void *, os_watchdog_capabilities *); os_result (*get_state)(void *, os_watchdog_state *); os_result (*start)(void *, const os_watchdog_config *); os_result (*feed)(void *); os_result (*reconfigure)(void *, const os_watchdog_config *); os_result (*stop)(void *, os_deadline); } os_watchdog_backend_ops;

os_result os_watchdog_backend_register(os_descriptor_id, const os_watchdog_backend_ops *, void *);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
