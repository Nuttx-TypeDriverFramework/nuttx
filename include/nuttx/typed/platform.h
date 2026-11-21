/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_PLATFORM_H
#define __INCLUDE_NUTTX_TYPED_PLATFORM_H

typedef struct os_adc_config os_adc_config;
typedef struct os_adc_config_canonical os_adc_config_canonical;
typedef struct os_clock_output_desc os_clock_output_desc;
typedef struct os_clock_private_config os_clock_private_config;
typedef struct os_clock_switch_plan os_clock_switch_plan;
typedef struct os_dma_route_options os_dma_route_options;
typedef struct os_irq_descriptor os_irq_descriptor;
typedef struct os_memory_domain_options os_memory_domain_options;
typedef struct os_pin_state_descriptor os_pin_state_descriptor;
typedef struct os_platform_alias os_platform_alias;
typedef struct os_platform_binding_entry os_platform_binding_entry;
typedef struct os_platform_binding_identity os_platform_binding_identity;
typedef struct os_platform_binding_options os_platform_binding_options;
typedef struct os_platform_boot_action os_platform_boot_action;
typedef struct os_platform_bus_descriptor os_platform_bus_descriptor;
typedef struct os_platform_clock_attachment os_platform_clock_attachment;
typedef struct os_platform_config_owner os_platform_config_owner;
typedef struct os_platform_cpu os_platform_cpu;
typedef struct os_platform_default os_platform_default;
typedef struct os_platform_dependency os_platform_dependency;
typedef struct os_platform_description os_platform_description;
typedef struct os_platform_device os_platform_device;
typedef struct os_platform_external_memory os_platform_external_memory;
typedef struct os_platform_field_projection os_platform_field_projection;
typedef struct os_platform_memory_intent os_platform_memory_intent;
typedef struct os_platform_placement os_platform_placement;
typedef struct os_platform_property_map os_platform_property_map;
typedef struct os_platform_record_projection os_platform_record_projection;
typedef struct os_platform_resource os_platform_resource;
typedef struct os_platform_resource_ref os_platform_resource_ref;
typedef struct os_platform_snapshot os_platform_snapshot;
typedef struct os_platform_span os_platform_span;
typedef struct os_platform_string os_platform_string;
typedef struct os_platform_switch os_platform_switch;
typedef struct os_platform_switch_progress os_platform_switch_progress;
typedef struct os_platform_switch_result os_platform_switch_result;
typedef struct os_power_domain_descriptor os_power_domain_descriptor;
typedef struct os_regulator_descriptor os_regulator_descriptor;
typedef struct os_reset_descriptor os_reset_descriptor;
typedef struct os_transport_policy_entry os_transport_policy_entry;
typedef struct os_transport_policy_options os_transport_policy_options;

#include <nuttx/typed/adc.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/memory.h>
#include <nuttx/typed/platform_provider.h>
#include <nuttx/typed/types.h>

