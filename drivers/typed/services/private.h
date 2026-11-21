#ifndef __DRIVERS_TYPED_SERVICES_PRIVATE_H
#define __DRIVERS_TYPED_SERVICES_PRIVATE_H

#include <stdbool.h>
#include <nuttx/atomic.h>
#include <nuttx/typed/namespace.h>
#include <nuttx/typed/shell.h>
#include <nuttx/spinlock.h>
#include <nuttx/semaphore.h>
#include <nuttx/mutex.h>
#include <poll.h>
#include "../core/console_admission_layout.h"

typedef struct os_cfg_console_capacity os_cfg_console_capacity;

#define CONSOLE_ROUTE_STDIO 1u
#define CONSOLE_ROUTE_SHELL 2u

enum os_console_state
{
  CONSOLE_OPEN,
  CONSOLE_CLOSING,
  CONSOLE_CLOSED
};

enum os_console_slot_state
{
  CONSOLE_SLOT_FREE,
  CONSOLE_SLOT_COPYING,
  CONSOLE_SLOT_QUEUED,
  CONSOLE_SLOT_LEASED
};

struct os_console_packet_lease
{
  struct os_console *console;
  os_uart_rx_lease *source_lease;
  uint8_t *bytes;
  os_device_id source_device_id;
  uint64_t packet_id;
  os_epoch epoch;
  uint32_t length;
  uint32_t delimiter;
  uint32_t state;
  uint32_t next;
  bool shell_owned;
};

struct os_console_fd_desc
{
  struct os_console *console;
  struct os_console_packet_lease *cursor;
  mutex_t read_lock;
  uint32_t offset;
  uint32_t direction;
  bool used;
};

struct os_console_poll_waiter
{
  struct os_console_fd_desc *owner;
  struct pollfd *fds;
};

struct os_console
{
  bool used;
  struct os_typed_console_admission admission;
  const os_cfg_console_capacity *capacity;
  os_uart_session *uart;
  os_subscription *subscription;
  struct os_console_packet_lease *slots;
  uint8_t *payload;
  struct os_console_fd_desc *fd_descs;
  struct os_console_poll_waiter *poll_waiters;
  sem_t ready;
  sem_t changed;
  mutex_t tx_lock;
  mutex_t close_lock;
  uint32_t slot_count;
  uint32_t queue_limit;
  uint32_t lease_limit;
  uint32_t fd_capacity;
  uint32_t read_fd_capacity;
  uint32_t write_fd_capacity;
  uint32_t read_fd_used;
  uint32_t write_fd_used;
  uint32_t poll_capacity;
  uint32_t packet_bytes;
  uint32_t input_route;
  uint32_t queued;
  uint32_t copying;
  uint32_t leased;
  uint32_t app_leased;
  uint32_t waiters;
  uint32_t close_waiters;
  uint32_t active_writes;
  uint32_t fd_refs;
  uint32_t shell_consumers;
  uint32_t shell_backing_refs;
  int shell_worker_pid;
  bool shell_stop_requested;
  bool subscription_closed;
  bool uart_closed;
  uint32_t first;
  uint32_t last;
  uint32_t state;
  uint64_t packets_received;
  uint64_t whole_packets_dropped;
  uint64_t parse_errors;
  uint64_t unknown_commands;
  uint64_t completed_commands;
  uint32_t queue_high_water;
};

void os_console_rx_event(void *context, const os_uart_event *event);
void os_console_fd_notify(struct os_console *console, pollevent_t events);
extern spinlock_t g_console_lock;

struct os_shell_invocation
{
  os_console *console;
  os_namespace_enum *retained_cursor;
  os_shell_argument *arguments;
  uint32_t argument_capacity;
  uint32_t argument_count;
  os_deadline deadline;
  atomic_t cancelled;
  atomic_t active;
};

os_result os_shell_parse_packet(struct os_shell_invocation *invocation,
                                const os_console_packet_view *packet);

/* Owned by one Shell worker. Never place this scratch on a task stack. */
struct os_shell_ls_scratch
{
  os_namespace_entry entry;
  char path[256];
  char segment[128];
};

os_result os_shell_run_builtin_ls(os_shell_invocation *invocation,
                                  struct os_shell_ls_scratch *scratch);

#endif
