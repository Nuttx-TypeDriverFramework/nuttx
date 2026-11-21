#include <nuttx/config.h>
#include <generated/typed/product_profile.h>

#if defined(CONFIG_TYPED_DRIVER_FRAMEWORK) && OS_CFG_CONSOLES_COUNT > 0
#include <errno.h>
#include <limits.h>
#include <malloc.h>
#include <sched.h>
#include <string.h>
#include <time.h>
#include <nuttx/arch.h>
#include <nuttx/irq.h>
#include <nuttx/mm/mm.h>
#include <nuttx/sched.h>
#include "../platform/memory_internal.h"
#include "../core/session_private.h"
#include "../core/workers.h"
#include "shell_internal.h"

#define SHELL_ALLOC(n) ((n) == 0 ? 1 : (n))

static os_shell_record g_shell_records[
    SHELL_ALLOC(OS_CFG_CONSOLES_SHELL_INSTANCES_TOTAL)];
static os_shell_command_slot g_shell_commands[
    SHELL_ALLOC(OS_CFG_CONSOLES_SHELL_COMMAND_SLOTS_TOTAL)];
static os_shell_argv_slot g_shell_argv[
    SHELL_ALLOC(OS_CFG_CONSOLES_SHELL_ARGV_SLOTS_TOTAL)];
static uint8_t g_shell_line[
    SHELL_ALLOC(OS_CFG_CONSOLES_SHELL_LINE_BYTES_TOTAL)];
static os_shell_scratch g_shell_scratch[
    SHELL_ALLOC(OS_CFG_CONSOLES_SHELL_WORKERS_TOTAL)];
static os_shell_worker_control g_shell_workers[
    SHELL_ALLOC(OS_CFG_CONSOLES_SHELL_WORKERS_TOTAL)];
static _Alignas(STACK_ALIGNMENT) uint8_t g_shell_worker_stack[
    SHELL_ALLOC(OS_CFG_CONSOLES_SHELL_WORKER_STACK_BYTES_TOTAL)];
static mutex_t g_shell_lock = NXMUTEX_INITIALIZER;
static sem_t g_shell_start;
static sem_t g_shell_exit_hold;
static bool g_shell_workers_created;
static bool g_shell_workers_active;
static uint32_t g_shell_worker_count;

_Static_assert(sizeof(os_shell_argv_slot) == sizeof(os_shell_argument),
               "argv pool slots must be contiguous argument views");

static os_result shell_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_CORE, 0, 0};
  return result;
}

static os_result shell_lock_until(os_deadline deadline)
{
  struct timespec until;
  int ret;
  if (deadline.monotonic_ns == UINT64_MAX)
    {
      ret = nxmutex_lock(&g_shell_lock);
    }
  else
    {
      until.tv_sec = deadline.monotonic_ns / 1000000000ull;
      until.tv_nsec = deadline.monotonic_ns % 1000000000ull;
      ret = nxmutex_clocklock(&g_shell_lock, CLOCK_MONOTONIC, &until);
    }

  if (ret == -ETIMEDOUT)
    {
      return shell_result(OS_TIMEOUT);
    }

  if (ret < 0)
    {
      return shell_result(OS_IO_ERROR);
    }

  if (deadline.monotonic_ns != UINT64_MAX &&
      os_typed_now_ns() >= deadline.monotonic_ns)
    {
      nxmutex_unlock(&g_shell_lock);
      return shell_result(OS_TIMEOUT);
    }

  return shell_result(OS_OK);
}

static os_result shell_builtin_ls(os_shell_invocation *invocation,
                                  void *context)
{
  os_shell *shell = context;
  return os_shell_run_builtin_ls(invocation, shell->worker->scratch);
}

static bool shell_name_valid(const char *name)
{
  uint32_t i;
  if (name[0] < 'A' || (name[0] > 'Z' && name[0] < 'a') ||
      name[0] > 'z')
    {
      return false;
    }

  for (i = 1; i < 32; i++)
    {
      uint8_t c = name[i];
      if (c == '\0')
        {
          return true;
        }

      if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '_' || c == '-'))
        {
          return false;
        }
    }

  return false;
}

