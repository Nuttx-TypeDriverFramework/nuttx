/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#include <generated/typed/typed_source_projection.h>
#include <stddef.h>
#include <limits.h>
#include <stdbool.h>
#include <string.h>
#include <nuttx/typed/adc.h>
#include <nuttx/typed/audio.h>
#include <nuttx/typed/backend/adc.h>
#include <nuttx/typed/backend/arch_critical.h>
#include <nuttx/typed/backend/audio.h>
#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/backend/camera.h>
#include <nuttx/typed/backend/can.h>
#include <nuttx/typed/backend/crc.h>
#include <nuttx/typed/backend/dac.h>
#include <nuttx/typed/backend/display.h>
#include <nuttx/typed/backend/dma-route.h>
#include <nuttx/typed/backend/entropy.h>
#include <nuttx/typed/backend/ethernet.h>
#include <nuttx/typed/backend/fmc-memory.h>
#include <nuttx/typed/backend/gpio.h>
#include <nuttx/typed/backend/i2c.h>
#include <nuttx/typed/backend/mtd.h>
#include <nuttx/typed/backend/pwm.h>
#include <nuttx/typed/backend/qspi-ospi.h>
#include <nuttx/typed/backend/request.h>
#include <nuttx/typed/backend/rtc.h>
#include <nuttx/typed/backend/sdmmc.h>
#include <nuttx/typed/backend/sensor.h>
#include <nuttx/typed/backend/soc_clock_binding.h>
#include <nuttx/typed/backend/spi.h>
#include <nuttx/typed/backend/timer.h>
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/usb-device.h>
#include <nuttx/typed/backend/usb-host.h>
#include <nuttx/typed/backend/watchdog.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/bsp.h>
#include <nuttx/typed/camera.h>
#include <nuttx/typed/can.h>
#include <nuttx/typed/console_service.h>
#include <nuttx/typed/crc.h>
#include <nuttx/typed/dac.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/device_query.h>
#include <nuttx/typed/diagnostics.h>
#include <nuttx/typed/display.h>
#include <nuttx/typed/entropy.h>
#include <nuttx/typed/ethernet.h>
#include <nuttx/typed/fmc.h>
#include <nuttx/typed/gpio.h>
#include <nuttx/typed/i2c.h>
#include <nuttx/typed/memory.h>
#include <nuttx/typed/memory_domain.h>
#include <nuttx/typed/mtd.h>
#include <nuttx/typed/namespace.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/platform_provider.h>
#include <nuttx/typed/pm.h>
#include <nuttx/typed/pwm.h>
#include <nuttx/typed/qspi.h>
#include <nuttx/typed/resource.h>
#include <nuttx/typed/rtc.h>
#include <nuttx/typed/runtime_services.h>
#include <nuttx/typed/sdmmc.h>
#include <nuttx/typed/sensor.h>
#include <nuttx/typed/shell.h>
#include <nuttx/typed/spi.h>
#include <nuttx/typed/timer.h>
#include <nuttx/typed/uart.h>
#include <nuttx/typed/usb-device.h>
#include <nuttx/typed/usb-host.h>
#include <nuttx/typed/watchdog.h>

