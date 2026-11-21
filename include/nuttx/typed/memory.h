/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_MEMORY_H
#define __INCLUDE_NUTTX_TYPED_MEMORY_H

typedef struct os_bus_master_desc os_bus_master_desc;
typedef struct os_cpu_buffer_range os_cpu_buffer_range;
typedef struct os_cpu_memory_snapshot os_cpu_memory_snapshot;
typedef struct os_dma_buffer os_dma_buffer;
typedef struct os_dma_channel_constraint os_dma_channel_constraint;
typedef struct os_dma_channel_info os_dma_channel_info;
typedef struct os_dma_completion_info os_dma_completion_info;
typedef struct os_dma_diagnostics os_dma_diagnostics;
typedef struct os_dma_mapping os_dma_mapping;
typedef struct os_dma_mapping_info os_dma_mapping_info;
typedef struct os_dma_prepare_options os_dma_prepare_options;
typedef struct os_dma_route_options os_dma_route_options;
typedef struct os_master_address_view os_master_address_view;
typedef struct os_master_region_edge os_master_region_edge;
typedef struct os_memory_domain_options os_memory_domain_options;
typedef struct os_memory_hook_ops os_memory_hook_ops;
typedef struct os_memory_region_desc os_memory_region_desc;
typedef struct os_memory_reservation os_memory_reservation;
typedef struct os_memory_view os_memory_view;
typedef struct os_memory_view_info os_memory_view_info;
typedef struct os_platform_report os_platform_report;
typedef struct os_platform_report_view os_platform_report_view;
typedef struct os_report_error os_report_error;
typedef struct os_resource_group os_resource_group;
typedef struct os_resource_lease os_resource_lease;
typedef struct os_transport_path_desc os_transport_path_desc;

#include <nuttx/typed/resource.h>
#include <nuttx/typed/types.h>

#define OS_CACHE_NONE 0u
#define OS_CACHE_WRITE_BACK 2u
#define OS_CACHE_WRITE_THROUGH 1u
#define OS_MASTER_CPU 1u
#define OS_MASTER_DMA 2u
#define OS_MASTER_IDMA 4u
#define OS_MASTER_MDMA 3u
#define OS_MASTER_OTHER 5u
#define OS_MEMORY_FLASH 3u
#define OS_MEMORY_LOST 3u
#define OS_MEMORY_MMIO 4u
#define OS_MEMORY_NOT_READY 1u
#define OS_MEMORY_RAM 1u
#define OS_MEMORY_READY 2u
#define OS_MEMORY_ROM 2u
#define OS_MEMORY_UNKNOWN 0u
#define OS_MEM_EXECUTE 4u
#define OS_MEM_READ 1u
#define OS_MEM_WRITE 2u
#define OS_RES_CODE 1u
#define OS_RES_DMA_POOL 4u
#define OS_RES_FIRMWARE 5u
#define OS_RES_HEAP 3u
#define OS_RES_STACK 2u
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

