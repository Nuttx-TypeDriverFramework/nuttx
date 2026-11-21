/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_QSPI_H
#define __INCLUDE_NUTTX_TYPED_QSPI_H

typedef struct os_mapped_memory_options os_mapped_memory_options;
typedef struct os_memory_view os_memory_view;
typedef struct os_qspi_caps os_qspi_caps;
typedef struct os_qspi_command os_qspi_command;
typedef struct os_qspi_command_template os_qspi_command_template;
typedef struct os_qspi_options os_qspi_options;
typedef struct os_qspi_result os_qspi_result;
typedef struct os_qspi_session os_qspi_session;
typedef struct os_qspi_value_phase os_qspi_value_phase;
typedef struct os_qspi_window_desc os_qspi_window_desc;

#include <nuttx/typed/memory.h>
#include <nuttx/typed/types.h>

#define OS_MEMORY_OP_QSPI_COMMAND 1442305u
#define OS_QSPI_DATA_NONE 0u
#define OS_QSPI_DATA_RX 2u
#define OS_QSPI_DATA_TX 1u
#define OS_QSPI_DTR 2u
#define OS_QSPI_EXEC_DMA 2u
#define OS_QSPI_EXEC_IRQ 1u
#define OS_QSPI_PHASE_NONE 0u
#define OS_QSPI_SDR 1u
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

typedef struct os_qspi_value_phase { uint32_t width; uint32_t rate; uint32_t bit_count; OS_TYPED_HEADER_ALIGNAS(8) uint64_t value; } os_qspi_value_phase;
typedef struct os_qspi_command { os_abi_header abi; os_qspi_value_phase instruction, address, alternate; uint32_t dummy_cycles, data_width, data_rate, direction; uint32_t dqs_enabled, chip_select, cs_high_ns; const uint8_t *tx_data; uint8_t *rx_data; uint32_t length; } os_qspi_command;
typedef struct os_mapped_memory_options { os_abi_header abi; os_qspi_command read_template;  os_qspi_command write_template;  uint64_t target_offset, length; uint32_t access;  uint32_t timeout_counter_cycles; } os_mapped_memory_options;
typedef struct os_qspi_caps { os_abi_header abi; uint32_t width_mask, rate_mask; uint32_t instruction_bits_mask, address_bits_mask, alternate_bits_mask; uint32_t maximum_dummy_cycles, maximum_transfer_bytes; uint32_t supports_dqs, supports_mapping, supports_dma; uint32_t execution_mask;  uint32_t dma_command_only_irq;  uint64_t maximum_clock_hz; } os_qspi_caps;
typedef struct os_qspi_command_template { OS_TYPED_HEADER_ALIGNAS(8) os_qspi_value_phase instruction; OS_TYPED_HEADER_ALIGNAS(8) os_qspi_value_phase address; OS_TYPED_HEADER_ALIGNAS(8) os_qspi_value_phase alternate; uint32_t dummy_cycles; uint32_t data_width; uint32_t data_rate; uint32_t direction; uint32_t dqs_enabled; uint32_t chip_select; uint32_t cs_high_ns; } os_qspi_command_template;
typedef void (*os_qspi_completion)(void *context, os_request_id request_id, const os_qspi_result *result);
typedef struct os_qspi_options { os_abi_header abi; uint32_t total_bytes; uint32_t binding_version; OS_TYPED_HEADER_ALIGNAS(8) uint64_t desired_clock_hz; OS_TYPED_HEADER_ALIGNAS(8) uint64_t target_capacity_bytes; uint32_t chip_select; uint32_t address_bits; uint32_t page_bytes; uint32_t erase_bytes; uint32_t templates_offset; uint32_t templates_count; uint32_t windows_offset; uint32_t windows_count; uint32_t init_templates_offset; uint32_t init_templates_count; } os_qspi_options;
typedef struct os_qspi_result { os_completion_header completion; uint32_t transferred_bytes, protocol_phase; } os_qspi_result;
typedef struct os_qspi_session os_qspi_session;
typedef struct os_qspi_window_desc { uint32_t window_id; uint32_t read_template_index; uint32_t write_template_index; uint32_t write_template_present; os_backing_id backing_id; uint32_t access; uint32_t timeout_counter_cycles; OS_TYPED_HEADER_ALIGNAS(8) uint64_t target_offset; OS_TYPED_HEADER_ALIGNAS(8) uint64_t length; OS_TYPED_HEADER_ALIGNAS(8) uint64_t cpu_window_base; } os_qspi_window_desc;

os_result os_qspi_acquire_mapped(os_qspi_session *qspi, uint32_t window_id, os_memory_view **out);
os_result os_qspi_close(os_qspi_session *qspi, os_deadline deadline);
os_result os_qspi_execute(os_qspi_session *qspi, const os_qspi_command *command, os_deadline deadline, os_qspi_result *out);
os_result os_qspi_get_caps(os_qspi_session *qspi, os_qspi_caps *out);
os_result os_qspi_open(const char *path, os_qspi_session **out);
os_result os_qspi_release(os_qspi_session *qspi);
os_result os_qspi_request_get_result(os_request *request, os_qspi_result *out);
os_result os_qspi_submit(os_qspi_session *qspi, const os_qspi_command *command, const os_submit_options *options, os_qspi_completion completion, void *context, os_request **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