_Static_assert(sizeof(os_adc_channel_config) == 24u, "canonical size os_adc_channel_config");
_Static_assert(offsetof(os_adc_channel_config, abi) == 0u, "canonical field os_adc_channel_config.abi");
_Static_assert(offsetof(os_adc_channel_config, channel_id) == 8u, "canonical field os_adc_channel_config.channel_id");
_Static_assert(offsetof(os_adc_channel_config, sample_cycles_x2) == 12u, "canonical field os_adc_channel_config.sample_cycles_x2");
_Static_assert(offsetof(os_adc_channel_config, differential) == 16u, "canonical field os_adc_channel_config.differential");
_Static_assert(offsetof(os_adc_channel_config, reserved) == 20u, "canonical field os_adc_channel_config.reserved");
_Static_assert(sizeof(os_fmc_init_command) == 24u, "canonical size os_fmc_init_command");
_Static_assert(offsetof(os_fmc_init_command, opcode) == 0u, "canonical field os_fmc_init_command.opcode");
_Static_assert(offsetof(os_fmc_init_command, bank_mask) == 4u, "canonical field os_fmc_init_command.bank_mask");
_Static_assert(offsetof(os_fmc_init_command, count) == 8u, "canonical field os_fmc_init_command.count");
_Static_assert(offsetof(os_fmc_init_command, mode) == 12u, "canonical field os_fmc_init_command.mode");
_Static_assert(offsetof(os_fmc_init_command, minimum_delay_ns) == 16u, "canonical field os_fmc_init_command.minimum_delay_ns");
_Static_assert(sizeof(os_fmc_async_timing) == 56u, "canonical size os_fmc_async_timing");
_Static_assert(offsetof(os_fmc_async_timing, address_setup_ns) == 0u, "canonical field os_fmc_async_timing.address_setup_ns");
_Static_assert(offsetof(os_fmc_async_timing, address_hold_ns) == 8u, "canonical field os_fmc_async_timing.address_hold_ns");
_Static_assert(offsetof(os_fmc_async_timing, data_setup_ns) == 16u, "canonical field os_fmc_async_timing.data_setup_ns");
_Static_assert(offsetof(os_fmc_async_timing, bus_turnaround_ns) == 24u, "canonical field os_fmc_async_timing.bus_turnaround_ns");
_Static_assert(offsetof(os_fmc_async_timing, access_ns) == 32u, "canonical field os_fmc_async_timing.access_ns");
_Static_assert(offsetof(os_fmc_async_timing, recovery_ns) == 40u, "canonical field os_fmc_async_timing.recovery_ns");
_Static_assert(offsetof(os_fmc_async_timing, wait_signal_mode) == 48u, "canonical field os_fmc_async_timing.wait_signal_mode");
_Static_assert(offsetof(os_fmc_async_timing, synchronous_mode) == 52u, "canonical field os_fmc_async_timing.synchronous_mode");
_Static_assert(sizeof(os_fmc_init_sequence) == 8u, "canonical size os_fmc_init_sequence");
_Static_assert(offsetof(os_fmc_init_sequence, first_command) == 0u, "canonical field os_fmc_init_sequence.first_command");
_Static_assert(offsetof(os_fmc_init_sequence, command_count) == 4u, "canonical field os_fmc_init_sequence.command_count");
_Static_assert(sizeof(os_fmc_options) == 56u, "canonical size os_fmc_options");
_Static_assert(offsetof(os_fmc_options, abi) == 0u, "canonical field os_fmc_options.abi");
_Static_assert(offsetof(os_fmc_options, total_bytes) == 8u, "canonical field os_fmc_options.total_bytes");
_Static_assert(offsetof(os_fmc_options, binding_version) == 12u, "canonical field os_fmc_options.binding_version");
_Static_assert(offsetof(os_fmc_options, targets) == 16u, "canonical field os_fmc_options.targets");
_Static_assert(offsetof(os_fmc_options, sdram_timings) == 24u, "canonical field os_fmc_options.sdram_timings");
_Static_assert(offsetof(os_fmc_options, async_timings) == 32u, "canonical field os_fmc_options.async_timings");
_Static_assert(offsetof(os_fmc_options, sequences) == 40u, "canonical field os_fmc_options.sequences");
_Static_assert(offsetof(os_fmc_options, commands) == 48u, "canonical field os_fmc_options.commands");
_Static_assert(sizeof(os_fmc_target_desc) == 160u, "canonical size os_fmc_target_desc");
_Static_assert(offsetof(os_fmc_target_desc, controller_device_id) == 0u, "canonical field os_fmc_target_desc.controller_device_id");
_Static_assert(offsetof(os_fmc_target_desc, target_device_id) == 8u, "canonical field os_fmc_target_desc.target_device_id");
_Static_assert(offsetof(os_fmc_target_desc, backing_id) == 16u, "canonical field os_fmc_target_desc.backing_id");
_Static_assert(offsetof(os_fmc_target_desc, kind) == 20u, "canonical field os_fmc_target_desc.kind");
_Static_assert(offsetof(os_fmc_target_desc, bank_id) == 24u, "canonical field os_fmc_target_desc.bank_id");
_Static_assert(offsetof(os_fmc_target_desc, clock_resource_id) == 28u, "canonical field os_fmc_target_desc.clock_resource_id");
_Static_assert(offsetof(os_fmc_target_desc, pin_group_id) == 32u, "canonical field os_fmc_target_desc.pin_group_id");
_Static_assert(offsetof(os_fmc_target_desc, power_resource_id) == 36u, "canonical field os_fmc_target_desc.power_resource_id");
_Static_assert(offsetof(os_fmc_target_desc, geometry) == 40u, "canonical field os_fmc_target_desc.geometry");
_Static_assert(offsetof(os_fmc_target_desc, timing_index) == 88u, "canonical field os_fmc_target_desc.timing_index");
_Static_assert(offsetof(os_fmc_target_desc, initialization_sequence_index) == 92u, "canonical field os_fmc_target_desc.initialization_sequence_index");
_Static_assert(offsetof(os_fmc_target_desc, cas_latency_cycles) == 96u, "canonical field os_fmc_target_desc.cas_latency_cycles");
_Static_assert(offsetof(os_fmc_target_desc, burst_length) == 100u, "canonical field os_fmc_target_desc.burst_length");
_Static_assert(offsetof(os_fmc_target_desc, burst_type) == 104u, "canonical field os_fmc_target_desc.burst_type");
_Static_assert(offsetof(os_fmc_target_desc, write_burst_mode) == 108u, "canonical field os_fmc_target_desc.write_burst_mode");
_Static_assert(offsetof(os_fmc_target_desc, read_pipe_cycles) == 112u, "canonical field os_fmc_target_desc.read_pipe_cycles");
_Static_assert(offsetof(os_fmc_target_desc, read_burst_enabled) == 116u, "canonical field os_fmc_target_desc.read_burst_enabled");
_Static_assert(offsetof(os_fmc_target_desc, power_up_delay_ns) == 120u, "canonical field os_fmc_target_desc.power_up_delay_ns");
_Static_assert(offsetof(os_fmc_target_desc, refresh_row_count) == 128u, "canonical field os_fmc_target_desc.refresh_row_count");
_Static_assert(offsetof(os_fmc_target_desc, sdram_mode_register) == 132u, "canonical field os_fmc_target_desc.sdram_mode_register");
_Static_assert(offsetof(os_fmc_target_desc, ecc_mode) == 136u, "canonical field os_fmc_target_desc.ecc_mode");
_Static_assert(offsetof(os_fmc_target_desc, nand_page_bytes) == 140u, "canonical field os_fmc_target_desc.nand_page_bytes");
_Static_assert(offsetof(os_fmc_target_desc, nand_spare_bytes) == 144u, "canonical field os_fmc_target_desc.nand_spare_bytes");
_Static_assert(offsetof(os_fmc_target_desc, nand_pages_per_block) == 148u, "canonical field os_fmc_target_desc.nand_pages_per_block");
_Static_assert(offsetof(os_fmc_target_desc, lcd_command_offset) == 152u, "canonical field os_fmc_target_desc.lcd_command_offset");
_Static_assert(offsetof(os_fmc_target_desc, lcd_data_offset) == 156u, "canonical field os_fmc_target_desc.lcd_data_offset");
_Static_assert(sizeof(os_sdram_timing) == 96u, "canonical size os_sdram_timing");
_Static_assert(offsetof(os_sdram_timing, trcd_ns) == 0u, "canonical field os_sdram_timing.trcd_ns");
_Static_assert(offsetof(os_sdram_timing, trp_ns) == 8u, "canonical field os_sdram_timing.trp_ns");
_Static_assert(offsetof(os_sdram_timing, tras_ns) == 16u, "canonical field os_sdram_timing.tras_ns");
_Static_assert(offsetof(os_sdram_timing, trc_ns) == 24u, "canonical field os_sdram_timing.trc_ns");
_Static_assert(offsetof(os_sdram_timing, txsr_ns) == 32u, "canonical field os_sdram_timing.txsr_ns");
_Static_assert(offsetof(os_sdram_timing, tmrd_ns) == 40u, "canonical field os_sdram_timing.tmrd_ns");
_Static_assert(offsetof(os_sdram_timing, twr_ns) == 48u, "canonical field os_sdram_timing.twr_ns");
_Static_assert(offsetof(os_sdram_timing, refresh_max_interval_ns) == 56u, "canonical field os_sdram_timing.refresh_max_interval_ns");
_Static_assert(offsetof(os_sdram_timing, minimum_trcd_cycles) == 64u, "canonical field os_sdram_timing.minimum_trcd_cycles");
_Static_assert(offsetof(os_sdram_timing, minimum_trp_cycles) == 68u, "canonical field os_sdram_timing.minimum_trp_cycles");
_Static_assert(offsetof(os_sdram_timing, minimum_tras_cycles) == 72u, "canonical field os_sdram_timing.minimum_tras_cycles");
_Static_assert(offsetof(os_sdram_timing, minimum_trc_cycles) == 76u, "canonical field os_sdram_timing.minimum_trc_cycles");
_Static_assert(offsetof(os_sdram_timing, minimum_txsr_cycles) == 80u, "canonical field os_sdram_timing.minimum_txsr_cycles");
_Static_assert(offsetof(os_sdram_timing, minimum_tmrd_cycles) == 84u, "canonical field os_sdram_timing.minimum_tmrd_cycles");
_Static_assert(offsetof(os_sdram_timing, minimum_twr_cycles) == 88u, "canonical field os_sdram_timing.minimum_twr_cycles");
_Static_assert(offsetof(os_sdram_timing, refresh_safety_cycles) == 92u, "canonical field os_sdram_timing.refresh_safety_cycles");
_Static_assert(sizeof(os_dma_route_options) == 52u, "canonical size os_dma_route_options");
_Static_assert(offsetof(os_dma_route_options, abi) == 0u, "canonical field os_dma_route_options.abi");
_Static_assert(offsetof(os_dma_route_options, path_id) == 8u, "canonical field os_dma_route_options.path_id");
_Static_assert(offsetof(os_dma_route_options, channel_group) == 12u, "canonical field os_dma_route_options.channel_group");
_Static_assert(offsetof(os_dma_route_options, master_id) == 16u, "canonical field os_dma_route_options.master_id");
_Static_assert(offsetof(os_dma_route_options, route_id) == 20u, "canonical field os_dma_route_options.route_id");
_Static_assert(offsetof(os_dma_route_options, direction_mask) == 24u, "canonical field os_dma_route_options.direction_mask");
_Static_assert(offsetof(os_dma_route_options, width_mask) == 28u, "canonical field os_dma_route_options.width_mask");
_Static_assert(offsetof(os_dma_route_options, burst_bytes) == 32u, "canonical field os_dma_route_options.burst_bytes");
_Static_assert(offsetof(os_dma_route_options, channel_ids_offset) == 36u, "canonical field os_dma_route_options.channel_ids_offset");
_Static_assert(offsetof(os_dma_route_options, channel_ids_count) == 40u, "canonical field os_dma_route_options.channel_ids_count");
_Static_assert(offsetof(os_dma_route_options, reservation_id) == 44u, "canonical field os_dma_route_options.reservation_id");
_Static_assert(offsetof(os_dma_route_options, maximum_waiters) == 48u, "canonical field os_dma_route_options.maximum_waiters");
_Static_assert(sizeof(os_memory_domain_options) == 24u, "canonical size os_memory_domain_options");
_Static_assert(offsetof(os_memory_domain_options, abi) == 0u, "canonical field os_memory_domain_options.abi");
_Static_assert(offsetof(os_memory_domain_options, backing_id) == 8u, "canonical field os_memory_domain_options.backing_id");
_Static_assert(offsetof(os_memory_domain_options, require_ready) == 12u, "canonical field os_memory_domain_options.require_ready");
_Static_assert(offsetof(os_memory_domain_options, retention_required) == 16u, "canonical field os_memory_domain_options.retention_required");
_Static_assert(offsetof(os_memory_domain_options, runtime_change_mask) == 20u, "canonical field os_memory_domain_options.runtime_change_mask");
_Static_assert(sizeof(os_memory_geometry) == 48u, "canonical size os_memory_geometry");
_Static_assert(offsetof(os_memory_geometry, abi) == 0u, "canonical field os_memory_geometry.abi");
_Static_assert(offsetof(os_memory_geometry, row_bits) == 8u, "canonical field os_memory_geometry.row_bits");
_Static_assert(offsetof(os_memory_geometry, column_bits) == 12u, "canonical field os_memory_geometry.column_bits");
_Static_assert(offsetof(os_memory_geometry, internal_bank_count) == 16u, "canonical field os_memory_geometry.internal_bank_count");
_Static_assert(offsetof(os_memory_geometry, data_width_bits) == 20u, "canonical field os_memory_geometry.data_width_bits");
_Static_assert(offsetof(os_memory_geometry, rank_count) == 24u, "canonical field os_memory_geometry.rank_count");
_Static_assert(offsetof(os_memory_geometry, capacity_bytes) == 32u, "canonical field os_memory_geometry.capacity_bytes");
_Static_assert(offsetof(os_memory_geometry, mapped_base) == 40u, "canonical field os_memory_geometry.mapped_base");
_Static_assert(sizeof(os_platform_alias) == 16u, "canonical size os_platform_alias");
_Static_assert(offsetof(os_platform_alias, device_id) == 0u, "canonical field os_platform_alias.device_id");
_Static_assert(offsetof(os_platform_alias, path) == 8u, "canonical field os_platform_alias.path");
_Static_assert(sizeof(os_platform_boot_action) == 32u, "canonical size os_platform_boot_action");
_Static_assert(offsetof(os_platform_boot_action, stage) == 0u, "canonical field os_platform_boot_action.stage");
_Static_assert(offsetof(os_platform_boot_action, operation) == 4u, "canonical field os_platform_boot_action.operation");
_Static_assert(offsetof(os_platform_boot_action, provider) == 8u, "canonical field os_platform_boot_action.provider");
_Static_assert(offsetof(os_platform_boot_action, reservation_id) == 16u, "canonical field os_platform_boot_action.reservation_id");
_Static_assert(offsetof(os_platform_boot_action, parameter) == 20u, "canonical field os_platform_boot_action.parameter");
_Static_assert(offsetof(os_platform_boot_action, timeout_ns) == 24u, "canonical field os_platform_boot_action.timeout_ns");
_Static_assert(sizeof(os_platform_bus_descriptor) == 48u, "canonical size os_platform_bus_descriptor");
_Static_assert(offsetof(os_platform_bus_descriptor, abi) == 0u, "canonical field os_platform_bus_descriptor.abi");
_Static_assert(offsetof(os_platform_bus_descriptor, id) == 8u, "canonical field os_platform_bus_descriptor.id");
_Static_assert(offsetof(os_platform_bus_descriptor, parent_bus_id) == 12u, "canonical field os_platform_bus_descriptor.parent_bus_id");
_Static_assert(offsetof(os_platform_bus_descriptor, clock_output_id) == 16u, "canonical field os_platform_bus_descriptor.clock_output_id");
_Static_assert(offsetof(os_platform_bus_descriptor, address_cells) == 20u, "canonical field os_platform_bus_descriptor.address_cells");
_Static_assert(offsetof(os_platform_bus_descriptor, size_cells) == 24u, "canonical field os_platform_bus_descriptor.size_cells");
_Static_assert(offsetof(os_platform_bus_descriptor, maximum_targets) == 28u, "canonical field os_platform_bus_descriptor.maximum_targets");
_Static_assert(offsetof(os_platform_bus_descriptor, address_base) == 32u, "canonical field os_platform_bus_descriptor.address_base");
_Static_assert(offsetof(os_platform_bus_descriptor, address_length) == 40u, "canonical field os_platform_bus_descriptor.address_length");
_Static_assert(sizeof(os_platform_cpu) == 32u, "canonical size os_platform_cpu");
_Static_assert(offsetof(os_platform_cpu, id) == 0u, "canonical field os_platform_cpu.id");
_Static_assert(offsetof(os_platform_cpu, cpu_index) == 4u, "canonical field os_platform_cpu.cpu_index");
_Static_assert(offsetof(os_platform_cpu, master_id) == 8u, "canonical field os_platform_cpu.master_id");
_Static_assert(offsetof(os_platform_cpu, root_clock_id) == 12u, "canonical field os_platform_cpu.root_clock_id");
_Static_assert(offsetof(os_platform_cpu, power_id) == 16u, "canonical field os_platform_cpu.power_id");
_Static_assert(offsetof(os_platform_cpu, enabled) == 20u, "canonical field os_platform_cpu.enabled");
_Static_assert(offsetof(os_platform_cpu, compatible) == 24u, "canonical field os_platform_cpu.compatible");
_Static_assert(sizeof(os_platform_default) == 32u, "canonical size os_platform_default");
_Static_assert(offsetof(os_platform_default, device_id) == 0u, "canonical field os_platform_default.device_id");
_Static_assert(offsetof(os_platform_default, role) == 8u, "canonical field os_platform_default.role");
_Static_assert(offsetof(os_platform_default, option_binding_id) == 12u, "canonical field os_platform_default.option_binding_id");
_Static_assert(offsetof(os_platform_default, option_major) == 16u, "canonical field os_platform_default.option_major");
_Static_assert(offsetof(os_platform_default, option_minor) == 18u, "canonical field os_platform_default.option_minor");
_Static_assert(offsetof(os_platform_default, option_offset) == 20u, "canonical field os_platform_default.option_offset");
_Static_assert(offsetof(os_platform_default, option_size) == 24u, "canonical field os_platform_default.option_size");
_Static_assert(offsetof(os_platform_default, reserved) == 28u, "canonical field os_platform_default.reserved");
_Static_assert(sizeof(os_platform_dependency) == 40u, "canonical size os_platform_dependency");
_Static_assert(offsetof(os_platform_dependency, consumer_kind) == 0u, "canonical field os_platform_dependency.consumer_kind");
_Static_assert(offsetof(os_platform_dependency, consumer_resource_id) == 4u, "canonical field os_platform_dependency.consumer_resource_id");
_Static_assert(offsetof(os_platform_dependency, consumer_device_id) == 8u, "canonical field os_platform_dependency.consumer_device_id");
_Static_assert(offsetof(os_platform_dependency, provider_kind) == 16u, "canonical field os_platform_dependency.provider_kind");
_Static_assert(offsetof(os_platform_dependency, provider_resource_id) == 20u, "canonical field os_platform_dependency.provider_resource_id");
_Static_assert(offsetof(os_platform_dependency, provider_device_id) == 24u, "canonical field os_platform_dependency.provider_device_id");
_Static_assert(offsetof(os_platform_dependency, boot_stage) == 32u, "canonical field os_platform_dependency.boot_stage");
_Static_assert(offsetof(os_platform_dependency, flags) == 36u, "canonical field os_platform_dependency.flags");
_Static_assert(sizeof(os_platform_description) == 160u, "canonical size os_platform_description");
_Static_assert(offsetof(os_platform_description, abi) == 0u, "canonical field os_platform_description.abi");
_Static_assert(offsetof(os_platform_description, schema_id) == 8u, "canonical field os_platform_description.schema_id");
_Static_assert(offsetof(os_platform_description, total_size) == 12u, "canonical field os_platform_description.total_size");
_Static_assert(offsetof(os_platform_description, product_id) == 16u, "canonical field os_platform_description.product_id");
_Static_assert(offsetof(os_platform_description, revision) == 24u, "canonical field os_platform_description.revision");
_Static_assert(offsetof(os_platform_description, strings) == 32u, "canonical field os_platform_description.strings");
_Static_assert(offsetof(os_platform_description, cpus) == 40u, "canonical field os_platform_description.cpus");
_Static_assert(offsetof(os_platform_description, devices) == 48u, "canonical field os_platform_description.devices");
_Static_assert(offsetof(os_platform_description, clocks) == 56u, "canonical field os_platform_description.clocks");
_Static_assert(offsetof(os_platform_description, clock_outputs) == 64u, "canonical field os_platform_description.clock_outputs");
_Static_assert(offsetof(os_platform_description, resources) == 72u, "canonical field os_platform_description.resources");
_Static_assert(offsetof(os_platform_description, resource_refs) == 80u, "canonical field os_platform_description.resource_refs");
_Static_assert(offsetof(os_platform_description, dependencies) == 88u, "canonical field os_platform_description.dependencies");
_Static_assert(offsetof(os_platform_description, aliases) == 96u, "canonical field os_platform_description.aliases");
_Static_assert(offsetof(os_platform_description, defaults) == 104u, "canonical field os_platform_description.defaults");
_Static_assert(offsetof(os_platform_description, option_bytes) == 112u, "canonical field os_platform_description.option_bytes");
_Static_assert(offsetof(os_platform_description, memory_intents) == 120u, "canonical field os_platform_description.memory_intents");
_Static_assert(offsetof(os_platform_description, placements) == 128u, "canonical field os_platform_description.placements");
_Static_assert(offsetof(os_platform_description, external_memories) == 136u, "canonical field os_platform_description.external_memories");
_Static_assert(offsetof(os_platform_description, boot_actions) == 144u, "canonical field os_platform_description.boot_actions");
_Static_assert(offsetof(os_platform_description, flags) == 152u, "canonical field os_platform_description.flags");
_Static_assert(offsetof(os_platform_description, reserved) == 156u, "canonical field os_platform_description.reserved");
_Static_assert(sizeof(os_platform_device) == 88u, "canonical size os_platform_device");
_Static_assert(offsetof(os_platform_device, device_id) == 0u, "canonical field os_platform_device.device_id");
_Static_assert(offsetof(os_platform_device, parent_device_id) == 8u, "canonical field os_platform_device.parent_device_id");
_Static_assert(offsetof(os_platform_device, path) == 16u, "canonical field os_platform_device.path");
_Static_assert(offsetof(os_platform_device, compatible) == 24u, "canonical field os_platform_device.compatible");
_Static_assert(offsetof(os_platform_device, family_id) == 32u, "canonical field os_platform_device.family_id");
_Static_assert(offsetof(os_platform_device, binding_id) == 36u, "canonical field os_platform_device.binding_id");
_Static_assert(offsetof(os_platform_device, binding_major) == 40u, "canonical field os_platform_device.binding_major");
_Static_assert(offsetof(os_platform_device, binding_minor) == 42u, "canonical field os_platform_device.binding_minor");
_Static_assert(offsetof(os_platform_device, enabled) == 44u, "canonical field os_platform_device.enabled");
_Static_assert(offsetof(os_platform_device, descriptor_id) == 48u, "canonical field os_platform_device.descriptor_id");
_Static_assert(offsetof(os_platform_device, descriptor_reserved) == 52u, "canonical field os_platform_device.descriptor_reserved");
_Static_assert(offsetof(os_platform_device, register_base) == 56u, "canonical field os_platform_device.register_base");
_Static_assert(offsetof(os_platform_device, register_length) == 64u, "canonical field os_platform_device.register_length");
_Static_assert(offsetof(os_platform_device, resource_first) == 72u, "canonical field os_platform_device.resource_first");
_Static_assert(offsetof(os_platform_device, resource_count) == 76u, "canonical field os_platform_device.resource_count");
_Static_assert(offsetof(os_platform_device, default_first) == 80u, "canonical field os_platform_device.default_first");
_Static_assert(offsetof(os_platform_device, default_count) == 84u, "canonical field os_platform_device.default_count");
_Static_assert(sizeof(os_platform_external_memory) == 56u, "canonical size os_platform_external_memory");
_Static_assert(offsetof(os_platform_external_memory, controller_device_id) == 0u, "canonical field os_platform_external_memory.controller_device_id");
_Static_assert(offsetof(os_platform_external_memory, region_id) == 8u, "canonical field os_platform_external_memory.region_id");
_Static_assert(offsetof(os_platform_external_memory, clock_id) == 12u, "canonical field os_platform_external_memory.clock_id");
_Static_assert(offsetof(os_platform_external_memory, base) == 16u, "canonical field os_platform_external_memory.base");
_Static_assert(offsetof(os_platform_external_memory, length) == 24u, "canonical field os_platform_external_memory.length");
_Static_assert(offsetof(os_platform_external_memory, bank) == 32u, "canonical field os_platform_external_memory.bank");
_Static_assert(offsetof(os_platform_external_memory, kind) == 36u, "canonical field os_platform_external_memory.kind");
_Static_assert(offsetof(os_platform_external_memory, enabled) == 40u, "canonical field os_platform_external_memory.enabled");
_Static_assert(offsetof(os_platform_external_memory, default_index) == 44u, "canonical field os_platform_external_memory.default_index");
_Static_assert(offsetof(os_platform_external_memory, provider_binding_id) == 48u, "canonical field os_platform_external_memory.provider_binding_id");
_Static_assert(offsetof(os_platform_external_memory, reserved) == 52u, "canonical field os_platform_external_memory.reserved");
_Static_assert(sizeof(os_platform_memory_intent) == 40u, "canonical size os_platform_memory_intent");
_Static_assert(offsetof(os_platform_memory_intent, region_id) == 0u, "canonical field os_platform_memory_intent.region_id");
_Static_assert(offsetof(os_platform_memory_intent, domain_id) == 4u, "canonical field os_platform_memory_intent.domain_id");
_Static_assert(offsetof(os_platform_memory_intent, desired_base) == 8u, "canonical field os_platform_memory_intent.desired_base");
_Static_assert(offsetof(os_platform_memory_intent, desired_length) == 16u, "canonical field os_platform_memory_intent.desired_length");
_Static_assert(offsetof(os_platform_memory_intent, cache_policy) == 24u, "canonical field os_platform_memory_intent.cache_policy");
_Static_assert(offsetof(os_platform_memory_intent, cpu_permissions) == 28u, "canonical field os_platform_memory_intent.cpu_permissions");
_Static_assert(offsetof(os_platform_memory_intent, usage_flags) == 32u, "canonical field os_platform_memory_intent.usage_flags");
_Static_assert(offsetof(os_platform_memory_intent, reserved) == 36u, "canonical field os_platform_memory_intent.reserved");
_Static_assert(sizeof(os_platform_placement) == 32u, "canonical size os_platform_placement");
_Static_assert(offsetof(os_platform_placement, region_id) == 0u, "canonical field os_platform_placement.region_id");
_Static_assert(offsetof(os_platform_placement, purpose) == 4u, "canonical field os_platform_placement.purpose");
_Static_assert(offsetof(os_platform_placement, offset) == 8u, "canonical field os_platform_placement.offset");
_Static_assert(offsetof(os_platform_placement, length) == 16u, "canonical field os_platform_placement.length");
_Static_assert(offsetof(os_platform_placement, alignment) == 24u, "canonical field os_platform_placement.alignment");
_Static_assert(offsetof(os_platform_placement, owner_id) == 28u, "canonical field os_platform_placement.owner_id");
_Static_assert(sizeof(os_platform_resource) == 48u, "canonical size os_platform_resource");
_Static_assert(offsetof(os_platform_resource, id) == 0u, "canonical field os_platform_resource.id");
_Static_assert(offsetof(os_platform_resource, kind) == 4u, "canonical field os_platform_resource.kind");
_Static_assert(offsetof(os_platform_resource, provider_device_id) == 8u, "canonical field os_platform_resource.provider_device_id");
_Static_assert(offsetof(os_platform_resource, provider_index) == 16u, "canonical field os_platform_resource.provider_index");
_Static_assert(offsetof(os_platform_resource, flags) == 20u, "canonical field os_platform_resource.flags");
_Static_assert(offsetof(os_platform_resource, option_binding_id) == 24u, "canonical field os_platform_resource.option_binding_id");
_Static_assert(offsetof(os_platform_resource, option_major) == 28u, "canonical field os_platform_resource.option_major");
_Static_assert(offsetof(os_platform_resource, option_minor) == 30u, "canonical field os_platform_resource.option_minor");
_Static_assert(offsetof(os_platform_resource, option_offset) == 32u, "canonical field os_platform_resource.option_offset");
_Static_assert(offsetof(os_platform_resource, option_size) == 36u, "canonical field os_platform_resource.option_size");
_Static_assert(offsetof(os_platform_resource, reserved) == 40u, "canonical field os_platform_resource.reserved");
_Static_assert(sizeof(os_platform_resource_ref) == 24u, "canonical size os_platform_resource_ref");
_Static_assert(offsetof(os_platform_resource_ref, device_id) == 0u, "canonical field os_platform_resource_ref.device_id");
_Static_assert(offsetof(os_platform_resource_ref, kind) == 8u, "canonical field os_platform_resource_ref.kind");
_Static_assert(offsetof(os_platform_resource_ref, resource_id) == 12u, "canonical field os_platform_resource_ref.resource_id");
_Static_assert(offsetof(os_platform_resource_ref, role) == 16u, "canonical field os_platform_resource_ref.role");
_Static_assert(offsetof(os_platform_resource_ref, parameter) == 20u, "canonical field os_platform_resource_ref.parameter");
_Static_assert(sizeof(os_clock_output_desc) == 32u, "canonical size os_clock_output_desc");
_Static_assert(offsetof(os_clock_output_desc, abi) == 0u, "canonical field os_clock_output_desc.abi");
_Static_assert(offsetof(os_clock_output_desc, output_id) == 8u, "canonical field os_clock_output_desc.output_id");
_Static_assert(offsetof(os_clock_output_desc, clock_id) == 12u, "canonical field os_clock_output_desc.clock_id");
_Static_assert(offsetof(os_clock_output_desc, desired_hz) == 16u, "canonical field os_clock_output_desc.desired_hz");
_Static_assert(offsetof(os_clock_output_desc, tolerance_ppm) == 24u, "canonical field os_clock_output_desc.tolerance_ppm");
_Static_assert(offsetof(os_clock_output_desc, enabled) == 28u, "canonical field os_clock_output_desc.enabled");
_Static_assert(sizeof(os_clock_switch_plan) == 48u, "canonical size os_clock_switch_plan");
_Static_assert(offsetof(os_clock_switch_plan, abi) == 0u, "canonical field os_clock_switch_plan.abi");
_Static_assert(offsetof(os_clock_switch_plan, resource_id) == 8u, "canonical field os_clock_switch_plan.resource_id");
_Static_assert(offsetof(os_clock_switch_plan, source_output_id) == 12u, "canonical field os_clock_switch_plan.source_output_id");
_Static_assert(offsetof(os_clock_switch_plan, power_id) == 16u, "canonical field os_clock_switch_plan.power_id");
_Static_assert(offsetof(os_clock_switch_plan, enabled) == 20u, "canonical field os_clock_switch_plan.enabled");
_Static_assert(offsetof(os_clock_switch_plan, ready_timeout_ns) == 24u, "canonical field os_clock_switch_plan.ready_timeout_ns");
_Static_assert(offsetof(os_clock_switch_plan, output_first) == 32u, "canonical field os_clock_switch_plan.output_first");
_Static_assert(offsetof(os_clock_switch_plan, output_count) == 36u, "canonical field os_clock_switch_plan.output_count");
_Static_assert(offsetof(os_clock_switch_plan, apply_flags) == 40u, "canonical field os_clock_switch_plan.apply_flags");
_Static_assert(offsetof(os_clock_switch_plan, reserved) == 44u, "canonical field os_clock_switch_plan.reserved");
_Static_assert(sizeof(os_irq_descriptor) == 32u, "canonical size os_irq_descriptor");
_Static_assert(offsetof(os_irq_descriptor, abi) == 0u, "canonical field os_irq_descriptor.abi");
_Static_assert(offsetof(os_irq_descriptor, resource_id) == 8u, "canonical field os_irq_descriptor.resource_id");
_Static_assert(offsetof(os_irq_descriptor, interrupt_id) == 12u, "canonical field os_irq_descriptor.interrupt_id");
_Static_assert(offsetof(os_irq_descriptor, trigger) == 16u, "canonical field os_irq_descriptor.trigger");
_Static_assert(offsetof(os_irq_descriptor, priority) == 20u, "canonical field os_irq_descriptor.priority");
_Static_assert(offsetof(os_irq_descriptor, cpu_index) == 24u, "canonical field os_irq_descriptor.cpu_index");
_Static_assert(offsetof(os_irq_descriptor, shared) == 28u, "canonical field os_irq_descriptor.shared");
_Static_assert(sizeof(os_pin_setting) == 32u, "canonical size os_pin_setting");
_Static_assert(offsetof(os_pin_setting, pin_id) == 0u, "canonical field os_pin_setting.pin_id");
_Static_assert(offsetof(os_pin_setting, function_id) == 4u, "canonical field os_pin_setting.function_id");
_Static_assert(offsetof(os_pin_setting, pull) == 8u, "canonical field os_pin_setting.pull");
_Static_assert(offsetof(os_pin_setting, drive) == 12u, "canonical field os_pin_setting.drive");
_Static_assert(offsetof(os_pin_setting, slew_id) == 16u, "canonical field os_pin_setting.slew_id");
_Static_assert(offsetof(os_pin_setting, output_initial) == 20u, "canonical field os_pin_setting.output_initial");
_Static_assert(offsetof(os_pin_setting, flags) == 24u, "canonical field os_pin_setting.flags");
_Static_assert(offsetof(os_pin_setting, reserved) == 28u, "canonical field os_pin_setting.reserved");
_Static_assert(sizeof(os_pin_state_options) == 32u, "canonical size os_pin_state_options");
_Static_assert(offsetof(os_pin_state_options, abi) == 0u, "canonical field os_pin_state_options.abi");
_Static_assert(offsetof(os_pin_state_options, resource_id) == 8u, "canonical field os_pin_state_options.resource_id");
_Static_assert(offsetof(os_pin_state_options, state) == 12u, "canonical field os_pin_state_options.state");
_Static_assert(offsetof(os_pin_state_options, shared_identical) == 16u, "canonical field os_pin_state_options.shared_identical");
_Static_assert(offsetof(os_pin_state_options, settings_offset) == 20u, "canonical field os_pin_state_options.settings_offset");
_Static_assert(offsetof(os_pin_state_options, settings_count) == 24u, "canonical field os_pin_state_options.settings_count");
_Static_assert(offsetof(os_pin_state_options, reserved) == 28u, "canonical field os_pin_state_options.reserved");
_Static_assert(sizeof(os_power_domain_descriptor) == 40u, "canonical size os_power_domain_descriptor");
_Static_assert(offsetof(os_power_domain_descriptor, abi) == 0u, "canonical field os_power_domain_descriptor.abi");
_Static_assert(offsetof(os_power_domain_descriptor, resource_id) == 8u, "canonical field os_power_domain_descriptor.resource_id");
_Static_assert(offsetof(os_power_domain_descriptor, parent_id) == 12u, "canonical field os_power_domain_descriptor.parent_id");
_Static_assert(offsetof(os_power_domain_descriptor, regulator_id) == 16u, "canonical field os_power_domain_descriptor.regulator_id");
_Static_assert(offsetof(os_power_domain_descriptor, initial_state) == 20u, "canonical field os_power_domain_descriptor.initial_state");
_Static_assert(offsetof(os_power_domain_descriptor, retention_required) == 24u, "canonical field os_power_domain_descriptor.retention_required");
_Static_assert(offsetof(os_power_domain_descriptor, reserved) == 28u, "canonical field os_power_domain_descriptor.reserved");
_Static_assert(offsetof(os_power_domain_descriptor, ready_timeout_ns) == 32u, "canonical field os_power_domain_descriptor.ready_timeout_ns");
_Static_assert(sizeof(os_regulator_descriptor) == 48u, "canonical size os_regulator_descriptor");
_Static_assert(offsetof(os_regulator_descriptor, abi) == 0u, "canonical field os_regulator_descriptor.abi");
_Static_assert(offsetof(os_regulator_descriptor, resource_id) == 8u, "canonical field os_regulator_descriptor.resource_id");
_Static_assert(offsetof(os_regulator_descriptor, parent_id) == 12u, "canonical field os_regulator_descriptor.parent_id");
_Static_assert(offsetof(os_regulator_descriptor, minimum_uv) == 16u, "canonical field os_regulator_descriptor.minimum_uv");
_Static_assert(offsetof(os_regulator_descriptor, maximum_uv) == 20u, "canonical field os_regulator_descriptor.maximum_uv");
_Static_assert(offsetof(os_regulator_descriptor, initial_uv) == 24u, "canonical field os_regulator_descriptor.initial_uv");
_Static_assert(offsetof(os_regulator_descriptor, initially_enabled) == 28u, "canonical field os_regulator_descriptor.initially_enabled");
_Static_assert(offsetof(os_regulator_descriptor, startup_delay_ns) == 32u, "canonical field os_regulator_descriptor.startup_delay_ns");
_Static_assert(offsetof(os_regulator_descriptor, ready_timeout_ns) == 40u, "canonical field os_regulator_descriptor.ready_timeout_ns");
_Static_assert(sizeof(os_reset_descriptor) == 32u, "canonical size os_reset_descriptor");
_Static_assert(offsetof(os_reset_descriptor, abi) == 0u, "canonical field os_reset_descriptor.abi");
_Static_assert(offsetof(os_reset_descriptor, resource_id) == 8u, "canonical field os_reset_descriptor.resource_id");
_Static_assert(offsetof(os_reset_descriptor, clock_output_id) == 12u, "canonical field os_reset_descriptor.clock_output_id");
_Static_assert(offsetof(os_reset_descriptor, reserved) == 16u, "canonical field os_reset_descriptor.reserved");
_Static_assert(offsetof(os_reset_descriptor, flags) == 20u, "canonical field os_reset_descriptor.flags");
_Static_assert(offsetof(os_reset_descriptor, minimum_pulse_ns) == 24u, "canonical field os_reset_descriptor.minimum_pulse_ns");
_Static_assert(sizeof(os_qspi_command_template) == 104u, "canonical size os_qspi_command_template");
_Static_assert(offsetof(os_qspi_command_template, instruction) == 0u, "canonical field os_qspi_command_template.instruction");
_Static_assert(offsetof(os_qspi_command_template, address) == 24u, "canonical field os_qspi_command_template.address");
_Static_assert(offsetof(os_qspi_command_template, alternate) == 48u, "canonical field os_qspi_command_template.alternate");
_Static_assert(offsetof(os_qspi_command_template, dummy_cycles) == 72u, "canonical field os_qspi_command_template.dummy_cycles");
_Static_assert(offsetof(os_qspi_command_template, data_width) == 76u, "canonical field os_qspi_command_template.data_width");
_Static_assert(offsetof(os_qspi_command_template, data_rate) == 80u, "canonical field os_qspi_command_template.data_rate");
_Static_assert(offsetof(os_qspi_command_template, direction) == 84u, "canonical field os_qspi_command_template.direction");
_Static_assert(offsetof(os_qspi_command_template, dqs_enabled) == 88u, "canonical field os_qspi_command_template.dqs_enabled");
_Static_assert(offsetof(os_qspi_command_template, chip_select) == 92u, "canonical field os_qspi_command_template.chip_select");
_Static_assert(offsetof(os_qspi_command_template, cs_high_ns) == 96u, "canonical field os_qspi_command_template.cs_high_ns");
_Static_assert(sizeof(os_qspi_options) == 72u, "canonical size os_qspi_options");
_Static_assert(offsetof(os_qspi_options, abi) == 0u, "canonical field os_qspi_options.abi");
_Static_assert(offsetof(os_qspi_options, total_bytes) == 8u, "canonical field os_qspi_options.total_bytes");
_Static_assert(offsetof(os_qspi_options, binding_version) == 12u, "canonical field os_qspi_options.binding_version");
_Static_assert(offsetof(os_qspi_options, desired_clock_hz) == 16u, "canonical field os_qspi_options.desired_clock_hz");
_Static_assert(offsetof(os_qspi_options, target_capacity_bytes) == 24u, "canonical field os_qspi_options.target_capacity_bytes");
_Static_assert(offsetof(os_qspi_options, chip_select) == 32u, "canonical field os_qspi_options.chip_select");
_Static_assert(offsetof(os_qspi_options, address_bits) == 36u, "canonical field os_qspi_options.address_bits");
_Static_assert(offsetof(os_qspi_options, page_bytes) == 40u, "canonical field os_qspi_options.page_bytes");
_Static_assert(offsetof(os_qspi_options, erase_bytes) == 44u, "canonical field os_qspi_options.erase_bytes");
_Static_assert(offsetof(os_qspi_options, templates_offset) == 48u, "canonical field os_qspi_options.templates_offset");
_Static_assert(offsetof(os_qspi_options, templates_count) == 52u, "canonical field os_qspi_options.templates_count");
_Static_assert(offsetof(os_qspi_options, windows_offset) == 56u, "canonical field os_qspi_options.windows_offset");
_Static_assert(offsetof(os_qspi_options, windows_count) == 60u, "canonical field os_qspi_options.windows_count");
_Static_assert(offsetof(os_qspi_options, init_templates_offset) == 64u, "canonical field os_qspi_options.init_templates_offset");
_Static_assert(offsetof(os_qspi_options, init_templates_count) == 68u, "canonical field os_qspi_options.init_templates_count");
_Static_assert(sizeof(os_qspi_value_phase) == 24u, "canonical size os_qspi_value_phase");
_Static_assert(offsetof(os_qspi_value_phase, width) == 0u, "canonical field os_qspi_value_phase.width");
_Static_assert(offsetof(os_qspi_value_phase, rate) == 4u, "canonical field os_qspi_value_phase.rate");
_Static_assert(offsetof(os_qspi_value_phase, bit_count) == 8u, "canonical field os_qspi_value_phase.bit_count");
_Static_assert(offsetof(os_qspi_value_phase, value) == 16u, "canonical field os_qspi_value_phase.value");
_Static_assert(sizeof(os_qspi_window_desc) == 56u, "canonical size os_qspi_window_desc");
_Static_assert(offsetof(os_qspi_window_desc, window_id) == 0u, "canonical field os_qspi_window_desc.window_id");
_Static_assert(offsetof(os_qspi_window_desc, read_template_index) == 4u, "canonical field os_qspi_window_desc.read_template_index");
_Static_assert(offsetof(os_qspi_window_desc, write_template_index) == 8u, "canonical field os_qspi_window_desc.write_template_index");
_Static_assert(offsetof(os_qspi_window_desc, write_template_present) == 12u, "canonical field os_qspi_window_desc.write_template_present");
_Static_assert(offsetof(os_qspi_window_desc, backing_id) == 16u, "canonical field os_qspi_window_desc.backing_id");
_Static_assert(offsetof(os_qspi_window_desc, access) == 20u, "canonical field os_qspi_window_desc.access");
_Static_assert(offsetof(os_qspi_window_desc, timeout_counter_cycles) == 24u, "canonical field os_qspi_window_desc.timeout_counter_cycles");
_Static_assert(offsetof(os_qspi_window_desc, target_offset) == 32u, "canonical field os_qspi_window_desc.target_offset");
_Static_assert(offsetof(os_qspi_window_desc, length) == 40u, "canonical field os_qspi_window_desc.length");
_Static_assert(offsetof(os_qspi_window_desc, cpu_window_base) == 48u, "canonical field os_qspi_window_desc.cpu_window_base");
_Static_assert(sizeof(os_spi_config) == 48u, "canonical size os_spi_config");
_Static_assert(offsetof(os_spi_config, abi) == 0u, "canonical field os_spi_config.abi");
_Static_assert(offsetof(os_spi_config, frequency_hz) == 8u, "canonical field os_spi_config.frequency_hz");
_Static_assert(offsetof(os_spi_config, rate_goal_kind) == 12u, "canonical field os_spi_config.rate_goal_kind");
_Static_assert(offsetof(os_spi_config, mode) == 16u, "canonical field os_spi_config.mode");
_Static_assert(offsetof(os_spi_config, word_bits) == 20u, "canonical field os_spi_config.word_bits");
_Static_assert(offsetof(os_spi_config, bit_order) == 24u, "canonical field os_spi_config.bit_order");
_Static_assert(offsetof(os_spi_config, cs_setup_ns) == 28u, "canonical field os_spi_config.cs_setup_ns");
_Static_assert(offsetof(os_spi_config, cs_hold_ns) == 32u, "canonical field os_spi_config.cs_hold_ns");
_Static_assert(offsetof(os_spi_config, cs_inactive_ns) == 36u, "canonical field os_spi_config.cs_inactive_ns");
_Static_assert(offsetof(os_spi_config, reserved0) == 40u, "canonical field os_spi_config.reserved0");
_Static_assert(offsetof(os_spi_config, reserved1) == 44u, "canonical field os_spi_config.reserved1");
_Static_assert(sizeof(os_spi_target_connection) == 24u, "canonical size os_spi_target_connection");
_Static_assert(offsetof(os_spi_target_connection, abi) == 0u, "canonical field os_spi_target_connection.abi");
_Static_assert(offsetof(os_spi_target_connection, controller_device_id) == 8u, "canonical field os_spi_target_connection.controller_device_id");
_Static_assert(offsetof(os_spi_target_connection, chip_select_id) == 16u, "canonical field os_spi_target_connection.chip_select_id");
_Static_assert(offsetof(os_spi_target_connection, reserved) == 20u, "canonical field os_spi_target_connection.reserved");
_Static_assert(sizeof(os_uart_config) == 48u, "canonical size os_uart_config");
_Static_assert(offsetof(os_uart_config, abi) == 0u, "canonical field os_uart_config.abi");
_Static_assert(offsetof(os_uart_config, baudrate) == 8u, "canonical field os_uart_config.baudrate");
_Static_assert(offsetof(os_uart_config, data_bits) == 12u, "canonical field os_uart_config.data_bits");
_Static_assert(offsetof(os_uart_config, parity) == 16u, "canonical field os_uart_config.parity");
_Static_assert(offsetof(os_uart_config, stop_half_bits) == 20u, "canonical field os_uart_config.stop_half_bits");
_Static_assert(offsetof(os_uart_config, flow_control) == 24u, "canonical field os_uart_config.flow_control");
_Static_assert(offsetof(os_uart_config, rs485_mode) == 28u, "canonical field os_uart_config.rs485_mode");
_Static_assert(offsetof(os_uart_config, de_assert_ns) == 32u, "canonical field os_uart_config.de_assert_ns");
_Static_assert(offsetof(os_uart_config, de_release_ns) == 36u, "canonical field os_uart_config.de_release_ns");
_Static_assert(offsetof(os_uart_config, rx_idle_us) == 40u, "canonical field os_uart_config.rx_idle_us");
_Static_assert(offsetof(os_uart_config, reserved) == 44u, "canonical field os_uart_config.reserved");
_Static_assert(sizeof(os_uart_open_options) == 48u, "canonical size os_uart_open_options");
_Static_assert(offsetof(os_uart_open_options, abi) == 0u, "canonical field os_uart_open_options.abi");
_Static_assert(offsetof(os_uart_open_options, flags) == 8u, "canonical field os_uart_open_options.flags");
_Static_assert(offsetof(os_uart_open_options, rx_ring_bytes) == 12u, "canonical field os_uart_open_options.rx_ring_bytes");
_Static_assert(offsetof(os_uart_open_options, rx_chunk_bytes) == 16u, "canonical field os_uart_open_options.rx_chunk_bytes");
_Static_assert(offsetof(os_uart_open_options, reserved) == 20u, "canonical field os_uart_open_options.reserved");
_Static_assert(offsetof(os_uart_open_options, rx_profile) == 24u, "canonical field os_uart_open_options.rx_profile");
_Static_assert(sizeof(os_uart_rx_profile) == 24u, "canonical size os_uart_rx_profile");
_Static_assert(offsetof(os_uart_rx_profile, abi) == 0u, "canonical field os_uart_rx_profile.abi");
_Static_assert(offsetof(os_uart_rx_profile, mode) == 8u, "canonical field os_uart_rx_profile.mode");
_Static_assert(offsetof(os_uart_rx_profile, delimiter) == 12u, "canonical field os_uart_rx_profile.delimiter");
_Static_assert(offsetof(os_uart_rx_profile, max_packet_bytes) == 16u, "canonical field os_uart_rx_profile.max_packet_bytes");
_Static_assert(offsetof(os_uart_rx_profile, packet_pool_count) == 20u, "canonical field os_uart_rx_profile.packet_pool_count");
_Static_assert(sizeof(os_transport_policy_options) == 16u, "canonical size os_transport_policy_options");
_Static_assert(offsetof(os_transport_policy_options, abi) == 0u, "canonical field os_transport_policy_options.abi");
_Static_assert(offsetof(os_transport_policy_options, entries_offset) == 8u, "canonical field os_transport_policy_options.entries_offset");
_Static_assert(offsetof(os_transport_policy_options, entries_count) == 12u, "canonical field os_transport_policy_options.entries_count");
_Static_assert(sizeof(os_transport_policy_entry) == 24u, "canonical size os_transport_policy_entry");
_Static_assert(offsetof(os_transport_policy_entry, operation_class) == 0u, "canonical field os_transport_policy_entry.operation_class");
_Static_assert(offsetof(os_transport_policy_entry, direction) == 4u, "canonical field os_transport_policy_entry.direction");
_Static_assert(offsetof(os_transport_policy_entry, mode) == 8u, "canonical field os_transport_policy_entry.mode");
_Static_assert(offsetof(os_transport_policy_entry, path_id) == 12u, "canonical field os_transport_policy_entry.path_id");
_Static_assert(offsetof(os_transport_policy_entry, allow_bounce) == 16u, "canonical field os_transport_policy_entry.allow_bounce");
_Static_assert(offsetof(os_transport_policy_entry, reserved) == 20u, "canonical field os_transport_policy_entry.reserved");
_Static_assert(sizeof(os_uart_default_options) == 104u, "canonical size os_uart_default_options");
_Static_assert(offsetof(os_uart_default_options, abi) == 0u, "canonical field os_uart_default_options.abi");
_Static_assert(offsetof(os_uart_default_options, open) == 8u, "canonical field os_uart_default_options.open");
_Static_assert(offsetof(os_uart_default_options, initial_line) == 56u, "canonical field os_uart_default_options.initial_line");
_Static_assert(sizeof(os_pin_state_pair_options) == 76u, "canonical size os_pin_state_pair_options");
_Static_assert(offsetof(os_pin_state_pair_options, abi) == 0u, "canonical field os_pin_state_pair_options.abi");
_Static_assert(offsetof(os_pin_state_pair_options, active) == 8u, "canonical field os_pin_state_pair_options.active");
_Static_assert(offsetof(os_pin_state_pair_options, has_sleep) == 40u, "canonical field os_pin_state_pair_options.has_sleep");
_Static_assert(offsetof(os_pin_state_pair_options, sleep) == 44u, "canonical field os_pin_state_pair_options.sleep");