#define OS_BOOT_OPERATION_ACTIVATE_PROVIDER 2u
#define OS_BOOT_OPERATION_PREPARE_PROVIDER 1u
#define OS_BOOT_OPERATION_RELEASE_BOOT_RESERVATION 4u
#define OS_BOOT_OPERATION_VERIFY_READY 3u
#define OS_BOOT_STAGE_APPLICATION 6u
#define OS_BOOT_STAGE_CORE_CLOCKS 2u
#define OS_BOOT_STAGE_DEVICES 5u
#define OS_BOOT_STAGE_EXTERNAL_MEMORY 3u
#define OS_BOOT_STAGE_SAFE_INTERNAL 1u
#define OS_BOOT_STAGE_SERVICE_PROVIDERS 4u
#define OS_MEMORY_USAGE_CODE 4u
#define OS_MEMORY_USAGE_DMA_POOL 2u
#define OS_MEMORY_USAGE_HEAP 1u
#define OS_MEMORY_USAGE_MAPPED 16u
#define OS_MEMORY_USAGE_STACK 8u
#define OS_PLACEMENT_PURPOSE_DMA_POOL 2u
#define OS_PLACEMENT_PURPOSE_EARLY_ARENA 4u
#define OS_PLACEMENT_PURPOSE_FIRMWARE_RESERVED 3u
#define OS_PLACEMENT_PURPOSE_HEAP 1u
#define OS_PLACEMENT_PURPOSE_SERVICE_BUFFER 5u
#define OS_PLATFORM_BINDING_FLAG_FORWARDED 1u
#define OS_PLATFORM_EXTERNAL_MEMORY_NAND 4u
#define OS_PLATFORM_EXTERNAL_MEMORY_NOR 3u
#define OS_PLATFORM_EXTERNAL_MEMORY_QSPI_RAM 5u
#define OS_PLATFORM_EXTERNAL_MEMORY_SDRAM 1u
#define OS_PLATFORM_EXTERNAL_MEMORY_SRAM 2u
#define OS_PLATFORM_PROPERTY_UNIT_BITS 4u
#define OS_PLATFORM_PROPERTY_UNIT_BYTES 3u
#define OS_PLATFORM_PROPERTY_UNIT_COUNT 6u
#define OS_PLATFORM_PROPERTY_UNIT_HZ 1u
#define OS_PLATFORM_PROPERTY_UNIT_ID 7u
#define OS_PLATFORM_PROPERTY_UNIT_NONE 0u
#define OS_PLATFORM_PROPERTY_UNIT_NS 2u
#define OS_PLATFORM_PROPERTY_UNIT_UV 5u
#define OS_PLATFORM_SCHEMA_V1 1u
#define OS_TRANSPORT_DIRECTION_BOTH 3u
#define OS_TRANSPORT_DIRECTION_NONE 0u
#define OS_TRANSPORT_DIRECTION_RX 2u
#define OS_TRANSPORT_DIRECTION_TX 1u
#define OS_TRANSPORT_MODE_DMA 3u
#define OS_TRANSPORT_MODE_IRQ 2u
#define OS_TRANSPORT_MODE_PIO 1u
#define OS_OPTION_KIND_RESOURCE 1u
#define OS_OPTION_KIND_DEVICE_DEFAULT 2u
#define OS_OPTION_KIND_CLOCK_PLAN 3u
#define OS_OPTION_KIND_CLOCK_OUTPUT 4u
#define OS_OPTION_KIND_PORT_PRIVATE 5u
#define OS_BINDING_CLOCK_PLAN 1u
#define OS_BINDING_RESET 2u
#define OS_BINDING_POWER_DOMAIN 3u
#define OS_BINDING_PIN_STATE 4u
#define OS_BINDING_IRQ 5u
#define OS_BINDING_DMA_ROUTE 6u
#define OS_BINDING_MEMORY_DOMAIN 7u
#define OS_BINDING_BUS 8u
#define OS_BINDING_REGULATOR 9u
#define OS_BINDING_CLOCK_OUTPUT 10u
#define OS_BINDING_SPI_TARGET 268435969u
#define OS_BINDING_FMC 65550u
#define OS_BINDING_QSPI 65549u
#define OS_BINDING_FAMILY_BASE 65536u
#define OS_BINDING_SUBBINDING_BASE 268435456u
#define OS_BINDING_FAMILY_STRIDE 256u
#define OS_BINDING_TRANSPORT_POLICY_LOCAL_ID 255u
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

