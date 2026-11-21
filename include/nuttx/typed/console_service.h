/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_CONSOLE_SERVICE_H
#define __INCLUDE_NUTTX_TYPED_CONSOLE_SERVICE_H

typedef struct os_console os_console;
typedef struct os_console_options os_console_options;
typedef struct os_console_packet_lease os_console_packet_lease;
typedef struct os_console_packet_view os_console_packet_view;
typedef struct os_console_shell_diagnostics os_console_shell_diagnostics;
typedef struct os_shell os_shell;
typedef struct os_uart_session os_uart_session;

#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>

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

typedef struct os_console os_console;
typedef struct os_console_options { os_abi_header abi; uint32_t input_route; uint32_t packet_queue_count; uint32_t packet_bytes; uint32_t flags; } os_console_options;
typedef struct os_console_packet_lease os_console_packet_lease;
typedef struct os_console_packet_view { os_abi_header abi; os_device_id source_device_id; uint64_t packet_id; os_epoch configuration_epoch; const uint8_t *bytes; uint32_t length; uint32_t delimiter; } os_console_packet_view;
typedef struct os_console_shell_diagnostics { os_abi_header abi; uint64_t packets_received; uint64_t whole_packets_dropped; uint64_t parse_errors; uint64_t unknown_commands; uint64_t completed_commands; uint32_t queue_used; uint32_t queue_high_water; } os_console_shell_diagnostics;
typedef struct os_shell os_shell;

os_result os_console_acquire_packet(os_console *console, os_deadline deadline, os_console_packet_lease **out);
os_result os_console_close(os_console *console, os_deadline deadline);
os_result os_console_create_stdio_fd(os_console *console, uint32_t direction, int32_t *out_fd);
os_result os_console_open_uart(os_uart_session *uart, const os_console_options *options, os_console **out);
os_result os_console_packet_get_view(os_console_packet_lease *lease, os_console_packet_view *out);
os_result os_console_packet_release(os_console_packet_lease *lease);
os_result os_console_release(os_console *console);
os_result os_console_shell_get_diagnostics(os_console *console, os_console_shell_diagnostics *out);
os_result os_console_write(os_console *console, const uint8_t *bytes, uint32_t length, os_deadline deadline, uint32_t *out_written);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
