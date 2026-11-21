/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_SENSOR_H
#define __INCLUDE_NUTTX_TYPED_SENSOR_H

typedef struct os_sensor_batch os_sensor_batch;
typedef struct os_sensor_capabilities os_sensor_capabilities;
typedef struct os_sensor_channel_info os_sensor_channel_info;
typedef struct os_sensor_config os_sensor_config;
typedef struct os_sensor_event os_sensor_event;
typedef struct os_sensor_result os_sensor_result;
typedef struct os_sensor_session os_sensor_session;
typedef struct os_sensor_value os_sensor_value;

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

typedef struct os_sensor_batch { os_abi_header abi; os_sensor_value *values; uint32_t capacity_values; uint32_t valid_values; uint32_t coherent_sample;  uint32_t reserved; } os_sensor_batch;
typedef void (*os_sensor_callback)(void *, const os_sensor_event *);
typedef struct os_sensor_capabilities { os_abi_header abi; uint32_t channel_count; uint32_t batch_supported;  uint32_t trigger_supported;  uint32_t timestamp_kind;  uint64_t minimum_interval_ns; } os_sensor_capabilities;
typedef struct os_sensor_channel_info { os_abi_header abi; uint32_t channel_id; uint32_t quantity;  uint32_t unit;  uint32_t axis;  int64_t minimum_nano_units; int64_t maximum_nano_units; uint64_t resolution_nano_units; } os_sensor_channel_info;
typedef void (*os_sensor_completion)(void *, os_request_id, const os_sensor_result *);
typedef struct os_sensor_config { os_abi_header abi; uint64_t interval_ns; os_device_id trigger;  uint32_t channel_mask;  uint32_t reserved; } os_sensor_config;
typedef struct os_sensor_event { os_abi_header abi; uint32_t kind;  uint32_t channel_id; uint64_t sample_monotonic_ns; uint32_t lost_samples; uint32_t reserved; os_result status; uint32_t reserved2; } os_sensor_event;
typedef struct os_sensor_result { os_completion_header completion; uint32_t valid_values; uint32_t coherent_sample; } os_sensor_result;
typedef struct os_sensor_session os_sensor_session;
typedef struct os_sensor_value { os_abi_header abi; uint32_t channel_id; uint32_t unit; int64_t nano_units; uint64_t sample_monotonic_ns; uint64_t calibration_generation; uint32_t timestamp_kind; uint32_t quality;  } os_sensor_value;

os_result os_sensor_close(os_sensor_session *, os_deadline);
os_result os_sensor_configure(os_sensor_session *, const os_sensor_config *);
os_result os_sensor_get_capabilities(os_sensor_session *, os_sensor_capabilities *out);
os_result os_sensor_get_channel_info(os_sensor_session *, uint32_t index, os_sensor_channel_info *out);
os_result os_sensor_get_result(os_request *, os_sensor_result *out);
os_result os_sensor_open(const char *, uint32_t open_flags, os_sensor_session **out);
os_result os_sensor_read_batch(os_sensor_session *, os_deadline, os_sensor_batch *inout);
os_result os_sensor_release(os_sensor_session *);
os_result os_sensor_sample(os_sensor_session *, uint32_t channel_id, os_deadline, os_sensor_value *out);
os_result os_sensor_submit_batch(os_sensor_session *, os_sensor_batch *inout, const os_submit_options *, os_sensor_completion, void *, os_request **out);
os_result os_sensor_subscribe(os_sensor_session *, uint32_t event_mask, os_sensor_callback, void *, os_subscription **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
