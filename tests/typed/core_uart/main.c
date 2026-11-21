#include "host_compat.h"
#include "soft_uart_backend.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <nuttx/kmalloc.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/device_query.h>
#include <nuttx/typed/memory.h>
#include <nuttx/typed/namespace.h>
#include <nuttx/typed/request.h>
#include <nuttx/typed/resource.h>
#include <nuttx/typed/uart.h>
#include <generated/typed/typed_source_projection.h>
#include "../../../drivers/typed/core/internal.h"
#include "../../../fs/inode/fs_typed_namespace.h"

#define CHECK(test) do { if (!(test)) { \
  fprintf(stderr, "N1 FAIL line %d: %s\n", __LINE__, #test); return 1; \
} } while (0)

extern os_result os_generated_platform_boot(os_deadline deadline);
extern struct n1_soft_uart *n1_fixture_uart(void);
extern bool os_typed_in_dispatcher(void);
extern void os_typed_engine_notify(void);
extern os_result os_pin_validate_pair_options(
    const os_typed_pin_pair_view *pair, uint32_t bytes);
extern void n1_fixture_dma_set_idle(bool idle);
extern uint32_t n1_fixture_dma_reserve_count(void);
extern uint32_t n1_fixture_dma_release_count(void);

#define N1_DMA_GROUP 2u

static volatile LONG g_completion_count;
static volatile LONG g_dispatcher_seen;
static volatile LONG g_context_error;
static os_result g_completion_result;
static volatile LONG g_sync_probe_armed;
static HANDLE g_wait_started;
static HANDLE g_wait_continue;
static HANDLE g_terminal_entered;
static HANDLE g_terminal_continue;
static HANDLE g_final_entered;
static HANDLE g_final_continue;
static HANDLE g_barrier_waiting;
static volatile LONG g_engine_pending_code;
static volatile LONG g_engine_pending_flags;
static volatile LONG g_engine_future_code;
static volatile LONG g_engine_ready_code;
static volatile LONG g_engine_ready_armed;
static HANDLE g_engine_ready_done;
static os_request *g_engine_ready_request;

static os_deadline after_ms(uint32_t milliseconds);

void n1_probe_request_wait_blocking(void)
{
  if (InterlockedCompareExchange(&g_sync_probe_armed, 0, 0))
    {
      SetEvent(g_wait_started);
      if (WaitForSingleObject(g_wait_continue, 3000) != WAIT_OBJECT_0)
        {
          abort();
        }
    }
}

void n1_probe_terminal_before_changed_post(void)
{
  if (InterlockedCompareExchange(&g_sync_probe_armed, 0, 0))
    {
      SetEvent(g_terminal_entered);
      if (WaitForSingleObject(g_terminal_continue, 3000) != WAIT_OBJECT_0)
        {
          abort();
        }
    }
}

void n1_probe_engine_before_final_unpin(os_request *request)
{
  if (InterlockedCompareExchange(&g_sync_probe_armed, 0, 0) &&
      WaitForSingleObject(g_terminal_entered, 0) == WAIT_OBJECT_0)
    {
      os_result pending = os_request_wait_callbacks(request,
                                                    (os_deadline){0});
      os_result future = os_request_wait_callbacks(
          request, (os_deadline){UINT64_MAX});
      InterlockedExchange(&g_engine_pending_code, (LONG)pending.code);
      InterlockedExchange(&g_engine_pending_flags, (LONG)pending.flags);
      InterlockedExchange(&g_engine_future_code, (LONG)future.code);
      SetEvent(g_final_entered);
      if (WaitForSingleObject(g_final_continue, 3000) != WAIT_OBJECT_0)
        {
          abort();
        }
    }
}

void n1_probe_engine_ready_query(void)
{
  if (InterlockedCompareExchange(&g_engine_ready_armed, 0, 1) == 1)
    {
      os_result ready = os_request_wait_callbacks(
          g_engine_ready_request, (os_deadline){0});
      InterlockedExchange(&g_engine_ready_code, (LONG)ready.code);
      SetEvent(g_engine_ready_done);
    }
}

