/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_SHELL_H
#define __INCLUDE_NUTTX_TYPED_SHELL_H

typedef struct os_console os_console;
typedef struct os_shell os_shell;
typedef struct os_shell_argument os_shell_argument;
typedef struct os_shell_command_desc os_shell_command_desc;
typedef struct os_shell_invocation os_shell_invocation;
typedef struct os_shell_options os_shell_options;

#include <nuttx/typed/console_service.h>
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

typedef struct os_shell_argument { const uint8_t *bytes; uint32_t length; uint32_t reserved; } os_shell_argument;
typedef os_result (*os_shell_command_handler)(os_shell_invocation *invocation, void *context);
typedef struct os_shell_command_desc { os_abi_header abi; uint32_t command_id; uint32_t flags; char name[32]; os_shell_command_handler handler; void *context; } os_shell_command_desc;
typedef struct os_shell_invocation os_shell_invocation;
typedef struct os_shell_options { os_abi_header abi; uint32_t command_capacity; uint32_t maximum_arguments; uint64_t command_timeout_ns; uint32_t flags; uint32_t reserved; } os_shell_options;

os_result os_shell_close(os_shell *shell, os_deadline deadline);
os_result os_shell_create(os_console *console, const os_shell_options *options, os_shell **out);
os_result os_shell_invocation_get_arguments(os_shell_invocation *invocation, const os_shell_argument **out, uint32_t *out_count);
os_result os_shell_invocation_get_deadline(os_shell_invocation *invocation, os_deadline *out);
os_result os_shell_invocation_is_cancelled(os_shell_invocation *invocation, uint32_t *out_cancelled);
os_result os_shell_register_command(os_shell *shell, const os_shell_command_desc *command);
os_result os_shell_release(os_shell *shell);
os_result os_shell_reply_write(os_shell_invocation *invocation, const uint8_t *bytes, uint32_t length, uint32_t *out_written);
os_result os_shell_start(os_shell *shell);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
