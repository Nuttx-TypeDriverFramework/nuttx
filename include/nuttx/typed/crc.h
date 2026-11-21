/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_CRC_H
#define __INCLUDE_NUTTX_TYPED_CRC_H

typedef struct os_crc_capabilities os_crc_capabilities;
typedef struct os_crc_context os_crc_context;
typedef struct os_crc_operation os_crc_operation;
typedef struct os_crc_profile os_crc_profile;
typedef struct os_crc_result os_crc_result;
typedef struct os_crc_session os_crc_session;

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

typedef struct os_crc_capabilities { os_abi_header abi; uint32_t width_mask_low;  uint32_t width_mask_high;  uint32_t arbitrary_polynomial; uint32_t incremental_supported; uint32_t software_route_enabled; uint32_t reserved; } os_crc_capabilities;
typedef void (*os_crc_completion)(void *, os_request_id, const os_crc_result *);
typedef struct os_crc_context os_crc_context;
typedef struct os_crc_profile { os_abi_header abi; uint32_t width;  uint32_t reflect_input;  uint64_t polynomial;  uint64_t initial; uint64_t xor_output; uint32_t reflect_output;  uint32_t reserved; } os_crc_profile;
typedef struct os_crc_operation { os_abi_header abi; os_crc_profile profile; const uint8_t *bytes; uint32_t length;  uint32_t reserved; } os_crc_operation;
typedef struct os_crc_result { os_completion_header completion; uint64_t value; uint32_t width; uint32_t processed_bytes; uint64_t total_bytes; } os_crc_result;
typedef struct os_crc_session os_crc_session;

os_result os_crc_begin(os_crc_session *, const os_crc_profile *, os_crc_context **out);
os_result os_crc_close(os_crc_session *, os_deadline);
os_result os_crc_compute(os_crc_session *, const os_crc_operation *, os_deadline, os_crc_result *out);
os_result os_crc_finish(os_crc_context *, os_deadline, os_crc_result *out);
os_result os_crc_get_capabilities(os_crc_session *, os_crc_capabilities *out);
os_result os_crc_get_result(os_request *, os_crc_result *out);
os_result os_crc_open(const char *, os_crc_session **out);
os_result os_crc_release(os_crc_session *);
os_result os_crc_release_context(os_crc_context *);
os_result os_crc_reset(os_crc_context *);
os_result os_crc_submit(os_crc_session *, const os_crc_operation *, const os_submit_options *, os_crc_completion, void *, os_request **out);
os_result os_crc_supports_profile(os_crc_session *, const os_crc_profile *, uint32_t *out_supported);
os_result os_crc_update(os_crc_context *, const uint8_t *bytes, uint32_t length, os_deadline);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