void n1_probe_release_wait_registered(void)
{
  if (InterlockedCompareExchange(&g_sync_probe_armed, 0, 0))
    {
      SetEvent(g_barrier_waiting);
    }
}

void n1_probe_sync_timeout_observed(void)
{
  /* This terminal-first probe does not arm the UART timeout branch. */
}

struct callback_context
{
  volatile LONG live;
};

static os_deadline after_ms(uint32_t milliseconds)
{
  struct timespec now;
  os_deadline deadline = { UINT64_MAX };
  if (clock_gettime(CLOCK_MONOTONIC, &now) == 0)
    {
      deadline.monotonic_ns = (uint64_t)now.tv_sec * UINT64_C(1000000000) +
          (uint64_t)now.tv_nsec + (uint64_t)milliseconds * UINT64_C(1000000);
    }

  return deadline;
}

static void completion(void *context, os_request_id id,
                       const os_uart_progress *progress)
{
  struct callback_context *owned = context;
  (void)id;
  if (owned == NULL || InterlockedCompareExchange(&owned->live, 0, 0) != 1)
    {
      InterlockedExchange(&g_context_error, 1);
    }

  g_completion_result = progress->completion.result;
  if (os_typed_in_dispatcher())
    {
      InterlockedExchange(&g_dispatcher_seen, 1);
    }

  InterlockedIncrement(&g_completion_count);
}

static bool wait_tx_active(struct n1_soft_uart *uart)
{
  uint32_t i;
  for (i = 0; i < 2000; i++)
    {
      bool active;
      AcquireSRWLockShared(&uart->lock);
      active = uart->tx_active != 0;
      ReleaseSRWLockShared(&uart->lock);
      if (active)
        {
          return true;
        }

      Sleep(1);
    }

  return false;
}

static int check_pin_pair_validator(void)
{
  os_pin_setting pin = { .pin_id = 1u, .function_id = 1u,
                         .drive = OS_PIN_DRIVE_PUSH_PULL };
  os_typed_pin_pair_view pair = { 0 };
  pair.active.abi.abi_size = sizeof(pair.active);
  pair.active.abi.abi_major = 1u;
  pair.active.resource_id = 1u;
  pair.active.state = OS_PIN_STATE_ACTIVE;
  pair.active.pins = &pin;
  pair.active.pin_count = 1u;
  CHECK(os_pin_validate_pair_options(&pair, sizeof(pair)).code == OS_OK);
  pair.has_sleep = 1u;
  CHECK(os_pin_validate_pair_options(&pair, sizeof(pair)).code ==
        OS_INVALID_ARGUMENT);
  pair.has_sleep = 0u;
  pair.sleep.state = OS_PIN_STATE_SLEEP;
  CHECK(os_pin_validate_pair_options(&pair, sizeof(pair)).code ==
        OS_INVALID_ARGUMENT);
  return 0;
}

