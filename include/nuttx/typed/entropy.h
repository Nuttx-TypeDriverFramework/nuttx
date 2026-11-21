/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_ENTROPY_H
#define __INCLUDE_NUTTX_TYPED_ENTROPY_H

typedef struct os_entropy_capabilities os_entropy_capabilities;
typedef struct os_entropy_event os_entropy_event;
typedef struct os_entropy_result os_entropy_result;
typedef struct os_entropy_session os_entropy_session;
typedef struct os_entropy_state os_entropy_state;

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

typedef void (*os_entropy_callback)(void *, const os_entropy_event *);
typedef struct os_entropy_capabilities { os_abi_header abi; uint32_t source_kind;  uint32_t health_report_supported; uint32_t startup_test_supported; uint32_t maximum_request_bytes; uint64_t estimated_bytes_per_second;  } os_entropy_capabilities;
typedef void (*os_entropy_completion)(void *, os_request_id, const os_entropy_result *);
typedef struct os_entropy_event { os_abi_header abi; uint32_t state; uint32_t reason; uint64_t health_generation; } os_entropy_event;
typedef struct os_entropy_result { os_completion_header completion; uint32_t actual_bytes; uint32_t reserved; uint64_t health_generation; } os_entropy_result;
typedef struct os_entropy_session os_entropy_session;
typedef struct os_entropy_state { os_abi_header abi; uint32_t state;  uint32_t reason;  uint64_t health_generation; } os_entropy_state;

os_result os_entropy_close(os_entropy_session *, os_deadline);
os_result os_entropy_get_capabilities(os_entropy_session *, os_entropy_capabilities *out);
os_result os_entropy_get_result(os_request *, os_entropy_result *out);
os_result os_entropy_get_state(os_entropy_session *, os_entropy_state *out);
os_result os_entropy_open(const char *, os_entropy_session **out);
os_result os_entropy_read(os_entropy_session *, uint8_t *buffer, uint32_t length, os_deadline, uint32_t *out_count);
os_result os_entropy_release(os_entropy_session *);
os_result os_entropy_submit(os_entropy_session *, uint8_t *buffer, uint32_t length, const os_submit_options *, os_entropy_completion, void *, os_request **out);
os_result os_entropy_subscribe(os_entropy_session *, os_entropy_callback, void *, os_subscription **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
