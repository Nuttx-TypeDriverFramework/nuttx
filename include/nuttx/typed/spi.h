/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_SPI_H
#define __INCLUDE_NUTTX_TYPED_SPI_H

typedef struct os_spi_capabilities os_spi_capabilities;
typedef struct os_spi_chip_select_target_fact os_spi_chip_select_target_fact;
typedef struct os_spi_config os_spi_config;
typedef struct os_spi_event os_spi_event;
typedef struct os_spi_open_options os_spi_open_options;
typedef struct os_spi_progress os_spi_progress;
typedef struct os_spi_segment os_spi_segment;
typedef struct os_spi_session os_spi_session;
typedef struct os_spi_state os_spi_state;
typedef struct os_spi_target_connection os_spi_target_connection;
typedef struct os_spi_transaction os_spi_transaction;

#include <nuttx/typed/types.h>

#define OS_SPI_CAP_CS_TOGGLE 4u
#define OS_SPI_CAP_FULL_DUPLEX 1u
#define OS_SPI_CAP_INTERSEGMENT_DELAY 16u
#define OS_SPI_CAP_IN_PLACE 2u
#define OS_SPI_CAP_LSB_FIRST 8u
#define OS_SPI_DETAIL_CS_TIMING 4u
#define OS_SPI_DETAIL_MODE_FAULT 2u
#define OS_SPI_DETAIL_NONE 0u
#define OS_SPI_DETAIL_OVERRUN 1u
#define OS_SPI_DETAIL_PROGRESS_UNKNOWN 5u
#define OS_SPI_DETAIL_UNDERRUN 3u
#define OS_SPI_EVENT_ERROR 2u
#define OS_SPI_EVENT_REMOVED 3u
#define OS_SPI_EVENT_STATE 1u
#define OS_SPI_EXEC_DMA 2u
#define OS_SPI_EXEC_IRQ 1u
#define OS_SPI_EXEC_PIO 0u
#define OS_SPI_LSB_FIRST 1u
#define OS_SPI_MODE_0 0u
#define OS_SPI_MODE_1 1u
#define OS_SPI_MODE_2 2u
#define OS_SPI_MODE_3 3u
#define OS_SPI_MSB_FIRST 0u
#define OS_SPI_SEGMENT_CS_TOGGLE_AFTER 1u
#define OS_SPI_STATE_BUSY 2u
#define OS_SPI_STATE_READY 1u
#define OS_SPI_STATE_REMOVED 3u
#define OS_SPI_STATE_STOPPED 0u
#define OS_SPI_STATE_UNAVAILABLE 4u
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

typedef void (*os_spi_callback)(void *context, const os_spi_event *event);
typedef struct os_spi_capabilities { os_abi_header abi; uint32_t flags, reserved0; uint64_t word_bits_mask; uint32_t frequency_min_hz, frequency_max_hz; uint32_t max_segments, max_words_per_segment, max_requests, reserved1; } os_spi_capabilities;
typedef struct os_spi_chip_select_target_fact { uint32_t chip_select_id; uint32_t kind; uint32_t pin_provider_resource_id; uint32_t pin_id; uint32_t active_level; uint32_t mode_mask; uint32_t word_bits; uint32_t execution_mask; uint32_t max_rate_hz; } os_spi_chip_select_target_fact;
typedef void (*os_spi_completion)(void *context, os_request_id request_id, const os_spi_progress *result);
typedef struct os_spi_config { OS_TYPED_HEADER_ALIGNAS(4) os_abi_header abi; uint32_t frequency_hz; uint32_t rate_goal_kind; uint32_t mode; uint32_t word_bits; uint32_t bit_order; uint32_t cs_setup_ns; uint32_t cs_hold_ns; uint32_t cs_inactive_ns; uint32_t reserved0; uint32_t reserved1; } os_spi_config;
OS_TYPED_HEADER_ASSERT(sizeof(os_spi_config) == 48, "os_spi_config size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_spi_config) == 4, "os_spi_config alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_spi_config, abi) == 0, "os_spi_config.abi offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_spi_config, frequency_hz) == 8, "os_spi_config.frequency_hz offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_spi_config, rate_goal_kind) == 12, "os_spi_config.rate_goal_kind offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_spi_config, mode) == 16, "os_spi_config.mode offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_spi_config, word_bits) == 20, "os_spi_config.word_bits offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_spi_config, bit_order) == 24, "os_spi_config.bit_order offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_spi_config, cs_setup_ns) == 28, "os_spi_config.cs_setup_ns offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_spi_config, cs_hold_ns) == 32, "os_spi_config.cs_hold_ns offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_spi_config, cs_inactive_ns) == 36, "os_spi_config.cs_inactive_ns offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_spi_config, reserved0) == 40, "os_spi_config.reserved0 offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_spi_config, reserved1) == 44, "os_spi_config.reserved1 offset");
typedef struct os_spi_state { os_abi_header abi; uint32_t state, configured_frequency_hz; uint64_t config_epoch; uint32_t frequency_valid, reserved; } os_spi_state;
typedef struct os_spi_event { os_abi_header abi; uint32_t kind, reserved; os_result result; uint32_t result_reserved; os_spi_state state; } os_spi_event;
typedef struct os_spi_open_options { os_abi_header abi; uint32_t flags, reserved; } os_spi_open_options;
typedef struct os_spi_progress { os_completion_header completion; uint32_t completed_segments, active_segment; uint32_t active_tx_words, active_rx_words; uint32_t tx_prefix_valid, rx_prefix_valid; uint64_t clock_complete_ns; } os_spi_progress;
typedef struct os_spi_segment { os_abi_header abi; const uint8_t *tx; uint8_t *rx; uint32_t word_count, flags, delay_after_ns, reserved; } os_spi_segment;
typedef struct os_spi_session os_spi_session;
typedef struct os_spi_target_connection { os_abi_header abi; OS_TYPED_HEADER_ALIGNAS(8) os_device_id controller_device_id; uint32_t chip_select_id; uint32_t reserved; } os_spi_target_connection;
typedef struct os_spi_transaction { os_abi_header abi; const os_spi_segment *segments; uint32_t segment_count, reserved; } os_spi_transaction;

os_result os_spi_close(os_spi_session *spi, os_deadline deadline);
os_result os_spi_configure(os_spi_session *owner, const os_spi_config *config);
os_result os_spi_get_capabilities(os_spi_session *spi, os_spi_capabilities *out);
os_result os_spi_get_state(os_spi_session *spi, os_spi_state *out);
os_result os_spi_open(const char *path, const os_spi_open_options *options, os_spi_session **out);
os_result os_spi_release(os_spi_session *spi);
os_result os_spi_request_get_result(os_request *request, os_spi_progress *out);
os_result os_spi_submit(os_spi_session *spi, const os_spi_transaction *transaction, const os_submit_options *options, os_spi_completion completion, void *context, os_request **out);
os_result os_spi_subscribe(os_spi_session *spi, uint32_t mask, os_spi_callback callback, void *context, os_subscription **out);
os_result os_spi_transfer(os_spi_session *spi, const os_spi_transaction *transaction, os_deadline deadline, os_spi_progress *out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
