#include "../core_uart/host_compat.h"
#include "soft_spi_backend.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/device_query.h>
#include <nuttx/typed/request.h>
#include <nuttx/typed/spi.h>
#include "../../../drivers/typed/config/internal.h"
#include "../../../drivers/typed/core/publication_internal.h"
#include "../../../drivers/typed/core/registry_epoch.h"
#include "../../../drivers/typed/platform/memory_internal.h"

#define CHECK(test) do { if (!(test)) { \
  fprintf(stderr, "N-SPI FAIL line %d: %s\n", __LINE__, #test); return 1; \
} } while (0)

extern os_result os_generated_platform_boot(os_deadline deadline);
extern const os_platform_description *const os_generated_platform_description;
extern struct nspi_soft_spi *nspi_fixture_spi(void);
extern os_result nspi_fixture_config(os_spi_session *owner,
                                     os_spi_config *out);
extern bool os_typed_in_dispatcher(void);

void n1_probe_request_wait_blocking(void) {}
void n1_probe_terminal_before_changed_post(void) {}
void n1_probe_engine_before_final_unpin(os_request *request)
{
  (void)request;
}
void n1_probe_engine_ready_query(void) {}
void n1_probe_release_wait_registered(void) {}
void n1_probe_sync_timeout_observed(void) {}

static volatile LONG g_callbacks;
static volatile LONG g_callback_context_error;
static volatile LONG g_pause_config;
static HANDLE g_config_entered;
static HANDLE g_config_continue;
static volatile LONG g_publish_on_admit;
static volatile LONG g_publish_code;
static os_epoch g_publish_epoch;
static os_result g_completion_result;

void nspi_probe_config_before_control(os_descriptor_id descriptor,
                                      const os_spi_config *config)
{
  if (descriptor == 2u && config->mode == OS_SPI_MODE_1 &&
      InterlockedCompareExchange(&g_pause_config, 0, 1) == 1)
    {
      SetEvent(g_config_entered);
      if (WaitForSingleObject(g_config_continue, 3000) != WAIT_OBJECT_0)
        {
          abort();
        }
    }
}

struct config_call
{
  os_spi_session *owner;
  os_spi_config config;
  os_result result;
};

static DWORD WINAPI configure_thread(LPVOID context)
{
  struct config_call *call = context;
  call->result = os_spi_configure(call->owner, &call->config);
  return 0;
}

void nspi_probe_before_admit(os_epoch selected_epoch)
{
  os_typed_publication_frame *frame;
  os_platform_report *candidate = NULL;
  os_registry_publication_result publication = { 0 };
  os_result result;
  if (InterlockedCompareExchange(&g_publish_on_admit, 0, 1) != 1)
    {
      return;
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code == OS_OK)
    {
      result = os_typed_platform_actual_candidate_collect(
          os_typed_publication_snapshot(frame), &candidate);
      os_typed_publication_release(frame);
    }

  if (result.code == OS_OK)
    {
      publication.abi.abi_size = sizeof(publication);
      publication.abi.abi_major = 1u;
      result = os_typed_registry_device_state_publish(selected_epoch, 3u,
          OS_DEVICE_STATE_READY,
          (os_result){ OS_OK, OS_DOMAIN_PLATFORM, 0, 0 },
          candidate, &publication);
      if (result.code == OS_OK)
        {
          g_publish_epoch = publication.effective_epoch;
        }
      else
        {
          os_device_id affected = 3u;
          os_result aborted = os_typed_registry_private_abort(
              selected_epoch, &affected, 1u, true);
          if (aborted.code != OS_OK && aborted.code != OS_INVALID_CONTEXT)
            {
              result = aborted;
            }
        }
    }

  if (candidate != NULL)
    {
      os_platform_report_release(candidate);
    }

  InterlockedExchange(&g_publish_code, (LONG)result.code);
}

static os_deadline after_ms(uint32_t milliseconds)
{
  struct timespec now;
  os_deadline deadline = { UINT64_MAX };
  if (clock_gettime(CLOCK_MONOTONIC, &now) == 0)
    {
      deadline.monotonic_ns = (uint64_t)now.tv_sec * UINT64_C(1000000000) +
          (uint64_t)now.tv_nsec +
          (uint64_t)milliseconds * UINT64_C(1000000);
    }

  return deadline;
}