static int check_dma_route_group(os_epoch epoch)
{
  os_resource_claim claim =
  {
    .abi = { sizeof(os_resource_claim), 1u, 0u },
    .consumer = 1u,
    .epoch = epoch,
    .resource = { OS_RESOURCE_DMA_ROUTE, N1_DMA_GROUP },
    .use = OS_RESOURCE_USE_RUN
  };
  os_resource_group_description description =
  {
    .abi = { sizeof(os_resource_group_description), 1u, 0u },
    .claims = &claim,
    .claim_count = 1u
  };
  os_resource_group *group = NULL;
  os_resource_group *second = NULL;
  os_dma_channel_info info =
  {
    .abi = { sizeof(os_dma_channel_info), 1u, 0u }
  };

  CHECK(epoch != 0u);
  CHECK(os_resource_group_acquire(&description, after_ms(2000),
                                  &group).code == OS_OK);
  CHECK(group != NULL && n1_fixture_dma_reserve_count() == 1u);
  CHECK(os_dma_resource_group_get_channel(group, N1_DMA_GROUP,
                                          &info).code == OS_OK);
  CHECK(info.abi.abi_size == sizeof(info) && info.abi.abi_major == 1u &&
        info.epoch == epoch && info.channel_group == N1_DMA_GROUP &&
        info.channel_id == 3u && info.master_id == 2u &&
        info.path_id == 17u && info.route_id == 41u &&
        info.reservation_id == 0u);
  CHECK(os_dma_resource_group_get_channel(group, N1_DMA_GROUP + 1u,
                                          &info).code == OS_NOT_FOUND);
  info.abi.abi_size = 0u;
  CHECK(os_dma_resource_group_get_channel(group, N1_DMA_GROUP,
                                          &info).code == OS_INVALID_ARGUMENT);
  info.abi.abi_size = sizeof(info);
  info.abi.abi_major = 1u;
  CHECK(os_resource_group_acquire(&description, after_ms(2000),
                                  &second).code == OS_BUSY);
  CHECK(second == NULL && n1_fixture_dma_reserve_count() == 1u);

  CHECK(os_resource_group_release(group).code == OS_BUSY);
  CHECK(n1_fixture_dma_release_count() == 0u);
  CHECK(os_dma_resource_group_get_channel(group, N1_DMA_GROUP,
                                          &info).code == OS_OK);
  n1_fixture_dma_set_idle(true);
  CHECK(os_resource_group_release(group).code == OS_OK);
  CHECK(n1_fixture_dma_release_count() == 1u);
  CHECK(os_dma_resource_group_get_channel(group, N1_DMA_GROUP,
                                          &info).code == OS_INVALID_CONTEXT);

  claim.epoch = epoch + 1u;
  CHECK(os_resource_group_acquire(&description, after_ms(2000),
                                  &second).code == OS_INVALID_ARGUMENT);
  CHECK(second == NULL && n1_fixture_dma_reserve_count() == 1u);
  claim.epoch = epoch;
  claim.resource.id = N1_DMA_GROUP + 1u;
  CHECK(os_resource_group_acquire(&description, after_ms(2000),
                                  &second).code == OS_UNAVAILABLE);
  CHECK(second == NULL && n1_fixture_dma_reserve_count() == 1u);
  return 0;
}

struct send_call
{
  os_uart_session *uart;
  uint32_t deadline_ms;
  os_result status;
  os_uart_progress progress;
};

static DWORD WINAPI send_thread(LPVOID context)
{
  struct send_call *call = context;
  static const uint8_t bytes[] = { 'S', 'Y', 'N', 'C' };
  memset(&call->progress, 0, sizeof(call->progress));
  call->progress.completion.abi.abi_size =
      sizeof(call->progress);
  call->progress.completion.abi.abi_major = 1u;
  call->status = os_uart_send(call->uart, bytes, sizeof(bytes),
                              after_ms(call->deadline_ms), &call->progress);
  return 0;
}

