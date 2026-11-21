/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_MTD_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_MTD_H

typedef struct os_dma_mapping_info os_dma_mapping_info;
typedef struct os_mtd_backend_notice os_mtd_backend_notice;
typedef struct os_mtd_backend_ops os_mtd_backend_ops;
typedef struct os_mtd_backend_plan os_mtd_backend_plan;
typedef struct os_mtd_caps os_mtd_caps;
typedef struct os_mtd_geometry os_mtd_geometry;

#include <nuttx/typed/memory.h>
#include <nuttx/typed/mtd.h>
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

typedef struct os_mtd_backend_notice { os_request_id marker; os_result status; uint64_t completed_units; uint64_t uncertain_units; uint32_t notice_kind; uint32_t unit_kind; uint64_t chunk_serial; } os_mtd_backend_notice;
typedef struct os_mtd_backend_ops { os_abi_header abi; os_result (*describe)(void *context, os_mtd_caps *out); os_result (*initialize)(void *context, os_descriptor_id descriptor); os_result (*start)(void *context, const os_mtd_backend_plan *plan); os_result (*request_stop)(void *context, os_request_id marker); os_result (*get_geometry)(void *context, os_mtd_geometry *out); os_result (*query_bad_block)(void *context, uint64_t block, uint32_t *out_bad); os_result (*mark_bad_block)(void *context, uint64_t block); os_result (*shutdown)(void *context); void (*resume)(void *context, os_request_id marker); } os_mtd_backend_ops;
typedef struct os_mtd_backend_plan { os_abi_header abi; os_request_id marker; os_epoch report_epoch; uint32_t route;  uint32_t direction; uint8_t *cpu_bytes; uint32_t length_bytes; os_dma_mapping_info dma; uint32_t operation; uint32_t unit_kind; uint64_t offset; uint64_t count; uint64_t chunk_serial; } os_mtd_backend_plan;

os_result os_mtd_backend_register(os_descriptor_id descriptor, const os_mtd_backend_ops *ops, void *context);
os_result os_mtd_backend_report(os_descriptor_id descriptor, const os_mtd_backend_notice *notice);
os_result os_mtd_backend_kick(os_descriptor_id child_descriptor, os_device_id expected_child_device, uint64_t expected_child_generation, os_epoch expected_request_epoch, os_request_id outer_marker);
os_result os_mtd_backend_registration_identity(os_descriptor_id child_descriptor, uint32_t expected_binding_id, os_device_id *out_child_device, uint64_t *out_generation);
os_result os_mtd_backend_report_ecc(os_descriptor_id device, os_request_id marker, uint32_t corrected_bits);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
