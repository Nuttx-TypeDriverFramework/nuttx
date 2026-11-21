/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_AUDIO_H
#define __INCLUDE_NUTTX_TYPED_AUDIO_H

typedef struct os_audio_caps os_audio_caps;
typedef struct os_audio_config os_audio_config;
typedef struct os_audio_event os_audio_event;
typedef struct os_audio_period_lease os_audio_period_lease;
typedef struct os_audio_period_result os_audio_period_result;
typedef struct os_audio_period_view os_audio_period_view;
typedef struct os_audio_session os_audio_session;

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

typedef void (*os_audio_callback)(void *context, const os_audio_event *event);
typedef struct os_audio_caps { os_abi_header abi; uint32_t direction_mask; uint32_t format_mask; uint32_t max_channels; uint32_t min_sample_rate_hz; uint32_t max_sample_rate_hz; uint32_t period_pool_count; uint32_t capability_mask; } os_audio_caps;
typedef void (*os_audio_completion)(void *context, os_request_id id, const os_audio_period_result *result);
typedef struct os_audio_config { os_abi_header abi; uint32_t direction; uint32_t sample_format; uint32_t channels; uint32_t sample_rate_hz; uint32_t frames_per_period; uint32_t xrun_policy; } os_audio_config;
typedef struct os_audio_event { uint32_t kind; uint32_t lost_frames; uint64_t period_sequence; os_result reason; } os_audio_event;
typedef struct os_audio_period_lease os_audio_period_lease;
typedef struct os_audio_period_result { os_completion_header completion; uint32_t completed_frames; uint32_t uncertain_frames; uint64_t period_sequence; } os_audio_period_result;
typedef struct os_audio_period_view { uint8_t *samples; uint32_t length_bytes; uint32_t valid_frames; uint32_t frames_capacity; uint64_t period_sequence; uint64_t monotonic_ns; } os_audio_period_view;
typedef struct os_audio_session os_audio_session;

os_result os_audio_acquire_rx_period(os_audio_session *audio, os_deadline deadline, os_audio_period_lease **out);
os_result os_audio_acquire_tx_period(os_audio_session *audio, os_audio_period_lease **out);
os_result os_audio_close(os_audio_session *audio, os_deadline deadline);
os_result os_audio_configure(os_audio_session *audio, const os_audio_config *config);
os_result os_audio_drain(os_audio_session *audio, os_deadline deadline);
os_result os_audio_get_caps(os_audio_session *audio, os_audio_caps *out);
os_result os_audio_get_rx_period_view(os_audio_period_lease *period, os_audio_period_view *out);
os_result os_audio_get_tx_period_view(os_audio_period_lease *period, os_audio_period_view *out);
os_result os_audio_open(const char *path, uint32_t open_flags, os_audio_session **out);
os_result os_audio_release(os_audio_session *audio);
os_result os_audio_release_period(os_audio_period_lease *period);
os_result os_audio_request_get_result(os_request *request, os_audio_period_result *out);
os_result os_audio_start(os_audio_session *audio);
os_result os_audio_stop(os_audio_session *audio, os_deadline deadline);
os_result os_audio_submit_period(os_audio_session *audio, os_audio_period_lease *period, uint32_t valid_frames, const os_submit_options *options, os_audio_completion completion, void *context, os_request **out);
os_result os_audio_subscribe(os_audio_session *audio, os_audio_callback callback, void *context, os_subscription **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