typedef struct os_platform_span { OS_TYPED_HEADER_ALIGNAS(8) uint32_t offset; uint32_t count; } os_platform_span;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_span) == 8, "os_platform_span size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_span) == 8, "os_platform_span alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_span, offset) == 0, "os_platform_span.offset offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_span, count) == 4, "os_platform_span.count offset");
typedef struct os_adc_config_canonical { OS_TYPED_HEADER_ALIGNAS(8) os_abi_header abi; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span channels; uint32_t resolution_bits; uint32_t layout_reserved; OS_TYPED_HEADER_ALIGNAS(8) os_device_id trigger; OS_TYPED_HEADER_ALIGNAS(8) uint64_t frame_rate_hz; uint32_t oversample_ratio; uint32_t reserved; } os_adc_config_canonical;
OS_TYPED_HEADER_ASSERT(sizeof(os_adc_config_canonical) == 48, "os_adc_config_canonical size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_adc_config_canonical) == 8, "os_adc_config_canonical alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_adc_config_canonical, abi) == 0, "os_adc_config_canonical.abi offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_adc_config_canonical, channels) == 8, "os_adc_config_canonical.channels offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_adc_config_canonical, resolution_bits) == 16, "os_adc_config_canonical.resolution_bits offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_adc_config_canonical, layout_reserved) == 20, "os_adc_config_canonical.layout_reserved offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_adc_config_canonical, trigger) == 24, "os_adc_config_canonical.trigger offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_adc_config_canonical, frame_rate_hz) == 32, "os_adc_config_canonical.frame_rate_hz offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_adc_config_canonical, oversample_ratio) == 40, "os_adc_config_canonical.oversample_ratio offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_adc_config_canonical, reserved) == 44, "os_adc_config_canonical.reserved offset");
typedef struct os_platform_string { OS_TYPED_HEADER_ALIGNAS(8) uint32_t offset; uint32_t length; } os_platform_string;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_string) == 8, "os_platform_string size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_string) == 8, "os_platform_string alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_string, offset) == 0, "os_platform_string.offset offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_string, length) == 4, "os_platform_string.length offset");
typedef struct os_platform_alias { OS_TYPED_HEADER_ALIGNAS(8) os_device_id device_id; OS_TYPED_HEADER_ALIGNAS(8) os_platform_string path; } os_platform_alias;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_alias) == 16, "os_platform_alias size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_alias) == 8, "os_platform_alias alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_alias, device_id) == 0, "os_platform_alias.device_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_alias, path) == 8, "os_platform_alias.path offset");
typedef struct os_platform_binding_entry { OS_TYPED_HEADER_ALIGNAS(4) os_abi_header abi; uint32_t binding_id; uint32_t family_id; uint16_t binding_major; uint16_t binding_minor; uint32_t record_size; uint32_t record_alignment; uint32_t option_kind; uint32_t property_first; uint32_t property_count; uint32_t projection_record_first; uint32_t projection_record_count; uint32_t projection_field_first; uint32_t projection_field_count; uint32_t flags; uint32_t reserved; } os_platform_binding_entry;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_binding_entry) == 64, "os_platform_binding_entry size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_binding_entry) == 4, "os_platform_binding_entry alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, abi) == 0, "os_platform_binding_entry.abi offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, binding_id) == 8, "os_platform_binding_entry.binding_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, family_id) == 12, "os_platform_binding_entry.family_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, binding_major) == 16, "os_platform_binding_entry.binding_major offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, binding_minor) == 18, "os_platform_binding_entry.binding_minor offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, record_size) == 20, "os_platform_binding_entry.record_size offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, record_alignment) == 24, "os_platform_binding_entry.record_alignment offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, option_kind) == 28, "os_platform_binding_entry.option_kind offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, property_first) == 32, "os_platform_binding_entry.property_first offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, property_count) == 36, "os_platform_binding_entry.property_count offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, projection_record_first) == 40, "os_platform_binding_entry.projection_record_first offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, projection_record_count) == 44, "os_platform_binding_entry.projection_record_count offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, projection_field_first) == 48, "os_platform_binding_entry.projection_field_first offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, projection_field_count) == 52, "os_platform_binding_entry.projection_field_count offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, flags) == 56, "os_platform_binding_entry.flags offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_entry, reserved) == 60, "os_platform_binding_entry.reserved offset");
typedef struct os_platform_binding_identity { OS_TYPED_HEADER_ALIGNAS(4) os_abi_header abi; uint32_t binding_id; uint16_t schema_major; uint16_t schema_minor; uint32_t byte_length; uint32_t source_default_index; } os_platform_binding_identity;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_binding_identity) == 24, "os_platform_binding_identity size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_binding_identity) == 4, "os_platform_binding_identity alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_identity, abi) == 0, "os_platform_binding_identity.abi offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_identity, binding_id) == 8, "os_platform_binding_identity.binding_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_identity, schema_major) == 12, "os_platform_binding_identity.schema_major offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_identity, schema_minor) == 14, "os_platform_binding_identity.schema_minor offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_identity, byte_length) == 16, "os_platform_binding_identity.byte_length offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_binding_identity, source_default_index) == 20, "os_platform_binding_identity.source_default_index offset");
typedef struct os_platform_binding_options os_platform_binding_options;
typedef struct os_platform_boot_action { OS_TYPED_HEADER_ALIGNAS(8) uint32_t stage; uint32_t operation; os_resource_key provider; os_reservation_id reservation_id; uint32_t parameter; OS_TYPED_HEADER_ALIGNAS(8) uint64_t timeout_ns; } os_platform_boot_action;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_boot_action) == 32, "os_platform_boot_action size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_boot_action) == 8, "os_platform_boot_action alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_boot_action, stage) == 0, "os_platform_boot_action.stage offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_boot_action, operation) == 4, "os_platform_boot_action.operation offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_boot_action, provider) == 8, "os_platform_boot_action.provider offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_boot_action, reservation_id) == 16, "os_platform_boot_action.reservation_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_boot_action, parameter) == 20, "os_platform_boot_action.parameter offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_boot_action, timeout_ns) == 24, "os_platform_boot_action.timeout_ns offset");
typedef uint32_t os_platform_id;
typedef struct os_platform_bus_descriptor { OS_TYPED_HEADER_ALIGNAS(8) os_abi_header abi; os_platform_id id; os_platform_id parent_bus_id; os_clock_output_id clock_output_id; uint32_t address_cells; uint32_t size_cells; uint32_t maximum_targets; OS_TYPED_HEADER_ALIGNAS(8) uint64_t address_base; OS_TYPED_HEADER_ALIGNAS(8) uint64_t address_length; } os_platform_bus_descriptor;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_bus_descriptor) == 48, "os_platform_bus_descriptor size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_bus_descriptor) == 8, "os_platform_bus_descriptor alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_bus_descriptor, abi) == 0, "os_platform_bus_descriptor.abi offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_bus_descriptor, id) == 8, "os_platform_bus_descriptor.id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_bus_descriptor, parent_bus_id) == 12, "os_platform_bus_descriptor.parent_bus_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_bus_descriptor, clock_output_id) == 16, "os_platform_bus_descriptor.clock_output_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_bus_descriptor, address_cells) == 20, "os_platform_bus_descriptor.address_cells offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_bus_descriptor, size_cells) == 24, "os_platform_bus_descriptor.size_cells offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_bus_descriptor, maximum_targets) == 28, "os_platform_bus_descriptor.maximum_targets offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_bus_descriptor, address_base) == 32, "os_platform_bus_descriptor.address_base offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_bus_descriptor, address_length) == 40, "os_platform_bus_descriptor.address_length offset");
typedef struct os_platform_clock_attachment { os_resource_id clock_node_id; uint32_t default_index; os_clock_private_config *config; } os_platform_clock_attachment;
typedef struct os_platform_cpu { OS_TYPED_HEADER_ALIGNAS(8) os_platform_id id; uint32_t cpu_index; os_platform_id master_id; os_platform_id root_clock_id; os_platform_id power_id; uint32_t enabled; OS_TYPED_HEADER_ALIGNAS(8) os_platform_string compatible; } os_platform_cpu;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_cpu) == 32, "os_platform_cpu size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_cpu) == 8, "os_platform_cpu alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_cpu, id) == 0, "os_platform_cpu.id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_cpu, cpu_index) == 4, "os_platform_cpu.cpu_index offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_cpu, master_id) == 8, "os_platform_cpu.master_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_cpu, root_clock_id) == 12, "os_platform_cpu.root_clock_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_cpu, power_id) == 16, "os_platform_cpu.power_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_cpu, enabled) == 20, "os_platform_cpu.enabled offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_cpu, compatible) == 24, "os_platform_cpu.compatible offset");
typedef struct os_platform_default { OS_TYPED_HEADER_ALIGNAS(8) os_device_id device_id; uint32_t role; uint32_t option_binding_id; uint16_t option_major; uint16_t option_minor; uint32_t option_offset; uint32_t option_size; uint32_t reserved; } os_platform_default;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_default) == 32, "os_platform_default size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_default) == 8, "os_platform_default alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_default, device_id) == 0, "os_platform_default.device_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_default, role) == 8, "os_platform_default.role offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_default, option_binding_id) == 12, "os_platform_default.option_binding_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_default, option_major) == 16, "os_platform_default.option_major offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_default, option_minor) == 18, "os_platform_default.option_minor offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_default, option_offset) == 20, "os_platform_default.option_offset offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_default, option_size) == 24, "os_platform_default.option_size offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_default, reserved) == 28, "os_platform_default.reserved offset");
typedef struct os_platform_dependency { OS_TYPED_HEADER_ALIGNAS(8) uint32_t consumer_kind; os_platform_id consumer_resource_id; OS_TYPED_HEADER_ALIGNAS(8) os_device_id consumer_device_id; uint32_t provider_kind; os_platform_id provider_resource_id; OS_TYPED_HEADER_ALIGNAS(8) os_device_id provider_device_id; uint32_t boot_stage; uint32_t flags; } os_platform_dependency;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_dependency) == 40, "os_platform_dependency size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_dependency) == 8, "os_platform_dependency alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_dependency, consumer_kind) == 0, "os_platform_dependency.consumer_kind offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_dependency, consumer_resource_id) == 4, "os_platform_dependency.consumer_resource_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_dependency, consumer_device_id) == 8, "os_platform_dependency.consumer_device_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_dependency, provider_kind) == 16, "os_platform_dependency.provider_kind offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_dependency, provider_resource_id) == 20, "os_platform_dependency.provider_resource_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_dependency, provider_device_id) == 24, "os_platform_dependency.provider_device_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_dependency, boot_stage) == 32, "os_platform_dependency.boot_stage offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_dependency, flags) == 36, "os_platform_dependency.flags offset");
typedef struct os_platform_description { OS_TYPED_HEADER_ALIGNAS(8) os_abi_header abi; uint32_t schema_id; uint32_t total_size; OS_TYPED_HEADER_ALIGNAS(8) uint64_t product_id; OS_TYPED_HEADER_ALIGNAS(8) uint64_t revision; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span strings; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span cpus; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span devices; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span clocks; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span clock_outputs; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span resources; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span resource_refs; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span dependencies; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span aliases; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span defaults; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span option_bytes; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span memory_intents; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span placements; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span external_memories; OS_TYPED_HEADER_ALIGNAS(8) os_platform_span boot_actions; uint32_t flags; uint32_t reserved; } os_platform_description;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_description) == 160, "os_platform_description size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_description) == 8, "os_platform_description alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, abi) == 0, "os_platform_description.abi offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, schema_id) == 8, "os_platform_description.schema_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, total_size) == 12, "os_platform_description.total_size offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, product_id) == 16, "os_platform_description.product_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, revision) == 24, "os_platform_description.revision offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, strings) == 32, "os_platform_description.strings offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, cpus) == 40, "os_platform_description.cpus offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, devices) == 48, "os_platform_description.devices offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, clocks) == 56, "os_platform_description.clocks offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, clock_outputs) == 64, "os_platform_description.clock_outputs offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, resources) == 72, "os_platform_description.resources offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, resource_refs) == 80, "os_platform_description.resource_refs offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, dependencies) == 88, "os_platform_description.dependencies offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, aliases) == 96, "os_platform_description.aliases offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, defaults) == 104, "os_platform_description.defaults offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, option_bytes) == 112, "os_platform_description.option_bytes offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, memory_intents) == 120, "os_platform_description.memory_intents offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, placements) == 128, "os_platform_description.placements offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, external_memories) == 136, "os_platform_description.external_memories offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, boot_actions) == 144, "os_platform_description.boot_actions offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, flags) == 152, "os_platform_description.flags offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_description, reserved) == 156, "os_platform_description.reserved offset");
typedef struct os_platform_device { OS_TYPED_HEADER_ALIGNAS(8) os_device_id device_id; OS_TYPED_HEADER_ALIGNAS(8) os_device_id parent_device_id; OS_TYPED_HEADER_ALIGNAS(8) os_platform_string path; OS_TYPED_HEADER_ALIGNAS(8) os_platform_string compatible; os_family_id family_id; uint32_t binding_id; uint16_t binding_major; uint16_t binding_minor; uint32_t enabled; os_descriptor_id descriptor_id; uint32_t descriptor_reserved; OS_TYPED_HEADER_ALIGNAS(8) uint64_t register_base; OS_TYPED_HEADER_ALIGNAS(8) uint64_t register_length; uint32_t resource_first; uint32_t resource_count; uint32_t default_first; uint32_t default_count; } os_platform_device;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_device) == 88, "os_platform_device size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_device) == 8, "os_platform_device alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, device_id) == 0, "os_platform_device.device_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, parent_device_id) == 8, "os_platform_device.parent_device_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, path) == 16, "os_platform_device.path offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, compatible) == 24, "os_platform_device.compatible offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, family_id) == 32, "os_platform_device.family_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, binding_id) == 36, "os_platform_device.binding_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, binding_major) == 40, "os_platform_device.binding_major offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, binding_minor) == 42, "os_platform_device.binding_minor offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, enabled) == 44, "os_platform_device.enabled offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, descriptor_id) == 48, "os_platform_device.descriptor_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, descriptor_reserved) == 52, "os_platform_device.descriptor_reserved offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, register_base) == 56, "os_platform_device.register_base offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, register_length) == 64, "os_platform_device.register_length offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, resource_first) == 72, "os_platform_device.resource_first offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, resource_count) == 76, "os_platform_device.resource_count offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, default_first) == 80, "os_platform_device.default_first offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_device, default_count) == 84, "os_platform_device.default_count offset");
typedef struct os_platform_external_memory { OS_TYPED_HEADER_ALIGNAS(8) os_device_id controller_device_id; os_platform_id region_id; os_platform_id clock_id; OS_TYPED_HEADER_ALIGNAS(8) uint64_t base; OS_TYPED_HEADER_ALIGNAS(8) uint64_t length; uint32_t bank; uint32_t kind; uint32_t enabled; uint32_t default_index; uint32_t provider_binding_id; uint32_t reserved; } os_platform_external_memory;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_external_memory) == 56, "os_platform_external_memory size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_external_memory) == 8, "os_platform_external_memory alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_external_memory, controller_device_id) == 0, "os_platform_external_memory.controller_device_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_external_memory, region_id) == 8, "os_platform_external_memory.region_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_external_memory, clock_id) == 12, "os_platform_external_memory.clock_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_external_memory, base) == 16, "os_platform_external_memory.base offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_external_memory, length) == 24, "os_platform_external_memory.length offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_external_memory, bank) == 32, "os_platform_external_memory.bank offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_external_memory, kind) == 36, "os_platform_external_memory.kind offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_external_memory, enabled) == 40, "os_platform_external_memory.enabled offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_external_memory, default_index) == 44, "os_platform_external_memory.default_index offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_external_memory, provider_binding_id) == 48, "os_platform_external_memory.provider_binding_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_external_memory, reserved) == 52, "os_platform_external_memory.reserved offset");
typedef struct os_platform_field_projection { OS_TYPED_HEADER_ALIGNAS(4) uint32_t field_id; uint32_t source_record_id; uint32_t target_record_id; uint32_t runtime_offset; uint32_t canonical_offset; uint32_t value_kind; uint32_t primitive_bits; uint32_t count_field_id; uint32_t element_record_id; uint32_t maximum_count; uint32_t flags; uint32_t reserved; } os_platform_field_projection;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_field_projection) == 48, "os_platform_field_projection size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_field_projection) == 4, "os_platform_field_projection alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_field_projection, field_id) == 0, "os_platform_field_projection.field_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_field_projection, source_record_id) == 4, "os_platform_field_projection.source_record_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_field_projection, target_record_id) == 8, "os_platform_field_projection.target_record_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_field_projection, runtime_offset) == 12, "os_platform_field_projection.runtime_offset offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_field_projection, canonical_offset) == 16, "os_platform_field_projection.canonical_offset offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_field_projection, value_kind) == 20, "os_platform_field_projection.value_kind offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_field_projection, primitive_bits) == 24, "os_platform_field_projection.primitive_bits offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_field_projection, count_field_id) == 28, "os_platform_field_projection.count_field_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_field_projection, element_record_id) == 32, "os_platform_field_projection.element_record_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_field_projection, maximum_count) == 36, "os_platform_field_projection.maximum_count offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_field_projection, flags) == 40, "os_platform_field_projection.flags offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_field_projection, reserved) == 44, "os_platform_field_projection.reserved offset");
typedef struct os_platform_memory_intent { OS_TYPED_HEADER_ALIGNAS(8) os_platform_id region_id; os_platform_id domain_id; OS_TYPED_HEADER_ALIGNAS(8) uint64_t desired_base; OS_TYPED_HEADER_ALIGNAS(8) uint64_t desired_length; uint32_t cache_policy; uint32_t cpu_permissions; uint32_t usage_flags; uint32_t reserved; } os_platform_memory_intent;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_memory_intent) == 40, "os_platform_memory_intent size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_memory_intent) == 8, "os_platform_memory_intent alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_memory_intent, region_id) == 0, "os_platform_memory_intent.region_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_memory_intent, domain_id) == 4, "os_platform_memory_intent.domain_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_memory_intent, desired_base) == 8, "os_platform_memory_intent.desired_base offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_memory_intent, desired_length) == 16, "os_platform_memory_intent.desired_length offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_memory_intent, cache_policy) == 24, "os_platform_memory_intent.cache_policy offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_memory_intent, cpu_permissions) == 28, "os_platform_memory_intent.cpu_permissions offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_memory_intent, usage_flags) == 32, "os_platform_memory_intent.usage_flags offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_memory_intent, reserved) == 36, "os_platform_memory_intent.reserved offset");
typedef struct os_platform_placement { OS_TYPED_HEADER_ALIGNAS(8) os_platform_id region_id; uint32_t purpose; OS_TYPED_HEADER_ALIGNAS(8) uint64_t offset; OS_TYPED_HEADER_ALIGNAS(8) uint64_t length; uint32_t alignment; uint32_t owner_id; } os_platform_placement;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_placement) == 32, "os_platform_placement size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_placement) == 8, "os_platform_placement alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_placement, region_id) == 0, "os_platform_placement.region_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_placement, purpose) == 4, "os_platform_placement.purpose offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_placement, offset) == 8, "os_platform_placement.offset offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_placement, length) == 16, "os_platform_placement.length offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_placement, alignment) == 24, "os_platform_placement.alignment offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_placement, owner_id) == 28, "os_platform_placement.owner_id offset");
typedef struct os_platform_property_map { OS_TYPED_HEADER_ALIGNAS(4) uint32_t property_name_index; uint32_t field_offset; uint32_t field_width; uint32_t count_min; uint32_t count_max; uint32_t unit; uint32_t required; uint32_t reserved; } os_platform_property_map;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_property_map) == 32, "os_platform_property_map size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_property_map) == 4, "os_platform_property_map alignment");
typedef struct os_platform_record_projection { OS_TYPED_HEADER_ALIGNAS(4) uint32_t record_id; uint16_t abi_major; uint16_t abi_minor; uint32_t field_first; uint32_t field_count; uint32_t canonical_size; uint32_t canonical_alignment; uint32_t runtime_size; uint32_t runtime_alignment; uint32_t flags; uint32_t reserved; } os_platform_record_projection;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_record_projection) == 40, "os_platform_record_projection size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_record_projection) == 4, "os_platform_record_projection alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_record_projection, record_id) == 0, "os_platform_record_projection.record_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_record_projection, abi_major) == 4, "os_platform_record_projection.abi_major offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_record_projection, abi_minor) == 6, "os_platform_record_projection.abi_minor offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_record_projection, field_first) == 8, "os_platform_record_projection.field_first offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_record_projection, field_count) == 12, "os_platform_record_projection.field_count offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_record_projection, canonical_size) == 16, "os_platform_record_projection.canonical_size offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_record_projection, canonical_alignment) == 20, "os_platform_record_projection.canonical_alignment offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_record_projection, runtime_size) == 24, "os_platform_record_projection.runtime_size offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_record_projection, runtime_alignment) == 28, "os_platform_record_projection.runtime_alignment offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_record_projection, flags) == 32, "os_platform_record_projection.flags offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_record_projection, reserved) == 36, "os_platform_record_projection.reserved offset");
typedef struct os_platform_resource { OS_TYPED_HEADER_ALIGNAS(8) os_platform_id id; uint32_t kind; OS_TYPED_HEADER_ALIGNAS(8) os_device_id provider_device_id; uint32_t provider_index; uint32_t flags; uint32_t option_binding_id; uint16_t option_major; uint16_t option_minor; uint32_t option_offset; uint32_t option_size; uint32_t reserved; } os_platform_resource;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_resource) == 48, "os_platform_resource size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_resource) == 8, "os_platform_resource alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource, id) == 0, "os_platform_resource.id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource, kind) == 4, "os_platform_resource.kind offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource, provider_device_id) == 8, "os_platform_resource.provider_device_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource, provider_index) == 16, "os_platform_resource.provider_index offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource, flags) == 20, "os_platform_resource.flags offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource, option_binding_id) == 24, "os_platform_resource.option_binding_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource, option_major) == 28, "os_platform_resource.option_major offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource, option_minor) == 30, "os_platform_resource.option_minor offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource, option_offset) == 32, "os_platform_resource.option_offset offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource, option_size) == 36, "os_platform_resource.option_size offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource, reserved) == 40, "os_platform_resource.reserved offset");
typedef struct os_platform_resource_ref { OS_TYPED_HEADER_ALIGNAS(8) os_device_id device_id; uint32_t kind; os_platform_id resource_id; uint32_t role; uint32_t parameter; } os_platform_resource_ref;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_resource_ref) == 24, "os_platform_resource_ref size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_platform_resource_ref) == 8, "os_platform_resource_ref alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource_ref, device_id) == 0, "os_platform_resource_ref.device_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource_ref, kind) == 8, "os_platform_resource_ref.kind offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource_ref, resource_id) == 12, "os_platform_resource_ref.resource_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource_ref, role) == 16, "os_platform_resource_ref.role offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_resource_ref, parameter) == 20, "os_platform_resource_ref.parameter offset");
typedef struct os_platform_snapshot os_platform_snapshot;
typedef struct os_platform_switch os_platform_switch;
typedef struct os_platform_switch_progress { os_abi_header abi; OS_TYPED_HEADER_ALIGNAS(8) uint64_t effective_epoch; OS_TYPED_HEADER_ALIGNAS(8) uint64_t candidate_revision; uint32_t phase; uint32_t affected_devices; uint32_t retained_snapshot_count; uint32_t resource_flags; } os_platform_switch_progress;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_switch_progress) == 40, "os_platform_switch_progress size");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_progress, abi) == 0, "os_platform_switch_progress.abi offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_progress, effective_epoch) == 8, "os_platform_switch_progress.effective_epoch offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_progress, candidate_revision) == 16, "os_platform_switch_progress.candidate_revision offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_progress, phase) == 24, "os_platform_switch_progress.phase offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_progress, affected_devices) == 28, "os_platform_switch_progress.affected_devices offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_progress, retained_snapshot_count) == 32, "os_platform_switch_progress.retained_snapshot_count offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_progress, resource_flags) == 36, "os_platform_switch_progress.resource_flags offset");
typedef struct os_platform_switch_result { os_abi_header abi; OS_TYPED_HEADER_ALIGNAS(8) uint64_t candidate_revision; OS_TYPED_HEADER_ALIGNAS(8) uint64_t previous_epoch; OS_TYPED_HEADER_ALIGNAS(8) uint64_t effective_epoch; os_result result; uint32_t phase; uint32_t affected_devices; uint32_t failed_devices; uint32_t rollback_confirmed; uint32_t reserved; } os_platform_switch_result;
OS_TYPED_HEADER_ASSERT(sizeof(os_platform_switch_result) == 64, "os_platform_switch_result size");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_result, abi) == 0, "os_platform_switch_result.abi offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_result, candidate_revision) == 8, "os_platform_switch_result.candidate_revision offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_result, previous_epoch) == 16, "os_platform_switch_result.previous_epoch offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_result, effective_epoch) == 24, "os_platform_switch_result.effective_epoch offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_result, result) == 32, "os_platform_switch_result.result offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_result, phase) == 44, "os_platform_switch_result.phase offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_result, affected_devices) == 48, "os_platform_switch_result.affected_devices offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_result, failed_devices) == 52, "os_platform_switch_result.failed_devices offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_result, rollback_confirmed) == 56, "os_platform_switch_result.rollback_confirmed offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_platform_switch_result, reserved) == 60, "os_platform_switch_result.reserved offset");
typedef struct os_transport_policy_entry { OS_TYPED_HEADER_ALIGNAS(4) uint32_t operation_class; uint32_t direction; uint32_t mode; os_transport_path_id path_id; uint32_t allow_bounce; uint32_t reserved; } os_transport_policy_entry;
OS_TYPED_HEADER_ASSERT(sizeof(os_transport_policy_entry) == 24, "os_transport_policy_entry size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_transport_policy_entry) == 4, "os_transport_policy_entry alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_transport_policy_entry, operation_class) == 0, "os_transport_policy_entry.operation_class offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_transport_policy_entry, direction) == 4, "os_transport_policy_entry.direction offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_transport_policy_entry, mode) == 8, "os_transport_policy_entry.mode offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_transport_policy_entry, path_id) == 12, "os_transport_policy_entry.path_id offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_transport_policy_entry, allow_bounce) == 16, "os_transport_policy_entry.allow_bounce offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_transport_policy_entry, reserved) == 20, "os_transport_policy_entry.reserved offset");
typedef struct os_transport_policy_options { OS_TYPED_HEADER_ALIGNAS(4) os_abi_header abi; uint32_t entries_offset; uint32_t entries_count; } os_transport_policy_options;
OS_TYPED_HEADER_ASSERT(sizeof(os_transport_policy_options) == 16, "os_transport_policy_options size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_transport_policy_options) == 4, "os_transport_policy_options alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_transport_policy_options, abi) == 0, "os_transport_policy_options.abi offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_transport_policy_options, entries_offset) == 8, "os_transport_policy_options.entries_offset offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_transport_policy_options, entries_count) == 12, "os_transport_policy_options.entries_count offset");

