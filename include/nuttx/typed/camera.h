/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_CAMERA_H
#define __INCLUDE_NUTTX_TYPED_CAMERA_H

typedef struct os_camera_caps os_camera_caps;
typedef struct os_camera_capture_result os_camera_capture_result;
typedef struct os_camera_config os_camera_config;
typedef struct os_camera_event os_camera_event;
typedef struct os_camera_frame_lease os_camera_frame_lease;
typedef struct os_camera_frame_view os_camera_frame_view;
typedef struct os_camera_session os_camera_session;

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

typedef void (*os_camera_callback)(void *context, const os_camera_event *event);
typedef struct os_camera_caps { os_abi_header abi; uint32_t format_mask; uint32_t max_width_pixels; uint32_t max_height_pixels; uint32_t frame_pool_count; } os_camera_caps;
typedef struct os_camera_capture_result { os_completion_header completion; os_camera_frame_lease *frame; } os_camera_capture_result;
typedef void (*os_camera_completion)(void *context, os_request_id id, const os_camera_capture_result *result);
typedef struct os_camera_config { os_abi_header abi; uint32_t width_pixels; uint32_t height_pixels; uint32_t format; uint32_t frame_rate_millihz; uint32_t drop_policy; uint32_t reserved; } os_camera_config;
typedef struct os_camera_event { uint32_t kind; uint32_t dropped_frames; uint64_t frame_sequence; os_result reason; } os_camera_event;
typedef struct os_camera_frame_lease os_camera_frame_lease;
typedef struct os_camera_frame_view { const uint8_t *pixels; uint32_t length_bytes; uint32_t stride_bytes; uint32_t width_pixels; uint32_t height_pixels; uint32_t format; uint64_t frame_sequence; uint64_t capture_monotonic_ns; uint64_t configuration_generation; } os_camera_frame_view;
typedef struct os_camera_session os_camera_session;

os_result os_camera_acquire_frame(os_camera_session *camera, os_deadline deadline, os_camera_frame_lease **out);
os_result os_camera_close(os_camera_session *camera, os_deadline deadline);
os_result os_camera_configure(os_camera_session *camera, const os_camera_config *config);
os_result os_camera_get_caps(os_camera_session *camera, os_camera_caps *out);
os_result os_camera_get_frame_view(os_camera_frame_lease *frame, os_camera_frame_view *out);
os_result os_camera_open(const char *path, uint32_t open_flags, os_camera_session **out);
os_result os_camera_release(os_camera_session *camera);
os_result os_camera_release_frame(os_camera_frame_lease *frame);
os_result os_camera_request_get_result(os_request *request, os_camera_capture_result *out);
os_result os_camera_start(os_camera_session *camera);
os_result os_camera_stop(os_camera_session *camera, os_deadline deadline);
os_result os_camera_submit_capture(os_camera_session *camera, const os_submit_options *options, os_camera_completion completion, void *context, os_request **out);
os_result os_camera_subscribe(os_camera_session *camera, os_camera_callback callback, void *context, os_subscription **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
