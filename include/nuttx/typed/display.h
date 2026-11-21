/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_DISPLAY_H
#define __INCLUDE_NUTTX_TYPED_DISPLAY_H

typedef struct os_display_caps os_display_caps;
typedef struct os_display_mode os_display_mode;
typedef struct os_display_session os_display_session;
typedef struct os_present_options os_present_options;
typedef struct os_present_result os_present_result;
typedef struct os_surface_desc os_surface_desc;
typedef struct os_surface_lease os_surface_lease;
typedef struct os_surface_view os_surface_view;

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

typedef struct os_display_caps { os_abi_header abi; uint32_t format_mask; uint32_t max_width_pixels; uint32_t max_height_pixels; uint32_t surface_pool_count; } os_display_caps;
typedef void (*os_display_completion)(void *context, os_request_id id, const os_present_result *result);
typedef struct os_display_mode { uint32_t mode_id; uint32_t width_pixels; uint32_t height_pixels; uint32_t refresh_millihz; uint32_t pixel_clock_hz; } os_display_mode;
typedef struct os_display_session os_display_session;
typedef struct os_present_options { os_abi_header abi; uint32_t mode; uint32_t reserved; } os_present_options;
typedef struct os_present_result { os_completion_header completion; uint64_t latched_monotonic_ns; uint64_t vsync_sequence; } os_present_result;
typedef struct os_surface_desc { os_abi_header abi; uint32_t width_pixels; uint32_t height_pixels; uint32_t format; uint32_t minimum_stride_bytes; } os_surface_desc;
typedef struct os_surface_lease os_surface_lease;
typedef struct os_surface_view { uint8_t *pixels; uint32_t length_bytes; uint32_t stride_bytes; uint32_t width_pixels; uint32_t height_pixels; uint32_t format; } os_surface_view;

os_result os_display_close(os_display_session *display, os_deadline deadline);
os_result os_display_create_surface(os_display_session *display, const os_surface_desc *desc, os_surface_lease **out);
os_result os_display_get_caps(os_display_session *display, os_display_caps *out);
os_result os_display_get_modes(os_display_session *display, os_display_mode *modes, uint32_t capacity, uint32_t *out_count);
os_result os_display_map_surface(os_surface_lease *surface, os_surface_view *out);
os_result os_display_open(const char *path, uint32_t open_flags, os_display_session **out);
os_result os_display_present(os_display_session *display, os_surface_lease *surface, const os_present_options *present, const os_submit_options *options, os_display_completion completion, void *context, os_request **out);
os_result os_display_release(os_display_session *display);
os_result os_display_release_surface(os_surface_lease *surface);
os_result os_display_request_get_result(os_request *request, os_present_result *out);
os_result os_display_set_mode(os_display_session *display, uint32_t mode_id, os_deadline deadline);
os_result os_display_stop(os_display_session *display, os_deadline deadline);
os_result os_display_unmap_surface(os_surface_lease *surface);
os_result os_display_wait_surface_idle(os_surface_lease *surface, os_deadline deadline);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