static void completion(void *context, os_request_id marker,
                       const os_spi_progress *progress)
{
  (void)marker;
  if (context == NULL || !os_typed_in_dispatcher())
    {
      InterlockedExchange(&g_callback_context_error, 1);
    }

  g_completion_result = progress->completion.result;
  InterlockedIncrement(&g_callbacks);
}

static bool wait_active(struct nspi_soft_spi *spi)
{
  uint32_t i;
  for (i = 0; i < 2000u; i++)
    {
      uint32_t active;
      AcquireSRWLockShared(&spi->lock);
      active = spi->active;
      ReleaseSRWLockShared(&spi->lock);
      if (active)
        {
          return true;
        }

      Sleep(1);
    }

  return false;
}

static bool wait_stopped(struct nspi_soft_spi *spi)
{
  uint32_t i;
  for (i = 0; i < 2000u; i++)
    {
      uint32_t stopped;
      AcquireSRWLockShared(&spi->lock);
      stopped = spi->stop_requested;
      ReleaseSRWLockShared(&spi->lock);
      if (stopped)
        {
          return true;
        }

      Sleep(1);
    }

  return false;
}

static int check_wrong_parent(void)
{
  const os_platform_description *source = os_generated_platform_description;
  uint8_t *bytes = malloc(source->total_size);
  os_platform_description *copy;
  os_platform_default *defaults;
  os_platform_snapshot *snapshot = NULL;
  const os_spi_target_connection *connection = NULL;
  os_result result;
  uint32_t i;
  CHECK(bytes != NULL);
  memcpy(bytes, source, source->total_size);
  copy = (os_platform_description *)bytes;
  defaults = (os_platform_default *)(bytes + copy->defaults.offset);
  for (i = 0; i < copy->defaults.count; i++)
    {
      if (defaults[i].device_id == 2u &&
          defaults[i].option_binding_id == OS_BINDING_SPI_TARGET)
        {
          os_spi_target_connection *wire =
              (os_spi_target_connection *)(bytes + defaults[i].option_offset);
          wire->controller_device_id = 99u;
          break;
        }
    }

  CHECK(i < copy->defaults.count);
  result = os_platform_description_load_static(copy, copy->total_size,
                                                &snapshot);
  if (result.code == OS_OK)
    {
      CHECK(os_typed_snapshot_spi_target_connection_get(snapshot, 2u,
              &connection).code == OS_CONFIG_CONFLICT);
      CHECK(connection == NULL);
      CHECK(os_platform_snapshot_release(snapshot).code == OS_OK);
    }

  free(bytes);
  return 0;
}

