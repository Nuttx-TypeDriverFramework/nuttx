/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_FMC_H
#define __INCLUDE_NUTTX_TYPED_FMC_H

typedef struct os_fmc_async_timing os_fmc_async_timing;
typedef struct os_fmc_bank_info os_fmc_bank_info;
typedef struct os_fmc_caps os_fmc_caps;
typedef struct os_fmc_init_sequence os_fmc_init_sequence;
typedef struct os_fmc_option_span os_fmc_option_span;
typedef struct os_fmc_options os_fmc_options;
typedef struct os_fmc_session os_fmc_session;
typedef struct os_fmc_target_desc os_fmc_target_desc;
typedef struct os_memory_geometry os_memory_geometry;
typedef struct os_sdram_timing os_sdram_timing;

#include <nuttx/typed/memory.h>
#include <nuttx/typed/memory_domain.h>
#include <nuttx/typed/types.h>

#define OS_FMC_BURST_INTERLEAVED 1u
#define OS_FMC_BURST_SEQUENTIAL 0u
#define OS_FMC_INIT_AUTO_REFRESH 3u
#define OS_FMC_INIT_CLOCK_ENABLE 1u
#define OS_FMC_INIT_DELAY 6u
#define OS_FMC_INIT_LOAD_MODE 4u
#define OS_FMC_INIT_PRECHARGE_ALL 2u
#define OS_FMC_INIT_SET_REFRESH 5u
#define OS_FMC_INIT_TARGET_RESET 7u
#define OS_FMC_INIT_WAIT_READY 8u
#define OS_FMC_KIND_MASK_LCD 32u
#define OS_FMC_KIND_MASK_NAND 16u
#define OS_FMC_KIND_MASK_NOR 8u
#define OS_FMC_KIND_MASK_SDRAM 2u
#define OS_FMC_KIND_MASK_SRAM 4u
#define OS_FMC_LCD 5u
#define OS_FMC_NAND 4u
#define OS_FMC_NOR 3u
#define OS_FMC_SDRAM 1u
#define OS_FMC_SHARED_ACCESS 4096u
#define OS_FMC_SHARED_ADDRESS_HOLD 512u
#define OS_FMC_SHARED_ADDRESS_SETUP 256u
#define OS_FMC_SHARED_BUS_TURNAROUND 2048u
#define OS_FMC_SHARED_DATA_SETUP 1024u
#define OS_FMC_SHARED_RECOVERY 8192u
#define OS_FMC_SHARED_REFRESH 128u
#define OS_FMC_SHARED_TMRD 32u
#define OS_FMC_SHARED_TRAS 4u
#define OS_FMC_SHARED_TRC 8u
#define OS_FMC_SHARED_TRCD 1u
#define OS_FMC_SHARED_TRP 2u
#define OS_FMC_SHARED_TWR 64u
#define OS_FMC_SHARED_TXSR 16u
#define OS_FMC_SRAM 2u
#define OS_FMC_WIDTH_16 2u
#define OS_FMC_WIDTH_32 4u
#define OS_FMC_WIDTH_8 1u
#define OS_FMC_WRITE_BURST_PROGRAMMED 0u
#define OS_FMC_WRITE_BURST_SINGLE 1u
#define OS_MEM_ALLOCATOR_ELIGIBLE 6u
#define OS_MEM_CONFIGURED 2u
#define OS_MEM_DESCRIBED 1u
#define OS_MEM_DOMAIN_READY 4u
#define OS_MEM_INITIALIZED 3u
#define OS_MEM_PUBLISHED 5u
#define OS_MEM_SELF_REFRESH 7u
#define OS_MEM_UNAVAILABLE 8u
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