static uint8_t shell_fold(uint8_t c)
{
  return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

static bool shell_name_equal(const char *left, const char *right)
{
  uint32_t i;
  for (i = 0; i < 32; i++)
    {
      if (shell_fold(left[i]) != shell_fold(right[i]))
        {
          return false;
        }

      if (left[i] == '\0')
        {
          return true;
        }
    }

  return true;
}

static os_shell_worker_control *shell_find_worker(os_device_id device_id)
{
  uint32_t i;
  for (i = 0; i < g_shell_worker_count; i++)
    {
      if (g_shell_workers[i].device_id == device_id)
        {
          return &g_shell_workers[i];
        }
    }

  return NULL;
}

os_result os_shell_create(os_console *console,
                           const os_shell_options *options,
                           os_shell **out)
{
  os_shell *shell = NULL;
  os_shell_command_slot *commands = NULL;
  os_device_id device_id;
  size_t instance_first = 0;
  size_t command_first = 0;
  uint32_t instance_capacity;
  uint32_t command_capacity;
  uint32_t argv_capacity;
  uint32_t i;
  uint32_t j;
  irqstate_t flags;

  if (out == NULL || console == NULL || options == NULL)
    {
      return shell_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      return shell_result(OS_VERSION_MISMATCH);
    }

  if (options->flags != 0 || options->reserved != 0 ||
      options->command_capacity == 0 || options->maximum_arguments == 0)
    {
      return shell_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_console_lock);
  if (console->state != CONSOLE_OPEN ||
      console->input_route != CONSOLE_ROUTE_SHELL)
    {
      spin_unlock_irqrestore(&g_console_lock, flags);
      return shell_result(OS_UNAVAILABLE);
    }

  instance_capacity = console->capacity->shell_instances;
  command_capacity = console->capacity->shell_commands;
  argv_capacity = console->capacity->shell_argv;
  device_id = console->admission.device_id;
  if (instance_capacity == 0 ||
      console->shell_backing_refs >= instance_capacity ||
      options->command_capacity > command_capacity ||
      options->maximum_arguments > argv_capacity)
    {
      spin_unlock_irqrestore(&g_console_lock, flags);
      return shell_result(OS_NO_MEMORY);
    }

  console->shell_backing_refs++;
  spin_unlock_irqrestore(&g_console_lock, flags);

  for (i = 0; i < OS_CFG_CONSOLES_COUNT; i++)
    {
      const os_cfg_console_capacity *row = &os_cfg_console_capacities[i];
      if (row->device_id == device_id)
        {
          break;
        }

      instance_first += row->shell_instances;
      command_first += (size_t)row->shell_instances * row->shell_commands;
    }

  if (i == OS_CFG_CONSOLES_COUNT ||
      nxmutex_lock(&g_shell_lock) < 0)
    {
      goto undo_backing;
    }

  for (j = 0; j < instance_capacity; j++)
    {
      if (g_shell_records[instance_first + j].state == SHELL_FREE)
        {
          shell = &g_shell_records[instance_first + j];
          commands = &g_shell_commands[command_first +
                                       j * command_capacity];
          break;
        }
    }

  if (shell == NULL || nxsem_init(&shell->changed, 0, 0) < 0)
    {
      nxmutex_unlock(&g_shell_lock);
      goto undo_backing;
    }

  memset(commands, 0, command_capacity * sizeof(*commands));
  shell->console = console;
  shell->commands = commands;
  shell->command_capacity = options->command_capacity;
  shell->maximum_arguments = options->maximum_arguments;
  shell->command_timeout_ns = options->command_timeout_ns;
  shell->command_count = 1;
  shell->state = SHELL_CREATED;
  commands[0].command.abi.abi_size = sizeof(commands[0].command);
  commands[0].command.abi.abi_major = 1;
  commands[0].command.command_id = 1;
  memcpy(commands[0].command.name, "ls", 3);
  commands[0].command.handler = shell_builtin_ls;
  commands[0].command.context = shell;
  nxmutex_unlock(&g_shell_lock);
  *out = shell;
  return shell_result(OS_OK);

undo_backing:
  flags = spin_lock_irqsave(&g_console_lock);
  console->shell_backing_refs--;
  spin_unlock_irqrestore(&g_console_lock, flags);
  return shell_result(OS_NO_MEMORY);
}

os_result os_shell_register_command(os_shell *shell,
                                     const os_shell_command_desc *command)
{
  uint32_t i;
  if (shell == NULL || command == NULL || command->handler == NULL ||
      command->command_id < 2 || command->flags != 0 ||
      !shell_name_valid(command->name))
    {
      return shell_result(OS_INVALID_ARGUMENT);
    }

  if (command->abi.abi_size < sizeof(*command) ||
      command->abi.abi_major != 1)
    {
      return shell_result(OS_VERSION_MISMATCH);
    }

  if (nxmutex_lock(&g_shell_lock) < 0)
    {
      return shell_result(OS_IO_ERROR);
    }

  if (shell->state != SHELL_CREATED)
    {
      nxmutex_unlock(&g_shell_lock);
      return shell_result(OS_BUSY);
    }

  for (i = 0; i < shell->command_count; i++)
    {
      if (shell->commands[i].command.command_id == command->command_id ||
          shell_name_equal(shell->commands[i].command.name, command->name))
        {
          nxmutex_unlock(&g_shell_lock);
          return shell_result(OS_CONFIG_CONFLICT);
        }
    }

  if (shell->command_count == shell->command_capacity)
    {
      nxmutex_unlock(&g_shell_lock);
      return shell_result(OS_NO_MEMORY);
    }

  shell->commands[shell->command_count++].command = *command;
  nxmutex_unlock(&g_shell_lock);
  return shell_result(OS_OK);
}

os_result os_shell_start(os_shell *shell)
{
  os_shell_worker_control *worker;
  os_console *console;
  irqstate_t flags;

  if (shell == NULL)
    {
      return shell_result(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return shell_result(OS_INVALID_CONTEXT);
    }

  if (nxmutex_lock(&g_shell_lock) < 0)
    {
      return shell_result(OS_IO_ERROR);
    }

  if (shell->state != SHELL_CREATED)
    {
      nxmutex_unlock(&g_shell_lock);
      return shell_result(OS_BUSY);
    }

  console = shell->console;
  worker = shell_find_worker(console->admission.device_id);
  if (!g_shell_workers_active || worker == NULL ||
      worker->bound != NULL || !worker->active || worker->stopping)
    {
      nxmutex_unlock(&g_shell_lock);
      return shell_result(OS_BUSY);
    }

  shell->state = SHELL_STARTING;
  shell->worker = worker;
  worker->bound = shell;
  nxmutex_unlock(&g_shell_lock);

  flags = spin_lock_irqsave(&g_console_lock);
  if (console->state != CONSOLE_OPEN || console->shell_consumers != 0)
    {
      spin_unlock_irqrestore(&g_console_lock, flags);
      nxmutex_lock(&g_shell_lock);
      worker->bound = NULL;
      shell->worker = NULL;
      shell->state = SHELL_CREATED;
      nxmutex_unlock(&g_shell_lock);
      return shell_result(OS_BUSY);
    }

  console->shell_consumers = 1;
  console->shell_worker_pid = worker->pid;
  console->shell_stop_requested = false;
  spin_unlock_irqrestore(&g_console_lock, flags);

  nxmutex_lock(&g_shell_lock);
  atomic_set(&shell->invocation.cancelled, 0);
  shell->state = SHELL_RUNNING;
  nxmutex_unlock(&g_shell_lock);
  nxsem_post(&worker->wake);
  return shell_result(OS_OK);
}

os_result os_shell_close(os_shell *shell, os_deadline deadline)
{
  os_shell_worker_control *worker;
  os_console *console;
  os_result result;
  irqstate_t flags;
  bool wake;
  bool retry_cursor;

  if (shell == NULL)
    {
      return shell_result(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return shell_result(OS_INVALID_CONTEXT);
    }

  result = shell_lock_until(deadline);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (shell->state == SHELL_CLOSED)
    {
      nxmutex_unlock(&g_shell_lock);
      return shell_result(OS_OK);
    }

  if (shell->state == SHELL_CREATED)
    {
      shell->state = SHELL_CLOSED;
      nxmutex_unlock(&g_shell_lock);
      return shell_result(OS_OK);
    }

  if (shell->state == SHELL_STARTING || shell->state == SHELL_FREE)
    {
      nxmutex_unlock(&g_shell_lock);
      return shell_result(OS_BUSY);
    }

  if (shell->worker != NULL &&
      shell->worker->pid == nxsched_gettid())
    {
      nxmutex_unlock(&g_shell_lock);
      return shell_result(OS_INVALID_CONTEXT);
    }

  shell->state = SHELL_CLOSING;
  atomic_set(&shell->invocation.cancelled, 1);
  console = shell->console;
  worker = shell->worker;
  retry_cursor = atomic_read(&shell->invocation.active) == 0 &&
                 (shell->invocation.retained_cursor != NULL ||
                  worker->held_packet != NULL);
  nxmutex_unlock(&g_shell_lock);

  flags = spin_lock_irqsave(&g_console_lock);
  console->shell_stop_requested = console->shell_consumers != 0;
  wake = console->shell_consumers != 0 && console->waiters != 0;
  spin_unlock_irqrestore(&g_console_lock, flags);
  if (wake)
    {
      nxsem_post(&console->ready);
    }

  if (retry_cursor)
    {
      nxsem_post(&worker->wake);
    }

  for (;;)
    {
      result = shell_lock_until(deadline);
      if (result.code != OS_OK)
        {
          return result;
        }

      if (shell->state == SHELL_CLOSED)
        {
          nxmutex_unlock(&g_shell_lock);
          return shell_result(OS_OK);
        }

      nxmutex_unlock(&g_shell_lock);
      result = os_typed_wait_changed(&shell->changed, deadline);
      if (result.code != OS_OK)
        {
          return result;
        }
    }
}

os_result os_shell_release(os_shell *shell)
{
  os_console *console;
  irqstate_t flags;

  if (shell == NULL)
    {
      return shell_result(OS_INVALID_ARGUMENT);
    }

  if (nxmutex_lock(&g_shell_lock) < 0)
    {
      return shell_result(OS_IO_ERROR);
    }

  if (shell->state != SHELL_CLOSED)
    {
      nxmutex_unlock(&g_shell_lock);
      return shell_result(OS_BUSY);
    }

  console = shell->console;
  nxsem_destroy(&shell->changed);
  memset(shell->commands, 0,
         shell->command_capacity * sizeof(*shell->commands));
  memset(shell, 0, sizeof(*shell));
  nxmutex_unlock(&g_shell_lock);

  flags = spin_lock_irqsave(&g_console_lock);
  console->shell_backing_refs--;
  spin_unlock_irqrestore(&g_console_lock, flags);
  return shell_result(OS_OK);
}

static bool shell_command_matches(const os_shell_argument *word,
                                   const char *name)
{
  uint32_t i;
  for (i = 0; i < word->length && i < 32; i++)
    {
      if (name[i] == '\0' ||
          shell_fold(word->bytes[i]) != shell_fold(name[i]))
        {
          return false;
        }
    }

  return i == word->length && i < 32 && name[i] == '\0';
}

static void shell_diag(os_console *console, uint32_t kind)
{
  irqstate_t flags = spin_lock_irqsave(&g_console_lock);
  if (kind == 1)
    {
      console->parse_errors++;
    }
  else if (kind == 2)
    {
      console->unknown_commands++;
    }
  else
    {
      console->completed_commands++;
    }

  spin_unlock_irqrestore(&g_console_lock, flags);
}

static void shell_run_packet(os_shell *shell,
                             os_shell_worker_control *worker,
                             os_console_packet_lease *lease)
{
  struct os_shell_invocation *invocation = &shell->invocation;
  os_console_packet_view packet;
  os_shell_command_desc *command = NULL;
  os_result result;
  uint64_t now;
  uint32_t i;

  memset(&packet, 0, sizeof(packet));
  packet.abi.abi_size = sizeof(packet);
  packet.abi.abi_major = 1;
  result = os_console_packet_get_view(lease, &packet);
  if (result.code != OS_OK || packet.length > worker->line_capacity)
    {
      shell_diag(shell->console, 1);
      return;
    }

  invocation->console = shell->console;
  invocation->arguments = &worker->argv[0].argument;
  invocation->argument_capacity = shell->maximum_arguments;
  invocation->argument_count = 0;
  result = os_shell_parse_packet(invocation, &packet);
  if (result.code != OS_OK)
    {
      shell_diag(shell->console, 1);
      return;
    }

  if (invocation->argument_count == 0)
    {
      return;
    }

  for (i = 0; i < shell->command_count; i++)
    {
      if (shell_command_matches(&invocation->arguments[0],
                                shell->commands[i].command.name))
        {
          command = &shell->commands[i].command;
          break;
        }
    }

  if (command == NULL)
    {
      shell_diag(shell->console, 2);
      return;
    }

  now = os_typed_now_ns();
  if (shell->command_timeout_ns == 0)
    {
      invocation->deadline.monotonic_ns = UINT64_MAX;
    }
  else if (shell->command_timeout_ns >= UINT64_MAX - now)
    {
      invocation->deadline.monotonic_ns = UINT64_MAX - 1;
    }
  else
    {
      invocation->deadline.monotonic_ns = now + shell->command_timeout_ns;
    }

  if (atomic_read(&invocation->cancelled) != 0)
    {
      return;
    }

  atomic_set(&invocation->active, 1);
  command->handler(invocation, command->context);
  atomic_set(&invocation->active, 0);
  shell_diag(shell->console, 3);
}

static void shell_drain_cursor(os_shell *shell,
                               os_shell_worker_control *worker)
{
  os_result result;
  while (shell->invocation.retained_cursor != NULL)
    {
      result = os_namespace_close_enum(shell->invocation.retained_cursor);
      if (result.code == OS_OK)
        {
          result = os_namespace_enum_release(
              shell->invocation.retained_cursor);
        }

      if (result.code == OS_OK)
        {
          nxmutex_lock(&g_shell_lock);
          shell->invocation.retained_cursor = NULL;
          nxmutex_unlock(&g_shell_lock);
          break;
        }

      nxmutex_lock(&g_shell_lock);
      shell->state = SHELL_CLOSING;
      nxmutex_unlock(&g_shell_lock);
      nxsem_wait_uninterruptible(&worker->wake);
    }
}

static int shell_worker_entry(int argc, char *argv[])
{
  os_shell_worker_control *worker = NULL;
  os_shell *shell;
  os_console_packet_lease *lease;
  os_result result;
  irqstate_t flags;
  uint32_t i;
  bool running;
  bool stopping;

  (void)argc;
  (void)argv;

  nxsem_wait_uninterruptible(&g_shell_start);
  for (i = 0; i < g_shell_worker_count; i++)
    {
      if (g_shell_workers[i].pid == nxsched_gettid())
        {
          worker = &g_shell_workers[i];
          break;
        }
    }

  if (worker == NULL)
    {
      return -EINVAL;
    }

  for (;;)
    {
      nxsem_post(&worker->parked);
      nxsem_wait_uninterruptible(&worker->wake);
      nxmutex_lock(&g_shell_lock);
      stopping = worker->stopping;
      nxmutex_unlock(&g_shell_lock);
      if (stopping)
        {
          break;
        }

      nxmutex_lock(&g_shell_lock);
      shell = worker->bound;
      nxmutex_unlock(&g_shell_lock);
      if (shell == NULL)
        {
          continue;
        }

      for (;;)
        {
          nxmutex_lock(&g_shell_lock);
          running = shell->state == SHELL_RUNNING;
          nxmutex_unlock(&g_shell_lock);
          if (!running)
            {
              break;
            }

          result = os_console_acquire_packet(shell->console,
                                              (os_deadline){UINT64_MAX},
                                              &lease);
          if (result.code != OS_OK)
            {
              break;
            }

          nxmutex_lock(&g_shell_lock);
          worker->held_packet = lease;
          nxmutex_unlock(&g_shell_lock);
          shell_run_packet(shell, worker, lease);
          while (os_console_packet_release(lease).code != OS_OK)
            {
              nxmutex_lock(&g_shell_lock);
              shell->state = SHELL_CLOSING;
              nxmutex_unlock(&g_shell_lock);
              nxsem_wait_uninterruptible(&worker->wake);
            }

          nxmutex_lock(&g_shell_lock);
          worker->held_packet = NULL;
          nxmutex_unlock(&g_shell_lock);
          shell_drain_cursor(shell, worker);
        }

      flags = spin_lock_irqsave(&g_console_lock);
      shell->console->shell_consumers = 0;
      shell->console->shell_worker_pid = 0;
      shell->console->shell_stop_requested = false;
      if (shell->console->close_waiters != 0)
        {
          nxsem_post(&shell->console->changed);
        }

      spin_unlock_irqrestore(&g_console_lock, flags);
      nxmutex_lock(&g_shell_lock);
      shell->state = SHELL_CLOSED;
      shell->worker = NULL;
      worker->bound = NULL;
      nxsem_post(&shell->changed);
      nxmutex_unlock(&g_shell_lock);
    }

  nxsem_post(&worker->quiet);
  nxsem_wait_uninterruptible(&g_shell_exit_hold);
  return 0;
}

static os_result shell_check_pool(const void *address, size_t bytes)
{
  return os_typed_internal_range_check(address, bytes);
}

os_result os_typed_console_workers_create_parked(
    os_deadline deadline, os_typed_console_worker_boot_report *out)
{
  struct mallinfo before;
  struct mallinfo after;
  os_result result;
  size_t stack_offset = 0;
  size_t argv_offset = 0;
  size_t line_offset = 0;
  uint32_t count = 0;
  uint32_t i;
  int pid;

  if (out == NULL || out->abi.abi_size < sizeof(*out) ||
      out->abi.abi_major != 1 || g_shell_workers_created)
    {
      return shell_result(OS_INVALID_ARGUMENT);
    }

  result = shell_check_pool(g_shell_records, sizeof(g_shell_records));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = shell_check_pool(g_shell_commands, sizeof(g_shell_commands));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = shell_check_pool(g_shell_argv, sizeof(g_shell_argv));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = shell_check_pool(g_shell_line, sizeof(g_shell_line));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = shell_check_pool(g_shell_scratch, sizeof(g_shell_scratch));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = shell_check_pool(g_shell_workers, sizeof(g_shell_workers));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = shell_check_pool(g_shell_worker_stack,
                            sizeof(g_shell_worker_stack));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = shell_check_pool(&g_shell_lock, sizeof(g_shell_lock));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = shell_check_pool(&g_shell_start, sizeof(g_shell_start));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = shell_check_pool(&g_shell_exit_hold, sizeof(g_shell_exit_hold));
  if (result.code != OS_OK)
    {
      return result;
    }

  if (nxsem_init(&g_shell_start, 0, 0) < 0)
    {
      return shell_result(OS_IO_ERROR);
    }

  if (nxsem_init(&g_shell_exit_hold, 0, 0) < 0)
    {
      nxsem_destroy(&g_shell_start);
      return shell_result(OS_IO_ERROR);
    }

  for (i = 0; i < OS_CFG_CONSOLES_COUNT; i++)
    {
      const os_cfg_console_capacity *row = &os_cfg_console_capacities[i];
      os_shell_worker_control *worker;
      size_t stack_bytes;
      if (row->shell_workers == 0)
        {
          continue;
        }

      if (count == OS_CFG_CONSOLES_SHELL_WORKERS_TOTAL ||
          row->shell_workers != 1 ||
          row->shell_worker_stack_bytes == 0 ||
          row->shell_worker_stack_bytes > INT_MAX ||
          row->shell_worker_priority < SCHED_PRIORITY_MIN ||
          row->shell_worker_priority > SCHED_PRIORITY_MAX)
        {
          result = shell_result(OS_CONFIG_CONFLICT);
          goto fail;
        }

      stack_bytes = (row->shell_worker_stack_bytes + STACK_ALIGNMENT - 1) &
                    ~(size_t)(STACK_ALIGNMENT - 1);
      if (stack_offset + stack_bytes > sizeof(g_shell_worker_stack) ||
          argv_offset + row->shell_argv > OS_CFG_CONSOLES_SHELL_ARGV_SLOTS_TOTAL ||
          line_offset + row->shell_line_bytes >
              OS_CFG_CONSOLES_SHELL_LINE_BYTES_TOTAL)
        {
          result = shell_result(OS_CONFIG_CONFLICT);
          goto fail;
        }

      worker = &g_shell_workers[count];
      worker->device_id = row->device_id;
      worker->argv = &g_shell_argv[argv_offset];
      worker->argv_capacity = row->shell_argv;
      worker->line = &g_shell_line[line_offset];
      worker->line_capacity = row->shell_line_bytes;
      worker->scratch = &g_shell_scratch[count];
      worker->stack = &g_shell_worker_stack[stack_offset];
      worker->stack_bytes = stack_bytes;
      worker->priority = row->shell_worker_priority;
      g_shell_worker_count = count + 1;
      if (nxsem_init(&worker->wake, 0, 0) < 0)
        {
          result = shell_result(OS_IO_ERROR);
          goto fail;
        }

      worker->wake_initialized = true;
      if (nxsem_init(&worker->parked, 0, 0) < 0)
        {
          result = shell_result(OS_IO_ERROR);
          goto fail;
        }

      worker->parked_initialized = true;
      if (nxsem_init(&worker->quiet, 0, 0) < 0)
        {
          result = shell_result(OS_IO_ERROR);
          goto fail;
        }

      worker->quiet_initialized = true;
      count++;
      stack_offset += stack_bytes;
      argv_offset += row->shell_argv;
      line_offset += row->shell_line_bytes;
    }

  g_shell_worker_count = count;
  if (count != OS_CFG_CONSOLES_SHELL_WORKERS_TOTAL ||
      stack_offset != OS_CFG_CONSOLES_SHELL_WORKER_STACK_BYTES_TOTAL)
    {
      result = shell_result(OS_CONFIG_CONFLICT);
      goto fail;
    }

  before = kmm_mallinfo();
  if (before.uordblks < 0)
    {
      result = shell_result(OS_IO_ERROR);
      goto fail;
    }

  for (i = 0; i < count; i++)
    {
      os_shell_worker_control *worker = &g_shell_workers[i];
      pid = kthread_create_with_stack("typed-shell", worker->priority,
                                       worker->stack, worker->stack_bytes,
                                       shell_worker_entry, NULL);
      if (pid <= 0)
        {
          result = shell_result(pid == -ENOMEM ? OS_NO_MEMORY : OS_IO_ERROR);
          goto fail;
        }

      worker->pid = pid;
      nxsem_post(&g_shell_start);
      result = os_typed_wait_changed(&worker->parked, deadline);
      if (result.code != OS_OK)
        {
          goto fail;
        }

      worker->tcb_identity = nxsched_get_tcb(pid);
      result = os_typed_worker_tcb_placement_check(pid, worker->stack,
                                                    worker->stack_bytes);
      if (result.code != OS_OK)
        {
          goto fail;
        }

      worker->active = true;
    }

  after = kmm_mallinfo();
  if (after.uordblks < before.uordblks)
    {
      result = shell_result(OS_IO_ERROR);
      goto fail;
    }

  g_shell_workers_created = true;
  out->worker_count = count;
  out->kmm_before_used = before.uordblks;
  out->kmm_after_used = after.uordblks;
  out->kmm_delta_bytes = after.uordblks - before.uordblks;
  out->placement_verified = 1;
  return shell_result(OS_OK);

fail:
  os_typed_console_workers_stop(deadline);
  return result;
}

os_result os_typed_console_workers_activate(void)
{
  if (nxmutex_lock(&g_shell_lock) < 0)
    {
      return shell_result(OS_IO_ERROR);
    }

  if (!g_shell_workers_created || g_shell_workers_active)
    {
      nxmutex_unlock(&g_shell_lock);
      return shell_result(OS_BUSY);
    }

  g_shell_workers_active = true;
  nxmutex_unlock(&g_shell_lock);
  return shell_result(OS_OK);
}

os_result os_typed_console_workers_stop(os_deadline deadline)
{
  os_result result;
  uint32_t i;
  int ret;

  nxmutex_lock(&g_shell_lock);
  g_shell_workers_active = false;
  nxmutex_unlock(&g_shell_lock);
  for (i = 0; i < g_shell_worker_count; i++)
    {
      os_shell_worker_control *worker = &g_shell_workers[i];
      if (worker->pid <= 0)
        {
          continue;
        }

      nxmutex_lock(&g_shell_lock);
      if (worker->bound != NULL)
        {
          nxmutex_unlock(&g_shell_lock);
          return shell_result(OS_BUSY);
        }

      worker->stopping = true;
      nxmutex_unlock(&g_shell_lock);
      nxsem_post(&worker->wake);
      if (!worker->quiet_seen)
        {
          result = os_typed_wait_changed(&worker->quiet, deadline);
          if (result.code != OS_OK)
            {
              return result;
            }

          worker->quiet_seen = true;
        }

      if (worker->tcb_identity == NULL)
        {
          worker->tcb_identity = nxsched_get_tcb(worker->pid);
        }

      if (!worker->delete_requested)
        {
          ret = nxtask_delete(worker->pid);
          if (ret < 0)
            {
              return shell_result(OS_IO_ERROR);
            }

          worker->delete_requested = true;
        }

      if (nxsched_get_tcb(worker->pid) == worker->tcb_identity)
        {
          return shell_result(OS_BUSY);
        }

      worker->pid = 0;
    }

  for (i = 0; i < g_shell_worker_count; i++)
    {
      if (g_shell_workers[i].wake_initialized)
        {
          nxsem_destroy(&g_shell_workers[i].wake);
        }

      if (g_shell_workers[i].parked_initialized)
        {
          nxsem_destroy(&g_shell_workers[i].parked);
        }

      if (g_shell_workers[i].quiet_initialized)
        {
          nxsem_destroy(&g_shell_workers[i].quiet);
        }
    }

  nxsem_destroy(&g_shell_start);
  nxsem_destroy(&g_shell_exit_hold);
  memset(g_shell_workers, 0, sizeof(g_shell_workers));
  g_shell_worker_count = 0;
  g_shell_workers_created = false;
  return shell_result(OS_OK);
}

os_result os_shell_parse_packet(struct os_shell_invocation *invocation,
                                const os_console_packet_view *packet)
{
  const uint8_t *bytes;
  uint32_t length;
  uint32_t i;
  uint32_t begin;
  uint32_t count = 0;

  if (invocation == NULL || packet == NULL || packet->bytes == NULL ||
      invocation->arguments == NULL || invocation->argument_capacity == 0)
    {
      return shell_result(OS_INVALID_ARGUMENT);
    }

  bytes = packet->bytes;
  length = packet->length;
  if (packet->delimiter == OS_UART_DELIMITER_CR)
    {
      if (length == 0 || bytes[length - 1] != '\r')
        {
          return shell_result(OS_IO_ERROR);
        }

      length--;
    }
  else if (packet->delimiter == OS_UART_DELIMITER_LF)
    {
      if (length == 0 || bytes[length - 1] != '\n')
        {
          return shell_result(OS_IO_ERROR);
        }

      length--;
    }
  else if (packet->delimiter == OS_UART_DELIMITER_CRLF)
    {
      if (length < 2 || bytes[length - 2] != '\r' ||
          bytes[length - 1] != '\n')
        {
          return shell_result(OS_IO_ERROR);
        }

      length -= 2;
    }
  else
    {
      return shell_result(OS_INVALID_ARGUMENT);
    }

  for (i = 0; i < length; )
    {
      while (i < length && (bytes[i] == ' ' || bytes[i] == '\t'))
        {
          i++;
        }

      if (i == length)
        {
          break;
        }

      if (count == invocation->argument_capacity)
        {
          invocation->argument_count = 0;
          return shell_result(OS_INVALID_ARGUMENT);
        }

      begin = i;
      while (i < length && bytes[i] != ' ' && bytes[i] != '\t')
        {
          i++;
        }

      invocation->arguments[count].bytes = bytes + begin;
      invocation->arguments[count].length = i - begin;
      invocation->arguments[count].reserved = 0;
      count++;
    }

  invocation->argument_count = count;
  return shell_result(OS_OK);
}

os_result os_shell_invocation_get_arguments(
    os_shell_invocation *invocation, const os_shell_argument **out,
    uint32_t *out_count)
{
  if (invocation == NULL || out == NULL || out_count == NULL ||
      atomic_read(&invocation->active) == 0)
    {
      return shell_result(OS_INVALID_ARGUMENT);
    }

  *out = invocation->arguments;
  *out_count = invocation->argument_count;
  return shell_result(OS_OK);
}

os_result os_shell_invocation_get_deadline(os_shell_invocation *invocation,
                                           os_deadline *out)
{
  if (invocation == NULL || out == NULL ||
      atomic_read(&invocation->active) == 0)
    {
      return shell_result(OS_INVALID_ARGUMENT);
    }

  *out = invocation->deadline;
  return shell_result(OS_OK);
}

os_result os_shell_invocation_is_cancelled(os_shell_invocation *invocation,
                                           uint32_t *out_cancelled)
{
  if (invocation == NULL || out_cancelled == NULL ||
      atomic_read(&invocation->active) == 0)
    {
      return shell_result(OS_INVALID_ARGUMENT);
    }

  *out_cancelled = atomic_read(&invocation->cancelled) != 0 ||
      (invocation->deadline.monotonic_ns != UINT64_MAX &&
       os_typed_now_ns() >= invocation->deadline.monotonic_ns);
  return shell_result(OS_OK);
}

os_result os_shell_reply_write(os_shell_invocation *invocation,
                                const uint8_t *bytes, uint32_t length,
                                uint32_t *out_written)
{
  uint32_t cancelled;
  os_result result;

  if (out_written == NULL)
    {
      return shell_result(OS_INVALID_ARGUMENT);
    }

  *out_written = 0;
  result = os_shell_invocation_is_cancelled(invocation, &cancelled);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (cancelled)
    {
      return shell_result(OS_CANCELLED);
    }

  return os_console_write(invocation->console, bytes, length,
                          invocation->deadline, out_written);
}
#endif
