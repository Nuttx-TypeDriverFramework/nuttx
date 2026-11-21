/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_SDMMC_H
#define __INCLUDE_NUTTX_TYPED_SDMMC_H

typedef struct os_sd_bus_observed os_sd_bus_observed;
typedef struct os_sd_bus_settings os_sd_bus_settings;
typedef struct os_sd_card_info os_sd_card_info;
typedef struct os_sd_command_response os_sd_command_response;
typedef struct os_sd_host_caps os_sd_host_caps;
typedef struct os_sd_host_config os_sd_host_config;
typedef struct os_sd_host_session os_sd_host_session;
typedef struct os_sd_media_event os_sd_media_event;
typedef struct os_sd_probe_result os_sd_probe_result;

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

typedef struct os_sd_bus_observed { uint32_t actual_bus_hz; uint32_t bus_width_bits; uint32_t timing; uint32_t signal_microvolt; } os_sd_bus_observed;
typedef struct os_sd_bus_settings { os_abi_header abi; uint32_t requested_bus_hz; uint32_t bus_width_bits; uint32_t timing; uint32_t signal_microvolt; } os_sd_bus_settings;
typedef struct os_sd_card_info { os_device_id card_id; uint64_t media_generation; uint64_t block_count; uint32_t block_bytes; uint32_t protocol; uint32_t bus_hz; uint32_t bus_width_bits; uint32_t timing; uint32_t write_protected; } os_sd_card_info;
typedef struct os_sd_command_response { os_request_id marker; uint32_t response_words[4]; uint32_t valid_response_bits; os_result status; } os_sd_command_response;
typedef struct os_sd_host_caps { os_abi_header abi; uint32_t protocol_mask; uint32_t bus_width_mask; uint32_t timing_mask; uint32_t max_bus_hz; uint32_t max_blocks_per_request; uint32_t media_event_capacity; } os_sd_host_caps;
typedef struct os_sd_host_config { os_abi_header abi; uint32_t maximum_bus_hz; uint32_t allowed_bus_width_mask; uint32_t allowed_timing_mask; } os_sd_host_config;
typedef struct os_sd_host_session os_sd_host_session;
typedef void (*os_sd_media_callback)(void *context, const os_sd_media_event *event);
typedef struct os_sd_media_event { uint32_t kind; uint32_t reserved; os_device_id card_id; uint64_t media_generation; os_result status; } os_sd_media_event;
typedef void (*os_sd_probe_completion)(void *context, os_request_id id, const os_sd_probe_result *result);
typedef struct os_sd_probe_result { os_completion_header completion; os_sd_card_info card; } os_sd_probe_result;

os_result os_sd_host_close(os_sd_host_session *host, os_deadline deadline);
os_result os_sd_host_configure(os_sd_host_session *host, const os_sd_host_config *config);
os_result os_sd_host_get_caps(os_sd_host_session *host, os_sd_host_caps *out);
os_result os_sd_host_get_card(os_sd_host_session *host, os_sd_card_info *out);
os_result os_sd_host_open(const char *path, uint32_t open_flags, os_sd_host_session **out);
os_result os_sd_host_probe(os_sd_host_session *host, os_deadline deadline, os_sd_probe_result *out);
os_result os_sd_host_release(os_sd_host_session *host);
os_result os_sd_host_request_get_result(os_request *request, os_sd_probe_result *out);
os_result os_sd_host_submit_probe(os_sd_host_session *host, const os_submit_options *options, os_sd_probe_completion completion, void *context, os_request **out);
os_result os_sd_host_subscribe_media(os_sd_host_session *host, os_sd_media_callback callback, void *context, os_subscription **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