typedef struct os_fmc_async_timing { OS_TYPED_HEADER_ALIGNAS(8) uint64_t address_setup_ns; OS_TYPED_HEADER_ALIGNAS(8) uint64_t address_hold_ns; OS_TYPED_HEADER_ALIGNAS(8) uint64_t data_setup_ns; OS_TYPED_HEADER_ALIGNAS(8) uint64_t bus_turnaround_ns; OS_TYPED_HEADER_ALIGNAS(8) uint64_t access_ns; OS_TYPED_HEADER_ALIGNAS(8) uint64_t recovery_ns; uint32_t wait_signal_mode; uint32_t synchronous_mode; } os_fmc_async_timing;
typedef struct os_fmc_bank_info { os_abi_header abi; uint32_t bank_id, target_kind; os_device_id target_id; os_backing_id backing_id;  uint64_t mapped_base, capacity_bytes; } os_fmc_bank_info;
typedef struct os_fmc_caps { OS_TYPED_HEADER_ALIGNAS(4) os_abi_header abi; uint32_t maximum_banks; uint32_t supported_kind_mask; uint32_t data_width_mask; uint32_t timing_cycle_max; uint32_t shared_timing_mask; uint32_t supports_runtime_retention; uint32_t refresh_counter_min_cycles; uint32_t refresh_counter_max_cycles; uint32_t refresh_fixed_latency_cycles; } os_fmc_caps;
OS_TYPED_HEADER_ASSERT(sizeof(os_fmc_caps) == 44, "os_fmc_caps size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_fmc_caps) == 4, "os_fmc_caps alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_caps, abi) == 0, "os_fmc_caps.abi offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_caps, maximum_banks) == 8, "os_fmc_caps.maximum_banks offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_caps, supported_kind_mask) == 12, "os_fmc_caps.supported_kind_mask offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_caps, data_width_mask) == 16, "os_fmc_caps.data_width_mask offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_caps, timing_cycle_max) == 20, "os_fmc_caps.timing_cycle_max offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_caps, shared_timing_mask) == 24, "os_fmc_caps.shared_timing_mask offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_caps, supports_runtime_retention) == 28, "os_fmc_caps.supports_runtime_retention offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_caps, refresh_counter_min_cycles) == 32, "os_fmc_caps.refresh_counter_min_cycles offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_caps, refresh_counter_max_cycles) == 36, "os_fmc_caps.refresh_counter_max_cycles offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_caps, refresh_fixed_latency_cycles) == 40, "os_fmc_caps.refresh_fixed_latency_cycles offset");
typedef struct os_fmc_init_sequence { uint32_t first_command; uint32_t command_count; } os_fmc_init_sequence;
typedef struct os_fmc_option_span { uint32_t offset, count; } os_fmc_option_span;
typedef struct os_fmc_options { os_abi_header abi; uint32_t total_bytes; uint32_t binding_version; os_fmc_option_span targets; os_fmc_option_span sdram_timings; os_fmc_option_span async_timings; os_fmc_option_span sequences; os_fmc_option_span commands; } os_fmc_options;
typedef struct os_fmc_session os_fmc_session;
typedef struct os_fmc_target_desc { OS_TYPED_HEADER_ALIGNAS(8) os_device_id controller_device_id; OS_TYPED_HEADER_ALIGNAS(8) os_device_id target_device_id; os_backing_id backing_id; uint32_t kind; uint32_t bank_id; uint32_t clock_resource_id; uint32_t pin_group_id; uint32_t power_resource_id; OS_TYPED_HEADER_ALIGNAS(8) os_memory_geometry geometry; uint32_t timing_index; uint32_t initialization_sequence_index; uint32_t cas_latency_cycles; uint32_t burst_length; uint32_t burst_type; uint32_t write_burst_mode; uint32_t read_pipe_cycles; uint32_t read_burst_enabled; OS_TYPED_HEADER_ALIGNAS(8) uint64_t power_up_delay_ns; uint32_t refresh_row_count; uint32_t sdram_mode_register; uint32_t ecc_mode; uint32_t nand_page_bytes; uint32_t nand_spare_bytes; uint32_t nand_pages_per_block; uint32_t lcd_command_offset; uint32_t lcd_data_offset; } os_fmc_target_desc;
OS_TYPED_HEADER_ASSERT(sizeof(os_fmc_target_desc) == 160, "os_fmc_target_desc size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_fmc_target_desc) == 8, "os_fmc_target_desc alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, controller_device_id) == 0, "os_fmc_target_desc.controller_device_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, target_device_id) == 8, "os_fmc_target_desc.target_device_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, backing_id) == 16, "os_fmc_target_desc.backing_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, kind) == 20, "os_fmc_target_desc.kind offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, bank_id) == 24, "os_fmc_target_desc.bank_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, clock_resource_id) == 28, "os_fmc_target_desc.clock_resource_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, pin_group_id) == 32, "os_fmc_target_desc.pin_group_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, power_resource_id) == 36, "os_fmc_target_desc.power_resource_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, geometry) == 40, "os_fmc_target_desc.geometry offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, timing_index) == 88, "os_fmc_target_desc.timing_index offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, initialization_sequence_index) == 92, "os_fmc_target_desc.initialization_sequence_index offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, cas_latency_cycles) == 96, "os_fmc_target_desc.cas_latency_cycles offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, burst_length) == 100, "os_fmc_target_desc.burst_length offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, burst_type) == 104, "os_fmc_target_desc.burst_type offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, write_burst_mode) == 108, "os_fmc_target_desc.write_burst_mode offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, read_pipe_cycles) == 112, "os_fmc_target_desc.read_pipe_cycles offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, read_burst_enabled) == 116, "os_fmc_target_desc.read_burst_enabled offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, power_up_delay_ns) == 120, "os_fmc_target_desc.power_up_delay_ns offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, refresh_row_count) == 128, "os_fmc_target_desc.refresh_row_count offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, sdram_mode_register) == 132, "os_fmc_target_desc.sdram_mode_register offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, ecc_mode) == 136, "os_fmc_target_desc.ecc_mode offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, nand_page_bytes) == 140, "os_fmc_target_desc.nand_page_bytes offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, nand_spare_bytes) == 144, "os_fmc_target_desc.nand_spare_bytes offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, nand_pages_per_block) == 148, "os_fmc_target_desc.nand_pages_per_block offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, lcd_command_offset) == 152, "os_fmc_target_desc.lcd_command_offset offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_target_desc, lcd_data_offset) == 156, "os_fmc_target_desc.lcd_data_offset offset");
typedef struct os_sdram_timing { OS_TYPED_HEADER_ALIGNAS(8) uint64_t trcd_ns; OS_TYPED_HEADER_ALIGNAS(8) uint64_t trp_ns; OS_TYPED_HEADER_ALIGNAS(8) uint64_t tras_ns; OS_TYPED_HEADER_ALIGNAS(8) uint64_t trc_ns; OS_TYPED_HEADER_ALIGNAS(8) uint64_t txsr_ns; OS_TYPED_HEADER_ALIGNAS(8) uint64_t tmrd_ns; OS_TYPED_HEADER_ALIGNAS(8) uint64_t twr_ns; OS_TYPED_HEADER_ALIGNAS(8) uint64_t refresh_max_interval_ns; uint32_t minimum_trcd_cycles; uint32_t minimum_trp_cycles; uint32_t minimum_tras_cycles; uint32_t minimum_trc_cycles; uint32_t minimum_txsr_cycles; uint32_t minimum_tmrd_cycles; uint32_t minimum_twr_cycles; uint32_t refresh_safety_cycles; } os_sdram_timing;

os_result os_fmc_close(os_fmc_session *fmc, os_deadline deadline);
os_result os_fmc_get_bank(os_fmc_session *fmc, uint32_t bank_id, os_device_id *out);
os_result os_fmc_get_banks(os_fmc_session *fmc, os_fmc_bank_info *items, uint32_t capacity, uint32_t *out_count);
os_result os_fmc_get_caps(os_fmc_session *fmc, os_fmc_caps *out);
os_result os_fmc_open(const char *path, os_fmc_session **out);
os_result os_fmc_release(os_fmc_session *fmc);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
