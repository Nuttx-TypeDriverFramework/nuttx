/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_ADC_H
#define __INCLUDE_NUTTX_TYPED_ADC_H

typedef struct os_adc_capabilities os_adc_capabilities;
typedef struct os_adc_channel_config os_adc_channel_config;
typedef struct os_adc_channel_info os_adc_channel_info;
typedef struct os_adc_config os_adc_config;
typedef struct os_adc_event os_adc_event;
typedef struct os_adc_result os_adc_result;
typedef struct os_adc_session os_adc_session;
typedef struct os_sample_batch os_sample_batch;
typedef struct os_sample_lease os_sample_lease;
typedef struct os_sample_period_view os_sample_period_view;
typedef struct os_sample_stream os_sample_stream;
typedef struct os_sample_stream_options os_sample_stream_options;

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

typedef void (*os_adc_callback)(void *, const os_adc_event *);
typedef struct os_adc_capabilities { os_abi_header abi; uint32_t maximum_channels; uint32_t resolution_mask;  uint32_t differential_supported; uint32_t stream_supported; uint64_t maximum_frame_rate_hz; uint32_t timestamp_kind;  uint32_t reserved; uint32_t native_storage_bytes;  uint32_t native_signed_encoding;  } os_adc_capabilities;
typedef struct os_adc_channel_config { os_abi_header abi; uint32_t channel_id; uint32_t sample_cycles_x2; uint32_t differential; uint32_t reserved; } os_adc_channel_config;
typedef struct os_adc_channel_info { os_abi_header abi; uint32_t channel_id; uint32_t resolution_bits; int64_t nanovolt_numerator;  uint64_t scale_denominator;  int64_t offset_nanovolt; uint64_t calibration_generation; uint32_t scale_valid;  uint32_t signed_code;  int32_t minimum_code; int32_t maximum_code; } os_adc_channel_info;
typedef void (*os_adc_completion)(void *, os_request_id, const os_adc_result *);
typedef struct os_adc_config { os_abi_header abi; const os_adc_channel_config *channels; uint32_t channel_count; uint32_t resolution_bits; os_device_id trigger;  uint64_t frame_rate_hz;  uint32_t oversample_ratio;  uint32_t reserved; } os_adc_config;
typedef struct os_adc_event { os_abi_header abi; uint32_t kind;  uint32_t dropped_periods; uint64_t sequence; os_result status; uint32_t reserved; } os_adc_event;
typedef struct os_adc_result { os_completion_header completion; uint32_t valid_frames; uint32_t valid_codes; uint64_t first_trigger_ns; uint64_t calibration_generation; } os_adc_result;
typedef struct os_adc_session os_adc_session;
typedef struct os_sample_batch { os_abi_header abi; int32_t *codes;  uint32_t capacity_codes; uint32_t valid_frames; uint64_t first_trigger_ns; uint64_t frame_interval_ns;  uint32_t timestamp_kind; uint32_t reserved; uint64_t calibration_generation; } os_sample_batch;
typedef struct os_sample_lease os_sample_lease;
typedef struct os_sample_period_view { os_abi_header abi; const int32_t *codes; uint32_t valid_frames; uint32_t channel_count; uint64_t sequence; uint64_t first_trigger_ns; uint64_t frame_interval_ns; uint64_t calibration_generation; uint32_t timestamp_kind; uint32_t overrun_count; } os_sample_period_view;
typedef struct os_sample_stream os_sample_stream;
typedef struct os_sample_stream_options { os_abi_header abi; uint32_t frames_per_period; uint32_t period_count;  } os_sample_stream_options;

os_result os_adc_calibrate(os_adc_session *, os_deadline);
os_result os_adc_close(os_adc_session *, os_deadline);
os_result os_adc_configure(os_adc_session *, const os_adc_config *);
os_result os_adc_get_capabilities(os_adc_session *, os_adc_capabilities *out);
os_result os_adc_get_channel_info(os_adc_session *, uint32_t channel_id, uint64_t calibration_generation, os_adc_channel_info *out);
os_result os_adc_get_result(os_request *, os_adc_result *out);
os_result os_adc_open_group(const char *, uint32_t open_flags, os_adc_session **out);
os_result os_adc_release(os_adc_session *);
os_result os_adc_sample(os_adc_session *, uint32_t frames, os_deadline, os_sample_batch *inout);
os_result os_adc_start_stream(os_adc_session *, const os_sample_stream_options *, os_sample_stream **out);
os_result os_adc_submit_sample(os_adc_session *, uint32_t frames, os_sample_batch *inout, const os_submit_options *, os_adc_completion, void *, os_request **out);
os_result os_adc_subscribe(os_adc_session *, os_adc_callback, void *, os_subscription **out);
os_result os_sample_acquire_period(os_sample_stream *, os_deadline, os_sample_lease **out);
os_result os_sample_get_period(os_sample_lease *, os_sample_period_view *out);
os_result os_sample_release_period(os_sample_lease *);
os_result os_sample_release_stream(os_sample_stream *);
os_result os_sample_stop_stream(os_sample_stream *, os_deadline);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
