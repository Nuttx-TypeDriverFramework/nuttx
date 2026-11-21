/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_SDMMC_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_SDMMC_H

typedef struct os_dma_mapping_info os_dma_mapping_info;
typedef struct os_sd_bus_observed os_sd_bus_observed;
typedef struct os_sd_bus_settings os_sd_bus_settings;
typedef struct os_sd_command_response os_sd_command_response;
typedef struct os_sd_host_backend_notice os_sd_host_backend_notice;
typedef struct os_sd_host_backend_ops os_sd_host_backend_ops;
typedef struct os_sd_host_backend_plan os_sd_host_backend_plan;
typedef struct os_sd_host_caps os_sd_host_caps;
typedef struct os_sd_host_config os_sd_host_config;

#include <nuttx/typed/memory.h>
#include <nuttx/typed/sdmmc.h>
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

typedef struct os_sd_host_backend_notice { os_request_id marker; os_result status; uint64_t completed_units; uint64_t uncertain_units; uint32_t notice_kind; uint32_t unit_kind; } os_sd_host_backend_notice;
typedef struct os_sd_host_backend_ops { os_abi_header abi; os_result (*describe)(void *context, os_sd_host_caps *out); os_result (*initialize)(void *context, os_descriptor_id descriptor); os_result (*start)(void *context, const os_sd_host_backend_plan *plan); os_result (*request_stop)(void *context, os_request_id marker); os_result (*configure)(void *context, const os_sd_host_config *config); os_result (*apply_bus_settings)(void *context, const os_sd_bus_settings *settings, os_sd_bus_observed *out); os_result (*shutdown)(void *context); } os_sd_host_backend_ops;
typedef struct os_sd_host_backend_plan { os_abi_header abi; os_request_id marker; os_epoch report_epoch; uint32_t route; uint32_t direction; uint8_t *cpu_bytes; uint32_t length_bytes; os_dma_mapping_info dma; uint32_t command_index; uint32_t command_argument; uint32_t response_kind; uint32_t block_bytes; uint32_t block_count; } os_sd_host_backend_plan;

os_result os_sd_host_backend_register(os_descriptor_id descriptor, const os_sd_host_backend_ops *ops, void *context);
os_result os_sd_host_backend_report(os_descriptor_id descriptor, const os_sd_host_backend_notice *notice);
os_result os_sd_host_backend_report_response(os_descriptor_id host, const os_sd_command_response *response);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
