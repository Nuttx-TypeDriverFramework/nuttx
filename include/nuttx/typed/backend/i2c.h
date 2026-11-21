/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_I2C_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_I2C_H

typedef struct os_dma_mapping_info os_dma_mapping_info;
typedef struct os_i2c_backend_message os_i2c_backend_message;
typedef struct os_i2c_backend_ops os_i2c_backend_ops;
typedef struct os_i2c_backend_plan os_i2c_backend_plan;
typedef struct os_i2c_backend_progress os_i2c_backend_progress;
typedef struct os_i2c_capabilities os_i2c_capabilities;
typedef struct os_i2c_config os_i2c_config;
typedef struct os_i2c_state os_i2c_state;

#include <nuttx/typed/i2c.h>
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

typedef struct os_i2c_backend_message { const uint8_t *pio_tx; uint8_t *pio_rx; os_dma_mapping_info dma; os_resource_id dma_channel; uint32_t length, flags, execution; } os_i2c_backend_message;
typedef struct os_i2c_backend_ops { os_abi_header abi; os_result (*describe)(void *context, os_i2c_capabilities *out); os_result (*configure)(void *context, const os_i2c_config *desired, os_i2c_config *actual); os_result (*start)(void *context, const os_i2c_backend_plan *plan); os_result (*request_stop)(void *context, os_request_id marker); os_result (*query_progress)(void *context, os_request_id marker, os_i2c_backend_progress *out); os_result (*recover_bus)(void *context, os_deadline deadline, os_i2c_state *actual); os_result (*probe_address)(void *context, uint16_t address, uint8_t address_bits, os_deadline deadline); os_result (*shutdown)(void *context); } os_i2c_backend_ops;
typedef struct os_i2c_backend_plan { os_abi_header abi; os_request_id marker; os_epoch report_epoch; os_descriptor_id target; uint32_t message_count; uint16_t address; uint8_t address_bits, reserved; uint32_t reserved1; os_i2c_config config; const os_i2c_backend_message *messages; } os_i2c_backend_plan;
typedef struct os_i2c_backend_progress { os_abi_header abi; os_request_id marker; os_result status; uint32_t hardware_quiesced, stop_observed; uint32_t completed_messages, active_message; uint32_t active_tx_acked_bytes, active_rx_valid_bytes; uint32_t tx_progress_valid, rx_progress_valid; uint64_t stop_complete_ns; } os_i2c_backend_progress;

os_result os_i2c_backend_register(os_descriptor_id controller, const os_i2c_backend_ops *ops, void *context);
os_result os_i2c_backend_report_progress(os_descriptor_id controller, const os_i2c_backend_progress *progress);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
