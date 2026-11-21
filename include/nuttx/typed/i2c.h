/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_I2C_H
#define __INCLUDE_NUTTX_TYPED_I2C_H

typedef struct os_i2c_capabilities os_i2c_capabilities;
typedef struct os_i2c_config os_i2c_config;
typedef struct os_i2c_event os_i2c_event;
typedef struct os_i2c_message os_i2c_message;
typedef struct os_i2c_open_options os_i2c_open_options;
typedef struct os_i2c_progress os_i2c_progress;
typedef struct os_i2c_session os_i2c_session;
typedef struct os_i2c_state os_i2c_state;
typedef struct os_i2c_transaction os_i2c_transaction;

#include <nuttx/typed/types.h>

#define OS_I2C_CAP_ADDRESS_PROBE 8u
#define OS_I2C_CAP_BUS_RECOVERY 4u
#define OS_I2C_CAP_REPEATED_START 2u
#define OS_I2C_CAP_TEN_BIT 1u
#define OS_I2C_DETAIL_ADDRESS_NACK 1u
#define OS_I2C_DETAIL_ARBITRATION_LOST 3u
#define OS_I2C_DETAIL_BUS_ERROR 4u
#define OS_I2C_DETAIL_BUS_STUCK 6u
#define OS_I2C_DETAIL_DATA_NACK 2u
#define OS_I2C_DETAIL_NONE 0u
#define OS_I2C_DETAIL_PROGRESS_UNKNOWN 7u
#define OS_I2C_DETAIL_STRETCH_TIMEOUT 5u
#define OS_I2C_EVENT_ERROR 2u
#define OS_I2C_EVENT_REMOVED 3u
#define OS_I2C_EVENT_STATE 1u
#define OS_I2C_EXEC_DMA 2u
#define OS_I2C_EXEC_IRQ 1u
#define OS_I2C_EXEC_PIO 0u
#define OS_I2C_MESSAGE_READ 1u
#define OS_I2C_MESSAGE_STOP_AFTER 2u
#define OS_I2C_STATE_BUSY 1u
#define OS_I2C_STATE_READY 0u
#define OS_I2C_STATE_REMOVED 3u
#define OS_I2C_STATE_STUCK 2u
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

typedef void (*os_i2c_callback)(void *context, const os_i2c_event *event);
typedef struct os_i2c_capabilities { os_abi_header abi; uint32_t flags, frequency_max_hz, max_messages, max_bytes_per_message; uint32_t max_requests, reserved; } os_i2c_capabilities;
typedef void (*os_i2c_completion)(void *context, os_request_id request_id, const os_i2c_progress *result);
typedef struct os_i2c_config { os_abi_header abi; uint32_t frequency_hz, clock_stretch_timeout_us; uint32_t reserved0, reserved1; } os_i2c_config;
typedef struct os_i2c_state { os_abi_header abi; uint32_t state, configured_frequency_hz; uint64_t config_epoch; } os_i2c_state;
typedef struct os_i2c_event { os_abi_header abi; uint32_t kind, reserved; os_result result; uint32_t result_reserved; os_i2c_state state; } os_i2c_event;
typedef struct os_i2c_message { os_abi_header abi; const uint8_t *tx; uint8_t *rx; uint32_t length, flags; } os_i2c_message;
typedef struct os_i2c_open_options { os_abi_header abi; uint32_t flags, reserved; } os_i2c_open_options;
typedef struct os_i2c_progress { os_completion_header completion; uint32_t completed_messages, active_message; uint32_t active_tx_acked_bytes, active_rx_valid_bytes; uint32_t tx_progress_valid, rx_progress_valid; uint64_t stop_complete_ns; } os_i2c_progress;
typedef struct os_i2c_session os_i2c_session;
typedef struct os_i2c_transaction { os_abi_header abi; const os_i2c_message *messages; uint32_t message_count; uint16_t address; uint8_t address_bits, reserved; } os_i2c_transaction;

os_result os_i2c_close(os_i2c_session *i2c, os_deadline deadline);
os_result os_i2c_configure(os_i2c_session *owner, const os_i2c_config *config);
os_result os_i2c_get_capabilities(os_i2c_session *i2c, os_i2c_capabilities *out);
os_result os_i2c_get_state(os_i2c_session *i2c, os_i2c_state *out);
os_result os_i2c_open(const char *path, const os_i2c_open_options *options, os_i2c_session **out);
os_result os_i2c_probe_address(os_i2c_session *i2c, os_deadline deadline);
os_result os_i2c_recover_bus(os_i2c_session *owner, os_deadline deadline);
os_result os_i2c_release(os_i2c_session *i2c);
os_result os_i2c_request_get_result(os_request *request, os_i2c_progress *out);
os_result os_i2c_submit(os_i2c_session *i2c, const os_i2c_transaction *transaction, const os_submit_options *options, os_i2c_completion completion, void *context, os_request **out);
os_result os_i2c_subscribe(os_i2c_session *i2c, uint32_t mask, os_i2c_callback callback, void *context, os_subscription **out);
os_result os_i2c_transfer(os_i2c_session *i2c, const os_i2c_transaction *transaction, os_deadline deadline, os_i2c_progress *out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
