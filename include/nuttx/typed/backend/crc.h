/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_CRC_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_CRC_H

typedef struct os_crc_backend_input os_crc_backend_input;
typedef struct os_crc_backend_ops os_crc_backend_ops;
typedef struct os_crc_capabilities os_crc_capabilities;
typedef struct os_crc_profile os_crc_profile;

#include <nuttx/typed/crc.h>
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

typedef struct os_crc_backend_input { os_abi_header abi; const uint8_t *cpu_bytes; uint64_t device_address; uint64_t report_epoch; uint32_t length; uint32_t execution;  } os_crc_backend_input;
typedef struct os_crc_backend_ops { os_abi_header abi; os_result (*get_capabilities)(void *, os_crc_capabilities *); os_result (*supports_profile)(void *, const os_crc_profile *, uint32_t *); os_result (*load_state)(void *, const os_crc_profile *, uint64_t normal_state); os_result (*update)(void *, const os_crc_backend_input *, os_deadline, uint32_t *processed_bytes); os_result (*save_state)(void *, uint64_t *normal_state); os_result (*quiesce)(void *, os_deadline); } os_crc_backend_ops;

os_result os_crc_backend_register(os_descriptor_id, const os_crc_backend_ops *, void *);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
