#include "private.h"
#include "transaction.h"
#include "../core/internal.h"
#include "../core/publication_internal.h"
#include "../config/internal.h"
#include "../platform/memory_internal.h"

#include <nuttx/kmalloc.h>
#include <nuttx/irq.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/request.h>
#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <generated/typed/product_profile.h>


static spinlock_t g_spi_transfer_lock = SP_UNLOCKED;
static uint32_t g_spi_transfer_slots;

static os_result spi_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_SPI, 0, 0};
  return result;
}

static void spi_transfer_destroy(void *context)
{
  struct spi_transfer *transfer = context;
  bool profile_slot;
  irqstate_t flags;
  uint32_t i;

  if (transfer == NULL)
    {
      return;
    }

  for (i = 0; i < transfer->segment_count; i++)
    {
      if (transfer->tx_mappings != NULL &&
          transfer->tx_mappings[i] != NULL)
        {
          os_dma_mapping_release(transfer->tx_mappings[i]);
        }

      if (transfer->rx_mappings != NULL &&
          transfer->rx_mappings[i] != NULL)
        {
          os_dma_mapping_release(transfer->rx_mappings[i]);
        }

      if (transfer->owned_tx != NULL)
        {
          kmm_free(transfer->owned_tx[i]);
        }
    }

  if (transfer->dma_channels != NULL)
    {
      os_resource_group_release(transfer->dma_channels);
    }

  kmm_free(transfer->segments);
  kmm_free(transfer->owned_tx);
  kmm_free(transfer->rx_buffers);
  kmm_free(transfer->tx_mappings);
  kmm_free(transfer->rx_mappings);
  kmm_free(transfer->tx_mapping_done);
  kmm_free(transfer->rx_mapping_done);
  kmm_free(transfer->tx_mapping_submitted);
  kmm_free(transfer->rx_mapping_submitted);
  profile_slot = transfer->profile_slot;
  kmm_free(transfer);
  if (profile_slot)
    {
      flags = spin_lock_irqsave(&g_spi_transfer_lock);
      g_spi_transfer_slots--;
      spin_unlock_irqrestore(&g_spi_transfer_lock, flags);
    }
}

static os_result spi_alloc_transfer(uint32_t count,
                                    struct spi_transfer **out)
{
  struct spi_transfer *transfer;
  irqstate_t flags;

  *out = NULL;
  if (count > SIZE_MAX / sizeof(os_spi_backend_segment) ||
      count > SIZE_MAX / sizeof(os_dma_mapping *) ||
      count > SIZE_MAX / sizeof(uint8_t *))
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_spi_transfer_lock);
  if (g_spi_transfer_slots >= OS_CFG_SPI_REQUESTS)
    {
      spin_unlock_irqrestore(&g_spi_transfer_lock, flags);
      return spi_result(OS_NO_MEMORY);
    }

  g_spi_transfer_slots++;
  spin_unlock_irqrestore(&g_spi_transfer_lock, flags);
  transfer = kmm_zalloc(sizeof(*transfer));
  if (transfer == NULL)
    {
      flags = spin_lock_irqsave(&g_spi_transfer_lock);
      g_spi_transfer_slots--;
      spin_unlock_irqrestore(&g_spi_transfer_lock, flags);
      return spi_result(OS_NO_MEMORY);
    }

  transfer->profile_slot = true;
  transfer->segment_count = count;
  transfer->segments = kmm_zalloc(count * sizeof(*transfer->segments));
  transfer->owned_tx = kmm_zalloc(count * sizeof(*transfer->owned_tx));
  transfer->rx_buffers = kmm_zalloc(count * sizeof(*transfer->rx_buffers));
  transfer->tx_mappings = kmm_zalloc(count * sizeof(*transfer->tx_mappings));
  transfer->rx_mappings = kmm_zalloc(count * sizeof(*transfer->rx_mappings));
  transfer->tx_mapping_done = kmm_zalloc(count);
  transfer->rx_mapping_done = kmm_zalloc(count);
  transfer->tx_mapping_submitted = kmm_zalloc(count);
  transfer->rx_mapping_submitted = kmm_zalloc(count);
  if (transfer->segments == NULL || transfer->owned_tx == NULL ||
      transfer->rx_buffers == NULL ||
      transfer->tx_mappings == NULL || transfer->rx_mappings == NULL ||
      transfer->tx_mapping_done == NULL ||
      transfer->rx_mapping_done == NULL ||
      transfer->tx_mapping_submitted == NULL ||
      transfer->rx_mapping_submitted == NULL)
    {
      spi_transfer_destroy(transfer);
      return spi_result(OS_NO_MEMORY);
    }

  *out = transfer;
  return spi_result(OS_OK);
}

