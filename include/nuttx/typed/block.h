/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BLOCK_H
#define __INCLUDE_NUTTX_TYPED_BLOCK_H

typedef struct os_block_caps os_block_caps;
typedef struct os_block_geometry os_block_geometry;
typedef struct os_block_progress os_block_progress;
typedef struct os_block_range os_block_range;
typedef struct os_block_read os_block_read;
typedef struct os_block_session os_block_session;
typedef struct os_block_write os_block_write;

#include <nuttx/typed/types.h>

#define OS_BLOCK_ROUTE_FORWARDED 4u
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

typedef struct os_block_caps { os_abi_header abi; uint32_t capability_mask; uint32_t max_blocks_per_request; } os_block_caps;
typedef void (*os_block_completion)(void *context, os_request_id id, const os_block_progress *result);
typedef struct os_block_geometry { uint64_t block_count; uint64_t media_generation; uint32_t block_bytes; uint32_t physical_block_bytes; uint32_t discard_granularity_blocks; uint32_t write_protected; } os_block_geometry;
typedef struct os_block_progress { os_completion_header completion; uint32_t completed_blocks; uint32_t uncertain_blocks; uint64_t media_generation; } os_block_progress;
typedef struct os_block_range { uint64_t lba; uint64_t count; } os_block_range;
typedef struct os_block_read { uint64_t lba; uint32_t count; uint32_t buffer_bytes; uint8_t *buffer; } os_block_read;
typedef struct os_block_session os_block_session;
typedef struct os_block_write { uint64_t lba; uint32_t count; uint32_t buffer_bytes; const uint8_t *buffer; } os_block_write;

os_result os_block_close(os_block_session *block, os_deadline deadline);
os_result os_block_discard(os_block_session *block, const os_block_range *range, os_deadline deadline);
os_result os_block_flush(os_block_session *block, os_deadline deadline);
os_result os_block_get_caps(os_block_session *block, os_block_caps *out);
os_result os_block_get_geometry(os_block_session *block, os_block_geometry *out);
os_result os_block_open(const char *path, uint32_t open_flags, os_block_session **out);
os_result os_block_read_blocks(os_block_session *block, const os_block_read *read, os_deadline deadline, os_block_progress *out);
os_result os_block_release(os_block_session *block);
os_result os_block_request_get_result(os_request *request, os_block_progress *out);
os_result os_block_submit_read(os_block_session *block, const os_block_read *read, const os_submit_options *options, os_block_completion completion, void *context, os_request **out);
os_result os_block_submit_write(os_block_session *block, const os_block_write *write, const os_submit_options *options, os_block_completion completion, void *context, os_request **out);
os_result os_block_write_blocks(os_block_session *block, const os_block_write *write, os_deadline deadline, os_block_progress *out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
