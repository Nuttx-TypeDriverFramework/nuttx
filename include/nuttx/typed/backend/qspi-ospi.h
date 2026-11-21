/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_QSPI_OSPI_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_QSPI_OSPI_H

typedef struct os_dma_channel_info os_dma_channel_info;
typedef struct os_dma_mapping_info os_dma_mapping_info;
typedef struct os_mapped_memory_options os_mapped_memory_options;
typedef struct os_memory_view_info os_memory_view_info;
typedef struct os_qspi_backend_ops os_qspi_backend_ops;
typedef struct os_qspi_backend_progress os_qspi_backend_progress;
typedef struct os_qspi_caps os_qspi_caps;
typedef struct os_qspi_command os_qspi_command;

#include <nuttx/typed/memory.h>
#include <nuttx/typed/qspi.h>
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

typedef struct os_qspi_backend_ops { os_abi_header abi; os_result (*describe)(void *context, os_device_id device, os_qspi_caps *out); os_result (*configure)(void *context, os_device_id device, uint64_t actual_clock_hz); os_result (*start)(void *context, os_device_id device, os_request_id marker, os_epoch report_epoch, uint32_t execution, const os_qspi_command *command, const os_dma_mapping_info *mapping, const os_dma_channel_info *channel); os_result (*request_stop)(void *context, os_device_id device, os_request_id marker); os_result (*map)(void *context, os_device_id device, const os_mapped_memory_options *options); os_result (*unmap)(void *context, os_device_id device); os_result (*get_actual_mapping)(void *context, os_device_id device, os_memory_view_info *out); } os_qspi_backend_ops;
typedef struct os_qspi_backend_progress { os_abi_header abi; os_request_id marker; os_epoch report_epoch; os_result status; uint32_t protocol_phase; uint32_t valid_tx_bytes, valid_rx_bytes; uint32_t tx_prefix_valid, rx_prefix_valid; uint32_t hardware_quiesced, wire_complete; uint64_t wire_complete_ns; } os_qspi_backend_progress;

os_result os_qspi_backend_register(os_descriptor_id controller, const os_qspi_backend_ops *ops, void *context);
os_result os_qspi_backend_report_progress(os_descriptor_id controller, const os_qspi_backend_progress *progress);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
