/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_CAN_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_CAN_H

typedef struct os_can_backend_ops os_can_backend_ops;
typedef struct os_can_backend_plan os_can_backend_plan;
typedef struct os_can_backend_progress os_can_backend_progress;
typedef struct os_can_capabilities os_can_capabilities;
typedef struct os_can_config os_can_config;
typedef struct os_can_error_event os_can_error_event;
typedef struct os_can_frame os_can_frame;
typedef struct os_can_overflow_event os_can_overflow_event;
typedef struct os_can_rx_event os_can_rx_event;
typedef struct os_can_state os_can_state;
typedef struct os_dma_mapping_info os_dma_mapping_info;

#include <nuttx/typed/can.h>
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

typedef struct os_can_backend_ops { os_abi_header abi; os_result (*describe)(void *context, os_can_capabilities *out); os_result (*configure)(void *context, const os_can_config *desired, os_can_config *actual); os_result (*start)(void *context, const os_can_backend_plan *plan); os_result (*request_stop)(void *context, os_request_id marker); os_result (*query_progress)(void *context, os_request_id marker, os_can_backend_progress *out); os_result (*restart)(void *context); os_result (*shutdown)(void *context); } os_can_backend_ops;
typedef struct os_can_backend_plan { os_abi_header abi; os_request_id marker; os_epoch report_epoch; os_can_frame frame; uint32_t execution, slot; os_resource_id dma_channel; uint32_t reserved; os_dma_mapping_info dma; } os_can_backend_plan;
typedef struct os_can_backend_progress { os_abi_header abi; os_request_id marker; os_result status; uint32_t hardware_quiesced, transmitted_frames; uint32_t timestamp_valid, reserved; uint64_t bus_complete_ns; } os_can_backend_progress;

os_result os_can_backend_register(os_descriptor_id descriptor, const os_can_backend_ops *ops, void *context);
os_result os_can_backend_report_error(os_descriptor_id descriptor, const os_can_error_event *error);
os_result os_can_backend_report_overflow(os_descriptor_id descriptor, const os_can_overflow_event *overflow);
os_result os_can_backend_report_rx(os_descriptor_id descriptor, const os_can_rx_event *rx);
os_result os_can_backend_report_state(os_descriptor_id descriptor, const os_can_state *state);
os_result os_can_backend_report_tx(os_descriptor_id descriptor, const os_can_backend_progress *progress);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
