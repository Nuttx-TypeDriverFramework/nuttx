/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_SENSOR_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_SENSOR_H

typedef struct os_sensor_backend_ops os_sensor_backend_ops;
typedef struct os_sensor_batch os_sensor_batch;
typedef struct os_sensor_capabilities os_sensor_capabilities;
typedef struct os_sensor_channel_info os_sensor_channel_info;
typedef struct os_sensor_config os_sensor_config;

#include <nuttx/typed/sensor.h>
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

typedef struct os_sensor_backend_ops { os_abi_header abi; os_result (*get_capabilities)(void *, os_sensor_capabilities *); os_result (*get_channel_info)(void *, uint32_t, os_sensor_channel_info *); os_result (*configure)(void *, const os_sensor_config *); os_result (*start_sample)(void *, os_request_id, uint32_t channel_mask); os_result (*read_batch)(void *, os_sensor_batch *); os_result (*quiesce)(void *, os_deadline); } os_sensor_backend_ops;

os_result os_sensor_backend_register(os_descriptor_id, const os_sensor_backend_ops *, void *);
os_result os_sensor_backend_report_ready(os_descriptor_id, os_request_id, os_result, uint64_t sample_ns, uint32_t lost_samples);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
