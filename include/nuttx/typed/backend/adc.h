/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_ADC_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_ADC_H

typedef struct os_adc_backend_ops os_adc_backend_ops;
typedef struct os_adc_backend_plan os_adc_backend_plan;
typedef struct os_adc_capabilities os_adc_capabilities;
typedef struct os_adc_channel_info os_adc_channel_info;
typedef struct os_adc_config os_adc_config;
typedef struct os_adc_raw_layout os_adc_raw_layout;

#include <nuttx/typed/adc.h>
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

typedef struct os_adc_backend_ops { os_abi_header abi; os_result (*get_capabilities)(void *, os_adc_capabilities *); os_result (*configure)(void *, const os_adc_config *); os_result (*get_raw_layout)(void *, os_adc_raw_layout *); os_result (*normalize_raw)(void *, const uint8_t *raw, uint32_t raw_bytes, uint8_t *canonical, uint32_t canonical_bytes, uint32_t valid_frames, uint32_t *normalized_frames); os_result (*calibrate)(void *, os_deadline); os_result (*get_channel_info)(void *, uint32_t, os_adc_channel_info *); os_result (*start)(void *, const os_adc_backend_plan *); os_result (*quiesce)(void *, os_deadline, uint32_t *valid_frames); } os_adc_backend_ops;
typedef struct os_adc_raw_layout { os_abi_header abi; uint32_t frame_stride_bytes; uint32_t required_alignment_bytes; uint32_t normalize_required;  uint32_t reserved; } os_adc_raw_layout;
typedef struct os_adc_backend_plan { os_abi_header abi; os_request_id request_id; uint8_t *cpu_raw; uint64_t device_address; uint64_t report_epoch; uint32_t frame_count; uint32_t channel_count; uint32_t execution;  uint32_t cyclic;  uint32_t storage_bytes;  uint32_t signed_encoding;  os_adc_raw_layout raw_layout; uint32_t raw_byte_count; uint32_t reserved; } os_adc_backend_plan;

os_result os_adc_backend_complete(os_descriptor_id, os_request_id, os_result, uint32_t valid_frames, uint64_t first_trigger_ns);
os_result os_adc_backend_register(os_descriptor_id, const os_adc_backend_ops *, void *);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
