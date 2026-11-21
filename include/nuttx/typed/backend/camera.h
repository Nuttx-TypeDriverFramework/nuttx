/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_CAMERA_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_CAMERA_H

typedef struct os_camera_backend_notice os_camera_backend_notice;
typedef struct os_camera_backend_ops os_camera_backend_ops;
typedef struct os_camera_backend_plan os_camera_backend_plan;
typedef struct os_camera_caps os_camera_caps;
typedef struct os_camera_config os_camera_config;
typedef struct os_dma_mapping_info os_dma_mapping_info;

#include <nuttx/typed/camera.h>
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

typedef struct os_camera_backend_notice { os_request_id marker; os_result status; uint64_t completed_units; uint64_t uncertain_units; uint32_t notice_kind; uint32_t unit_kind; uint64_t buffer_marker; uint64_t sequence; uint64_t monotonic_ns; } os_camera_backend_notice;
typedef struct os_camera_backend_ops { os_abi_header abi; os_result (*describe)(void *context, os_camera_caps *out); os_result (*initialize)(void *context, os_descriptor_id descriptor); os_result (*start)(void *context, const os_camera_backend_plan *plan); os_result (*request_stop)(void *context, os_request_id marker); os_result (*configure)(void *context, const os_camera_config *config); os_result (*set_sensor_running)(void *context, uint32_t enabled); os_result (*shutdown)(void *context); } os_camera_backend_ops;
typedef struct os_camera_backend_plan { os_abi_header abi; os_request_id marker; os_epoch report_epoch; uint32_t route; uint32_t direction; uint8_t *cpu_bytes; uint32_t length_bytes; os_dma_mapping_info dma; os_camera_config config; uint64_t frame_marker; uint32_t stride_bytes; uint32_t buffer_index; } os_camera_backend_plan;

os_result os_camera_backend_register(os_descriptor_id descriptor, const os_camera_backend_ops *ops, void *context);
os_result os_camera_backend_report(os_descriptor_id descriptor, const os_camera_backend_notice *notice);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