static void spi_deliver(void *context, os_request *request)
{
  struct spi_transfer *transfer = context;
  os_spi_progress progress;

  if (transfer->completion == NULL)
    {
      return;
    }

  memset(&progress, 0, sizeof(progress));
  progress.completion.abi.abi_size = sizeof(progress);
  progress.completion.abi.abi_major = 1;
  if (os_spi_request_get_result(request, &progress).code == OS_OK)
    {
      transfer->completion(transfer->completion_context,
                           os_typed_request_id(request), &progress);
    }
}

static os_result spi_prepare_direction(struct os_session_core *session,
                                       os_epoch epoch, uint32_t direction,
                                       os_transport_policy_entry *policy,
                                       os_transport_path_desc *path,
                                       os_master_id *cpu,
                                       uint32_t *constraint)
{
  os_result result = os_typed_transport_get(
      os_typed_session_descriptor(session), 0, direction, epoch,
      policy, constraint);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (policy->mode == OS_TRANSPORT_MODE_DMA)
    {
      result = os_typed_transport_path_get(policy->path_id, epoch,
                                           path, cpu);
      if (result.code != OS_OK)
        {
          return result;
        }

      if (path->master_id == 0 || path->channel_group_id == 0 ||
          path->id != policy->path_id)
        {
          return spi_result(OS_CONFIG_CONFLICT);
        }
    }

  return spi_result(OS_OK);
}

static os_result spi_prepare_mapping(struct spi_transfer *transfer,
                                     struct os_session_core *session,
                                     const os_spi_segment *segment,
                                     uint32_t index, uint32_t word_bytes,
                                     uint32_t direction,
                                     const os_transport_policy_entry *policy,
                                     const os_transport_path_desc *path,
                                     os_master_id cpu,
                                     const os_dma_channel_info *channel)
{
  os_dma_prepare_options options;
  os_dma_mapping *mapping;
  os_dma_mapping_info info;
  os_result result;
  void *bytes = direction == OS_TRANSPORT_DIRECTION_TX ?
                (void *)transfer->segments[index].pio_tx :
                transfer->segments[index].pio_rx;

  if (bytes == NULL)
    {
      return spi_result(OS_OK);
    }

  memset(&options, 0, sizeof(options));
  options.device_id = os_typed_session_device_id(session);
  options.cpu_id = cpu;
  options.path_id = policy->path_id;
  options.direction = direction;
  options.allow_bounce = policy->allow_bounce;
  options.range.data = bytes;
  options.range.length = segment->word_count * word_bytes;
  options.range.allocation_base = bytes;
  options.range.allocation_length = options.range.length;
  result = os_dma_prepare(&options, &mapping);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_dma_mapping_get_info(mapping, &info);
  if (result.code != OS_OK || info.report_epoch != transfer->plan.report_epoch ||
      info.path_id != policy->path_id ||
      info.master_id != channel->master_id ||
      info.route != path->route_id ||
      info.length < options.range.length)
    {
      os_dma_mapping_release(mapping);
      return result.code == OS_OK ? spi_result(OS_CONFIG_CONFLICT) : result;
    }

  if (direction == OS_TRANSPORT_DIRECTION_TX)
    {
      transfer->tx_mappings[index] = mapping;
      transfer->segments[index].tx_dma = info;
      transfer->segments[index].tx_dma_channel = channel->channel_id;
      transfer->segments[index].pio_tx = NULL;
    }
  else
    {
      transfer->rx_mappings[index] = mapping;
      transfer->segments[index].rx_dma = info;
      transfer->segments[index].rx_dma_channel = channel->channel_id;
      transfer->segments[index].pio_rx = NULL;
    }

  return spi_result(OS_OK);
}

