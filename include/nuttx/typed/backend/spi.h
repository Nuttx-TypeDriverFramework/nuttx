/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_SPI_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_SPI_H

typedef struct os_dma_mapping_info os_dma_mapping_info;
typedef struct os_spi_backend_ops os_spi_backend_ops;
typedef struct os_spi_backend_plan os_spi_backend_plan;
typedef struct os_spi_backend_progress os_spi_backend_progress;
typedef struct os_spi_backend_segment os_spi_backend_segment;
typedef struct os_spi_capabilities os_spi_capabilities;
typedef struct os_spi_config os_spi_config;
typedef struct os_spi_session os_spi_session;
typedef struct os_spi_state os_spi_state;

#include <nuttx/typed/memory.h>
#include <nuttx/typed/spi.h>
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

typedef struct os_spi_backend_ops { os_abi_header abi; os_result (*describe)(void *context, os_spi_capabilities *out); os_result (*prepare_config)(void *context, os_descriptor_id target, const os_spi_config *desired, os_spi_config *resolved); os_result (*configure)(void *context, os_descriptor_id target, const os_spi_config *desired, os_spi_config *actual); os_result (*start)(void *context, const os_spi_backend_plan *plan); os_result (*request_stop)(void *context, os_request_id marker); os_result (*query_progress)(void *context, os_request_id marker, os_spi_backend_progress *out); os_result (*shutdown)(void *context); } os_spi_backend_ops;
typedef struct os_spi_backend_plan { os_abi_header abi; os_request_id marker; os_epoch report_epoch; os_descriptor_id target; uint32_t segment_count; os_spi_config config; uint32_t expected_frequency_hz, chip_select_id; const os_spi_backend_segment *segments; } os_spi_backend_plan;
typedef struct os_spi_backend_progress { os_abi_header abi; os_request_id marker; os_result status; uint32_t hardware_quiesced, cs_released; uint32_t completed_segments, active_segment; uint32_t active_tx_words, active_rx_words; uint32_t tx_prefix_valid, rx_prefix_valid; uint64_t clock_complete_ns; } os_spi_backend_progress;
typedef struct os_spi_backend_segment { const uint8_t *pio_tx; uint8_t *pio_rx; os_dma_mapping_info tx_dma, rx_dma; os_resource_id tx_dma_channel, rx_dma_channel; uint32_t word_count, execution, flags, delay_after_ns; } os_spi_backend_segment;

os_result os_spi_backend_register(os_descriptor_id controller, const os_spi_backend_ops *ops, void *context);
os_result os_spi_backend_report_progress(os_descriptor_id controller, const os_spi_backend_progress *progress);
os_result os_spi_parent_open_for_child(os_descriptor_id child_descriptor, os_device_id expected_child_device, uint64_t expected_child_generation, os_device_id expected_spi_target, os_spi_session **out_spi, os_epoch *out_active_epoch);
os_result os_spi_parent_get_active_config(os_spi_session *parent, os_spi_config *out_actual, os_spi_state *out_state, os_epoch *out_execution_epoch);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