int main(void)
{
  struct nspi_soft_spi *backend;
  os_device_open_options generic = { 0 };
  os_device_info target_b_info = { 0 };
  os_spi_open_options owner_options = { 0 };
  os_spi_open_options shared_options = { 0 };
  os_submit_options submit_options = { 0 };
  os_spi_state state = { 0 };
  os_spi_config config = { 0 };
  os_spi_config config_b = { 0 };
  os_spi_config recovery_a = { 0 };
  os_spi_config fault_config = { 0 };
  os_spi_target_connection connection = { 0 };
  os_spi_progress progress = { 0 };
  os_request_result base = { 0 };
  os_unknown *controller = NULL;
  os_spi_session *controller_view = NULL;
  os_spi_session *controller_rejected =
      (os_spi_session *)(uintptr_t)1;
  os_spi_session *owner_a = NULL;
  os_spi_session *shared_a = NULL;
  os_spi_session *owner_b = NULL;
  os_request *request = NULL;
  os_request *rejected = (os_request *)(uintptr_t)1;
  uint8_t tx_a[] = { 0x9fu, 0x00u };
  uint8_t tx_b[] = { 0x55u, 0xaau, 0x31u };
  uint8_t rx_a[sizeof(tx_a)] = { 0 };
  uint8_t rx_b[sizeof(tx_b)] = { 0 };
  os_spi_segment segments[2] =
  {
    { .abi = { sizeof(os_spi_segment), 1u, 0u },
      .tx = tx_a, .rx = rx_a, .word_count = sizeof(tx_a) },
    { .abi = { sizeof(os_spi_segment), 1u, 0u },
      .tx = tx_b, .rx = rx_b, .word_count = sizeof(tx_b) }
  };
  os_spi_transaction transaction =
  {
    .abi = { sizeof(os_spi_transaction), 1u, 0u },
    .segments = segments, .segment_count = 2u
  };
  os_result result;
  struct config_call race = { 0 };
  HANDLE config_worker;
  uint32_t hardware_mode;
  uint32_t hardware_frequency;
  uint32_t describe_before;
  uint32_t shutdown_before;
  bool controller_open_untouched;
  os_epoch epoch;
  uint32_t callback_context = 1u;

  printf("N-SPI BUILD_ID %s %s\n", __DATE__, __TIME__);
  CHECK(check_wrong_parent() == 0);
  CHECK(os_generated_platform_boot(after_ms(3000)).code == OS_OK);
  backend = nspi_fixture_spi();
  epoch = os_typed_registry_published_epoch();
  CHECK(epoch != 0);
  target_b_info.abi.abi_size = sizeof(target_b_info);
  target_b_info.abi.abi_major = 1u;
  CHECK(os_device_get_info(3u, 1u, &target_b_info).code == OS_OK);
  fprintf(stderr, "SPI target B boot state=%u epoch=%llu\n",
          target_b_info.state,
          (unsigned long long)target_b_info.configuration_epoch);

  connection.abi.abi_size = sizeof(connection);
  connection.abi.abi_major = 1u;
  connection.chip_select_id = 99u;
  CHECK(os_typed_spi_target_get(2u, epoch + 1u, &connection).code ==
        OS_REMOVED);
  CHECK(connection.chip_select_id == 99u);
  CHECK(os_typed_spi_target_get(1u, epoch, &connection).code != OS_OK);
  CHECK(os_typed_spi_target_get(2u, epoch, &connection).code == OS_OK);
  CHECK(connection.controller_device_id == 1u &&
        connection.chip_select_id == 11u);

  generic.abi.abi_size = sizeof(generic);
  generic.abi.abi_major = 1u;
  generic.deadline.monotonic_ns = UINT64_MAX;
  CHECK(os_device_open("/dev/spi0", &generic, &controller).code == OS_OK);
  CHECK(os_unknown_query_spi(controller, &controller_view).code ==
        OS_TYPE_MISMATCH);
  CHECK(controller_view == NULL);

  owner_options.abi.abi_size = sizeof(owner_options);
  owner_options.abi.abi_major = 1u;
  owner_options.flags = OS_OPEN_CONFIG_OWNER | OS_OPEN_SHARED;
  shared_options.abi.abi_size = sizeof(shared_options);
  shared_options.abi.abi_major = 1u;
  shared_options.flags = OS_OPEN_SHARED;
  AcquireSRWLockShared(&backend->lock);
  describe_before = backend->describe_calls;
  shutdown_before = backend->shutdown_calls;
  ReleaseSRWLockShared(&backend->lock);
  CHECK(os_spi_open("/dev/spi0", &shared_options,
                    &controller_rejected).code == OS_TYPE_MISMATCH);
  CHECK(controller_rejected == NULL);
  AcquireSRWLockShared(&backend->lock);
  controller_open_untouched = backend->describe_calls == describe_before &&
                              backend->shutdown_calls == shutdown_before;
  ReleaseSRWLockShared(&backend->lock);
  CHECK(controller_open_untouched);
  CHECK(os_spi_open("/dev/spi-target-a", &owner_options, &owner_a).code ==
        OS_OK);
  state.abi.abi_size = sizeof(state);
  state.abi.abi_major = 1u;
  CHECK(os_spi_get_state(owner_a, &state).code == OS_OK);
  CHECK(state.state == OS_SPI_STATE_STOPPED);

  submit_options.abi.abi_size = sizeof(submit_options);
  submit_options.abi.abi_major = 1u;
  submit_options.deadline.monotonic_ns = UINT64_MAX;
  submit_options.buffer_policy = OS_BUFFER_BORROW;
  CHECK(os_spi_submit(owner_a, &transaction, &submit_options, completion,
                      &callback_context, &rejected).code == OS_UNAVAILABLE);
  CHECK(rejected == NULL && backend->cs_asserts == 0 && g_callbacks == 0);
  CHECK(nspi_fixture_config(owner_a, &config).code == OS_OK);
  CHECK(config.frequency_hz == 1000000u &&
        config.rate_goal_kind == OS_RATE_GOAL_EXACT);
  CHECK(os_spi_configure(owner_a, &config).code == OS_OK);
  CHECK(os_spi_get_state(owner_a, &state).code == OS_OK);
  CHECK(state.state == OS_SPI_STATE_READY && state.frequency_valid == 1u &&
        state.configured_frequency_hz == 1000000u);

  g_config_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_config_continue = CreateEventW(NULL, TRUE, FALSE, NULL);
  CHECK(g_config_entered != NULL && g_config_continue != NULL);
  race.owner = owner_a;
  race.config = config;
  race.config.mode = OS_SPI_MODE_1;
  InterlockedExchange(&g_pause_config, 1);
  config_worker = CreateThread(NULL, 0, configure_thread, &race, 0, NULL);
  CHECK(config_worker != NULL);
  CHECK(WaitForSingleObject(g_config_entered, 2000) == WAIT_OBJECT_0);
  config_b = config;
  config_b.frequency_hz = 2000000u;
  config_b.rate_goal_kind = OS_RATE_GOAL_CEILING;
  config_b.mode = OS_SPI_MODE_3;
  CHECK(os_spi_configure(owner_a, &config_b).code == OS_OK);
  AcquireSRWLockExclusive(&backend->lock);
  backend->fault_mode1_once = 1u;
  ReleaseSRWLockExclusive(&backend->lock);
  SetEvent(g_config_continue);
  CHECK(WaitForSingleObject(config_worker, 2000) == WAIT_OBJECT_0);
  CloseHandle(config_worker);
  CloseHandle(g_config_entered);
  CloseHandle(g_config_continue);
  CHECK(race.result.code == OS_CONFIG_CONFLICT);
  CHECK(os_spi_get_state(owner_a, &state).code == OS_OK);
  AcquireSRWLockShared(&backend->lock);
  hardware_mode = backend->hardware_line.mode;
  hardware_frequency = backend->hardware_line.frequency_hz;
  ReleaseSRWLockShared(&backend->lock);
  CHECK(state.state == OS_SPI_STATE_READY &&
        state.configured_frequency_hz == 1500000u &&
        hardware_mode == OS_SPI_MODE_3 &&
        hardware_frequency == 1500000u);
  CHECK(os_spi_configure(owner_a, &config).code == OS_OK);
  CHECK(os_spi_open("/dev/spi-target-a", &shared_options, &shared_a).code ==
        OS_OK);

  segments[0].word_count = 0u;
  rejected = (os_request *)(uintptr_t)1;
  CHECK(os_spi_submit(shared_a, &transaction, &submit_options, completion,
                      &callback_context, &rejected).code ==
        OS_INVALID_ARGUMENT);
  CHECK(rejected == NULL && g_callbacks == 0 && backend->cs_asserts == 0);
  segments[0].word_count = sizeof(tx_a);

  CHECK(os_spi_submit(shared_a, &transaction, &submit_options, completion,
                      &callback_context, &request).code == OS_OK);
  base.completion.abi.abi_size = sizeof(base);
  base.completion.abi.abi_major = 1u;
  CHECK(os_request_wait(request, after_ms(2000), &base).code == OS_OK);
  progress.completion.abi.abi_size = sizeof(progress);
  progress.completion.abi.abi_major = 1u;
  CHECK(os_spi_request_get_result(request, &progress).code == OS_OK);
  CHECK(progress.completion.result.code == OS_OK &&
        progress.completed_segments == 2u);
  CHECK(os_request_wait_callbacks(request, after_ms(2000)).code == OS_OK);
  CHECK(os_request_release(request).code == OS_OK);
  request = NULL;
  CHECK(g_callbacks == 1 && g_completion_result.code == OS_OK &&
        g_callback_context_error == 0);
  CHECK(memcmp(tx_a, rx_a, sizeof(tx_a)) == 0 &&
        memcmp(tx_b, rx_b, sizeof(tx_b)) == 0);
  CHECK(backend->cs_asserts == 1u && backend->cs_releases == 1u &&
        backend->segment_count == 2u && backend->last_cs == 11u &&
        backend->last_epoch == epoch && backend->engine_starts == 1u);

  g_publish_code = -1;
  g_publish_on_admit = 1;
  rejected = (os_request *)(uintptr_t)1;
  result = os_spi_submit(shared_a, &transaction, &submit_options, completion,
                         &callback_context, &rejected);
  if (result.code != OS_REMOVED)
    {
      fprintf(stderr, "SPI pre-admit race: submit=%u/%u/%u publish=%ld "
              "epoch=%llu old=%llu out=%p\n", result.code,
              result.domain, result.detail, g_publish_code,
              (unsigned long long)g_publish_epoch,
              (unsigned long long)epoch, (void *)rejected);
    }
  CHECK(result.code == OS_REMOVED);
  CHECK(rejected == NULL && g_publish_code == OS_OK &&
        g_publish_epoch > epoch && backend->cs_asserts == 1u &&
        g_callbacks == 1);
  epoch = g_publish_epoch;
  CHECK(os_spi_submit(shared_a, &transaction, &submit_options, NULL, NULL,
                      &request).code == OS_OK);
  CHECK(os_request_wait(request, after_ms(2000), &base).code == OS_OK);
  CHECK(os_request_wait_callbacks(request, after_ms(2000)).code == OS_OK);
  CHECK(os_request_release(request).code == OS_OK);
  request = NULL;
  CHECK(backend->last_epoch == epoch && backend->cs_asserts == 2u &&
        backend->cs_releases == 2u);

  CHECK(os_spi_open("/dev/spi-target-b", &owner_options, &owner_b).code ==
        OS_OK);
  CHECK(nspi_fixture_config(owner_b, &config).code == OS_OK);
  CHECK(os_spi_configure(owner_b, &config).code == OS_OK);
  config.frequency_hz = 2000000u;
  config.rate_goal_kind = OS_RATE_GOAL_CEILING;
  config.mode = OS_SPI_MODE_3;
  CHECK(os_spi_configure(owner_b, &config).code == OS_OK);
  CHECK(os_spi_get_state(owner_b, &state).code == OS_OK);
  CHECK(state.configured_frequency_hz == 1500000u &&
        state.frequency_valid == 1u);
  transaction.segment_count = 1u;
  CHECK(os_spi_submit(owner_b, &transaction, &submit_options, NULL, NULL,
                      &request).code == OS_OK);
  CHECK(os_request_wait(request, after_ms(2000), &base).code == OS_OK);
  CHECK(os_request_wait_callbacks(request, after_ms(2000)).code == OS_OK);
  CHECK(os_request_release(request).code == OS_OK);
  request = NULL;
  CHECK(backend->cs_asserts == 3u && backend->cs_releases == 3u &&
        backend->last_cs == 12u && backend->engine_starts == 3u &&
        backend->last_requested_frequency == 2000000u &&
        backend->last_rate_goal == OS_RATE_GOAL_CEILING &&
        backend->last_hw_mode == OS_SPI_MODE_3 &&
        backend->last_hw_frequency_hz == 1500000u &&
        backend->wrong_line_attempts == 0u);

  progress.completion.abi.abi_size = sizeof(progress);
  progress.completion.abi.abi_major = 1u;
  CHECK(os_spi_transfer(shared_a, &transaction, after_ms(2000),
                        &progress).code == OS_OK);
  CHECK(progress.completion.result.code == OS_OK &&
        backend->cs_asserts == 4u && backend->cs_releases == 4u &&
        backend->last_cs == 11u && backend->engine_starts == 4u &&
        backend->last_hw_mode == OS_SPI_MODE_0 &&
        backend->last_hw_frequency_hz == 1000000u &&
        backend->wrong_line_attempts == 0u);

  CHECK(nspi_fixture_config(owner_a, &recovery_a).code == OS_OK);
  fault_config = recovery_a;
  fault_config.frequency_hz = 2000000u;
  fault_config.rate_goal_kind = OS_RATE_GOAL_CEILING;
  AcquireSRWLockExclusive(&backend->lock);
  backend->fault_config_once = 1u;
  ReleaseSRWLockExclusive(&backend->lock);
  CHECK(os_spi_configure(owner_a, &fault_config).code == OS_UNAVAILABLE);
  CHECK(os_spi_get_state(owner_a, &state).code == OS_OK);
  CHECK(state.state == OS_SPI_STATE_UNAVAILABLE &&
        state.frequency_valid == 1u &&
        state.configured_frequency_hz == 1000000u);
  CHECK(os_spi_get_state(owner_b, &state).code == OS_OK);
  CHECK(state.state == OS_SPI_STATE_UNAVAILABLE &&
        state.frequency_valid == 0u &&
        state.configured_frequency_hz == 0u);
  rejected = (os_request *)(uintptr_t)1;
  CHECK(os_spi_submit(owner_b, &transaction, &submit_options, completion,
                      &callback_context, &rejected).code == OS_UNAVAILABLE);
  CHECK(rejected == NULL && backend->cs_asserts == 4u && g_callbacks == 1);
  CHECK(os_spi_configure(owner_b, &config).code == OS_BUSY);
  CHECK(os_spi_configure(owner_a, &recovery_a).code == OS_BUSY);
  CHECK(backend->shutdown_calls == 0u);
  nspi_soft_spi_confirm_control_quiesced(backend);
  CHECK(os_spi_configure(owner_a, &recovery_a).code == OS_OK);
  CHECK(backend->shutdown_calls == 1u);
  CHECK(os_spi_get_state(owner_a, &state).code == OS_OK);
  CHECK(state.state == OS_SPI_STATE_UNAVAILABLE &&
        state.frequency_valid == 1u &&
        state.configured_frequency_hz == 1000000u);
  rejected = (os_request *)(uintptr_t)1;
  CHECK(os_spi_submit(shared_a, &transaction, &submit_options, NULL,
                      NULL, &rejected).code == OS_UNAVAILABLE);
  CHECK(rejected == NULL && backend->cs_asserts == 4u);
  CHECK(os_spi_configure(owner_b, &config).code == OS_OK);
  CHECK(os_spi_get_state(owner_a, &state).code == OS_OK);
  CHECK(state.state == OS_SPI_STATE_READY &&
        state.configured_frequency_hz == 1000000u);
  CHECK(os_spi_get_state(owner_b, &state).code == OS_OK);
  CHECK(state.state == OS_SPI_STATE_READY &&
        state.configured_frequency_hz == 1500000u);
  CHECK(os_spi_submit(owner_b, &transaction, &submit_options, NULL, NULL,
                      &request).code == OS_OK);
  CHECK(os_request_wait(request, after_ms(2000), &base).code == OS_OK);
  CHECK(os_request_wait_callbacks(request, after_ms(2000)).code == OS_OK);
  CHECK(os_request_release(request).code == OS_OK);
  request = NULL;
  CHECK(backend->cs_asserts == 5u && backend->cs_releases == 5u);

  AcquireSRWLockExclusive(&backend->lock);
  backend->hold = 1u;
  ReleaseSRWLockExclusive(&backend->lock);
  CHECK(os_spi_submit(shared_a, &transaction, &submit_options, completion,
                      &callback_context, &request).code == OS_OK);
  CHECK(wait_active(backend));
  CHECK(os_request_cancel(request).code == OS_OK);
  CHECK(wait_stopped(backend));
  CHECK(os_request_wait(request, after_ms(10), &base).code == OS_TIMEOUT);
  result = os_spi_close(shared_a, after_ms(10));
  CHECK(result.code == OS_TIMEOUT);
  CHECK(backend->cs_asserts == 6u && backend->cs_releases == 5u);
  CHECK(nspi_soft_spi_finish(backend).code == OS_OK);
  CHECK(os_request_wait(request, after_ms(2000), &base).code == OS_OK);
  CHECK(base.completion.result.code == OS_CANCELLED);
  CHECK(os_request_wait_callbacks(request, after_ms(2000)).code == OS_OK);
  CHECK(os_request_release(request).code == OS_OK);
  CHECK(backend->cs_releases == 6u && g_callbacks == 2 &&
        g_callback_context_error == 0);
  CHECK(os_spi_close(shared_a, after_ms(2000)).code == OS_OK);
  CHECK(os_spi_release(shared_a).code == OS_OK);
  CHECK(os_spi_close(owner_b, after_ms(2000)).code == OS_OK);
  CHECK(os_spi_release(owner_b).code == OS_OK);
  CHECK(os_spi_open("/dev/spi-target-b", &owner_options, &owner_b).code ==
        OS_OK);
  CHECK(os_spi_get_state(owner_b, &state).code == OS_OK);
  CHECK(state.state == OS_SPI_STATE_STOPPED &&
        state.frequency_valid == 0u &&
        state.configured_frequency_hz == 0u);
  CHECK(os_spi_close(owner_b, after_ms(2000)).code == OS_OK);
  CHECK(os_spi_release(owner_b).code == OS_OK);

  AcquireSRWLockExclusive(&backend->lock);
  backend->hold = 0u;
  backend->fault_transaction_once = 1u;
  ReleaseSRWLockExclusive(&backend->lock);
  CHECK(os_spi_submit(owner_a, &transaction, &submit_options, NULL, NULL,
                      &request).code == OS_OK);
  CHECK(os_request_wait(request, after_ms(10), &base).code == OS_TIMEOUT);
  CHECK(os_spi_get_state(owner_a, &state).code == OS_OK);
  CHECK(state.state == OS_SPI_STATE_UNAVAILABLE &&
        backend->cs_asserts == 6u && backend->cs_releases == 6u);
  CHECK(os_spi_configure(owner_a, &recovery_a).code == OS_BUSY);
  nspi_soft_spi_confirm_control_quiesced(backend);
  CHECK(os_spi_configure(owner_a, &recovery_a).code == OS_BUSY);
  CHECK(os_request_wait(request, after_ms(2000), &base).code == OS_OK);
  CHECK(base.completion.result.code == OS_CONFIG_CONFLICT);
  CHECK(os_request_wait_callbacks(request, after_ms(2000)).code == OS_OK);
  CHECK(os_request_release(request).code == OS_OK);
  request = NULL;
  CHECK(backend->cs_asserts == 6u && backend->cs_releases == 6u &&
        backend->shutdown_calls == 2u &&
        backend->wrong_line_attempts == 0u);
  CHECK(os_spi_configure(owner_a, &recovery_a).code == OS_OK);
  CHECK(os_spi_get_state(owner_a, &state).code == OS_OK);
  CHECK(state.state == OS_SPI_STATE_READY &&
        state.configured_frequency_hz == 1000000u);

  backend->config_fault_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  backend->config_fault_continue = CreateEventW(NULL, TRUE, FALSE, NULL);
  CHECK(backend->config_fault_entered != NULL &&
        backend->config_fault_continue != NULL);
  AcquireSRWLockExclusive(&backend->lock);
  backend->fault_transaction_once = 1u;
  backend->pause_transaction_fault_once = 1u;
  ReleaseSRWLockExclusive(&backend->lock);
  CHECK(os_spi_submit(owner_a, &transaction, &submit_options, completion,
                      &callback_context, &request).code == OS_OK);
  CHECK(WaitForSingleObject(backend->config_fault_entered, 2000) ==
        WAIT_OBJECT_0);
  CHECK(os_request_cancel(request).code == OS_OK);
  SetEvent(backend->config_fault_continue);
  CHECK(os_request_wait(request, after_ms(10), &base).code == OS_TIMEOUT);
  AcquireSRWLockShared(&backend->lock);
  hardware_mode = backend->hardware_line.mode;
  ReleaseSRWLockShared(&backend->lock);
  CHECK(hardware_mode == OS_SPI_MODE_1 && backend->cs_asserts == 6u &&
        backend->cs_releases == 6u);
  nspi_soft_spi_confirm_control_quiesced(backend);
  CHECK(os_spi_configure(owner_a, &recovery_a).code == OS_BUSY);
  CHECK(os_request_wait(request, after_ms(2000), &base).code == OS_OK);
  CHECK(base.completion.result.code == OS_CANCELLED);
  CHECK(os_request_wait_callbacks(request, after_ms(2000)).code == OS_OK);
  CHECK(os_request_release(request).code == OS_OK);
  request = NULL;
  CHECK(g_callbacks == 3 && g_completion_result.code == OS_CANCELLED &&
        g_callback_context_error == 0 && backend->cs_asserts == 6u);
  CloseHandle(backend->config_fault_entered);
  CloseHandle(backend->config_fault_continue);
  backend->config_fault_entered = NULL;
  backend->config_fault_continue = NULL;
  CHECK(os_spi_configure(owner_a, &recovery_a).code == OS_OK);

  AcquireSRWLockExclusive(&backend->lock);
  backend->fault_invalid_once = 1u;
  ReleaseSRWLockExclusive(&backend->lock);
  CHECK(os_spi_configure(owner_a, &fault_config).code == OS_UNAVAILABLE);
  CHECK(os_spi_get_state(owner_a, &state).code == OS_OK);
  CHECK(state.state == OS_SPI_STATE_UNAVAILABLE &&
        state.frequency_valid == 0u &&
        state.configured_frequency_hz == 0u &&
        backend->shutdown_calls == 4u);
  CHECK(os_spi_close(owner_a, after_ms(2000)).code == OS_OK);
  CHECK(os_spi_release(owner_a).code == OS_OK);
  CHECK(os_device_close(controller, after_ms(2000)).code == OS_OK);
  CHECK(os_unknown_release(controller).code == OS_OK);

  printf("N-SPI hosted Core+SPI PASS; W25/MCU/board NOT_TESTED\n");
  return 0;
}
