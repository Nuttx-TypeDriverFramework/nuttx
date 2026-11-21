/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_DAC_H
#define __INCLUDE_NUTTX_TYPED_DAC_H

typedef struct os_dac_capabilities os_dac_capabilities;
typedef struct os_dac_config os_dac_config;
typedef struct os_dac_event os_dac_event;
typedef struct os_dac_native_format os_dac_native_format;
typedef struct os_dac_period_lease os_dac_period_lease;
typedef struct os_dac_period_view os_dac_period_view;
typedef struct os_dac_result os_dac_result;
typedef struct os_dac_session os_dac_session;
typedef struct os_dac_stream os_dac_stream;
typedef struct os_dac_stream_options os_dac_stream_options;
typedef struct os_waveform_options os_waveform_options;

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

typedef void (*os_dac_callback)(void *, const os_dac_event *);
typedef struct os_dac_capabilities { os_abi_header abi; uint32_t resolution_bits;  uint32_t maximum_channels; uint32_t stream_supported; uint32_t atomic_group_supported; uint64_t maximum_frame_rate_hz; } os_dac_capabilities;
typedef void (*os_dac_completion)(void *, os_request_id, const os_dac_result *);
typedef struct os_dac_config { os_abi_header abi; os_device_id trigger;  uint64_t frame_rate_hz;  uint32_t buffer_enabled;  uint32_t reserved; } os_dac_config;
typedef struct os_dac_event { os_abi_header abi; uint32_t kind;  uint32_t output_defined; uint64_t sequence; uint64_t consumed_frames; os_result status; uint32_t reserved; } os_dac_event;
typedef struct os_dac_native_format { os_abi_header abi; uint32_t layout;  uint32_t storage_bytes;  uint32_t channel_count; uint32_t code_bits;  uint32_t frame_stride_bytes; uint32_t channel_stride_bytes;  uint32_t byte_order;  uint32_t code0_lsb; uint32_t code1_lsb;  uint32_t required_alignment_bytes;  } os_dac_native_format;
typedef struct os_dac_period_lease os_dac_period_lease;
typedef struct os_dac_period_view { os_abi_header abi; uint32_t *codes; uint32_t capacity_frames; uint32_t channel_count; } os_dac_period_view;
typedef struct os_dac_result { os_completion_header completion; uint32_t consumed_frames; uint32_t valid_count;  uint64_t last_trigger_ns; uint32_t output_defined;  uint32_t reserved; } os_dac_result;
typedef struct os_dac_session os_dac_session;
typedef struct os_dac_stream os_dac_stream;
typedef struct os_dac_stream_options { os_abi_header abi; uint32_t frames_per_period; uint32_t period_count;  uint32_t underrun_policy;  uint32_t reserved; } os_dac_stream_options;
typedef struct os_waveform_options { os_abi_header abi; const uint32_t *codes;  uint32_t frame_count; uint32_t channel_count; } os_waveform_options;

os_result os_dac_acquire_period(os_dac_stream *, os_deadline, os_dac_period_lease **out);
os_result os_dac_close(os_dac_session *, os_deadline);
os_result os_dac_configure(os_dac_session *, const os_dac_config *);
os_result os_dac_get_capabilities(os_dac_session *, os_dac_capabilities *out);
os_result os_dac_get_period(os_dac_period_lease *, os_dac_period_view *out);
os_result os_dac_get_result(os_request *, os_dac_result *out);
os_result os_dac_open_group(const char *, const os_device_open_options *, os_dac_session **out);
os_result os_dac_release(os_dac_session *);
os_result os_dac_release_period(os_dac_period_lease *);
os_result os_dac_release_stream(os_dac_stream *);
os_result os_dac_set(os_dac_session *, uint32_t value);
os_result os_dac_set_group(os_dac_session *, const uint32_t *, uint32_t channel_count);
os_result os_dac_start_waveform(os_dac_session *, const os_dac_stream_options *, os_dac_stream **out);
os_result os_dac_stop_waveform(os_dac_stream *, os_deadline);
os_result os_dac_submit_period(os_dac_period_lease *, uint32_t valid_frames);
os_result os_dac_submit_waveform(os_dac_session *, const os_waveform_options *, const os_submit_options *, os_dac_completion, void *, os_request **out);
os_result os_dac_subscribe(os_dac_session *, os_dac_callback, void *, os_subscription **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