int main(void)
{
  struct n1_soft_uart *backend;
  os_namespace_enum_options enum_options = { 0 };
  os_namespace_entry entry = { 0 };
  os_device_open_options open_options = { 0 };
  os_submit_options submit_options = { 0 };
  os_request_result base = { 0 };
  os_uart_rx_view rx_view = { 0 };
  os_namespace_enum *cursor = NULL;
  os_unknown *unknown = NULL;
  os_unknown *second = NULL;
  os_uart_session *uart = NULL;
  os_interface_ref *interface_view = NULL;
  os_uart_rx_lease *lease = NULL;
  os_request *request = NULL;
  os_request *rejected = (os_request *)(uintptr_t)1;
  os_session_id unknown_id = 0;
  os_session_id uart_id = 0;
  uint32_t has_entry;
  uint32_t seen_device = 0;
  uint32_t seen_alias = 0;
  uint8_t borrowed[] = { 'B', 'O', 'R', 'R', 'O', 'W' };
  uint8_t copied[] = { 'C', 'O', 'P', 'Y' };
  static const uint8_t packet[] = { 'P', 'S', '\r' };
  struct send_call send = { 0 };
  struct callback_context callback_context = { 1 };
  HANDLE sender;
  os_result result;
  void *internal_alloc;

  printf("N1 BUILD_ID %s %s\n", __DATE__, __TIME__);
  CHECK(check_pin_pair_validator() == 0);
  CHECK(os_typed_namespace_claim_begin("/missing/device") == -EINVAL);
  internal_alloc = kmm_malloc(32u);
  CHECK(internal_alloc != NULL);
  memset(internal_alloc, 0x5a, 32u);
  kmm_free(internal_alloc);
  result = os_generated_platform_boot(after_ms(2000));
  if (result.code != OS_OK)
    {
      fprintf(stderr, "N1 boot result: code=%u domain=%u detail=%u\n",
              result.code, result.domain, result.detail);
    }
  CHECK(result.code == OS_OK);
  CHECK(check_dma_route_group(os_typed_registry_published_epoch()) == 0);
  backend = n1_fixture_uart();
  CHECK(backend != NULL);

  enum_options.abi.abi_size = sizeof(enum_options);
  enum_options.abi.abi_major = 1u;
  enum_options.maximum_entries = 8u;
  CHECK(os_namespace_open_enum("/dev", &enum_options, &cursor).code == OS_OK);
  entry.abi.abi_size = sizeof(entry);
  entry.abi.abi_major = 1u;
  for (;;)
    {
      CHECK(os_namespace_read_next(cursor, &entry, &has_entry).code == OS_OK);
      if (!has_entry)
        {
          break;
        }

      if (strcmp(entry.path, "/dev/uart-test") == 0)
        {
          CHECK(entry.device_id == 1u && entry.generation == 1u);
          seen_device++;
        }
      else if (strcmp(entry.path, "/dev/console-test") == 0)
        {
          CHECK(entry.device_id == 1u && entry.generation == 1u);
          seen_alias++;
        }
    }

  CHECK(seen_device == 1u && seen_alias == 1u);
  CHECK(os_namespace_close_enum(cursor).code == OS_OK);
  CHECK(os_namespace_enum_release(cursor).code == OS_OK);

  open_options.abi.abi_size = sizeof(open_options);
  open_options.abi.abi_major = 1u;
  open_options.deadline.monotonic_ns = UINT64_MAX;
  result = os_device_open("/dev/uart-test", &open_options, &unknown);
  if (result.code != OS_OK)
    {
      fprintf(stderr, "N1 GenericOpen failed: %u/%u/%u\n",
              result.code, result.domain, result.detail);
    }
  CHECK(result.code == OS_OK);
  CHECK(os_unknown_query_uart(unknown, &uart).code == OS_OK);
  CHECK(os_unknown_get_session_id(unknown, &unknown_id).code == OS_OK);
  CHECK(os_unknown_query_interface(unknown, &OS_INTERFACE_UART, 1u, 0u,
                                   &interface_view).code == OS_OK);
  CHECK(os_interface_ref_get_session_id(interface_view, &uart_id).code == OS_OK);
  CHECK(unknown_id != 0 && unknown_id == uart_id);
  CHECK(os_interface_ref_release(interface_view).code == OS_OK);
  CHECK(os_typed_namespace_claim_begin("/dev/uart-test/child") == -ENOTDIR);
  result = os_device_open("/dev/console-test", &open_options, &second);
  if (result.code != OS_BUSY || second != NULL)
    {
      fprintf(stderr, "N1 alias Open: %u/%u/%u handle=%p\n",
              result.code, result.domain, result.detail, (void *)second);
    }
  CHECK(result.code == OS_BUSY && second == NULL);

  submit_options.abi.abi_size = sizeof(submit_options);
  submit_options.abi.abi_major = 1u;
  submit_options.deadline.monotonic_ns = UINT64_MAX;
  submit_options.buffer_policy = OS_BUFFER_BORROW;
  CHECK(os_uart_submit(uart, NULL, 0u, &submit_options,
                       completion, &callback_context, &rejected).code ==
        OS_INVALID_ARGUMENT);
  CHECK(rejected == NULL &&
        InterlockedCompareExchange(&g_completion_count, 0, 0) == 0);
  CHECK(os_uart_submit(uart, borrowed, sizeof(borrowed), &submit_options,
                       completion, &callback_context, &request).code == OS_OK);
  CHECK(wait_tx_active(backend));
  base.completion.abi.abi_size = sizeof(base);
  base.completion.abi.abi_major = 1u;
  result = os_request_wait(request, after_ms(10), &base);
  if (result.code != OS_TIMEOUT)
    {
      fprintf(stderr, "N1 pre-TC wait: %u/%u/%u\n",
              result.code, result.domain, result.detail);
    }
  CHECK(result.code == OS_TIMEOUT);
  CHECK(InterlockedCompareExchange(&g_completion_count, 0, 0) == 0);
  CHECK(n1_soft_uart_finish_tx(backend).code == OS_OK);
  CHECK(os_request_wait(request, after_ms(2000), &base).code == OS_OK);
  CHECK(base.completion.result.code == OS_OK);
  CHECK(os_request_wait_callbacks(request, after_ms(2000)).code == OS_OK);
  CHECK(InterlockedCompareExchange(&g_completion_count, 0, 0) == 1);
  CHECK(InterlockedCompareExchange(&g_dispatcher_seen, 0, 0) == 1);
  CHECK(backend->tx_capture_length == sizeof(borrowed) &&
        memcmp(backend->tx_capture, borrowed, sizeof(borrowed)) == 0);
  CHECK(os_request_release(request).code == OS_OK);
  request = NULL;

  submit_options.buffer_policy = OS_BUFFER_COPY_TX;
  CHECK(os_uart_submit(uart, copied, sizeof(copied), &submit_options,
                       completion, &callback_context, &request).code == OS_OK);
  copied[0] = 'X';
  CHECK(wait_tx_active(backend));
  CHECK(n1_soft_uart_finish_tx(backend).code == OS_OK);
  CHECK(os_request_wait(request, after_ms(2000), &base).code == OS_OK);
  CHECK(os_request_wait_callbacks(request, after_ms(2000)).code == OS_OK);
  CHECK(backend->tx_capture_length == sizeof(copied) &&
        memcmp(backend->tx_capture, "COPY", sizeof(copied)) == 0);
  g_engine_ready_done = CreateEventW(NULL, TRUE, FALSE, NULL);
  CHECK(g_engine_ready_done != NULL);
  InterlockedExchange(&g_engine_ready_code, -1);
  g_engine_ready_request = request;
  InterlockedExchange(&g_engine_ready_armed, 1);
  os_typed_engine_notify();
  CHECK(WaitForSingleObject(g_engine_ready_done, 2000) == WAIT_OBJECT_0);
  CHECK(InterlockedCompareExchange(&g_engine_ready_code, 0, 0) == OS_OK);
  g_engine_ready_request = NULL;
  CloseHandle(g_engine_ready_done);
  result = os_request_release(request);
  printf("N1 COPY_TX Release: code=%u domain=%u detail=%u\n",
         result.code, result.domain, result.detail);
  CHECK(result.code == OS_OK);
  request = NULL;

  send.uart = uart;
  send.deadline_ms = 50u;
  g_wait_started = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_wait_continue = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_terminal_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_terminal_continue = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_final_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_final_continue = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_barrier_waiting = CreateEventW(NULL, TRUE, FALSE, NULL);
  CHECK(g_wait_started != NULL && g_wait_continue != NULL &&
        g_terminal_entered != NULL && g_terminal_continue != NULL &&
        g_final_entered != NULL && g_final_continue != NULL &&
        g_barrier_waiting != NULL);
  InterlockedExchange(&g_engine_pending_code, -1);
  InterlockedExchange(&g_engine_pending_flags, -1);
  InterlockedExchange(&g_engine_future_code, -1);
  InterlockedExchange(&g_sync_probe_armed, 1);
  sender = CreateThread(NULL, 0, send_thread, &send, 0, NULL);
  CHECK(sender != NULL && wait_tx_active(backend));
  CHECK(WaitForSingleObject(g_wait_started, 2000) == WAIT_OBJECT_0);
  CHECK(n1_soft_uart_finish_tx(backend).code == OS_OK);
  CHECK(WaitForSingleObject(g_terminal_entered, 2000) == WAIT_OBJECT_0);
  CHECK(SetEvent(g_wait_continue));
  CHECK(WaitForSingleObject(g_barrier_waiting, 2000) == WAIT_OBJECT_0);
  CHECK(WaitForSingleObject(sender, 0) == WAIT_TIMEOUT);
  SetEvent(g_terminal_continue);
  CHECK(WaitForSingleObject(g_final_entered, 2000) == WAIT_OBJECT_0);
  CHECK(InterlockedCompareExchange(&g_engine_pending_code, 0, 0) == OS_TIMEOUT);
  CHECK(InterlockedCompareExchange(&g_engine_pending_flags, 0, 0) == 0);
  CHECK(InterlockedCompareExchange(&g_engine_future_code, 0, 0) ==
        OS_INVALID_CONTEXT);
  CHECK(WaitForSingleObject(sender, 0) == WAIT_TIMEOUT);
  SetEvent(g_final_continue);
  CHECK(WaitForSingleObject(sender, 2000) == WAIT_OBJECT_0);
  CloseHandle(sender);
  InterlockedExchange(&g_sync_probe_armed, 0);
  CloseHandle(g_wait_started);
  CloseHandle(g_wait_continue);
  CloseHandle(g_terminal_entered);
  CloseHandle(g_terminal_continue);
  CloseHandle(g_final_entered);
  CloseHandle(g_final_continue);
  CloseHandle(g_barrier_waiting);
  CHECK(send.status.code == OS_OK && send.progress.line_complete == 1u);

  send.deadline_ms = 2000u;
  sender = CreateThread(NULL, 0, send_thread, &send, 0, NULL);
  CHECK(sender != NULL && wait_tx_active(backend));
  CHECK(n1_soft_uart_finish_tx(backend).code == OS_OK);
  CHECK(WaitForSingleObject(sender, 2000) == WAIT_OBJECT_0);
  CloseHandle(sender);
  CHECK(send.status.code == OS_OK && send.progress.line_complete == 1u);

  CHECK(n1_soft_uart_produce(backend, packet, sizeof(packet)).code == OS_OK);
  CHECK(os_uart_receive(uart, after_ms(2000), &lease).code == OS_OK);
  rx_view.abi.abi_size = sizeof(rx_view);
  rx_view.abi.abi_major = 1u;
  CHECK(os_uart_rx_get_view(lease, &rx_view).code == OS_OK);
  CHECK(rx_view.length == sizeof(packet) &&
        memcmp(rx_view.bytes, packet, sizeof(packet)) == 0 &&
        rx_view.delivery_mode == OS_UART_RX_DELIMITED_PACKET &&
        (rx_view.flags & OS_UART_RX_PACKET_COMPLETE) != 0);

  submit_options.buffer_policy = OS_BUFFER_BORROW;
  CHECK(os_uart_submit(uart, borrowed, sizeof(borrowed), &submit_options,
                       completion, &callback_context, &request).code == OS_OK);
  CHECK(wait_tx_active(backend));
  CHECK(os_request_cancel(request).code == OS_OK);
  CHECK(os_request_wait(request, after_ms(10), &base).code == OS_TIMEOUT);
  CHECK(os_device_close(unknown, after_ms(10)).code == OS_TIMEOUT);
  CHECK(backend->tx_stop_requested != 0 && backend->rx_stop_requested != 0);
  CHECK(n1_soft_uart_finish_tx(backend).code == OS_OK);
  CHECK(n1_soft_uart_finish_rx_stop(backend).code == OS_OK);
  CHECK(os_request_wait(request, after_ms(2000), &base).code == OS_OK);
  CHECK(base.completion.result.code == OS_CANCELLED);
  CHECK(os_request_wait_callbacks(request, after_ms(2000)).code == OS_OK);
  CHECK(os_request_release(request).code == OS_OK);
  CHECK(os_device_close(unknown, after_ms(10)).code == OS_TIMEOUT);
  CHECK(os_uart_release_rx(lease).code == OS_OK);
  CHECK(os_device_close(unknown, after_ms(2000)).code == OS_OK);
  CHECK(InterlockedCompareExchange(&g_context_error, 0, 0) == 0);
  CHECK(InterlockedCompareExchange(&g_completion_count, 0, 0) == 3);
  InterlockedExchange(&callback_context.live, 0);
  CHECK(os_uart_release(uart).code == OS_OK);
  CHECK(os_unknown_release(unknown).code == OS_OK);

  printf("N1 hosted Core+UART PASS; MCU stack/board/VFS NOT_TESTED\n");
  return 0;
}