os_result os_platform_binding_get(uint32_t binding_id, os_platform_binding_entry *out);
os_result os_platform_binding_options_get_bytes( const os_platform_binding_options *options, const uint8_t **out, uint32_t *out_length);
os_result os_platform_binding_options_get_identity( const os_platform_binding_options *options, os_platform_binding_identity *out);
os_result os_platform_binding_options_release(os_platform_binding_options *options);
os_result os_platform_description_load_dtb(const uint8_t *bytes, uint32_t length, os_platform_snapshot **out);
os_result os_platform_description_load_static(const os_platform_description *description, uint32_t byte_length, os_platform_snapshot **out);
os_result os_platform_snapshot_get_adc_config( const os_platform_snapshot *snapshot, uint32_t default_index, const os_adc_config **out);
os_result os_platform_snapshot_get_binding_options( const os_platform_snapshot *snapshot, uint32_t default_index, os_platform_binding_options **out);
os_result os_platform_snapshot_get_bus(const os_platform_snapshot *snapshot, os_platform_id resource_id, const os_platform_bus_descriptor **out);
os_result os_platform_snapshot_get_clock_output(const os_platform_snapshot *snapshot, os_clock_output_id output_id, const os_clock_output_desc **out);
os_result os_platform_snapshot_get_clock_plan(const os_platform_snapshot *snapshot, os_platform_id clock_node_id, const os_clock_switch_plan **out);
os_result os_platform_snapshot_get_clock_private_config( const os_platform_snapshot *snapshot, uint32_t default_index, const os_clock_private_config **out);
os_result os_platform_snapshot_get_dma_route(const os_platform_snapshot *snapshot, os_platform_id resource_id, const os_dma_route_options **out);
os_result os_platform_snapshot_get_irq(const os_platform_snapshot *snapshot, os_platform_id resource_id, const os_irq_descriptor **out);
os_result os_platform_snapshot_get_memory_domain(const os_platform_snapshot *snapshot, os_platform_id resource_id, const os_memory_domain_options **out);
os_result os_platform_snapshot_get_pin_state(const os_platform_snapshot *snapshot, os_platform_id resource_id, const os_pin_state_descriptor **out);
os_result os_platform_snapshot_get_power(const os_platform_snapshot *snapshot, os_platform_id resource_id, const os_power_domain_descriptor **out);
os_result os_platform_snapshot_get_regulator(const os_platform_snapshot *snapshot, os_platform_id resource_id, const os_regulator_descriptor **out);
os_result os_platform_snapshot_get_reset(const os_platform_snapshot *snapshot, os_platform_id resource_id, const os_reset_descriptor **out);
os_result os_platform_snapshot_release(os_platform_snapshot *snapshot);
os_result os_platform_switch_begin(os_platform_config_owner *owner, os_platform_snapshot *candidate, os_platform_switch **out);
os_result os_platform_switch_cancel(os_platform_switch *transition);
os_result os_platform_switch_get_progress(os_platform_switch *transition, os_platform_switch_progress *out);
os_result os_platform_switch_get_result(os_platform_switch *transition, os_platform_switch_result *out);
os_result os_platform_switch_release(os_platform_switch *transition);
os_result os_platform_switch_wait(os_platform_switch *transition, os_deadline deadline, os_platform_switch_result *out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
