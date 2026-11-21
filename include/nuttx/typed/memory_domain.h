/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_MEMORY_DOMAIN_H
#define __INCLUDE_NUTTX_TYPED_MEMORY_DOMAIN_H

typedef struct os_memory_domain os_memory_domain;
typedef struct os_memory_geometry os_memory_geometry;
typedef struct os_memory_retention_caps os_memory_retention_caps;
typedef struct os_memory_state os_memory_state;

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

typedef struct os_memory_domain os_memory_domain;
typedef struct os_memory_geometry { os_abi_header abi; uint32_t row_bits; uint32_t column_bits; uint32_t internal_bank_count; uint32_t data_width_bits; uint32_t rank_count; OS_TYPED_HEADER_ALIGNAS(8) uint64_t capacity_bytes; OS_TYPED_HEADER_ALIGNAS(8) uint64_t mapped_base; } os_memory_geometry;
typedef struct os_memory_retention_caps { os_abi_header abi; uint32_t supports_self_refresh, supports_retention; uint32_t runtime_timing_change, internal_execution_hook; } os_memory_retention_caps;
typedef struct os_memory_state { os_abi_header abi; uint32_t state, allocator_eligible; uint64_t report_epoch, actual_clock_hz; os_result last_status; } os_memory_state;

os_result os_memory_domain_close(os_memory_domain *memory, os_deadline deadline);
os_result os_memory_domain_get_geometry(os_memory_domain *memory, os_memory_geometry *out);
os_result os_memory_domain_get_state(os_memory_domain *memory, os_memory_state *out);
os_result os_memory_domain_open(os_device_id target, os_memory_domain **out);
os_result os_memory_domain_query_retention(os_memory_domain *memory, os_memory_retention_caps *out);
os_result os_memory_domain_release(os_memory_domain *memory);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
