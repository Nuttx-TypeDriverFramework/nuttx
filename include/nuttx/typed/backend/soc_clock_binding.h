/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_SOC_CLOCK_BINDING_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_SOC_CLOCK_BINDING_H

typedef struct os_clock_private_config os_clock_private_config;
typedef struct os_clock_private_config_info os_clock_private_config_info;
typedef struct os_clock_private_payload os_clock_private_payload;
typedef struct os_platform_binding_options os_platform_binding_options;
typedef struct os_soc_clock_binding_ops os_soc_clock_binding_ops;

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

typedef struct os_clock_private_config os_clock_private_config;
typedef struct os_clock_private_config_info { os_abi_header abi; uint32_t binding_id; uint16_t schema_major; uint16_t schema_minor; uint32_t source_byte_length; uint32_t source_default_index; } os_clock_private_config_info;
typedef struct os_clock_private_payload os_clock_private_payload;
typedef struct os_soc_clock_binding_ops { os_abi_header abi; os_result (*decode)(void *context, const os_platform_binding_options *options, os_clock_private_payload **out); os_result (*destroy)(void *context, os_clock_private_payload *payload); } os_soc_clock_binding_ops;

os_result os_clock_private_config_acquire(const os_clock_private_config *config, os_clock_private_config **out);
os_result os_clock_private_config_decode(const os_platform_binding_options *options, os_clock_private_config **out);
os_result os_clock_private_config_get_info(const os_clock_private_config *config, os_clock_private_config_info *out);
os_result os_clock_private_config_get_payload(const os_clock_private_config *config, uint32_t expected_binding_id, const os_clock_private_payload **out);
os_result os_clock_private_config_release(os_clock_private_config *config);
os_result os_soc_clock_binding_register(uint32_t binding_id, uint16_t schema_major, uint16_t schema_minor, const os_soc_clock_binding_ops *ops, void *context);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