const struct os_typed_source_field os_typed_source_fields[] =
{
  { 1u, offsetof(os_adc_channel_config, abi), sizeof(((os_adc_channel_config *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_adc_channel_config, channel_id), sizeof(((os_adc_channel_config *)0)->channel_id), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "channel-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_adc_channel_config, sample_cycles_x2), sizeof(((os_adc_channel_config *)0)->sample_cycles_x2), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "sample-cycles-x2", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_adc_channel_config, differential), sizeof(((os_adc_channel_config *)0)->differential), 16u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "differential", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_adc_channel_config, reserved), sizeof(((os_adc_channel_config *)0)->reserved), 20u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_adc_config, abi), sizeof(((os_adc_config *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_adc_config, channels), sizeof(((os_adc_config *)0)->channels), 8u, 8u, 12u, 7u, 3u, offsetof(os_adc_config, channel_count), 0u, 1001u, 24u, 4u, 5u, NULL, 0u, 0u, 1u, 1u, 3u, "channels", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_adc_config, channel_count), sizeof(((os_adc_config *)0)->channel_count), 12u, 4u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 4u, offsetof(os_adc_config, resolution_bits), sizeof(((os_adc_config *)0)->resolution_bits), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "resolution-bits", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_adc_config, trigger), sizeof(((os_adc_config *)0)->trigger), 24u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "trigger", 0u, 0u, 0u, 0u, 0u, 6u },
  { 6u, offsetof(os_adc_config, frame_rate_hz), sizeof(((os_adc_config *)0)->frame_rate_hz), 32u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "frame-rate-hz", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_adc_config, oversample_ratio), sizeof(((os_adc_config *)0)->oversample_ratio), 40u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "oversample-ratio", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_adc_config, reserved), sizeof(((os_adc_config *)0)->reserved), 44u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_fmc_init_command, opcode), sizeof(((os_fmc_init_command *)0)->opcode), 0u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "opcode", 0u, 0u, 0u, 0u, 0u, 5u },
  { 2u, offsetof(os_fmc_init_command, bank_mask), sizeof(((os_fmc_init_command *)0)->bank_mask), 4u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "bank-mask", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_fmc_init_command, count), sizeof(((os_fmc_init_command *)0)->count), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "count", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_fmc_init_command, mode), sizeof(((os_fmc_init_command *)0)->mode), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "mode", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_fmc_init_command, minimum_delay_ns), sizeof(((os_fmc_init_command *)0)->minimum_delay_ns), 16u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "minimum-delay-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_fmc_async_timing, address_setup_ns), sizeof(((os_fmc_async_timing *)0)->address_setup_ns), 0u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "address-setup-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 2u, offsetof(os_fmc_async_timing, address_hold_ns), sizeof(((os_fmc_async_timing *)0)->address_hold_ns), 8u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "address-hold-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_fmc_async_timing, data_setup_ns), sizeof(((os_fmc_async_timing *)0)->data_setup_ns), 16u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "data-setup-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_fmc_async_timing, bus_turnaround_ns), sizeof(((os_fmc_async_timing *)0)->bus_turnaround_ns), 24u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "bus-turnaround-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_fmc_async_timing, access_ns), sizeof(((os_fmc_async_timing *)0)->access_ns), 32u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "access-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_fmc_async_timing, recovery_ns), sizeof(((os_fmc_async_timing *)0)->recovery_ns), 40u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "recovery-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_fmc_async_timing, wait_signal_mode), sizeof(((os_fmc_async_timing *)0)->wait_signal_mode), 48u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "wait-signal-mode", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_fmc_async_timing, synchronous_mode), sizeof(((os_fmc_async_timing *)0)->synchronous_mode), 52u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "synchronous-mode", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_fmc_init_sequence, first_command), sizeof(((os_fmc_init_sequence *)0)->first_command), 0u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "first-command", 0u, 0u, 0u, 0u, 0u, 5u },
  { 2u, offsetof(os_fmc_init_sequence, command_count), sizeof(((os_fmc_init_sequence *)0)->command_count), 4u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "command-count", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_fmc_options, abi), sizeof(((os_fmc_options *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_fmc_options, total_bytes), sizeof(((os_fmc_options *)0)->total_bytes), 8u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 3u, offsetof(os_fmc_options, binding_version), sizeof(((os_fmc_options *)0)->binding_version), 12u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 4u, offsetof(os_fmc_options, targets), sizeof(((os_fmc_options *)0)->targets), 16u, 8u, 20u, 7u, 0u, 0u, 0u, 1153u, 160u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "targets", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_fmc_options, sdram_timings), sizeof(((os_fmc_options *)0)->sdram_timings), 24u, 8u, 28u, 7u, 0u, 0u, 0u, 1154u, 96u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "sdram-timings", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_fmc_options, async_timings), sizeof(((os_fmc_options *)0)->async_timings), 32u, 8u, 36u, 7u, 0u, 0u, 0u, 1147u, 56u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "async-timings", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_fmc_options, sequences), sizeof(((os_fmc_options *)0)->sequences), 40u, 8u, 44u, 7u, 0u, 0u, 0u, 1150u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "sequences", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_fmc_options, commands), sizeof(((os_fmc_options *)0)->commands), 48u, 8u, 52u, 7u, 0u, 0u, 0u, 1045u, 24u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "commands", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_fmc_target_desc, controller_device_id), sizeof(((os_fmc_target_desc *)0)->controller_device_id), 0u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "controller-device-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 2u, offsetof(os_fmc_target_desc, target_device_id), sizeof(((os_fmc_target_desc *)0)->target_device_id), 8u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "target-device-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_fmc_target_desc, backing_id), sizeof(((os_fmc_target_desc *)0)->backing_id), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "backing-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_fmc_target_desc, kind), sizeof(((os_fmc_target_desc *)0)->kind), 20u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "kind", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_fmc_target_desc, bank_id), sizeof(((os_fmc_target_desc *)0)->bank_id), 24u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "bank-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_fmc_target_desc, clock_resource_id), sizeof(((os_fmc_target_desc *)0)->clock_resource_id), 28u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "clock-resource-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_fmc_target_desc, pin_group_id), sizeof(((os_fmc_target_desc *)0)->pin_group_id), 32u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "pin-group-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_fmc_target_desc, power_resource_id), sizeof(((os_fmc_target_desc *)0)->power_resource_id), 36u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "power-resource-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 9u, offsetof(os_fmc_target_desc, geometry), sizeof(((os_fmc_target_desc *)0)->geometry), 40u, 48u, 0u, 5u, 0u, 0u, 0u, 1187u, 48u, 8u, 5u, NULL, 0u, 0u, 0u, 0u, 3u, "geometry", 0u, 0u, 0u, 0u, 0u, 5u },
  { 10u, offsetof(os_fmc_target_desc, timing_index), sizeof(((os_fmc_target_desc *)0)->timing_index), 88u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "timing-index", 0u, 0u, 0u, 0u, 0u, 5u },
  { 11u, offsetof(os_fmc_target_desc, initialization_sequence_index), sizeof(((os_fmc_target_desc *)0)->initialization_sequence_index), 92u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "initialization-sequence-index", 0u, 0u, 0u, 0u, 0u, 5u },
  { 12u, offsetof(os_fmc_target_desc, cas_latency_cycles), sizeof(((os_fmc_target_desc *)0)->cas_latency_cycles), 96u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "cas-latency-cycles", 0u, 0u, 0u, 0u, 0u, 5u },
  { 13u, offsetof(os_fmc_target_desc, burst_length), sizeof(((os_fmc_target_desc *)0)->burst_length), 100u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "burst-length", 0u, 0u, 0u, 0u, 0u, 5u },
  { 14u, offsetof(os_fmc_target_desc, burst_type), sizeof(((os_fmc_target_desc *)0)->burst_type), 104u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "burst-type", 0u, 0u, 0u, 0u, 0u, 5u },
  { 15u, offsetof(os_fmc_target_desc, write_burst_mode), sizeof(((os_fmc_target_desc *)0)->write_burst_mode), 108u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "write-burst-mode", 0u, 0u, 0u, 0u, 0u, 5u },
  { 16u, offsetof(os_fmc_target_desc, read_pipe_cycles), sizeof(((os_fmc_target_desc *)0)->read_pipe_cycles), 112u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "read-pipe-cycles", 0u, 0u, 0u, 0u, 0u, 5u },
  { 17u, offsetof(os_fmc_target_desc, read_burst_enabled), sizeof(((os_fmc_target_desc *)0)->read_burst_enabled), 116u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "read-burst-enabled", 0u, 0u, 0u, 0u, 0u, 5u },
  { 18u, offsetof(os_fmc_target_desc, power_up_delay_ns), sizeof(((os_fmc_target_desc *)0)->power_up_delay_ns), 120u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "power-up-delay-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 19u, offsetof(os_fmc_target_desc, refresh_row_count), sizeof(((os_fmc_target_desc *)0)->refresh_row_count), 128u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "refresh-row-count", 0u, 0u, 0u, 0u, 0u, 5u },
  { 20u, offsetof(os_fmc_target_desc, sdram_mode_register), sizeof(((os_fmc_target_desc *)0)->sdram_mode_register), 132u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "sdram-mode-register", 0u, 0u, 0u, 0u, 0u, 5u },
  { 21u, offsetof(os_fmc_target_desc, ecc_mode), sizeof(((os_fmc_target_desc *)0)->ecc_mode), 136u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "ecc-mode", 0u, 0u, 0u, 0u, 0u, 5u },
  { 22u, offsetof(os_fmc_target_desc, nand_page_bytes), sizeof(((os_fmc_target_desc *)0)->nand_page_bytes), 140u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "nand-page-bytes", 0u, 0u, 0u, 0u, 0u, 5u },
  { 23u, offsetof(os_fmc_target_desc, nand_spare_bytes), sizeof(((os_fmc_target_desc *)0)->nand_spare_bytes), 144u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "nand-spare-bytes", 0u, 0u, 0u, 0u, 0u, 5u },
  { 24u, offsetof(os_fmc_target_desc, nand_pages_per_block), sizeof(((os_fmc_target_desc *)0)->nand_pages_per_block), 148u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "nand-pages-per-block", 0u, 0u, 0u, 0u, 0u, 5u },
  { 25u, offsetof(os_fmc_target_desc, lcd_command_offset), sizeof(((os_fmc_target_desc *)0)->lcd_command_offset), 152u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "lcd-command-offset", 0u, 0u, 0u, 0u, 0u, 5u },
  { 26u, offsetof(os_fmc_target_desc, lcd_data_offset), sizeof(((os_fmc_target_desc *)0)->lcd_data_offset), 156u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "lcd-data-offset", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_sdram_timing, trcd_ns), sizeof(((os_sdram_timing *)0)->trcd_ns), 0u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "trcd-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 2u, offsetof(os_sdram_timing, trp_ns), sizeof(((os_sdram_timing *)0)->trp_ns), 8u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "trp-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_sdram_timing, tras_ns), sizeof(((os_sdram_timing *)0)->tras_ns), 16u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "tras-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_sdram_timing, trc_ns), sizeof(((os_sdram_timing *)0)->trc_ns), 24u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "trc-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_sdram_timing, txsr_ns), sizeof(((os_sdram_timing *)0)->txsr_ns), 32u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "txsr-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_sdram_timing, tmrd_ns), sizeof(((os_sdram_timing *)0)->tmrd_ns), 40u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "tmrd-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_sdram_timing, twr_ns), sizeof(((os_sdram_timing *)0)->twr_ns), 48u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "twr-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_sdram_timing, refresh_max_interval_ns), sizeof(((os_sdram_timing *)0)->refresh_max_interval_ns), 56u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "refresh-max-interval-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 9u, offsetof(os_sdram_timing, minimum_trcd_cycles), sizeof(((os_sdram_timing *)0)->minimum_trcd_cycles), 64u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "minimum-trcd-cycles", 0u, 0u, 0u, 0u, 0u, 5u },
  { 10u, offsetof(os_sdram_timing, minimum_trp_cycles), sizeof(((os_sdram_timing *)0)->minimum_trp_cycles), 68u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "minimum-trp-cycles", 0u, 0u, 0u, 0u, 0u, 5u },
  { 11u, offsetof(os_sdram_timing, minimum_tras_cycles), sizeof(((os_sdram_timing *)0)->minimum_tras_cycles), 72u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "minimum-tras-cycles", 0u, 0u, 0u, 0u, 0u, 5u },
  { 12u, offsetof(os_sdram_timing, minimum_trc_cycles), sizeof(((os_sdram_timing *)0)->minimum_trc_cycles), 76u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "minimum-trc-cycles", 0u, 0u, 0u, 0u, 0u, 5u },
  { 13u, offsetof(os_sdram_timing, minimum_txsr_cycles), sizeof(((os_sdram_timing *)0)->minimum_txsr_cycles), 80u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "minimum-txsr-cycles", 0u, 0u, 0u, 0u, 0u, 5u },
  { 14u, offsetof(os_sdram_timing, minimum_tmrd_cycles), sizeof(((os_sdram_timing *)0)->minimum_tmrd_cycles), 84u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "minimum-tmrd-cycles", 0u, 0u, 0u, 0u, 0u, 5u },
  { 15u, offsetof(os_sdram_timing, minimum_twr_cycles), sizeof(((os_sdram_timing *)0)->minimum_twr_cycles), 88u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "minimum-twr-cycles", 0u, 0u, 0u, 0u, 0u, 5u },
  { 16u, offsetof(os_sdram_timing, refresh_safety_cycles), sizeof(((os_sdram_timing *)0)->refresh_safety_cycles), 92u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "refresh-safety-cycles", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_dma_route_options, abi), sizeof(((os_dma_route_options *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_dma_route_options, path_id), sizeof(((os_dma_route_options *)0)->path_id), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "path-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_dma_route_options, channel_group), sizeof(((os_dma_route_options *)0)->channel_group), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "channel-group", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_dma_route_options, master_id), sizeof(((os_dma_route_options *)0)->master_id), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "master-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_dma_route_options, route_id), sizeof(((os_dma_route_options *)0)->route_id), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "route-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_dma_route_options, direction_mask), sizeof(((os_dma_route_options *)0)->direction_mask), 24u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "direction-mask", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_dma_route_options, width_mask), sizeof(((os_dma_route_options *)0)->width_mask), 28u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "width-mask", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_dma_route_options, burst_bytes), sizeof(((os_dma_route_options *)0)->burst_bytes), 32u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "burst-bytes", 0u, 0u, 0u, 0u, 0u, 5u },
  { 9u, offsetof(os_dma_route_options, channel_ids_offset), sizeof(((os_dma_route_options *)0)->channel_ids_offset), 36u, 4u, 40u, 7u, 10u, offsetof(os_dma_route_options, channel_ids_count), 0u, 10u, 4u, 4u, 1u, "value", 0u, 0u, 0u, 1u, 3u, "channel-ids", 0u, 0u, 0u, 0u, 0u, 5u },
  { 10u, offsetof(os_dma_route_options, channel_ids_count), sizeof(((os_dma_route_options *)0)->channel_ids_count), 40u, 4u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 11u, offsetof(os_dma_route_options, reservation_id), sizeof(((os_dma_route_options *)0)->reservation_id), 44u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "reservation-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 12u, offsetof(os_dma_route_options, maximum_waiters), sizeof(((os_dma_route_options *)0)->maximum_waiters), 48u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "maximum-waiters", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_memory_domain_options, abi), sizeof(((os_memory_domain_options *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_memory_domain_options, backing_id), sizeof(((os_memory_domain_options *)0)->backing_id), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "backing-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_memory_domain_options, require_ready), sizeof(((os_memory_domain_options *)0)->require_ready), 12u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "require-ready", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_memory_domain_options, retention_required), sizeof(((os_memory_domain_options *)0)->retention_required), 16u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "retention-required", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_memory_domain_options, runtime_change_mask), sizeof(((os_memory_domain_options *)0)->runtime_change_mask), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "runtime-change-mask", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_memory_geometry, abi), sizeof(((os_memory_geometry *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_memory_geometry, row_bits), sizeof(((os_memory_geometry *)0)->row_bits), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "row-bits", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_memory_geometry, column_bits), sizeof(((os_memory_geometry *)0)->column_bits), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "column-bits", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_memory_geometry, internal_bank_count), sizeof(((os_memory_geometry *)0)->internal_bank_count), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "internal-bank-count", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_memory_geometry, data_width_bits), sizeof(((os_memory_geometry *)0)->data_width_bits), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "data-width-bits", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_memory_geometry, rank_count), sizeof(((os_memory_geometry *)0)->rank_count), 24u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "rank-count", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_memory_geometry, capacity_bytes), sizeof(((os_memory_geometry *)0)->capacity_bytes), 32u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "capacity-bytes", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_memory_geometry, mapped_base), sizeof(((os_memory_geometry *)0)->mapped_base), 40u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "mapped-base", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_platform_alias, device_id), sizeof(((os_platform_alias *)0)->device_id), 0u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "device-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_platform_alias, path), sizeof(((os_platform_alias *)0)->path), 8u, 8u, 12u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "path", 0u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_platform_boot_action, stage), sizeof(((os_platform_boot_action *)0)->stage), 0u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "stage", 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_platform_boot_action, operation), sizeof(((os_platform_boot_action *)0)->operation), 4u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "operation", 0u, 0u, 0u, 0u, 0u, 6u },
  { 3u, offsetof(os_platform_boot_action, provider), sizeof(((os_platform_boot_action *)0)->provider), 8u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "provider", 0u, 0u, 0u, 0u, 0u, 6u },
  { 4u, offsetof(os_platform_boot_action, reservation_id), sizeof(((os_platform_boot_action *)0)->reservation_id), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "reservation-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 5u, offsetof(os_platform_boot_action, parameter), sizeof(((os_platform_boot_action *)0)->parameter), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "parameter", 0u, 0u, 0u, 0u, 0u, 6u },
  { 6u, offsetof(os_platform_boot_action, timeout_ns), sizeof(((os_platform_boot_action *)0)->timeout_ns), 24u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "timeout-ns", 0u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_platform_bus_descriptor, abi), sizeof(((os_platform_bus_descriptor *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_platform_bus_descriptor, id), sizeof(((os_platform_bus_descriptor *)0)->id), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_platform_bus_descriptor, parent_bus_id), sizeof(((os_platform_bus_descriptor *)0)->parent_bus_id), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "parent-bus-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 4u, offsetof(os_platform_bus_descriptor, clock_output_id), sizeof(((os_platform_bus_descriptor *)0)->clock_output_id), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "clock-output-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 5u, offsetof(os_platform_bus_descriptor, address_cells), sizeof(((os_platform_bus_descriptor *)0)->address_cells), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "address-cells", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_platform_bus_descriptor, size_cells), sizeof(((os_platform_bus_descriptor *)0)->size_cells), 24u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "size-cells", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_platform_bus_descriptor, maximum_targets), sizeof(((os_platform_bus_descriptor *)0)->maximum_targets), 28u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "maximum-targets", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_platform_bus_descriptor, address_base), sizeof(((os_platform_bus_descriptor *)0)->address_base), 32u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "address-base", 0u, 0u, 0u, 0u, 0u, 5u },
  { 9u, offsetof(os_platform_bus_descriptor, address_length), sizeof(((os_platform_bus_descriptor *)0)->address_length), 40u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "address-length", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_platform_cpu, id), sizeof(((os_platform_cpu *)0)->id), 0u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_platform_cpu, cpu_index), sizeof(((os_platform_cpu *)0)->cpu_index), 4u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "cpu-index", 0u, 0u, 0u, 0u, 0u, 6u },
  { 3u, offsetof(os_platform_cpu, master_id), sizeof(((os_platform_cpu *)0)->master_id), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "master-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 4u, offsetof(os_platform_cpu, root_clock_id), sizeof(((os_platform_cpu *)0)->root_clock_id), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "root-clock-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 5u, offsetof(os_platform_cpu, power_id), sizeof(((os_platform_cpu *)0)->power_id), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "power-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 6u, offsetof(os_platform_cpu, enabled), sizeof(((os_platform_cpu *)0)->enabled), 20u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "enabled", 0u, 0u, 0u, 0u, 0u, 6u },
  { 7u, offsetof(os_platform_cpu, compatible), sizeof(((os_platform_cpu *)0)->compatible), 24u, 8u, 28u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "compatible", 0u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_platform_default, device_id), sizeof(((os_platform_default *)0)->device_id), 0u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "device-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_platform_default, role), sizeof(((os_platform_default *)0)->role), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "role", 0u, 0u, 0u, 0u, 0u, 6u },
  { 3u, offsetof(os_platform_default, option_binding_id), sizeof(((os_platform_default *)0)->option_binding_id), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "option-binding-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 4u, offsetof(os_platform_default, option_major), sizeof(((os_platform_default *)0)->option_major), 16u, 2u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "option-major", 0u, 0u, 0u, 0u, 0u, 6u },
  { 5u, offsetof(os_platform_default, option_minor), sizeof(((os_platform_default *)0)->option_minor), 18u, 2u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "option-minor", 0u, 0u, 0u, 0u, 0u, 6u },
  { 6u, offsetof(os_platform_default, option_offset), sizeof(((os_platform_default *)0)->option_offset), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 7u, offsetof(os_platform_default, option_size), sizeof(((os_platform_default *)0)->option_size), 24u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 8u, offsetof(os_platform_default, reserved), sizeof(((os_platform_default *)0)->reserved), 28u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_platform_dependency, consumer_kind), sizeof(((os_platform_dependency *)0)->consumer_kind), 0u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "consumer-kind", 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_platform_dependency, consumer_resource_id), sizeof(((os_platform_dependency *)0)->consumer_resource_id), 4u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "consumer-resource-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 3u, offsetof(os_platform_dependency, consumer_device_id), sizeof(((os_platform_dependency *)0)->consumer_device_id), 8u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "consumer-device-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 4u, offsetof(os_platform_dependency, provider_kind), sizeof(((os_platform_dependency *)0)->provider_kind), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "provider-kind", 0u, 0u, 0u, 0u, 0u, 6u },
  { 5u, offsetof(os_platform_dependency, provider_resource_id), sizeof(((os_platform_dependency *)0)->provider_resource_id), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "provider-resource-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 6u, offsetof(os_platform_dependency, provider_device_id), sizeof(((os_platform_dependency *)0)->provider_device_id), 24u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "provider-device-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 7u, offsetof(os_platform_dependency, boot_stage), sizeof(((os_platform_dependency *)0)->boot_stage), 32u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "boot-stage", 0u, 0u, 0u, 0u, 0u, 6u },
  { 8u, offsetof(os_platform_dependency, flags), sizeof(((os_platform_dependency *)0)->flags), 36u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "flags", 0u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_platform_description, abi), sizeof(((os_platform_description *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_platform_description, schema_id), sizeof(((os_platform_description *)0)->schema_id), 8u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "schema-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 3u, offsetof(os_platform_description, total_size), sizeof(((os_platform_description *)0)->total_size), 12u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 4u, offsetof(os_platform_description, product_id), sizeof(((os_platform_description *)0)->product_id), 16u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "product-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 5u, offsetof(os_platform_description, revision), sizeof(((os_platform_description *)0)->revision), 24u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "revision", 0u, 0u, 0u, 0u, 0u, 6u },
  { 6u, offsetof(os_platform_description, strings), sizeof(((os_platform_description *)0)->strings), 32u, 8u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 7u, offsetof(os_platform_description, cpus), sizeof(((os_platform_description *)0)->cpus), 40u, 8u, 44u, 7u, 0u, 0u, 0u, 1205u, 32u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "cpus", 0u, 0u, 0u, 0u, 0u, 6u },
  { 8u, offsetof(os_platform_description, devices), sizeof(((os_platform_description *)0)->devices), 48u, 8u, 52u, 7u, 0u, 0u, 0u, 1209u, 88u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "devices", 0u, 0u, 0u, 0u, 0u, 6u },
  { 9u, offsetof(os_platform_description, clocks), sizeof(((os_platform_description *)0)->clocks), 56u, 8u, 60u, 7u, 0u, 0u, 0u, 1225u, 48u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "clocks", 0u, 0u, 0u, 0u, 0u, 6u },
  { 10u, offsetof(os_platform_description, clock_outputs), sizeof(((os_platform_description *)0)->clock_outputs), 64u, 8u, 68u, 7u, 0u, 0u, 0u, 1223u, 32u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "clock-outputs", 0u, 0u, 0u, 0u, 0u, 6u },
  { 11u, offsetof(os_platform_description, resources), sizeof(((os_platform_description *)0)->resources), 72u, 8u, 76u, 7u, 0u, 0u, 0u, 1215u, 48u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "resources", 0u, 0u, 0u, 0u, 0u, 6u },
  { 12u, offsetof(os_platform_description, resource_refs), sizeof(((os_platform_description *)0)->resource_refs), 80u, 8u, 84u, 7u, 0u, 0u, 0u, 1216u, 24u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "resource-refs", 0u, 0u, 0u, 0u, 0u, 6u },
  { 13u, offsetof(os_platform_description, dependencies), sizeof(((os_platform_description *)0)->dependencies), 88u, 8u, 92u, 7u, 0u, 0u, 0u, 1207u, 40u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "dependencies", 0u, 0u, 0u, 0u, 0u, 6u },
  { 14u, offsetof(os_platform_description, aliases), sizeof(((os_platform_description *)0)->aliases), 96u, 8u, 100u, 7u, 0u, 0u, 0u, 1199u, 16u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "aliases", 0u, 0u, 0u, 0u, 0u, 6u },
  { 15u, offsetof(os_platform_description, defaults), sizeof(((os_platform_description *)0)->defaults), 104u, 8u, 108u, 7u, 0u, 0u, 0u, 1206u, 32u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "defaults", 0u, 0u, 0u, 0u, 0u, 6u },
  { 16u, offsetof(os_platform_description, option_bytes), sizeof(((os_platform_description *)0)->option_bytes), 112u, 8u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 17u, offsetof(os_platform_description, memory_intents), sizeof(((os_platform_description *)0)->memory_intents), 120u, 8u, 124u, 7u, 0u, 0u, 0u, 1212u, 40u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "memory-intents", 0u, 0u, 0u, 0u, 0u, 6u },
  { 18u, offsetof(os_platform_description, placements), sizeof(((os_platform_description *)0)->placements), 128u, 8u, 132u, 7u, 0u, 0u, 0u, 1213u, 32u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "placements", 0u, 0u, 0u, 0u, 0u, 6u },
  { 19u, offsetof(os_platform_description, external_memories), sizeof(((os_platform_description *)0)->external_memories), 136u, 8u, 140u, 7u, 0u, 0u, 0u, 1210u, 56u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "external-memories", 0u, 0u, 0u, 0u, 0u, 6u },
  { 20u, offsetof(os_platform_description, boot_actions), sizeof(((os_platform_description *)0)->boot_actions), 144u, 8u, 148u, 7u, 0u, 0u, 0u, 1202u, 32u, 8u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "boot-actions", 0u, 0u, 0u, 0u, 0u, 6u },
  { 21u, offsetof(os_platform_description, flags), sizeof(((os_platform_description *)0)->flags), 152u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 22u, offsetof(os_platform_description, reserved), sizeof(((os_platform_description *)0)->reserved), 156u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_platform_device, device_id), sizeof(((os_platform_device *)0)->device_id), 0u, 8u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "device-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_platform_device, parent_device_id), sizeof(((os_platform_device *)0)->parent_device_id), 8u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "parent-device-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 3u, offsetof(os_platform_device, path), sizeof(((os_platform_device *)0)->path), 16u, 8u, 20u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "path", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_platform_device, compatible), sizeof(((os_platform_device *)0)->compatible), 24u, 8u, 28u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "compatible", 0u, 0u, 0u, 0u, 0u, 6u },
  { 5u, offsetof(os_platform_device, family_id), sizeof(((os_platform_device *)0)->family_id), 32u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "family-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 6u, offsetof(os_platform_device, binding_id), sizeof(((os_platform_device *)0)->binding_id), 36u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "binding-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 7u, offsetof(os_platform_device, binding_major), sizeof(((os_platform_device *)0)->binding_major), 40u, 2u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "binding-major", 0u, 0u, 0u, 0u, 0u, 6u },
  { 8u, offsetof(os_platform_device, binding_minor), sizeof(((os_platform_device *)0)->binding_minor), 42u, 2u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "binding-minor", 0u, 0u, 0u, 0u, 0u, 6u },
  { 9u, offsetof(os_platform_device, enabled), sizeof(((os_platform_device *)0)->enabled), 44u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "enabled", 0u, 0u, 0u, 0u, 0u, 5u },
  { 10u, offsetof(os_platform_device, descriptor_id), sizeof(((os_platform_device *)0)->descriptor_id), 48u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "descriptor-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 11u, offsetof(os_platform_device, descriptor_reserved), sizeof(((os_platform_device *)0)->descriptor_reserved), 52u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 12u, offsetof(os_platform_device, register_base), sizeof(((os_platform_device *)0)->register_base), 56u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "register-base", 0u, 0u, 0u, 0u, 0u, 6u },
  { 13u, offsetof(os_platform_device, register_length), sizeof(((os_platform_device *)0)->register_length), 64u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "register-length", 0u, 0u, 0u, 0u, 0u, 6u },
  { 14u, offsetof(os_platform_device, resource_first), sizeof(((os_platform_device *)0)->resource_first), 72u, 4u, 76u, 7u, 15u, offsetof(os_platform_device, resource_count), 0u, 1216u, 24u, 8u, 5u, NULL, 0u, 0u, 0u, 2u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 15u, offsetof(os_platform_device, resource_count), sizeof(((os_platform_device *)0)->resource_count), 76u, 4u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 16u, offsetof(os_platform_device, default_first), sizeof(((os_platform_device *)0)->default_first), 80u, 4u, 84u, 7u, 17u, offsetof(os_platform_device, default_count), 0u, 1206u, 32u, 8u, 5u, NULL, 0u, 0u, 0u, 2u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 17u, offsetof(os_platform_device, default_count), sizeof(((os_platform_device *)0)->default_count), 84u, 4u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_platform_external_memory, controller_device_id), sizeof(((os_platform_external_memory *)0)->controller_device_id), 0u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "controller-device-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 2u, offsetof(os_platform_external_memory, region_id), sizeof(((os_platform_external_memory *)0)->region_id), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "region-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_platform_external_memory, clock_id), sizeof(((os_platform_external_memory *)0)->clock_id), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "clock-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_platform_external_memory, base), sizeof(((os_platform_external_memory *)0)->base), 16u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "base", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_platform_external_memory, length), sizeof(((os_platform_external_memory *)0)->length), 24u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "length", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_platform_external_memory, bank), sizeof(((os_platform_external_memory *)0)->bank), 32u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "bank", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_platform_external_memory, kind), sizeof(((os_platform_external_memory *)0)->kind), 36u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "kind", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_platform_external_memory, enabled), sizeof(((os_platform_external_memory *)0)->enabled), 40u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "enabled", 0u, 0u, 0u, 0u, 0u, 5u },
  { 9u, offsetof(os_platform_external_memory, default_index), sizeof(((os_platform_external_memory *)0)->default_index), 44u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "default-index", 0u, 0u, 0u, 0u, 0u, 5u },
  { 10u, offsetof(os_platform_external_memory, provider_binding_id), sizeof(((os_platform_external_memory *)0)->provider_binding_id), 48u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "provider-binding-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 11u, offsetof(os_platform_external_memory, reserved), sizeof(((os_platform_external_memory *)0)->reserved), 52u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_platform_memory_intent, region_id), sizeof(((os_platform_memory_intent *)0)->region_id), 0u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "region-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 2u, offsetof(os_platform_memory_intent, domain_id), sizeof(((os_platform_memory_intent *)0)->domain_id), 4u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "domain-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_platform_memory_intent, desired_base), sizeof(((os_platform_memory_intent *)0)->desired_base), 8u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "desired-base", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_platform_memory_intent, desired_length), sizeof(((os_platform_memory_intent *)0)->desired_length), 16u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "desired-length", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_platform_memory_intent, cache_policy), sizeof(((os_platform_memory_intent *)0)->cache_policy), 24u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "cache-policy", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_platform_memory_intent, cpu_permissions), sizeof(((os_platform_memory_intent *)0)->cpu_permissions), 28u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "cpu-permissions", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_platform_memory_intent, usage_flags), sizeof(((os_platform_memory_intent *)0)->usage_flags), 32u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "usage-flags", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_platform_memory_intent, reserved), sizeof(((os_platform_memory_intent *)0)->reserved), 36u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_platform_placement, region_id), sizeof(((os_platform_placement *)0)->region_id), 0u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "region-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 2u, offsetof(os_platform_placement, purpose), sizeof(((os_platform_placement *)0)->purpose), 4u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "purpose", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_platform_placement, offset), sizeof(((os_platform_placement *)0)->offset), 8u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "offset", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_platform_placement, length), sizeof(((os_platform_placement *)0)->length), 16u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "length", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_platform_placement, alignment), sizeof(((os_platform_placement *)0)->alignment), 24u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "alignment", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_platform_placement, owner_id), sizeof(((os_platform_placement *)0)->owner_id), 28u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "owner-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_platform_resource, id), sizeof(((os_platform_resource *)0)->id), 0u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_platform_resource, kind), sizeof(((os_platform_resource *)0)->kind), 4u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "kind", 0u, 0u, 0u, 0u, 0u, 6u },
  { 3u, offsetof(os_platform_resource, provider_device_id), sizeof(((os_platform_resource *)0)->provider_device_id), 8u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "provider-device-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 4u, offsetof(os_platform_resource, provider_index), sizeof(((os_platform_resource *)0)->provider_index), 16u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "provider-index", 0u, 0u, 0u, 0u, 0u, 6u },
  { 5u, offsetof(os_platform_resource, flags), sizeof(((os_platform_resource *)0)->flags), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "flags", 0u, 0u, 0u, 0u, 0u, 6u },
  { 6u, offsetof(os_platform_resource, option_binding_id), sizeof(((os_platform_resource *)0)->option_binding_id), 24u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "option-binding-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 7u, offsetof(os_platform_resource, option_major), sizeof(((os_platform_resource *)0)->option_major), 28u, 2u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "option-major", 0u, 0u, 0u, 0u, 0u, 6u },
  { 8u, offsetof(os_platform_resource, option_minor), sizeof(((os_platform_resource *)0)->option_minor), 30u, 2u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "option-minor", 0u, 0u, 0u, 0u, 0u, 6u },
  { 9u, offsetof(os_platform_resource, option_offset), sizeof(((os_platform_resource *)0)->option_offset), 32u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 10u, offsetof(os_platform_resource, option_size), sizeof(((os_platform_resource *)0)->option_size), 36u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 11u, offsetof(os_platform_resource, reserved), sizeof(((os_platform_resource *)0)->reserved), 40u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_platform_resource_ref, device_id), sizeof(((os_platform_resource_ref *)0)->device_id), 0u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "device-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_platform_resource_ref, kind), sizeof(((os_platform_resource_ref *)0)->kind), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "kind", 0u, 0u, 0u, 0u, 0u, 6u },
  { 3u, offsetof(os_platform_resource_ref, resource_id), sizeof(((os_platform_resource_ref *)0)->resource_id), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "resource-id", 0u, 0u, 0u, 0u, 0u, 6u },
  { 4u, offsetof(os_platform_resource_ref, role), sizeof(((os_platform_resource_ref *)0)->role), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "role", 0u, 0u, 0u, 0u, 0u, 6u },
  { 5u, offsetof(os_platform_resource_ref, parameter), sizeof(((os_platform_resource_ref *)0)->parameter), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "parameter", 0u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_clock_output_desc, abi), sizeof(((os_clock_output_desc *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_clock_output_desc, output_id), sizeof(((os_clock_output_desc *)0)->output_id), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "output-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_clock_output_desc, clock_id), sizeof(((os_clock_output_desc *)0)->clock_id), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "clock-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_clock_output_desc, desired_hz), sizeof(((os_clock_output_desc *)0)->desired_hz), 16u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "desired-hz", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_clock_output_desc, tolerance_ppm), sizeof(((os_clock_output_desc *)0)->tolerance_ppm), 24u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "tolerance-ppm", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_clock_output_desc, enabled), sizeof(((os_clock_output_desc *)0)->enabled), 28u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "enabled", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_clock_switch_plan, abi), sizeof(((os_clock_switch_plan *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_clock_switch_plan, resource_id), sizeof(((os_clock_switch_plan *)0)->resource_id), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "resource-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_clock_switch_plan, source_output_id), sizeof(((os_clock_switch_plan *)0)->source_output_id), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "source-output-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_clock_switch_plan, power_id), sizeof(((os_clock_switch_plan *)0)->power_id), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "power-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_clock_switch_plan, enabled), sizeof(((os_clock_switch_plan *)0)->enabled), 20u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "enabled", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_clock_switch_plan, ready_timeout_ns), sizeof(((os_clock_switch_plan *)0)->ready_timeout_ns), 24u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "ready-timeout-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_clock_switch_plan, output_first), sizeof(((os_clock_switch_plan *)0)->output_first), 32u, 4u, 36u, 7u, 8u, offsetof(os_clock_switch_plan, output_count), 0u, 1223u, 32u, 8u, 5u, NULL, 0u, 0u, 0u, 2u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_clock_switch_plan, output_count), sizeof(((os_clock_switch_plan *)0)->output_count), 36u, 4u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 9u, offsetof(os_clock_switch_plan, apply_flags), sizeof(((os_clock_switch_plan *)0)->apply_flags), 40u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "apply-flags", 0u, 0u, 0u, 0u, 0u, 5u },
  { 10u, offsetof(os_clock_switch_plan, reserved), sizeof(((os_clock_switch_plan *)0)->reserved), 44u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_irq_descriptor, abi), sizeof(((os_irq_descriptor *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_irq_descriptor, resource_id), sizeof(((os_irq_descriptor *)0)->resource_id), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "resource-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_irq_descriptor, interrupt_id), sizeof(((os_irq_descriptor *)0)->interrupt_id), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "interrupt-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_irq_descriptor, trigger), sizeof(((os_irq_descriptor *)0)->trigger), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "trigger", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_irq_descriptor, priority), sizeof(((os_irq_descriptor *)0)->priority), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "priority", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_irq_descriptor, cpu_index), sizeof(((os_irq_descriptor *)0)->cpu_index), 24u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "cpu-index", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_irq_descriptor, shared), sizeof(((os_irq_descriptor *)0)->shared), 28u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "shared", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_pin_setting, pin_id), sizeof(((os_pin_setting *)0)->pin_id), 0u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "pin-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 2u, offsetof(os_pin_setting, function_id), sizeof(((os_pin_setting *)0)->function_id), 4u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "function-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_pin_setting, pull), sizeof(((os_pin_setting *)0)->pull), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "pull", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_pin_setting, drive), sizeof(((os_pin_setting *)0)->drive), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "drive", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_pin_setting, slew_id), sizeof(((os_pin_setting *)0)->slew_id), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "slew-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_pin_setting, output_initial), sizeof(((os_pin_setting *)0)->output_initial), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "output-initial", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_pin_setting, flags), sizeof(((os_pin_setting *)0)->flags), 24u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "flags", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_pin_setting, reserved), sizeof(((os_pin_setting *)0)->reserved), 28u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_pin_state_options, abi), sizeof(((os_pin_state_options *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_pin_state_options, resource_id), sizeof(((os_pin_state_options *)0)->resource_id), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "resource-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_pin_state_options, state), sizeof(((os_pin_state_options *)0)->state), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "state", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_pin_state_options, shared_identical), sizeof(((os_pin_state_options *)0)->shared_identical), 16u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "shared-identical", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_pin_state_options, settings_offset), sizeof(((os_pin_state_options *)0)->settings_offset), 20u, 4u, 24u, 7u, 6u, offsetof(os_pin_state_options, settings_count), 0u, 1233u, 32u, 4u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "settings", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_pin_state_options, settings_count), sizeof(((os_pin_state_options *)0)->settings_count), 24u, 4u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 7u, offsetof(os_pin_state_options, reserved), sizeof(((os_pin_state_options *)0)->reserved), 28u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_power_domain_descriptor, abi), sizeof(((os_power_domain_descriptor *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_power_domain_descriptor, resource_id), sizeof(((os_power_domain_descriptor *)0)->resource_id), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "resource-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_power_domain_descriptor, parent_id), sizeof(((os_power_domain_descriptor *)0)->parent_id), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "parent-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_power_domain_descriptor, regulator_id), sizeof(((os_power_domain_descriptor *)0)->regulator_id), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "regulator-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_power_domain_descriptor, initial_state), sizeof(((os_power_domain_descriptor *)0)->initial_state), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "initial-state", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_power_domain_descriptor, retention_required), sizeof(((os_power_domain_descriptor *)0)->retention_required), 24u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "retention-required", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_power_domain_descriptor, reserved), sizeof(((os_power_domain_descriptor *)0)->reserved), 28u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 8u, offsetof(os_power_domain_descriptor, ready_timeout_ns), sizeof(((os_power_domain_descriptor *)0)->ready_timeout_ns), 32u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "ready-timeout-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_regulator_descriptor, abi), sizeof(((os_regulator_descriptor *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_regulator_descriptor, resource_id), sizeof(((os_regulator_descriptor *)0)->resource_id), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "resource-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_regulator_descriptor, parent_id), sizeof(((os_regulator_descriptor *)0)->parent_id), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "parent-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_regulator_descriptor, minimum_uv), sizeof(((os_regulator_descriptor *)0)->minimum_uv), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "minimum-uv", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_regulator_descriptor, maximum_uv), sizeof(((os_regulator_descriptor *)0)->maximum_uv), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "maximum-uv", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_regulator_descriptor, initial_uv), sizeof(((os_regulator_descriptor *)0)->initial_uv), 24u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "initial-uv", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_regulator_descriptor, initially_enabled), sizeof(((os_regulator_descriptor *)0)->initially_enabled), 28u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "initially-enabled", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_regulator_descriptor, startup_delay_ns), sizeof(((os_regulator_descriptor *)0)->startup_delay_ns), 32u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "startup-delay-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 9u, offsetof(os_regulator_descriptor, ready_timeout_ns), sizeof(((os_regulator_descriptor *)0)->ready_timeout_ns), 40u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "ready-timeout-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_reset_descriptor, abi), sizeof(((os_reset_descriptor *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_reset_descriptor, resource_id), sizeof(((os_reset_descriptor *)0)->resource_id), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "resource-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_reset_descriptor, clock_output_id), sizeof(((os_reset_descriptor *)0)->clock_output_id), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "clock-output-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_reset_descriptor, reserved), sizeof(((os_reset_descriptor *)0)->reserved), 16u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 5u, offsetof(os_reset_descriptor, flags), sizeof(((os_reset_descriptor *)0)->flags), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "flags", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_reset_descriptor, minimum_pulse_ns), sizeof(((os_reset_descriptor *)0)->minimum_pulse_ns), 24u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "minimum-pulse-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_qspi_command_template, instruction), sizeof(((os_qspi_command_template *)0)->instruction), 0u, 24u, 0u, 5u, 0u, 0u, 0u, 1260u, 24u, 8u, 5u, NULL, 0u, 0u, 0u, 0u, 3u, "instruction", 0u, 0u, 0u, 0u, 0u, 5u },
  { 2u, offsetof(os_qspi_command_template, address), sizeof(((os_qspi_command_template *)0)->address), 24u, 24u, 0u, 5u, 0u, 0u, 0u, 1260u, 24u, 8u, 5u, NULL, 0u, 0u, 0u, 0u, 3u, "address", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_qspi_command_template, alternate), sizeof(((os_qspi_command_template *)0)->alternate), 48u, 24u, 0u, 5u, 0u, 0u, 0u, 1260u, 24u, 8u, 5u, NULL, 0u, 0u, 0u, 0u, 3u, "alternate", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_qspi_command_template, dummy_cycles), sizeof(((os_qspi_command_template *)0)->dummy_cycles), 72u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "dummy-cycles", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_qspi_command_template, data_width), sizeof(((os_qspi_command_template *)0)->data_width), 76u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "data-width", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_qspi_command_template, data_rate), sizeof(((os_qspi_command_template *)0)->data_rate), 80u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "data-rate", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_qspi_command_template, direction), sizeof(((os_qspi_command_template *)0)->direction), 84u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "direction", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_qspi_command_template, dqs_enabled), sizeof(((os_qspi_command_template *)0)->dqs_enabled), 88u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "dqs-enabled", 0u, 0u, 0u, 0u, 0u, 5u },
  { 9u, offsetof(os_qspi_command_template, chip_select), sizeof(((os_qspi_command_template *)0)->chip_select), 92u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "chip-select", 0u, 0u, 0u, 0u, 0u, 5u },
  { 10u, offsetof(os_qspi_command_template, cs_high_ns), sizeof(((os_qspi_command_template *)0)->cs_high_ns), 96u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "cs-high-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_qspi_options, abi), sizeof(((os_qspi_options *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_qspi_options, total_bytes), sizeof(((os_qspi_options *)0)->total_bytes), 8u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 3u, offsetof(os_qspi_options, binding_version), sizeof(((os_qspi_options *)0)->binding_version), 12u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 4u, offsetof(os_qspi_options, desired_clock_hz), sizeof(((os_qspi_options *)0)->desired_clock_hz), 16u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "desired-clock-hz", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_qspi_options, target_capacity_bytes), sizeof(((os_qspi_options *)0)->target_capacity_bytes), 24u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "target-capacity-bytes", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_qspi_options, chip_select), sizeof(((os_qspi_options *)0)->chip_select), 32u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "chip-select", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_qspi_options, address_bits), sizeof(((os_qspi_options *)0)->address_bits), 36u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "address-bits", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_qspi_options, page_bytes), sizeof(((os_qspi_options *)0)->page_bytes), 40u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "page-bytes", 0u, 0u, 0u, 0u, 0u, 5u },
  { 9u, offsetof(os_qspi_options, erase_bytes), sizeof(((os_qspi_options *)0)->erase_bytes), 44u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "erase-bytes", 0u, 0u, 0u, 0u, 0u, 5u },
  { 10u, offsetof(os_qspi_options, templates_offset), sizeof(((os_qspi_options *)0)->templates_offset), 48u, 4u, 52u, 7u, 11u, offsetof(os_qspi_options, templates_count), 0u, 1257u, 104u, 8u, 5u, NULL, 0u, 256u, 0u, 1u, 3u, "templates", 0u, 0u, 0u, 0u, 0u, 5u },
  { 11u, offsetof(os_qspi_options, templates_count), sizeof(((os_qspi_options *)0)->templates_count), 52u, 4u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 12u, offsetof(os_qspi_options, windows_offset), sizeof(((os_qspi_options *)0)->windows_offset), 56u, 4u, 60u, 7u, 13u, offsetof(os_qspi_options, windows_count), 0u, 1261u, 56u, 8u, 5u, NULL, 0u, 64u, 0u, 1u, 3u, "windows", 0u, 0u, 0u, 0u, 0u, 5u },
  { 13u, offsetof(os_qspi_options, windows_count), sizeof(((os_qspi_options *)0)->windows_count), 60u, 4u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 14u, offsetof(os_qspi_options, init_templates_offset), sizeof(((os_qspi_options *)0)->init_templates_offset), 64u, 4u, 68u, 7u, 15u, offsetof(os_qspi_options, init_templates_count), 0u, 10u, 4u, 4u, 1u, "value", 0u, 256u, 0u, 1u, 3u, "init-templates", 0u, 0u, 0u, 0u, 0u, 5u },
  { 15u, offsetof(os_qspi_options, init_templates_count), sizeof(((os_qspi_options *)0)->init_templates_count), 68u, 4u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_qspi_value_phase, width), sizeof(((os_qspi_value_phase *)0)->width), 0u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "width", 0u, 0u, 0u, 0u, 0u, 5u },
  { 2u, offsetof(os_qspi_value_phase, rate), sizeof(((os_qspi_value_phase *)0)->rate), 4u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "rate", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_qspi_value_phase, bit_count), sizeof(((os_qspi_value_phase *)0)->bit_count), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "bit-count", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_qspi_value_phase, value), sizeof(((os_qspi_value_phase *)0)->value), 16u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "value", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_qspi_window_desc, window_id), sizeof(((os_qspi_window_desc *)0)->window_id), 0u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "window-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 2u, offsetof(os_qspi_window_desc, read_template_index), sizeof(((os_qspi_window_desc *)0)->read_template_index), 4u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "read-template-index", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_qspi_window_desc, write_template_index), sizeof(((os_qspi_window_desc *)0)->write_template_index), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "write-template-index", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_qspi_window_desc, write_template_present), sizeof(((os_qspi_window_desc *)0)->write_template_present), 12u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "write-template-present", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_qspi_window_desc, backing_id), sizeof(((os_qspi_window_desc *)0)->backing_id), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "backing-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_qspi_window_desc, access), sizeof(((os_qspi_window_desc *)0)->access), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "access", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_qspi_window_desc, timeout_counter_cycles), sizeof(((os_qspi_window_desc *)0)->timeout_counter_cycles), 24u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "timeout-counter-cycles", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_qspi_window_desc, target_offset), sizeof(((os_qspi_window_desc *)0)->target_offset), 32u, 8u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 9u, offsetof(os_qspi_window_desc, length), sizeof(((os_qspi_window_desc *)0)->length), 40u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "length", 0u, 0u, 0u, 0u, 0u, 5u },
  { 10u, offsetof(os_qspi_window_desc, cpu_window_base), sizeof(((os_qspi_window_desc *)0)->cpu_window_base), 48u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "cpu-window-base", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_spi_config, abi), sizeof(((os_spi_config *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_spi_config, frequency_hz), sizeof(((os_spi_config *)0)->frequency_hz), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "frequency-hz", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_spi_config, rate_goal_kind), sizeof(((os_spi_config *)0)->rate_goal_kind), 12u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "rate-goal-kind", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_spi_config, mode), sizeof(((os_spi_config *)0)->mode), 16u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "mode", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_spi_config, word_bits), sizeof(((os_spi_config *)0)->word_bits), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "word-bits", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_spi_config, bit_order), sizeof(((os_spi_config *)0)->bit_order), 24u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "bit-order", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_spi_config, cs_setup_ns), sizeof(((os_spi_config *)0)->cs_setup_ns), 28u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "cs-setup-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_spi_config, cs_hold_ns), sizeof(((os_spi_config *)0)->cs_hold_ns), 32u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "cs-hold-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 9u, offsetof(os_spi_config, cs_inactive_ns), sizeof(((os_spi_config *)0)->cs_inactive_ns), 36u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "cs-inactive-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 10u, offsetof(os_spi_config, reserved0), sizeof(((os_spi_config *)0)->reserved0), 40u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 11u, offsetof(os_spi_config, reserved1), sizeof(((os_spi_config *)0)->reserved1), 44u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_spi_target_connection, abi), sizeof(((os_spi_target_connection *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_spi_target_connection, controller_device_id), sizeof(((os_spi_target_connection *)0)->controller_device_id), 8u, 8u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "controller-device-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_spi_target_connection, chip_select_id), sizeof(((os_spi_target_connection *)0)->chip_select_id), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "chip-select-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_spi_target_connection, reserved), sizeof(((os_spi_target_connection *)0)->reserved), 20u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_uart_config, abi), sizeof(((os_uart_config *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_uart_config, baudrate), sizeof(((os_uart_config *)0)->baudrate), 8u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "baudrate", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_uart_config, data_bits), sizeof(((os_uart_config *)0)->data_bits), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "data-bits", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_uart_config, parity), sizeof(((os_uart_config *)0)->parity), 16u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "parity", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_uart_config, stop_half_bits), sizeof(((os_uart_config *)0)->stop_half_bits), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "stop-half-bits", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_uart_config, flow_control), sizeof(((os_uart_config *)0)->flow_control), 24u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "flow-control", 0u, 0u, 0u, 0u, 0u, 5u },
  { 7u, offsetof(os_uart_config, rs485_mode), sizeof(((os_uart_config *)0)->rs485_mode), 28u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "rs485-mode", 0u, 0u, 0u, 0u, 0u, 5u },
  { 8u, offsetof(os_uart_config, de_assert_ns), sizeof(((os_uart_config *)0)->de_assert_ns), 32u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "de-assert-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 9u, offsetof(os_uart_config, de_release_ns), sizeof(((os_uart_config *)0)->de_release_ns), 36u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "de-release-ns", 0u, 0u, 0u, 0u, 0u, 5u },
  { 10u, offsetof(os_uart_config, rx_idle_us), sizeof(((os_uart_config *)0)->rx_idle_us), 40u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "rx-idle-us", 0u, 0u, 0u, 0u, 0u, 5u },
  { 11u, offsetof(os_uart_config, reserved), sizeof(((os_uart_config *)0)->reserved), 44u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_uart_open_options, abi), sizeof(((os_uart_open_options *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_uart_open_options, flags), sizeof(((os_uart_open_options *)0)->flags), 8u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 3u, offsetof(os_uart_open_options, rx_ring_bytes), sizeof(((os_uart_open_options *)0)->rx_ring_bytes), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "rx-ring-bytes", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_uart_open_options, rx_chunk_bytes), sizeof(((os_uart_open_options *)0)->rx_chunk_bytes), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "rx-chunk-bytes", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_uart_open_options, reserved), sizeof(((os_uart_open_options *)0)->reserved), 20u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 6u, offsetof(os_uart_open_options, rx_profile), sizeof(((os_uart_open_options *)0)->rx_profile), 24u, 24u, 0u, 5u, 0u, 0u, 0u, 1313u, 24u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 3u, "rx-profile", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_uart_rx_profile, abi), sizeof(((os_uart_rx_profile *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_uart_rx_profile, mode), sizeof(((os_uart_rx_profile *)0)->mode), 8u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "mode", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_uart_rx_profile, delimiter), sizeof(((os_uart_rx_profile *)0)->delimiter), 12u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "delimiter", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_uart_rx_profile, max_packet_bytes), sizeof(((os_uart_rx_profile *)0)->max_packet_bytes), 16u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "max-packet-bytes", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_uart_rx_profile, packet_pool_count), sizeof(((os_uart_rx_profile *)0)->packet_pool_count), 20u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "packet-pool-count", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_transport_policy_options, abi), sizeof(((os_transport_policy_options *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_transport_policy_options, entries_offset), sizeof(((os_transport_policy_options *)0)->entries_offset), 8u, 4u, 12u, 7u, 3u, offsetof(os_transport_policy_options, entries_count), 0u, 2001u, 24u, 4u, 5u, NULL, 0u, 0u, 0u, 1u, 3u, "entries", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_transport_policy_options, entries_count), sizeof(((os_transport_policy_options *)0)->entries_count), 12u, 4u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_transport_policy_entry, operation_class), sizeof(((os_transport_policy_entry *)0)->operation_class), 0u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "operation-class", 0u, 0u, 0u, 0u, 0u, 5u },
  { 2u, offsetof(os_transport_policy_entry, direction), sizeof(((os_transport_policy_entry *)0)->direction), 4u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "direction", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_transport_policy_entry, mode), sizeof(((os_transport_policy_entry *)0)->mode), 8u, 4u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "mode", 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_transport_policy_entry, path_id), sizeof(((os_transport_policy_entry *)0)->path_id), 12u, 4u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "path-id", 0u, 0u, 0u, 0u, 0u, 5u },
  { 5u, offsetof(os_transport_policy_entry, allow_bounce), sizeof(((os_transport_policy_entry *)0)->allow_bounce), 16u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 4u, "allow-bounce", 0u, 0u, 0u, 0u, 0u, 5u },
  { 6u, offsetof(os_transport_policy_entry, reserved), sizeof(((os_transport_policy_entry *)0)->reserved), 20u, 4u, 0u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 1u, 0u, 0u, 0u, 0u, 6u },
  { 1u, offsetof(os_uart_default_options, abi), sizeof(((os_uart_default_options *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_uart_default_options, open), sizeof(((os_uart_default_options *)0)->open), 8u, 48u, 0u, 5u, 0u, 0u, 0u, 1308u, 48u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 3u, "open", 0u, 0u, 0u, 0u, 0u, 5u },
  { 3u, offsetof(os_uart_default_options, initial_line), sizeof(((os_uart_default_options *)0)->initial_line), 56u, 48u, 0u, 5u, 0u, 0u, 0u, 1306u, 48u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 3u, "initial-line", 0u, 0u, 0u, 0u, 0u, 5u },
  { 1u, offsetof(os_pin_state_pair_options, abi), sizeof(((os_pin_state_pair_options *)0)->abi), 0u, 8u, 0u, 5u, 0u, 0u, 0u, 5u, 8u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 1u, NULL, 0u, 0u, 0u, 0u, 0u, 6u },
  { 2u, offsetof(os_pin_state_pair_options, active), sizeof(((os_pin_state_pair_options *)0)->active), 8u, 32u, 0u, 5u, 0u, 0u, 0u, 1235u, 32u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 3u, "active", 0u, 0u, 0u, 0u, 1u, 5u },
  { 3u, offsetof(os_pin_state_pair_options, has_sleep), sizeof(((os_pin_state_pair_options *)0)->has_sleep), 40u, 4u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, NULL, 0u, 0u, 0u, 0u, 2u, NULL, 0u, 0u, 0u, 0u, 0u, 5u },
  { 4u, offsetof(os_pin_state_pair_options, sleep), sizeof(((os_pin_state_pair_options *)0)->sleep), 44u, 32u, 0u, 5u, 0u, 0u, 0u, 1235u, 32u, 4u, 5u, NULL, 0u, 0u, 0u, 0u, 3u, "sleep", 0u, 3u, 1u, 1u, 1u, 6u },
};
const uint32_t os_typed_source_field_count =
  sizeof(os_typed_source_fields) / sizeof(os_typed_source_fields[0]);
const struct os_typed_source_record os_typed_source_records[] =
{
  { 0u, 1001u, sizeof(os_adc_channel_config), _Alignof(os_adc_channel_config), 24u, 4u, 0u, 5u, 2u },
  { 0u, 1003u, sizeof(os_adc_config), _Alignof(os_adc_config), 48u, 8u, 5u, 8u, 1u },
  { 0u, 1045u, sizeof(os_fmc_init_command), _Alignof(os_fmc_init_command), 24u, 8u, 13u, 5u, 2u },
  { 0u, 1147u, sizeof(os_fmc_async_timing), _Alignof(os_fmc_async_timing), 56u, 8u, 18u, 8u, 2u },
  { 0u, 1150u, sizeof(os_fmc_init_sequence), _Alignof(os_fmc_init_sequence), 8u, 4u, 26u, 2u, 2u },
  { 0u, 1152u, sizeof(os_fmc_options), _Alignof(os_fmc_options), 56u, 4u, 28u, 8u, 1u },
  { 0u, 1153u, sizeof(os_fmc_target_desc), _Alignof(os_fmc_target_desc), 160u, 8u, 36u, 26u, 2u },
  { 0u, 1154u, sizeof(os_sdram_timing), _Alignof(os_sdram_timing), 96u, 8u, 62u, 16u, 2u },
  { 0u, 1176u, sizeof(os_dma_route_options), _Alignof(os_dma_route_options), 52u, 4u, 78u, 12u, 1u },
  { 0u, 1179u, sizeof(os_memory_domain_options), _Alignof(os_memory_domain_options), 24u, 4u, 90u, 5u, 1u },
  { 0u, 1187u, sizeof(os_memory_geometry), _Alignof(os_memory_geometry), 48u, 8u, 95u, 8u, 2u },
  { 0u, 1199u, sizeof(os_platform_alias), _Alignof(os_platform_alias), 16u, 8u, 103u, 2u, 3u },
  { 0u, 1202u, sizeof(os_platform_boot_action), _Alignof(os_platform_boot_action), 32u, 8u, 105u, 6u, 3u },
  { 0u, 1203u, sizeof(os_platform_bus_descriptor), _Alignof(os_platform_bus_descriptor), 48u, 8u, 111u, 9u, 1u },
  { 0u, 1205u, sizeof(os_platform_cpu), _Alignof(os_platform_cpu), 32u, 8u, 120u, 7u, 3u },
  { 0u, 1206u, sizeof(os_platform_default), _Alignof(os_platform_default), 32u, 8u, 127u, 8u, 3u },
  { 0u, 1207u, sizeof(os_platform_dependency), _Alignof(os_platform_dependency), 40u, 8u, 135u, 8u, 3u },
  { 0u, 1208u, sizeof(os_platform_description), _Alignof(os_platform_description), 160u, 8u, 143u, 22u, 3u },
  { 0u, 1209u, sizeof(os_platform_device), _Alignof(os_platform_device), 88u, 8u, 165u, 17u, 3u },
  { 0u, 1210u, sizeof(os_platform_external_memory), _Alignof(os_platform_external_memory), 56u, 8u, 182u, 11u, 3u },
  { 0u, 1212u, sizeof(os_platform_memory_intent), _Alignof(os_platform_memory_intent), 40u, 8u, 193u, 8u, 3u },
  { 0u, 1213u, sizeof(os_platform_placement), _Alignof(os_platform_placement), 32u, 8u, 201u, 6u, 3u },
  { 0u, 1215u, sizeof(os_platform_resource), _Alignof(os_platform_resource), 48u, 8u, 207u, 11u, 3u },
  { 0u, 1216u, sizeof(os_platform_resource_ref), _Alignof(os_platform_resource_ref), 24u, 8u, 218u, 5u, 3u },
  { 0u, 1223u, sizeof(os_clock_output_desc), _Alignof(os_clock_output_desc), 32u, 8u, 223u, 6u, 1u },
  { 0u, 1225u, sizeof(os_clock_switch_plan), _Alignof(os_clock_switch_plan), 48u, 8u, 229u, 10u, 1u },
  { 0u, 1227u, sizeof(os_irq_descriptor), _Alignof(os_irq_descriptor), 32u, 4u, 239u, 7u, 1u },
  { 0u, 1233u, sizeof(os_pin_setting), _Alignof(os_pin_setting), 32u, 4u, 246u, 8u, 2u },
  { 0u, 1235u, sizeof(os_pin_state_options), _Alignof(os_pin_state_options), 32u, 4u, 254u, 7u, 2u },
  { 0u, 1237u, sizeof(os_power_domain_descriptor), _Alignof(os_power_domain_descriptor), 40u, 8u, 261u, 8u, 1u },
  { 0u, 1241u, sizeof(os_regulator_descriptor), _Alignof(os_regulator_descriptor), 48u, 8u, 269u, 9u, 1u },
  { 0u, 1245u, sizeof(os_reset_descriptor), _Alignof(os_reset_descriptor), 32u, 8u, 278u, 6u, 1u },
  { 0u, 1257u, sizeof(os_qspi_command_template), _Alignof(os_qspi_command_template), 104u, 8u, 284u, 10u, 2u },
  { 0u, 1258u, sizeof(os_qspi_options), _Alignof(os_qspi_options), 72u, 8u, 294u, 15u, 1u },
  { 0u, 1260u, sizeof(os_qspi_value_phase), _Alignof(os_qspi_value_phase), 24u, 8u, 309u, 4u, 2u },
  { 0u, 1261u, sizeof(os_qspi_window_desc), _Alignof(os_qspi_window_desc), 56u, 8u, 313u, 10u, 2u },
  { 0u, 1292u, sizeof(os_spi_config), _Alignof(os_spi_config), 48u, 4u, 323u, 11u, 1u },
  { 0u, 1298u, sizeof(os_spi_target_connection), _Alignof(os_spi_target_connection), 24u, 8u, 334u, 4u, 1u },
  { 0u, 1306u, sizeof(os_uart_config), _Alignof(os_uart_config), 48u, 4u, 338u, 11u, 2u },
  { 0u, 1308u, sizeof(os_uart_open_options), _Alignof(os_uart_open_options), 48u, 4u, 349u, 6u, 2u },
  { 0u, 1313u, sizeof(os_uart_rx_profile), _Alignof(os_uart_rx_profile), 24u, 4u, 355u, 5u, 2u },
  { 0u, 2000u, sizeof(os_transport_policy_options), _Alignof(os_transport_policy_options), 16u, 4u, 360u, 3u, 1u },
  { 0u, 2001u, sizeof(os_transport_policy_entry), _Alignof(os_transport_policy_entry), 24u, 4u, 363u, 6u, 2u },
  { 0u, 2003u, sizeof(os_uart_default_options), _Alignof(os_uart_default_options), 104u, 4u, 369u, 3u, 1u },
  { 0u, 2004u, sizeof(os_pin_state_pair_options), _Alignof(os_pin_state_pair_options), 76u, 4u, 372u, 4u, 1u },
};
const uint32_t os_typed_source_record_count =
  sizeof(os_typed_source_records) / sizeof(os_typed_source_records[0]);
const struct os_typed_source_root os_typed_source_roots[] =
{
  { 0u, 1003u, 65544u, 0u, 2u, 1u, 0u, sizeof(os_adc_config), _Alignof(os_adc_config), 1u, 2u, 0u },
  { 0u, 1152u, 65550u, 0u, 2u, 1u, 0u, sizeof(os_fmc_options), _Alignof(os_fmc_options), 1u, 1u, 0u },
  { 0u, 1176u, 6u, 0u, 1u, 1u, 0u, sizeof(os_dma_route_options), _Alignof(os_dma_route_options), 2u, 1u, 0u },
  { 0u, 1179u, 7u, 0u, 1u, 1u, 0u, sizeof(os_memory_domain_options), _Alignof(os_memory_domain_options), 2u, 1u, 1u },
  { 0u, 1203u, 8u, 0u, 1u, 1u, 0u, sizeof(os_platform_bus_descriptor), _Alignof(os_platform_bus_descriptor), 2u, 1u, 1u },
  { 0u, 1223u, 10u, 0u, 4u, 1u, 0u, sizeof(os_clock_output_desc), _Alignof(os_clock_output_desc), 4u, 1u, 1u },
  { 0u, 1225u, 1u, 0u, 3u, 1u, 0u, sizeof(os_clock_switch_plan), _Alignof(os_clock_switch_plan), 3u, 1u, 1u },
  { 0u, 1227u, 5u, 0u, 1u, 1u, 0u, sizeof(os_irq_descriptor), _Alignof(os_irq_descriptor), 2u, 1u, 1u },
  { 0u, 1237u, 3u, 0u, 1u, 1u, 0u, sizeof(os_power_domain_descriptor), _Alignof(os_power_domain_descriptor), 2u, 1u, 1u },
  { 0u, 1241u, 9u, 0u, 1u, 1u, 0u, sizeof(os_regulator_descriptor), _Alignof(os_regulator_descriptor), 2u, 1u, 1u },
  { 0u, 1245u, 2u, 0u, 1u, 1u, 0u, sizeof(os_reset_descriptor), _Alignof(os_reset_descriptor), 2u, 1u, 1u },
  { 0u, 1258u, 65549u, 0u, 2u, 1u, 0u, sizeof(os_qspi_options), _Alignof(os_qspi_options), 1u, 1u, 0u },
  { 0u, 1292u, 65538u, 0u, 2u, 1u, 0u, sizeof(os_spi_config), _Alignof(os_spi_config), 1u, 1u, 1u },
  { 0u, 1298u, 268435969u, 0u, 2u, 1u, 0u, sizeof(os_spi_target_connection), _Alignof(os_spi_target_connection), 5u, 1u, 1u },
  { 0u, 2000u, 0u, 255u, 2u, 1u, 0u, sizeof(os_transport_policy_options), _Alignof(os_transport_policy_options), 5u, 1u, 0u },
  { 0u, 2003u, 65540u, 0u, 2u, 1u, 0u, sizeof(os_uart_default_options), _Alignof(os_uart_default_options), 6u, 1u, 1u },
  { 0u, 2004u, 4u, 0u, 1u, 1u, 0u, sizeof(os_typed_pin_pair_view), _Alignof(os_typed_pin_pair_view), 2u, 4u, 0u },
};
const uint32_t os_typed_source_root_count =
  sizeof(os_typed_source_roots) / sizeof(os_typed_source_roots[0]);
struct os_typed_wire_table_entry
{
  const char *name;
  os_typed_source_key key;
  uint32_t root_span_offset;
};
static const struct os_typed_wire_table_entry g_wire_tables[] =
{
  { "aliases", { 0u, 1199u }, 96u },
  { "boot-actions", { 0u, 1202u }, 144u },
  { "clock-outputs", { 0u, 1223u }, 64u },
  { "clocks", { 0u, 1225u }, 56u },
  { "cpus", { 0u, 1205u }, 40u },
  { "defaults", { 0u, 1206u }, 104u },
  { "dependencies", { 0u, 1207u }, 88u },
  { "description", { 0u, 1208u }, 0u },
  { "devices", { 0u, 1209u }, 48u },
  { "external-memories", { 0u, 1210u }, 136u },
  { "memory-intents", { 0u, 1212u }, 120u },
  { "placements", { 0u, 1213u }, 128u },
  { "resource-refs", { 0u, 1216u }, 80u },
  { "resources", { 0u, 1215u }, 72u },
};
os_result os_typed_generated_wire_table(const char *name,
    os_typed_source_key *out_key, uint32_t *out_root_span_offset)
{
  uint32_t i;
  if (name == NULL || out_key == NULL ||
      out_root_span_offset == NULL)
    {
      os_result result = { OS_INVALID_ARGUMENT, OS_DOMAIN_PLATFORM, 0, 0 };
      return result;
    }
  for (i = 0; i < sizeof(g_wire_tables) / sizeof(g_wire_tables[0]); i++)
    {
      if (strcmp(g_wire_tables[i].name, name) == 0)
        {
          os_result result = { OS_OK, OS_DOMAIN_PLATFORM, 0, 0 };
          *out_key = g_wire_tables[i].key;
          *out_root_span_offset = g_wire_tables[i].root_span_offset;
          return result;
        }
    }
  {
    os_result result = { OS_NOT_FOUND, OS_DOMAIN_PLATFORM, 0, 0 };
    return result;
  }
}
const struct os_typed_source_record *
os_typed_source_record_find(uint32_t namespace_binding_id, uint32_t record_id)
{
  uint32_t i;
  for (i = 0; i < os_typed_source_record_count; i++)
    {
      if (os_typed_source_records[i].namespace_binding_id == namespace_binding_id &&
          os_typed_source_records[i].record_id == record_id)
        {
          return &os_typed_source_records[i];
        }
    }
  return NULL;
}
const struct os_typed_claim_role os_typed_claim_roles[] =
{
  { 65538u, 1u, 0u, 1u, OS_RESOURCE_CLOCK, OS_TYPED_CLAIM_PHASE_PROVIDER_ACTIVE, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_FRAME_TARGET },
  { 65538u, 1u, 0u, 2u, OS_RESOURCE_PIN_STATE, OS_TYPED_CLAIM_PHASE_PROVIDER_ACTIVE, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_FRAME_TARGET },
  { 65540u, 1u, 0u, 1u, OS_RESOURCE_CLOCK, OS_TYPED_CLAIM_PHASE_SESSION, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_FRAME_TARGET },
  { 65540u, 1u, 0u, 2u, OS_RESOURCE_RESET, OS_TYPED_CLAIM_PHASE_SESSION, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_FRAME_TARGET },
  { 65540u, 1u, 0u, 3u, OS_RESOURCE_PIN_STATE, OS_TYPED_CLAIM_PHASE_SESSION, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_FRAME_TARGET },
  { 65540u, 1u, 0u, 4u, OS_RESOURCE_IRQ, OS_TYPED_CLAIM_PHASE_SESSION, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_FRAME_TARGET },
  { 65540u, 1u, 0u, 5u, OS_RESOURCE_POWER, OS_TYPED_CLAIM_PHASE_SESSION, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_FRAME_TARGET },
  { 65540u, 1u, 0u, 6u, OS_RESOURCE_DMA_ROUTE, OS_TYPED_CLAIM_PHASE_RX_PRODUCER, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_DMA_SELECTED_POLICY },
  { 65540u, 1u, 0u, 7u, OS_RESOURCE_DMA_ROUTE, OS_TYPED_CLAIM_PHASE_TX_REQUEST, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_DMA_SELECTED_POLICY },
  { 65540u, 1u, 0u, 8u, OS_RESOURCE_REGULATOR, OS_TYPED_CLAIM_PHASE_SESSION, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_FRAME_TARGET },
  { 65550u, 1u, 0u, 1u, OS_RESOURCE_CLOCK, OS_TYPED_CLAIM_PHASE_PROVIDER_ACTIVE, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_FRAME_TARGET },
  { 65550u, 1u, 0u, 2u, OS_RESOURCE_RESET, OS_TYPED_CLAIM_PHASE_PROVIDER_ACTIVE, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_FRAME_TARGET },
  { 65550u, 1u, 0u, 3u, OS_RESOURCE_PIN_STATE, OS_TYPED_CLAIM_PHASE_PROVIDER_ACTIVE, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_FRAME_TARGET },
  { 65550u, 1u, 0u, 4u, OS_RESOURCE_POWER, OS_TYPED_CLAIM_PHASE_PROVIDER_ACTIVE, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_FRAME_TARGET },
  { 268435969u, 1u, 0u, 1u, OS_RESOURCE_PIN_STATE, OS_TYPED_CLAIM_PHASE_PROVIDER_ACTIVE, OS_TYPED_CLAIM_USE_RUN, OS_TYPED_CLAIM_SOURCE_FRAME_TARGET },
};
const uint32_t os_typed_claim_role_count =
  sizeof(os_typed_claim_roles) / sizeof(os_typed_claim_roles[0]);
const struct os_typed_claim_role *
os_typed_claim_role_find(uint32_t binding_id, uint32_t wire_role)
{
  uint32_t i;
  for (i = 0; i < os_typed_claim_role_count; i++)
    {
      const struct os_typed_claim_role *role = &os_typed_claim_roles[i];
      if (role->binding_id == binding_id && role->wire_role == wire_role)
        return role;
    }
  return NULL;
}
#define OS_TYPED_SCHEMA_MAJOR 1u
#define OS_TYPED_SCHEMA_MINOR 0u
#define OS_TYPED_ABI_HEADER_RECORD 5u
#define OS_TYPED_MATERIALIZE_BLOB 1u
#define OS_TYPED_MATERIALIZE_POINTER 2u
#define OS_TYPED_MATERIALIZE_VIEW 3u
#define OS_TYPED_MATERIALIZE_PIN_PAIR 4u

static os_result codec_error(uint32_t code, uint32_t field_id)
{
  os_result result = { code, OS_DOMAIN_PLATFORM, 0, field_id };
  return result;
}

static os_result codec_ok(void)
{
  return codec_error(OS_OK, 0);
}

static bool codec_range(uint32_t offset, uint32_t length,
                        uint32_t total)
{
  return offset <= total && length <= total - offset;
}

static uint32_t codec_u32(const uint8_t *bytes, uint32_t offset)
{
  uint32_t value;
  memcpy(&value, bytes + offset, sizeof(value));
  return value;
}

static const struct os_typed_source_root *
codec_root_find(uint32_t binding_id, os_typed_source_key key)
{
  uint32_t i;
  for (i = 0; i < os_typed_source_root_count; i++)
    {
      const struct os_typed_source_root *root =
          &os_typed_source_roots[i];
      if (root->namespace_binding_id != key.namespace_binding_id ||
          root->record_id != key.record_id)
        {
          continue;
        }

      if (root->binding_id == binding_id)
        {
          return root;
        }

      if (root->binding_id == 0 && root->transport_local_id != 0 &&
          binding_id >= OS_BINDING_SUBBINDING_BASE)
        {
          uint32_t local = binding_id - OS_BINDING_SUBBINDING_BASE;
          if (local / OS_BINDING_FAMILY_STRIDE > 0 &&
              local / OS_BINDING_FAMILY_STRIDE <= 27 &&
              local % OS_BINDING_FAMILY_STRIDE ==
                  root->transport_local_id)
            {
              return root;
            }
        }
    }

  return NULL;
}

os_result os_typed_generated_default_root(uint32_t binding_id,
    uint32_t option_kind, os_typed_source_key *out_key)
{
  const struct os_typed_source_root *matched = NULL;
  uint32_t i;
  if (out_key == NULL)
    {
      return codec_error(OS_INVALID_ARGUMENT, 0);
    }

  for (i = 0; i < os_typed_source_root_count; i++)
    {
      const struct os_typed_source_root *root =
          &os_typed_source_roots[i];
      bool selected = root->binding_id == binding_id;
      if (!selected && root->binding_id == 0 &&
          root->transport_local_id != 0 &&
          binding_id >= OS_BINDING_SUBBINDING_BASE)
        {
          uint32_t local = binding_id - OS_BINDING_SUBBINDING_BASE;
          selected = local / OS_BINDING_FAMILY_STRIDE > 0 &&
                     local / OS_BINDING_FAMILY_STRIDE <= 27 &&
                     local % OS_BINDING_FAMILY_STRIDE ==
                         root->transport_local_id;
        }

      if (selected && root->option_kind == option_kind)
        {
          if (matched != NULL)
            {
              return codec_error(OS_CONFIG_CONFLICT, 0);
            }

          matched = root;
        }
    }

  if (matched == NULL)
    {
      return codec_error(OS_UNSUPPORTED, 0);
    }

  out_key->namespace_binding_id = matched->namespace_binding_id;
  out_key->record_id = matched->record_id;
  return codec_ok();
}

os_result os_typed_generated_root_binding_info(uint32_t binding_id,
    uint32_t *out_option_kind, uint16_t *out_major,
    uint16_t *out_minor)
{
  const struct os_typed_source_root *matched = NULL;
  uint32_t i;
  if (out_option_kind == NULL || out_major == NULL ||
      out_minor == NULL)
    {
      return codec_error(OS_INVALID_ARGUMENT, 0);
    }

  for (i = 0; i < os_typed_source_root_count; i++)
    {
      const struct os_typed_source_root *root =
          &os_typed_source_roots[i];
      bool selected = root->binding_id == binding_id;
      if (!selected && root->binding_id == 0 &&
          root->transport_local_id != 0 &&
          binding_id >= OS_BINDING_SUBBINDING_BASE)
        {
          uint32_t local = binding_id - OS_BINDING_SUBBINDING_BASE;
          selected = local / OS_BINDING_FAMILY_STRIDE > 0 &&
                     local / OS_BINDING_FAMILY_STRIDE <= 27 &&
                     local % OS_BINDING_FAMILY_STRIDE ==
                         root->transport_local_id;
        }

      if (selected)
        {
          if (matched != NULL)
            {
              return codec_error(OS_CONFIG_CONFLICT, 0);
            }

          matched = root;
        }
    }

  if (matched == NULL)
    {
      return codec_error(OS_UNSUPPORTED, 0);
    }

  *out_option_kind = matched->option_kind;
  *out_major = matched->schema_major;
  *out_minor = matched->schema_minor;
  return codec_ok();
}

static const struct os_typed_source_record *
codec_child_record(const struct os_typed_source_field *field)
{
  return os_typed_source_record_find(
      field->element_namespace_binding_id, field->element_record_id);
}

static const struct os_typed_source_field *
codec_record_field(const struct os_typed_source_record *record,
                   uint32_t field_id)
{
  uint32_t i;
  for (i = 0; i < record->field_count; i++)
    {
      const struct os_typed_source_field *field =
          &os_typed_source_fields[record->field_first + i];
      if (field->field_id == field_id) return field;
    }

  return NULL;
}

static os_result codec_validate_record(
    const struct os_typed_source_record *record,
    const uint8_t *bytes, uint32_t length, uint32_t record_offset,
    uint32_t root_size, uint32_t depth)
{
  uint32_t i;
  if (record == NULL || depth > os_typed_source_record_count ||
      !codec_range(record_offset, record->canonical_size, length))
    {
      return codec_error(OS_INVALID_ARGUMENT, 0);
    }

  for (i = 0; i < record->field_count; i++)
    {
      const struct os_typed_source_field *field =
          &os_typed_source_fields[record->field_first + i];
      uint32_t at;
      if (!codec_range(field->canonical_offset,
                       field->canonical_width,
                       record->canonical_size) ||
          record_offset > UINT32_MAX - field->canonical_offset)
        {
          return codec_error(OS_INVALID_ARGUMENT, field->field_id);
        }

      at = record_offset + field->canonical_offset;
      if (field->presence_field_id != 0)
        {
          const struct os_typed_source_field *presence =
              codec_record_field(record, field->presence_field_id);
          uint32_t present_at;
          if (presence == NULL || presence->canonical_width != 4u ||
              !codec_range(presence->canonical_offset, 4u,
                           record->canonical_size) ||
              record_offset > UINT32_MAX - presence->canonical_offset)
            {
              return codec_error(OS_INVALID_ARGUMENT, field->field_id);
            }

          present_at = record_offset + presence->canonical_offset;
          if (codec_u32(bytes, present_at) != field->present_value)
            {
              uint32_t byte_index;
              if (field->absent_all_zero == 0)
                {
                  return codec_error(OS_INVALID_ARGUMENT,
                                     field->field_id);
                }

              for (byte_index = 0;
                   byte_index < field->canonical_width; byte_index++)
                {
                  if (bytes[at + byte_index] != 0)
                    {
                      return codec_error(OS_INVALID_ARGUMENT,
                                         field->field_id);
                    }
                }

              continue;
            }
        }
      if (field->must_zero != 0)
        {
          uint32_t byte_index;
          for (byte_index = 0;
               byte_index < field->canonical_width; byte_index++)
            {
              if (bytes[at + byte_index] != 0)
                {
                  return codec_error(OS_INVALID_ARGUMENT,
                                     field->field_id);
                }
            }
        }
      if (field->value_kind == 3u &&
          (field->canonical_width != 4u ||
           codec_u32(bytes, at) > 1u))
        {
          return codec_error(OS_INVALID_ARGUMENT, field->field_id);
        }

      if (field->dtb_mode == OS_TYPED_DTB_ABI)
        {
          uint16_t major;
          uint16_t minor;
          if (field->canonical_width != sizeof(os_abi_header) ||
              codec_u32(bytes, at) != record->canonical_size)
            {
              return codec_error(OS_INVALID_ARGUMENT, field->field_id);
            }

          memcpy(&major, bytes + at + 4u, sizeof(major));
          memcpy(&minor, bytes + at + 6u, sizeof(minor));
          if (major != OS_TYPED_SCHEMA_MAJOR ||
              minor > OS_TYPED_SCHEMA_MINOR)
            {
              return codec_error(OS_VERSION_MISMATCH, field->field_id);
            }

          continue;
        }

      if (field->value_kind == 5u)
        {
          const struct os_typed_source_record *child =
              codec_child_record(field);
          os_result result;
          if (child == NULL ||
              child->canonical_size != field->canonical_width)
            {
              return codec_error(OS_INVALID_ARGUMENT, field->field_id);
            }

          result = codec_validate_record(child, bytes, length,
              at, root_size, depth + 1u);
          if (result.code != OS_OK)
            {
              return result;
            }
        }
      else if (field->value_kind == 6u)
        {
          const struct os_typed_source_record *child =
              codec_child_record(field);
          uint32_t j;
          if (child == NULL || field->array_length == 0 ||
              child->canonical_size == 0 ||
              field->array_length !=
                  field->canonical_width / child->canonical_size ||
              field->canonical_width % child->canonical_size != 0)
            {
              return codec_error(OS_INVALID_ARGUMENT, field->field_id);
            }

          for (j = 0; j < field->array_length; j++)
            {
              os_result result = codec_validate_record(child,
                  bytes, length, at + j * child->canonical_size,
                  root_size, depth + 1u);
              if (result.code != OS_OK)
                {
                  return result;
                }
            }
        }
      else if (field->value_kind == 7u || field->value_kind == 8u)
        {
          const struct os_typed_source_record *child = NULL;
          uint32_t offset;
          uint32_t count;
          uint32_t stride = 1;
          uint32_t alignment = 1;
          uint32_t j;
          if (field->list_storage == OS_TYPED_LIST_SNAPSHOT_TABLE)
            {
              continue;
            }
          if (field->canonical_count_offset == 0 ||
              !codec_range(field->canonical_count_offset, 4u,
                           record->canonical_size))
            {
              return codec_error(OS_INVALID_ARGUMENT, field->field_id);
            }

          offset = codec_u32(bytes, at);
          count = codec_u32(bytes,
              record_offset + field->canonical_count_offset);
          if (field->maximum_count != 0 &&
              count > field->maximum_count)
            {
              return codec_error(OS_INVALID_ARGUMENT, field->field_id);
            }

          if (count == 0)
            {
              if (offset != 0)
                {
                  return codec_error(OS_INVALID_ARGUMENT,
                                     field->field_id);
                }

              continue;
            }

          if (field->value_kind == 7u)
            {
              if (field->element_value_kind == 1u ||
                  field->element_value_kind == 2u ||
                  field->element_value_kind == 3u)
                {
                  stride = field->element_size;
                  alignment = field->element_alignment;
                }
              else
                {
                  child = codec_child_record(field);
                  if (child == NULL)
                    {
                      return codec_error(OS_UNSUPPORTED,
                                         field->field_id);
                    }

                  stride = child->canonical_size;
                  alignment = child->canonical_alignment;
                }
            }

          if (stride == 0 || alignment == 0 ||
              count > (length - root_size) / stride ||
              offset < root_size || offset % alignment != 0 ||
              !codec_range(offset, count * stride, length) ||
              field->value_kind == 8u &&
              (!codec_range(offset, count + 1u, length) ||
               bytes[offset + count] != 0 ||
               memchr(bytes + offset, 0, count) != NULL))
            {
              return codec_error(OS_INVALID_ARGUMENT, field->field_id);
            }

          for (j = 0; j < i; j++)
            {
              const struct os_typed_source_field *previous =
                  &os_typed_source_fields[record->field_first + j];
              uint32_t previous_offset;
              uint32_t previous_count;
              uint32_t previous_stride = 1u;
              uint32_t previous_end;
              uint32_t current_end = offset + count * stride +
                  (field->value_kind == 8u ? 1u : 0u);
              if (previous->value_kind != 7u &&
                  previous->value_kind != 8u)
                {
                  continue;
                }
              if (previous->list_storage ==
                  OS_TYPED_LIST_SNAPSHOT_TABLE)
                {
                  continue;
                }

              previous_count = codec_u32(bytes, record_offset +
                  previous->canonical_count_offset);
              if (previous_count == 0)
                {
                  continue;
                }

              previous_offset = codec_u32(bytes, record_offset +
                  previous->canonical_offset);
              if (previous->value_kind == 7u)
                {
                  const struct os_typed_source_record *previous_child =
                      codec_child_record(previous);
                  previous_stride = previous_child != NULL ?
                      previous_child->canonical_size :
                      previous->element_size;
                }

              previous_end = previous_offset +
                  previous_count * previous_stride +
                  (previous->value_kind == 8u ? 1u : 0u);
              if (offset < previous_end &&
                  previous_offset < current_end)
                {
                  return codec_error(OS_INVALID_ARGUMENT,
                                     field->field_id);
                }
            }

          if (child != NULL)
            {
              for (j = 0; j < count; j++)
                {
                  os_result result = codec_validate_record(child,
                      bytes, length, offset + j * stride,
                      root_size, depth + 1u);
                  if (result.code != OS_OK)
                    {
                      return result;
                    }
                }
            }
        }
    }

  return codec_ok();
}
os_result os_typed_generated_resource_binding(uint32_t resource_kind,
    uint32_t *out_binding_id)
{
  if (out_binding_id == NULL)
    {
      return codec_error(OS_INVALID_ARGUMENT, 0);
    }
  switch (resource_kind)
    {
      case OS_RESOURCE_CLOCK:
        return codec_error(OS_UNSUPPORTED, 0);
      case OS_RESOURCE_RESET:
        *out_binding_id = OS_BINDING_RESET;
        return codec_ok();
      case OS_RESOURCE_POWER:
        *out_binding_id = OS_BINDING_POWER_DOMAIN;
        return codec_ok();
      case OS_RESOURCE_PIN_STATE:
        *out_binding_id = OS_BINDING_PIN_STATE;
        return codec_ok();
      case OS_RESOURCE_IRQ:
        *out_binding_id = OS_BINDING_IRQ;
        return codec_ok();
      case OS_RESOURCE_DMA_ROUTE:
        *out_binding_id = OS_BINDING_DMA_ROUTE;
        return codec_ok();
      case OS_RESOURCE_MEMORY_DOMAIN:
        *out_binding_id = OS_BINDING_MEMORY_DOMAIN;
        return codec_ok();
      case OS_RESOURCE_BUS:
        *out_binding_id = OS_BINDING_BUS;
        return codec_ok();
      case OS_RESOURCE_REGULATOR:
        *out_binding_id = OS_BINDING_REGULATOR;
        return codec_ok();
      default: return codec_error(OS_INVALID_ARGUMENT, 0);
    }
}
static os_result codec_materialize_0_1003(
    const uint8_t *bytes, uint32_t length,
    os_typed_arena_alloc_fn alloc, void *alloc_context,
    const void **out_view, uint32_t *out_view_bytes)
{
  os_adc_config *typed;
  void *allocated;
  os_result result;
  (void)length;
  uint32_t used = sizeof(os_adc_config);
  result = alloc(alloc_context, sizeof(os_adc_config), _Alignof(os_adc_config), &allocated);
  if (result.code != OS_OK) return result;
  if (allocated == NULL) return codec_error(OS_NO_MEMORY, 0);
  typed = (os_adc_config *)allocated;
  memset(typed, 0, sizeof(*typed));
  memcpy(&typed->abi, bytes + 0u, sizeof(os_abi_header));
  typed->abi.abi_size = sizeof(*typed);
  {
    uint32_t offset = codec_u32(bytes, 8u);
    uint32_t count = codec_u32(bytes, 12u);
    _Static_assert(sizeof(os_adc_channel_config) == 24u, "pointer element size");
    if (count > (UINT32_MAX - used) / sizeof(os_adc_channel_config))
      return codec_error(OS_NO_MEMORY, 0);
    if (count != 0)
      {
        result = alloc(alloc_context, count * sizeof(os_adc_channel_config), _Alignof(os_adc_channel_config), &allocated);
        if (result.code != OS_OK) return result;
        if (allocated == NULL) return codec_error(OS_NO_MEMORY, 0);
        memcpy(allocated, bytes + offset, count * sizeof(os_adc_channel_config));
        typed->channels = allocated;
        used += count * sizeof(os_adc_channel_config);
      }
  }
  _Static_assert(sizeof(typed->channel_count) == 4u, "root scalar width");
  memcpy(&typed->channel_count, bytes + 12u, sizeof(typed->channel_count));
  _Static_assert(sizeof(typed->resolution_bits) == 4u, "root scalar width");
  memcpy(&typed->resolution_bits, bytes + 16u, sizeof(typed->resolution_bits));
  _Static_assert(sizeof(typed->trigger) == 8u, "root scalar width");
  memcpy(&typed->trigger, bytes + 24u, sizeof(typed->trigger));
  _Static_assert(sizeof(typed->frame_rate_hz) == 8u, "root scalar width");
  memcpy(&typed->frame_rate_hz, bytes + 32u, sizeof(typed->frame_rate_hz));
  _Static_assert(sizeof(typed->oversample_ratio) == 4u, "root scalar width");
  memcpy(&typed->oversample_ratio, bytes + 40u, sizeof(typed->oversample_ratio));
  *out_view = typed;
  *out_view_bytes = used;
  return codec_ok();
}

static os_result codec_materialize_pin_pair(
    const uint8_t *bytes, uint32_t length,
    os_typed_arena_alloc_fn alloc, void *alloc_context,
    const void **out_view, uint32_t *out_view_bytes)
{
  const uint32_t active_at = offsetof(os_pin_state_pair_options, active);
  const uint32_t sleep_at = offsetof(os_pin_state_pair_options, sleep);
  os_pin_state_options active;
  os_pin_state_options sleep;
  os_typed_pin_pair_view *typed;
  void *allocated;
  uint32_t has_sleep;
  uint32_t used = sizeof(os_typed_pin_pair_view);
  uint32_t active_bytes;
  uint32_t sleep_bytes = 0;
  os_result result;
  (void)length;
  memcpy(&active, bytes + active_at, sizeof(active));
  has_sleep = codec_u32(bytes,
      offsetof(os_pin_state_pair_options, has_sleep));
  memset(&sleep, 0, sizeof(sleep));
  if (has_sleep != 0)
    {
      memcpy(&sleep, bytes + sleep_at, sizeof(sleep));
    }

  if (active.settings_count > UINT32_MAX / sizeof(os_pin_setting) ||
      has_sleep != 0 &&
      sleep.settings_count > UINT32_MAX / sizeof(os_pin_setting))
    {
      return codec_error(OS_INVALID_ARGUMENT, 0);
    }

  active_bytes = active.settings_count * sizeof(os_pin_setting);
  if (has_sleep != 0)
    {
      sleep_bytes = sleep.settings_count * sizeof(os_pin_setting);
      if (active_bytes != 0 && sleep_bytes != 0 &&
          (uint64_t)active.settings_offset <
              (uint64_t)sleep.settings_offset + sleep_bytes &&
          (uint64_t)sleep.settings_offset <
              (uint64_t)active.settings_offset + active_bytes)
        {
          return codec_error(OS_INVALID_ARGUMENT, 0);
        }
    }

  if (active_bytes > UINT32_MAX - used ||
      sleep_bytes > UINT32_MAX - used - active_bytes)
    {
      return codec_error(OS_NO_MEMORY, 0);
    }

  result = alloc(alloc_context, sizeof(os_typed_pin_pair_view),
                 _Alignof(os_typed_pin_pair_view), &allocated);
  if (result.code != OS_OK) return result;
  if (allocated == NULL) return codec_error(OS_NO_MEMORY, 0);
  typed = (os_typed_pin_pair_view *)allocated;
  memset(typed, 0, sizeof(*typed));
  typed->has_sleep = has_sleep;
  typed->active.abi = active.abi;
  typed->active.abi.abi_size = sizeof(os_pin_state_descriptor);
  typed->active.resource_id = active.resource_id;
  typed->active.state = active.state;
  typed->active.shared_identical = active.shared_identical;
  typed->active.pin_count = active.settings_count;
  if (active_bytes != 0)
    {
      result = alloc(alloc_context, active_bytes,
                     _Alignof(os_pin_setting), &allocated);
      if (result.code != OS_OK) return result;
      if (allocated == NULL) return codec_error(OS_NO_MEMORY, 0);
      memcpy(allocated, bytes + active.settings_offset, active_bytes);
      typed->active.pins = allocated;
    }

  if (has_sleep != 0)
    {
      typed->sleep.abi = sleep.abi;
      typed->sleep.abi.abi_size = sizeof(os_pin_state_descriptor);
      typed->sleep.resource_id = sleep.resource_id;
      typed->sleep.state = sleep.state;
      typed->sleep.shared_identical = sleep.shared_identical;
      typed->sleep.pin_count = sleep.settings_count;
      if (sleep_bytes != 0)
        {
          result = alloc(alloc_context, sleep_bytes,
                         _Alignof(os_pin_setting), &allocated);
          if (result.code != OS_OK) return result;
          if (allocated == NULL) return codec_error(OS_NO_MEMORY, 0);
          memcpy(allocated, bytes + sleep.settings_offset,
                 sleep_bytes);
          typed->sleep.pins = allocated;
        }
    }

  used += active_bytes + sleep_bytes;
  *out_view = typed;
  *out_view_bytes = used;
  return codec_ok();
}

os_result os_typed_generated_pin_state_view(const void *view,
    uint32_t view_bytes, uint32_t state,
    const os_pin_state_descriptor **out)
{
  const os_typed_pin_pair_view *pair = view;
  if (view == NULL || out == NULL ||
      view_bytes < sizeof(os_typed_pin_pair_view))
    {
      return codec_error(OS_INVALID_ARGUMENT, 0);
    }

  if (state == OS_PIN_STATE_ACTIVE)
    {
      *out = &pair->active;
      return codec_ok();
    }

  if (state == OS_PIN_STATE_SLEEP && pair->has_sleep != 0)
    {
      *out = &pair->sleep;
      return codec_ok();
    }

  return codec_error(state == OS_PIN_STATE_SLEEP ?
      OS_UNSUPPORTED : OS_INVALID_ARGUMENT, 0);
}
os_result os_typed_generated_materialize(uint32_t binding_id,
    os_typed_source_key key, const void *canonical_block,
    uint32_t byte_length, os_typed_arena_alloc_fn alloc,
    void *alloc_context, const void **out_view,
    uint32_t *out_view_bytes)
{
  const struct os_typed_source_root *root;
  const struct os_typed_source_record *record;
  const uint8_t *bytes = canonical_block;
  const void *view = NULL;
  uint32_t view_bytes = 0;
  void *allocated = NULL;
  os_result result;
  if (canonical_block == NULL || alloc == NULL || out_view == NULL ||
      out_view_bytes == NULL)
    {
      return codec_error(OS_INVALID_ARGUMENT, 0);
    }

  root = codec_root_find(binding_id, key);
  record = os_typed_source_record_find(key.namespace_binding_id,
                                        key.record_id);
  if (root == NULL || record == NULL)
    {
      return codec_error(OS_UNSUPPORTED, 0);
    }
  if (byte_length < record->canonical_size)
    {
      return codec_error(OS_INVALID_ARGUMENT, 0);
    }
  if (root->fixed_size_only != 0 &&
      byte_length != record->canonical_size)
    {
      return codec_error(OS_INVALID_ARGUMENT, 0);
    }

  result = codec_validate_record(record, bytes, byte_length, 0,
                                 record->canonical_size, 0);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (root->materialize_mode == OS_TYPED_MATERIALIZE_BLOB)
    {
      result = alloc(alloc_context, byte_length,
                     root->view_alignment, &allocated);
      if (result.code != OS_OK)
        {
          return result;
        }

      if (allocated == NULL)
        {
          return codec_error(OS_NO_MEMORY, 0);
        }

      memcpy(allocated, bytes, byte_length);
      view = allocated;
      view_bytes = byte_length;
    }
  else
    {
      switch (key.namespace_binding_id)
        {
                    case 0u:
                      switch (key.record_id)
                        {
                          case 1003u: result = codec_materialize_0_1003(bytes, byte_length, alloc, alloc_context,
                              &view, &view_bytes); break;
                          case 2004u: result = codec_materialize_pin_pair(bytes, byte_length, alloc, alloc_context,
                              &view, &view_bytes); break;
                          default: return codec_error(OS_UNSUPPORTED, 0);
                        }
                      break;
        default: return codec_error(OS_UNSUPPORTED, 0);
        }

      if (result.code != OS_OK)
        {
          return result;
        }
    }

  *out_view = view;
  *out_view_bytes = view_bytes;
  return codec_ok();
}
extern os_result os_adc_validate_default(const os_adc_config *view, uint32_t view_bytes);
extern os_result os_fmc_validate_options(const os_fmc_options *view, uint32_t view_bytes);
extern os_result os_dma_validate_route_options(const os_dma_route_options *view, uint32_t view_bytes);
extern os_result os_memory_domain_validate_options(const os_memory_domain_options *view, uint32_t view_bytes);
extern os_result os_bus_validate_descriptor(const os_platform_bus_descriptor *view, uint32_t view_bytes);
extern os_result os_clock_validate_output_default(const os_clock_output_desc *view, uint32_t view_bytes);
extern os_result os_clock_validate_plan_default(const os_clock_switch_plan *view, uint32_t view_bytes);
extern os_result os_irq_validate_descriptor(const os_irq_descriptor *view, uint32_t view_bytes);
extern os_result os_power_validate_descriptor(const os_power_domain_descriptor *view, uint32_t view_bytes);
extern os_result os_regulator_validate_descriptor(const os_regulator_descriptor *view, uint32_t view_bytes);
extern os_result os_reset_validate_descriptor(const os_reset_descriptor *view, uint32_t view_bytes);
extern os_result os_qspi_validate_options(const os_qspi_options *view, uint32_t view_bytes);
extern os_result os_spi_validate_default_config(const os_spi_config *view, uint32_t view_bytes);
extern os_result os_spi_validate_target_connection(const os_spi_target_connection *view, uint32_t view_bytes);
extern os_result os_typed_transport_validate_policy(const os_transport_policy_options *view, uint32_t view_bytes);
extern os_result os_uart_validate_default_options(const os_uart_default_options *view, uint32_t view_bytes);
extern os_result os_pin_validate_pair_options(const os_typed_pin_pair_view *view, uint32_t view_bytes);

os_result os_typed_generated_validate(uint32_t binding_id,
    os_typed_source_key key, const void *view,
    uint32_t view_bytes)
{
  const struct os_typed_source_root *root;
  if (view == NULL || view_bytes == 0)
    {
      return codec_error(OS_INVALID_ARGUMENT, 0);
    }

  root = codec_root_find(binding_id, key);
  if (root == NULL)
    {
      return codec_error(OS_UNSUPPORTED, 0);
    }
  if (view_bytes < root->view_size)
    {
      return codec_error(OS_INVALID_ARGUMENT, 0);
    }

  switch (key.namespace_binding_id)
    {
                case 0u:
                  switch (key.record_id)
                    {
#ifdef OS_TYPED_CORE_UART_ONLY
                      case 1003u: return codec_error(OS_UNSUPPORTED, 0);
#else
                      case 1003u: return os_adc_validate_default((const os_adc_config *)view, view_bytes);
#endif
#ifdef OS_TYPED_CORE_UART_ONLY
                      case 1152u: return codec_error(OS_UNSUPPORTED, 0);
#else
                      case 1152u: return os_fmc_validate_options((const os_fmc_options *)view, view_bytes);
#endif
                      case 1176u: return os_dma_validate_route_options((const os_dma_route_options *)view, view_bytes);
                      case 1179u: return os_memory_domain_validate_options((const os_memory_domain_options *)view, view_bytes);
                      case 1203u: return os_bus_validate_descriptor((const os_platform_bus_descriptor *)view, view_bytes);
                      case 1223u: return os_clock_validate_output_default((const os_clock_output_desc *)view, view_bytes);
                      case 1225u: return os_clock_validate_plan_default((const os_clock_switch_plan *)view, view_bytes);
                      case 1227u: return os_irq_validate_descriptor((const os_irq_descriptor *)view, view_bytes);
                      case 1237u: return os_power_validate_descriptor((const os_power_domain_descriptor *)view, view_bytes);
                      case 1241u: return os_regulator_validate_descriptor((const os_regulator_descriptor *)view, view_bytes);
                      case 1245u: return os_reset_validate_descriptor((const os_reset_descriptor *)view, view_bytes);
#ifdef OS_TYPED_CORE_UART_ONLY
                      case 1258u: return codec_error(OS_UNSUPPORTED, 0);
#else
                      case 1258u: return os_qspi_validate_options((const os_qspi_options *)view, view_bytes);
#endif
#ifdef OS_TYPED_CORE_UART_ONLY
                      case 1292u: return codec_error(OS_UNSUPPORTED, 0);
#else
                      case 1292u: return os_spi_validate_default_config((const os_spi_config *)view, view_bytes);
#endif
#ifdef OS_TYPED_CORE_UART_ONLY
                      case 1298u: return codec_error(OS_UNSUPPORTED, 0);
#else
                      case 1298u: return os_spi_validate_target_connection((const os_spi_target_connection *)view, view_bytes);
#endif
                      case 2000u: return os_typed_transport_validate_policy((const os_transport_policy_options *)view, view_bytes);
                      case 2003u: return os_uart_validate_default_options((const os_uart_default_options *)view, view_bytes);
                      case 2004u: return os_pin_validate_pair_options((const os_typed_pin_pair_view *)view, view_bytes);
                      default: return codec_error(OS_UNSUPPORTED, 0);
                    }
    default: return codec_error(OS_UNSUPPORTED, 0);
    }
}
