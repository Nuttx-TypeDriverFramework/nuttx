#ifndef __DRIVERS_TYPED_SERVICES_SHELL_INTERNAL_H
#define __DRIVERS_TYPED_SERVICES_SHELL_INTERNAL_H

#include "private.h"
#include <nuttx/kthread.h>

enum os_shell_state
{
  SHELL_FREE,
  SHELL_CREATED,
  SHELL_STARTING,
  SHELL_RUNNING,
  SHELL_CLOSING,
  SHELL_CLOSED
};

typedef struct os_shell_command_slot
{
  os_shell_command_desc command;
} os_shell_command_slot;

typedef struct os_shell_argv_slot
{
  os_shell_argument argument;
} os_shell_argv_slot;

typedef struct os_shell_ls_scratch os_shell_scratch;

struct os_shell_worker_control;
struct os_shell
{
  os_console *console;
  struct os_shell_worker_control *worker;
  os_shell_command_slot *commands;
  uint32_t command_count;
  uint32_t command_capacity;
  uint32_t maximum_arguments;
  uint64_t command_timeout_ns;
  uint32_t state;
  sem_t changed;
  struct os_shell_invocation invocation;
};

typedef struct os_shell os_shell_record;

typedef struct os_shell_worker_control
{
  os_device_id device_id;
  os_shell *bound;
  os_console_packet_lease *held_packet;
  os_shell_argv_slot *argv;
  uint8_t *line;
  os_shell_scratch *scratch;
  uint32_t argv_capacity;
  uint32_t line_capacity;
  uint8_t *stack;
  uint32_t stack_bytes;
  int priority;
  pid_t pid;
  sem_t wake;
  sem_t parked;
  sem_t quiet;
  bool active;
  bool stopping;
  bool wake_initialized;
  bool parked_initialized;
  bool quiet_initialized;
  bool quiet_seen;
  bool delete_requested;
  struct tcb_s *tcb_identity;
} os_shell_worker_control;

typedef struct os_typed_console_worker_boot_report
{
  os_abi_header abi;
  uint32_t worker_count;
  uint64_t kmm_before_used;
  uint64_t kmm_after_used;
  uint64_t kmm_delta_bytes;
  uint32_t placement_verified;
} os_typed_console_worker_boot_report;

os_result os_typed_console_workers_create_parked(
    os_deadline deadline, os_typed_console_worker_boot_report *out);
os_result os_typed_console_workers_activate(void);
os_result os_typed_console_workers_stop(os_deadline deadline);

#endif
