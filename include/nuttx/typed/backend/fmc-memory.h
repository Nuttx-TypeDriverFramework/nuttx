/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_FMC_MEMORY_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_FMC_MEMORY_H

typedef struct os_fmc_backend_ops os_fmc_backend_ops;
typedef struct os_fmc_caps os_fmc_caps;
typedef struct os_fmc_init_command os_fmc_init_command;
typedef struct os_fmc_register_plan os_fmc_register_plan;
typedef struct os_memory_geometry os_memory_geometry;
typedef struct os_memory_state os_memory_state;

#include <nuttx/typed/fmc.h>
#include <nuttx/typed/memory.h>
#include <nuttx/typed/memory_domain.h>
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

typedef struct os_fmc_backend_ops { os_abi_header abi; os_result (*describe)(void *context, os_device_id device, os_fmc_caps *out); os_result (*configure)(void *context, os_device_id device, const os_fmc_register_plan *plans, uint32_t count); os_result (*execute_init)(void *context, os_device_id device, const os_fmc_init_command *command, os_deadline deadline); os_result (*get_actual_state)(void *context, os_device_id target, os_memory_state *out); os_result (*enter_self_refresh)(void *context, os_device_id target, os_deadline deadline); os_result (*leave_self_refresh)(void *context, os_device_id target, os_deadline deadline); } os_fmc_backend_ops;
typedef struct os_fmc_init_command { uint32_t opcode; uint32_t bank_mask; uint32_t count; uint32_t mode; OS_TYPED_HEADER_ALIGNAS(8) uint64_t minimum_delay_ns; } os_fmc_init_command;
typedef struct os_fmc_register_plan { OS_TYPED_HEADER_ALIGNAS(8) os_device_id controller_device_id; OS_TYPED_HEADER_ALIGNAS(8) os_device_id target_device_id; os_backing_id backing_id; uint32_t bank_id; uint32_t target_kind; OS_TYPED_HEADER_ALIGNAS(8) os_memory_geometry geometry; uint32_t cas_latency_cycles; uint32_t burst_length; uint32_t burst_type; uint32_t write_burst_mode; uint32_t read_pipe_cycles; uint32_t read_burst_enabled; uint32_t sdram_mode_register; OS_TYPED_HEADER_ALIGNAS(8) uint64_t actual_clock_hz; uint32_t trcd; uint32_t trp; uint32_t tras; uint32_t trc; uint32_t txsr; uint32_t tmrd; uint32_t twr; uint32_t refresh_cycles; uint32_t address_setup; uint32_t address_hold; uint32_t data_setup; uint32_t bus_turnaround; uint32_t access; uint32_t recovery; uint32_t wait_signal_mode; uint32_t synchronous_mode; uint32_t ecc_mode; uint32_t nand_page_bytes; uint32_t nand_spare_bytes; uint32_t nand_pages_per_block; uint32_t lcd_command_offset; uint32_t lcd_data_offset; } os_fmc_register_plan;
OS_TYPED_HEADER_ASSERT(sizeof(os_fmc_register_plan) == 208, "os_fmc_register_plan size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_fmc_register_plan) == 8, "os_fmc_register_plan alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, controller_device_id) == 0, "os_fmc_register_plan.controller_device_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, target_device_id) == 8, "os_fmc_register_plan.target_device_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, backing_id) == 16, "os_fmc_register_plan.backing_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, bank_id) == 20, "os_fmc_register_plan.bank_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, target_kind) == 24, "os_fmc_register_plan.target_kind offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, geometry) == 32, "os_fmc_register_plan.geometry offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, cas_latency_cycles) == 80, "os_fmc_register_plan.cas_latency_cycles offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, burst_length) == 84, "os_fmc_register_plan.burst_length offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, burst_type) == 88, "os_fmc_register_plan.burst_type offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, write_burst_mode) == 92, "os_fmc_register_plan.write_burst_mode offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, read_pipe_cycles) == 96, "os_fmc_register_plan.read_pipe_cycles offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, read_burst_enabled) == 100, "os_fmc_register_plan.read_burst_enabled offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, sdram_mode_register) == 104, "os_fmc_register_plan.sdram_mode_register offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, actual_clock_hz) == 112, "os_fmc_register_plan.actual_clock_hz offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, trcd) == 120, "os_fmc_register_plan.trcd offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, trp) == 124, "os_fmc_register_plan.trp offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, tras) == 128, "os_fmc_register_plan.tras offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, trc) == 132, "os_fmc_register_plan.trc offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, txsr) == 136, "os_fmc_register_plan.txsr offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, tmrd) == 140, "os_fmc_register_plan.tmrd offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, twr) == 144, "os_fmc_register_plan.twr offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, refresh_cycles) == 148, "os_fmc_register_plan.refresh_cycles offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, address_setup) == 152, "os_fmc_register_plan.address_setup offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, address_hold) == 156, "os_fmc_register_plan.address_hold offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, data_setup) == 160, "os_fmc_register_plan.data_setup offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, bus_turnaround) == 164, "os_fmc_register_plan.bus_turnaround offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, access) == 168, "os_fmc_register_plan.access offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, recovery) == 172, "os_fmc_register_plan.recovery offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, wait_signal_mode) == 176, "os_fmc_register_plan.wait_signal_mode offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, synchronous_mode) == 180, "os_fmc_register_plan.synchronous_mode offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, ecc_mode) == 184, "os_fmc_register_plan.ecc_mode offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, nand_page_bytes) == 188, "os_fmc_register_plan.nand_page_bytes offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, nand_spare_bytes) == 192, "os_fmc_register_plan.nand_spare_bytes offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, nand_pages_per_block) == 196, "os_fmc_register_plan.nand_pages_per_block offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, lcd_command_offset) == 200, "os_fmc_register_plan.lcd_command_offset offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_fmc_register_plan, lcd_data_offset) == 204, "os_fmc_register_plan.lcd_data_offset offset");

os_result os_fmc_backend_register(os_descriptor_id controller, const os_fmc_backend_ops *ops, void *context);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