typedef uint32_t os_backing_id;
typedef uint32_t os_cache_domain_id;
typedef uint32_t os_master_id;
typedef struct os_bus_master_desc { os_master_id id; uint32_t kind, instance; os_device_id controller_id; os_cache_domain_id coherent_domain_id;  uint32_t source_node_id; } os_bus_master_desc;
typedef struct os_cpu_buffer_range { void *data; uint32_t length; void *allocation_base; uint32_t allocation_length; uint32_t exclusive_extent;  } os_cpu_buffer_range;
typedef uint32_t os_memory_hook_id;
typedef uint32_t os_memory_view_id;
typedef struct os_cpu_memory_snapshot { os_master_id cpu_id; os_memory_view_id view_id; uint64_t view_offset, length; uint32_t access, cache_mode, cache_line_bytes; uint32_t shareable; os_cache_domain_id cache_domain_id; os_memory_hook_id hook_id; } os_cpu_memory_snapshot;
typedef struct os_dma_buffer os_dma_buffer;
typedef uint32_t os_transport_path_id;
typedef struct os_dma_channel_constraint { os_abi_header abi; os_transport_path_id path_id; os_master_id master_id; uint32_t direction, width_bytes, burst_bytes, reservation_id; uint32_t priority; } os_dma_channel_constraint;
typedef uint32_t os_dma_channel_id;
typedef struct os_dma_channel_info { os_abi_header abi; os_epoch epoch; os_resource_id channel_group; os_dma_channel_id channel_id; os_master_id master_id; os_transport_path_id path_id; uint32_t route_id, reservation_id; } os_dma_channel_info;
typedef struct os_dma_completion_info { uint32_t valid_bytes; uint32_t hardware_quiesced; os_result status; } os_dma_completion_info;
typedef struct os_dma_diagnostics { uint64_t epoch, direct_count, bounce_count, copy_bytes; uint32_t mapping_active, mapping_high_water, pool_used, pool_high_water; uint32_t last_reason; os_transport_path_id last_path; } os_dma_diagnostics;
typedef struct os_dma_mapping os_dma_mapping;
typedef struct os_dma_mapping_info { uint64_t report_epoch, bus_address; uint32_t length, route;  os_master_id master_id; os_transport_path_id path_id; } os_dma_mapping_info;
typedef struct os_dma_prepare_options { os_device_id device_id; os_master_id cpu_id; os_transport_path_id path_id; uint32_t direction;  uint32_t allow_bounce; os_cpu_buffer_range range; } os_dma_prepare_options;
typedef struct os_dma_route_options { os_abi_header abi; os_transport_path_id path_id; os_resource_id channel_group; os_master_id master_id; uint32_t route_id; uint32_t direction_mask; uint32_t width_mask; uint32_t burst_bytes; uint32_t channel_ids_offset; uint32_t channel_ids_count; uint32_t reservation_id; uint32_t maximum_waiters; } os_dma_route_options;
typedef struct os_master_address_view { os_memory_view_id id; os_backing_id backing_id; os_master_id master_id; uint64_t backing_offset, address_base, length; } os_master_address_view;
typedef struct os_master_region_edge { os_master_id master_id; os_memory_view_id view_id; uint32_t access;  uint32_t known;  } os_master_region_edge;
typedef uint32_t os_memory_domain_id;
typedef struct os_memory_domain_options { os_abi_header abi; os_backing_id backing_id; uint32_t require_ready; uint32_t retention_required; uint32_t runtime_change_mask; } os_memory_domain_options;
typedef struct os_memory_hook_ops { os_abi_header abi; os_memory_hook_id id; os_result (*clean)(os_master_id cpu, uint64_t address, uint64_t length); os_result (*invalidate)(os_master_id cpu, uint64_t address, uint64_t length); os_result (*barrier)(os_master_id cpu, uint32_t phase); } os_memory_hook_ops;
typedef uint32_t os_memory_id;
typedef struct os_memory_region_desc { os_backing_id id; uint32_t kind; uint64_t physical_base, length; os_memory_domain_id domain_id; uint32_t readiness; uint32_t allocator_eligible; uint32_t source_node_id; } os_memory_region_desc;
typedef uint32_t os_reservation_id;
typedef struct os_memory_reservation { os_reservation_id id; os_backing_id backing_id; uint64_t offset, length; uint32_t purpose; os_device_id owner_id;  } os_memory_reservation;
typedef struct os_memory_view os_memory_view;
typedef struct os_memory_view_info { os_abi_header abi; os_backing_id backing_id; os_memory_view_id cpu_view_id; uint64_t cpu_address, length, report_epoch; uint32_t access; } os_memory_view_info;
typedef struct os_platform_report os_platform_report;
typedef struct os_platform_report_view { os_abi_header abi; uint16_t schema_major, schema_minor; uint32_t platform_id, boot_stage; const os_memory_region_desc *regions; uint32_t region_count; const os_bus_master_desc *masters; uint32_t master_count; const os_master_address_view *views; uint32_t view_count; const os_master_region_edge *edges; uint32_t edge_count; const os_cpu_memory_snapshot *cpu_state; uint32_t cpu_state_count; const os_memory_reservation *reservations; uint32_t reservation_count; const os_transport_path_desc *paths; uint32_t path_count; } os_platform_report_view;
typedef struct os_report_error { uint32_t table_kind, record_index, field_id, reason; uint32_t source_node_id; } os_report_error;
typedef struct os_transport_path_desc { os_transport_path_id id; os_device_id device_id; os_master_id master_id; uint32_t direction_mask;  uint32_t width_mask;  uint32_t address_alignment, length_granule; uint32_t maximum_bytes, burst_bytes, boundary_bytes;  uint32_t route_id, channel_group_id; uint32_t supports_pio, supports_irq; } os_transport_path_desc;

os_result bsp_collect_platform_report(uint32_t boot_stage, os_platform_report_view *out);
os_result os_dma_buffer_allocate(os_transport_path_id path, uint32_t direction, uint32_t length, os_dma_buffer **out);
os_result os_dma_buffer_get_range(os_dma_buffer *buffer, os_cpu_buffer_range *out);
os_result os_dma_buffer_release(os_dma_buffer *buffer);
os_result os_dma_get_diagnostics(os_device_id device, os_dma_diagnostics *out);
os_result os_dma_mapping_complete(os_dma_mapping *mapping, const os_dma_completion_info *completion);
os_result os_dma_mapping_get_info(const os_dma_mapping *mapping, os_dma_mapping_info *out);
os_result os_dma_mapping_mark_submitted(os_dma_mapping *mapping);
os_result os_dma_mapping_release(os_dma_mapping *mapping);
os_result os_dma_prepare(const os_dma_prepare_options *options, os_dma_mapping **out);
os_result os_dma_resource_group_get_channel(os_resource_group *group, os_resource_id channel_group, os_dma_channel_info *out);
os_result os_dma_resource_lease_get_channel(os_resource_lease *lease, os_dma_channel_info *out);
os_result os_memory_register_hooks(const os_memory_hook_ops *ops);
os_result os_memory_view_get_info(os_memory_view *view, os_memory_view_info *out);
os_result os_memory_view_release(os_memory_view *view);
os_result os_platform_report_acquire(os_platform_report **out);
os_result os_platform_report_get_view(const os_platform_report *report, os_platform_report_view *out, uint64_t *out_epoch);
os_result os_platform_report_normalize(const os_platform_report_view *view, os_platform_report **out, os_report_error *error);
os_result os_platform_report_release(os_platform_report *report);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
