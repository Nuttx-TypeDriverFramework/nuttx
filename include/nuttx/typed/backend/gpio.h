/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_GPIO_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_GPIO_H

typedef struct os_gpio_backend_ops os_gpio_backend_ops;
typedef struct os_gpio_capabilities os_gpio_capabilities;
typedef struct os_gpio_config os_gpio_config;
typedef struct os_gpio_edge_options os_gpio_edge_options;

#include <nuttx/typed/gpio.h>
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

typedef struct os_gpio_backend_ops { os_abi_header abi; os_result (*get_capabilities)(void *, os_gpio_capabilities *); os_result (*configure)(void *, const os_gpio_config *); os_result (*set)(void *, uint32_t logical_value); os_result (*get)(void *, uint32_t *logical_value); os_result (*enable_edges)(void *, const os_gpio_edge_options *); os_result (*quiesce)(void *, os_deadline); } os_gpio_backend_ops;

os_result os_gpio_backend_register(os_descriptor_id, const os_gpio_backend_ops *, void *);
os_result os_gpio_backend_report_edge(os_descriptor_id, uint32_t value, uint32_t edge, uint64_t capture_ns, uint32_t timestamp_kind);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
