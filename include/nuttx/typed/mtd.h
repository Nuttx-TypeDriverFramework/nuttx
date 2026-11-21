/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_MTD_H
#define __INCLUDE_NUTTX_TYPED_MTD_H

typedef struct os_mtd_caps os_mtd_caps;
typedef struct os_mtd_erase_range os_mtd_erase_range;
typedef struct os_mtd_geometry os_mtd_geometry;
typedef struct os_mtd_program_description os_mtd_program_description;
typedef struct os_mtd_progress os_mtd_progress;
typedef struct os_mtd_read_description os_mtd_read_description;
typedef struct os_mtd_session os_mtd_session;

#include <nuttx/typed/types.h>

#define OS_MTD_ROUTE_FORWARDED 4u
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

typedef struct os_mtd_caps { os_abi_header abi; uint32_t capability_mask; uint32_t max_transfer_bytes; } os_mtd_caps;
typedef void (*os_mtd_completion)(void *context, os_request_id id, const os_mtd_progress *result);
typedef struct os_mtd_erase_range { uint64_t first_block; uint64_t count; } os_mtd_erase_range;
typedef struct os_mtd_geometry { uint64_t capacity_bytes; uint64_t erase_block_count; uint32_t erase_bytes; uint32_t program_bytes; uint32_t program_alignment_bytes; uint32_t program_page_bytes; uint32_t erased_byte_value; } os_mtd_geometry;
typedef struct os_mtd_program_description { uint64_t offset; uint32_t length; const uint8_t *buffer; } os_mtd_program_description;
typedef struct os_mtd_progress { os_completion_header completion; uint64_t completed_units; uint64_t uncertain_units; uint32_t unit_kind; uint32_t corrected_bit_count; } os_mtd_progress;
typedef struct os_mtd_read_description { uint64_t offset; uint32_t length; uint8_t *buffer; } os_mtd_read_description;
typedef struct os_mtd_session os_mtd_session;

os_result os_mtd_close(os_mtd_session *mtd, os_deadline deadline);
os_result os_mtd_erase(os_mtd_session *mtd, const os_mtd_erase_range *range, os_deadline deadline, os_mtd_progress *out);
os_result os_mtd_get_caps(os_mtd_session *mtd, os_mtd_caps *out);
os_result os_mtd_get_geometry(os_mtd_session *mtd, os_mtd_geometry *out);
os_result os_mtd_mark_bad_block(os_mtd_session *mtd, uint64_t erase_block);
os_result os_mtd_open(const char *path, uint32_t open_flags, os_mtd_session **out);
os_result os_mtd_program(os_mtd_session *mtd, const os_mtd_program_description *program, os_deadline deadline, os_mtd_progress *out);
os_result os_mtd_query_bad_block(os_mtd_session *mtd, uint64_t erase_block, uint32_t *out_bad);
os_result os_mtd_read(os_mtd_session *mtd, const os_mtd_read_description *read, os_deadline deadline, os_mtd_progress *out);
os_result os_mtd_release(os_mtd_session *mtd);
os_result os_mtd_request_get_result(os_request *request, os_mtd_progress *out);
os_result os_mtd_submit_erase(os_mtd_session *mtd, const os_mtd_erase_range *range, const os_submit_options *options, os_mtd_completion completion, void *context, os_request **out);
os_result os_mtd_submit_program(os_mtd_session *mtd, const os_mtd_program_description *program, const os_submit_options *options, os_mtd_completion completion, void *context, os_request **out);
os_result os_mtd_submit_read(os_mtd_session *mtd, const os_mtd_read_description *read, const os_submit_options *options, os_mtd_completion completion, void *context, os_request **out);
os_result os_mtd_sync(os_mtd_session *mtd, os_deadline deadline);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
