/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_DAC_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_DAC_H

typedef struct os_dac_backend_ops os_dac_backend_ops;
typedef struct os_dac_backend_plan os_dac_backend_plan;
typedef struct os_dac_capabilities os_dac_capabilities;
typedef struct os_dac_config os_dac_config;
typedef struct os_dac_native_format os_dac_native_format;

#include <nuttx/typed/dac.h>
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

typedef struct os_dac_backend_ops { os_abi_header abi; os_result (*get_capabilities)(void *, os_dac_capabilities *); os_result (*get_native_format)(void *, os_dac_native_format *out); os_result (*configure)(void *, const os_dac_config *); os_result (*set_group)(void *, const uint32_t *, uint32_t count); os_result (*start)(void *, const os_dac_backend_plan *); os_result (*quiesce)(void *, os_deadline, uint32_t *consumed_frames, uint32_t *count_valid, uint32_t *output_defined); } os_dac_backend_ops;
typedef struct os_dac_backend_plan { os_abi_header abi; os_request_id request_id; const uint8_t *cpu_native_bytes; uint64_t device_address; uint64_t report_epoch; os_dac_native_format native_format; uint32_t frame_count; uint32_t byte_count; uint32_t execution;  uint32_t reserved; } os_dac_backend_plan;

os_result os_dac_backend_consumed(os_descriptor_id, os_request_id, os_result, uint32_t consumed_frames, uint64_t last_trigger_ns);
os_result os_dac_backend_register(os_descriptor_id, const os_dac_backend_ops *, void *);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