os_result spi_reject_started(struct spi_transfer *transfer,
                              os_result reason)
{
  os_spi_backend_progress rejected;

  memset(&rejected, 0, sizeof(rejected));
  rejected.abi.abi_size = sizeof(rejected);
  rejected.abi.abi_major = 1;
  rejected.marker = transfer->plan.marker;
  rejected.status = reason;
  rejected.hardware_quiesced = 1;
  rejected.cs_released = 1;
  rejected.active_segment = 0;
  return os_spi_backend_report_progress(transfer->controller, &rejected);
}

static os_result spi_admission_stop_reason(os_request *request,
                                            os_result fallback)
{
  os_result reason;
  if (os_typed_request_stop_reason(request, &reason).code == OS_OK)
    {
      return reason;
    }

  return fallback;
}

void spi_transfer_worker(void *context)
{
  struct spi_transfer *transfer = context;
  os_result result;
  os_result reason;
  os_result quiet;
  bool observed = false;
  uint32_t i;

  if (transfer->start_attempted)
    {
      spi_finish_report(transfer);
      return;
    }

  result = spi_prepare_config(transfer->adapter, transfer->plan.target,
                              &transfer->plan.config, &transfer->caps,
                              &transfer->resolved);
  if (result.code == OS_OK)
    {
      result = os_typed_request_mark_prepared(transfer->request);
    }
  for (i = 0; result.code == OS_OK && i < transfer->segment_count; i++)
    {
      if (transfer->tx_mappings[i] != NULL)
        {
          result = os_dma_mapping_mark_submitted(transfer->tx_mappings[i]);
          if (result.code == OS_OK)
            {
              transfer->tx_mapping_submitted[i] = 1;
            }
        }

      if (result.code == OS_OK && transfer->rx_mappings[i] != NULL)
        {
          result = os_dma_mapping_mark_submitted(transfer->rx_mappings[i]);
          if (result.code == OS_OK)
            {
              transfer->rx_mapping_submitted[i] = 1;
            }
        }
    }

  if (result.code == OS_OK)
    {
      result = os_typed_request_mark_started(transfer->request);
    }

  transfer->start_attempted = true;
  if (result.code == OS_OK)
    {
      result = spi_apply_prepared(transfer->adapter, transfer->plan.target,
                                  &transfer->plan.config,
                                  &transfer->resolved, &transfer->actual,
                                  &observed);
      if (result.code == OS_OK &&
          transfer->actual.frequency_hz !=
              transfer->plan.expected_frequency_hz)
        {
          result = spi_result(OS_CONFIG_CONFLICT);
        }

      if (result.code != OS_OK)
        {
          transfer->configure_error = result;
          os_typed_request_stop_intent(transfer->request, result);
          reason = spi_admission_stop_reason(transfer->request, result);
          quiet = spi_transfer_fault_begin(transfer, &transfer->actual,
                                            observed, reason);
          if (quiet.code == OS_OK)
            {
              spi_reject_started(transfer, reason);
            }

          return;
        }

      result = transfer->adapter->ops->start(transfer->adapter->context,
                                             &transfer->plan);
      if (result.code == OS_OK &&
          os_typed_request_stop_reason(transfer->request, &reason).code ==
              OS_OK)
        {
          transfer->adapter->ops->request_stop(transfer->adapter->context,
                                                transfer->plan.marker);
        }
    }

  if (result.code != OS_OK)
    {
      spi_reject_started(transfer,
                         spi_admission_stop_reason(transfer->request,
                                                   result));
    }
}

static os_result spi_submit_selected(os_spi_session *spi,
                                     const os_spi_transaction *transaction,
                                     const os_submit_options *options,
                                     os_spi_completion completion,
                                     void *context, os_request **out,
                                     os_epoch selected_epoch)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  struct spi_adapter *adapter;
  struct spi_transfer *transfer;
  os_spi_config config;
  os_spi_capabilities caps;
  os_spi_target_connection connection;
  os_transport_policy_entry tx_policy = {0};
  os_transport_policy_entry rx_policy = {0};
  os_transport_path_desc tx_path = {0};
  os_transport_path_desc rx_path = {0};
  os_dma_channel_info tx_channel = {0};
  os_dma_channel_info rx_channel = {0};
  os_resource_claim claims[2];
  os_resource_group_description group;
  os_deadline now;
  os_master_id tx_cpu = 0;
  os_master_id rx_cpu = 0;
  uint32_t tx_constraint = 0;
  uint32_t rx_constraint = 0;
  uint32_t configured_frequency_hz;
  uint32_t claim_count = 0;
  uint32_t direction = 0;
  uint32_t execution;
  uint32_t word_bytes;
  uint32_t i;
  uint64_t copy_bytes = 0;
  uint64_t config_epoch;
  os_device_id controller_device;
  os_epoch controller_epoch;
  os_family_id controller_family;
  uint32_t controller_binding;
  uint32_t controller_role;
  uint64_t controller_generation;
  os_result result;

  if (out == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (options == NULL || transaction == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_view_session(spi, OS_FAMILY_SPI, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_backend(session, OS_FAMILY_SPI, &backend);
  if (result.code != OS_OK)
    {
      return result;
    }

  adapter = backend->context;
  result = spi_target_snapshot(adapter,
                               os_typed_session_descriptor(session),
                               &config, &caps, &configured_frequency_hz,
                               &config_epoch);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_spi_validate_transaction(transaction, &config, &caps,
                                        options->buffer_policy);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      return spi_result(OS_VERSION_MISMATCH);
    }

  word_bytes = (config.word_bits + 7) / 8;
  for (i = 0; i < transaction->segment_count; i++)
    {
      if (options->buffer_policy == OS_BUFFER_COPY_TX)
        {
          copy_bytes += (uint64_t)transaction->segments[i].word_count *
                        word_bytes;
        }

      direction |= transaction->segments[i].tx != NULL ?
                   OS_TRANSPORT_DIRECTION_TX : 0;
      direction |= transaction->segments[i].rx != NULL ?
                   OS_TRANSPORT_DIRECTION_RX : 0;
    }

  if (copy_bytes > OS_CFG_SPI_COPY_BYTES)
    {
      return spi_result(OS_NO_MEMORY);
    }

  if ((direction & OS_TRANSPORT_DIRECTION_TX) != 0)
    {
      result = spi_prepare_direction(session, selected_epoch,
                                     OS_TRANSPORT_DIRECTION_TX, &tx_policy,
                                     &tx_path, &tx_cpu, &tx_constraint);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  if ((direction & OS_TRANSPORT_DIRECTION_RX) != 0)
    {
      result = spi_prepare_direction(session, selected_epoch,
                                     OS_TRANSPORT_DIRECTION_RX, &rx_policy,
                                     &rx_path, &rx_cpu, &rx_constraint);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  if (direction == OS_TRANSPORT_DIRECTION_BOTH &&
      tx_policy.mode != rx_policy.mode)
    {
      return spi_result(OS_CONFIG_CONFLICT);
    }

  switch ((direction & OS_TRANSPORT_DIRECTION_TX) != 0 ?
          tx_policy.mode : rx_policy.mode)
    {
      case OS_TRANSPORT_MODE_PIO:
        execution = OS_SPI_EXEC_PIO;
        break;
      case OS_TRANSPORT_MODE_IRQ:
        execution = OS_SPI_EXEC_IRQ;
        break;
      case OS_TRANSPORT_MODE_DMA:
        execution = OS_SPI_EXEC_DMA;
        break;
      default:
        return spi_result(OS_CONFIG_CONFLICT);
    }

  result = spi_alloc_transfer(transaction->segment_count, &transfer);
  if (result.code != OS_OK)
    {
      return result;
    }

  transfer->adapter = adapter;
  transfer->caps = caps;
  transfer->controller = backend->descriptor_id;
  transfer->completion = completion;
  transfer->completion_context = context;
  transfer->plan.abi.abi_size = sizeof(transfer->plan);
  transfer->plan.abi.abi_major = 1;
  transfer->plan.report_epoch = selected_epoch;
  transfer->plan.target = os_typed_session_descriptor(session);
  transfer->plan.segment_count = transaction->segment_count;
  transfer->plan.config = config;
  transfer->plan.expected_frequency_hz = configured_frequency_hz;
  transfer->plan.segments = transfer->segments;
  memset(&connection, 0, sizeof(connection));
  connection.abi.abi_size = sizeof(connection);
  connection.abi.abi_major = 1;
  result = os_typed_spi_target_get(transfer->plan.target, selected_epoch,
                                   &connection);
  if (result.code != OS_OK || connection.chip_select_id == 0)
    {
      spi_transfer_destroy(transfer);
      return result.code == OS_OK ? spi_result(OS_CONFIG_CONFLICT) : result;
    }

  result = os_typed_registry_binding_info(
      backend->descriptor_id, &controller_device, &controller_epoch,
      &controller_family, &controller_binding, &controller_role,
      &controller_generation);
  if (result.code != OS_OK ||
      controller_device != connection.controller_device_id ||
      controller_epoch != selected_epoch ||
      controller_family != OS_FAMILY_SPI ||
      controller_binding != OS_BINDING_FAMILY_BASE + OS_FAMILY_SPI ||
      controller_role != OS_DEVICE_ROLE_PRIMARY)
    {
      spi_transfer_destroy(transfer);
      return result.code == OS_OK ? spi_result(OS_CONFIG_CONFLICT) : result;
    }

  transfer->plan.chip_select_id = connection.chip_select_id;
  for (i = 0; i < transaction->segment_count; i++)
    {
      const os_spi_segment *segment = &transaction->segments[i];
      os_spi_backend_segment *prepared = &transfer->segments[i];
      uint32_t bytes = segment->word_count * word_bytes;

      prepared->word_count = segment->word_count;
      prepared->flags = segment->flags;
      prepared->delay_after_ns = segment->delay_after_ns;
      prepared->execution = execution;
      prepared->pio_tx = segment->tx;
      prepared->pio_rx = segment->rx;
      transfer->rx_buffers[i] = segment->rx;
      if (options->buffer_policy == OS_BUFFER_COPY_TX)
        {
          transfer->owned_tx[i] = kmm_malloc(bytes);
          if (transfer->owned_tx[i] == NULL)
            {
              spi_transfer_destroy(transfer);
              return spi_result(OS_NO_MEMORY);
            }

          memcpy(transfer->owned_tx[i], segment->tx, bytes);
          prepared->pio_tx = transfer->owned_tx[i];
        }
    }

  if (execution == OS_SPI_EXEC_DMA)
    {
      memset(claims, 0, sizeof(claims));
      if ((direction & OS_TRANSPORT_DIRECTION_TX) != 0)
        {
          claims[claim_count].abi.abi_size = sizeof(claims[0]);
          claims[claim_count].abi.abi_major = 1;
          claims[claim_count].consumer = os_typed_session_device_id(session);
          claims[claim_count].epoch = selected_epoch;
          claims[claim_count].resource.kind = OS_RESOURCE_DMA_ROUTE;
          claims[claim_count].resource.id = tx_path.channel_group_id;
          claims[claim_count].use = OS_RESOURCE_USE_RUN;
          claims[claim_count].constraint_index = tx_constraint;
          claim_count++;
        }

      if ((direction & OS_TRANSPORT_DIRECTION_RX) != 0)
        {
          if (claim_count != 0 &&
              tx_path.channel_group_id == rx_path.channel_group_id)
            {
              spi_transfer_destroy(transfer);
              return spi_result(OS_CONFIG_CONFLICT);
            }

          claims[claim_count].abi.abi_size = sizeof(claims[0]);
          claims[claim_count].abi.abi_major = 1;
          claims[claim_count].consumer = os_typed_session_device_id(session);
          claims[claim_count].epoch = selected_epoch;
          claims[claim_count].resource.kind = OS_RESOURCE_DMA_ROUTE;
          claims[claim_count].resource.id = rx_path.channel_group_id;
          claims[claim_count].use = OS_RESOURCE_USE_RUN;
          claims[claim_count].constraint_index = rx_constraint;
          claim_count++;
        }

      memset(&group, 0, sizeof(group));
      group.abi.abi_size = sizeof(group);
      group.abi.abi_major = 1;
      group.claims = claims;
      group.claim_count = claim_count;
      now.monotonic_ns = os_typed_now_ns();
      result = os_resource_group_acquire(&group, now,
                                         &transfer->dma_channels);
      if (result.code != OS_OK)
        {
          spi_transfer_destroy(transfer);
          return result;
        }

      if ((direction & OS_TRANSPORT_DIRECTION_TX) != 0)
        {
          tx_channel.abi.abi_size = sizeof(tx_channel);
          tx_channel.abi.abi_major = 1;
          result = os_dma_resource_group_get_channel(
              transfer->dma_channels, tx_path.channel_group_id,
              &tx_channel);
          if (result.code != OS_OK ||
              tx_channel.epoch != selected_epoch ||
              tx_channel.path_id != tx_path.id ||
              tx_channel.master_id != tx_path.master_id ||
              tx_channel.route_id != tx_path.route_id)
            {
              spi_transfer_destroy(transfer);
              return result.code == OS_OK ?
                     spi_result(OS_CONFIG_CONFLICT) : result;
            }
        }

      if ((direction & OS_TRANSPORT_DIRECTION_RX) != 0)
        {
          rx_channel.abi.abi_size = sizeof(rx_channel);
          rx_channel.abi.abi_major = 1;
          result = os_dma_resource_group_get_channel(
              transfer->dma_channels, rx_path.channel_group_id,
              &rx_channel);
          if (result.code != OS_OK ||
              rx_channel.epoch != selected_epoch ||
              rx_channel.path_id != rx_path.id ||
              rx_channel.master_id != rx_path.master_id ||
              rx_channel.route_id != rx_path.route_id)
            {
              spi_transfer_destroy(transfer);
              return result.code == OS_OK ?
                     spi_result(OS_CONFIG_CONFLICT) : result;
            }
        }

      for (i = 0; i < transaction->segment_count; i++)
        {
          const os_spi_segment *segment = &transaction->segments[i];
          if (segment->tx != NULL)
            {
              result = spi_prepare_mapping(
                  transfer, session, segment, i, word_bytes,
                  OS_TRANSPORT_DIRECTION_TX, &tx_policy, &tx_path,
                  tx_cpu, &tx_channel);
              if (result.code != OS_OK)
                {
                  spi_transfer_destroy(transfer);
                  return result;
                }
            }

          if (segment->rx != NULL)
            {
              result = spi_prepare_mapping(
                  transfer, session, segment, i, word_bytes,
                  OS_TRANSPORT_DIRECTION_RX, &rx_policy, &rx_path,
                  rx_cpu, &rx_channel);
              if (result.code != OS_OK)
                {
                  spi_transfer_destroy(transfer);
                  return result;
                }
            }
        }
    }

  result = spi_claim_controller(adapter, transfer->plan.target,
                                config_epoch);
  if (result.code != OS_OK)
    {
      spi_transfer_destroy(transfer);
      return result;
    }

  result = os_typed_request_admit(
      session, SPI_TRANSFER_OPERATION, 0, selected_epoch, options,
      options->buffer_policy == OS_BUFFER_BORROW,
      completion != NULL ? spi_deliver : NULL, transfer, out);
  if (result.code != OS_OK)
    {
      spi_release_controller(adapter, transfer->plan.target);
      spi_transfer_destroy(transfer);
      return result;
    }

  transfer->request = *out;
  transfer->plan.marker = os_typed_request_id(*out);
  transfer->result.completion.abi.abi_size = sizeof(transfer->result);
  transfer->result.completion.abi.abi_major = 1;
  transfer->result.completion.request_id = transfer->plan.marker;
  transfer->result.active_segment = 0;
  result = os_typed_request_set_payload(*out, transfer,
                                        spi_transfer_destroy);
  if (result.code != OS_OK)
    {
      PANIC();
    }

  result = os_typed_request_schedule(*out, spi_transfer_worker, transfer);
  if (result.code != OS_OK)
    {
      PANIC();
    }

  return spi_result(OS_OK);
}

os_result os_spi_submit(os_spi_session *spi,
                         const os_spi_transaction *transaction,
                         const os_submit_options *options,
                         os_spi_completion completion, void *context,
                         os_request **out)
{
  struct os_session_core *session;
  struct os_typed_publication_frame *frame;
  os_epoch selected_epoch;
  os_result result;
  os_result released;

  if (out == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (transaction == NULL || options == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_view_session(spi, OS_FAMILY_SPI, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_execution_acquire(session, &frame,
                                               &selected_epoch);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = spi_submit_selected(spi, transaction, options, completion,
                               context, out, selected_epoch);
  released = os_typed_publication_release(frame);
  if (released.code != OS_OK)
    {
      PANIC();
    }

  return result;
}

os_result os_spi_transfer(os_spi_session *spi,
                           const os_spi_transaction *transaction,
                           os_deadline deadline, os_spi_progress *out)
{
  os_submit_options options;
  os_request_result base;
  os_request *request;
  os_result result;

  if (out == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  if (out->completion.abi.abi_size < sizeof(*out) ||
      out->completion.abi.abi_major != 1)
    {
      return spi_result(OS_VERSION_MISMATCH);
    }

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return spi_result(OS_INVALID_CONTEXT);
    }

  memset(&options, 0, sizeof(options));
  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.deadline = deadline;
  options.buffer_policy = OS_BUFFER_BORROW;
  options.priority = OS_PRIORITY_DEFAULT;
  result = os_spi_submit(spi, transaction, &options, NULL, NULL, &request);
  if (result.code != OS_OK)
    {
      memset(out, 0, sizeof(*out));
      out->completion.abi.abi_size = sizeof(*out);
      out->completion.abi.abi_major = 1;
      out->completion.result = result;
      return result;
    }

  memset(&base, 0, sizeof(base));
  base.completion.abi.abi_size = sizeof(base);
  base.completion.abi.abi_major = 1;
  result = os_request_wait(request, deadline, &base);
  if (result.code == OS_TIMEOUT)
    {
      os_typed_request_stop_intent(request, spi_result(OS_TIMEOUT));
      result = os_request_wait(request,
                               (os_deadline){UINT64_MAX}, &base);
    }

  if (result.code != OS_OK)
    {
      PANIC();
    }

  result = os_spi_request_get_result(request, out);
  if (result.code != OS_OK)
    {
      PANIC();
    }

  result = os_request_wait_callbacks(request, (os_deadline){UINT64_MAX});
  if (result.code != OS_OK || os_request_release(request).code != OS_OK)
    {
      PANIC();
    }

  return out->completion.result;
}
