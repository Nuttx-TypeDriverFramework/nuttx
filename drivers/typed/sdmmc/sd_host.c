#include "sd_host.h"
#include "sd_block.h"
#include "sd_protocol.h"
#include "../core/internal.h"
#include "../core/registry_epoch.h"
#include "../core/publication_internal.h"
#include "../config/internal.h"
#include "../platform/memory_internal.h"

#include <nuttx/typed/device.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/resource.h>
#include <nuttx/typed/request.h>
#include <nuttx/kmalloc.h>
#include <nuttx/irq.h>
#include <nuttx/spinlock.h>
#include <nuttx/wdog.h>
#include <nuttx/clock.h>
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define SD_PROBE_OPERATION ((OS_DOMAIN_STORAGE << 16) | 0x0101u)
#define SD_BLOCK_READ 0x0201u
#define SD_BLOCK_WRITE 0x0202u

struct sd_host_adapter
{
  struct sd_host_adapter *next;
  spinlock_t lock;
  const os_sd_host_backend_ops *ops;
  void *context;
  struct os_session_core *session;
  os_descriptor_id descriptor;
  os_device_id device;
  os_epoch epoch;
  uint32_t block_binding_id;
  char *card_path;
  char *block_path;
  os_typed_dynamic_child_row children[2];
  uint64_t next_media_generation;
  os_platform_report *retained_report;
  const os_platform_snapshot *pending_build_snapshot;
  os_epoch pending_publication_source;
  bool pending_registration_end;
  bool pending_nodes_discard;
  bool pair_active;
  bool faulted;
  os_sd_host_caps caps;
  os_sd_host_config config;
  uint32_t command_route;
  uint32_t metadata_route;
  os_sd_bus_observed bus;
  os_sd_card_info card;
  struct sd_protocol_state protocol;
  os_sd_host_backend_plan command_plan;
  os_block_backend_plan block_plan;
  os_dma_mapping *mapping;
  os_resource_group *channel;
  bool mapping_submitted;
  os_dma_buffer *metadata_buffer;
  os_dma_mapping *metadata_mapping;
  os_resource_group *metadata_channel;
  uint8_t *metadata_bytes;
  bool metadata_submitted;
  uint32_t metadata_path;
  uint32_t metadata_allow_bounce;
  uint32_t metadata_constraint;
  os_sd_command_response response;
  os_sd_host_backend_notice notice;
  os_sd_host_backend_notice sector_data_notice;
  os_request *probe;
  os_deadline probe_deadline;
  os_request_id active_marker;
  os_request_id draining_block_marker;
  os_descriptor_id block_descriptor;
  uint32_t active_kind;
  uint32_t sector_operation;
  uint32_t sector_stage;
  uint32_t status_polls;
  uint32_t opened;
  bool initialized;
  bool configured;
  bool ready;
  bool starting;
  bool command_live;
  bool poll_waiting;
  bool media_present;
  bool media_pending;
  bool media_removed_latched;
  bool closing;
  struct wdog_s poll_wdog;
  bool response_pending;
  bool complete_pending;
  bool quiesced_pending;
  bool command_complete;
  bool command_quiesced;
  bool block_complete_reported;
  bool block_quiesced_reported;
  os_result command_status;
  os_result probe_failure;
  struct sd_media_receipt *media_receipts;
  uint32_t media_receipt_count;
};

struct sd_probe_payload
{
  os_sd_probe_result result;
  os_sd_probe_completion callback;
  void *callback_context;
  struct sd_host_adapter *host;
};

struct sd_media_receiver
{
  os_sd_media_callback callback;
  void *context;
};

struct sd_media_receipt
{
  os_sd_media_event event;
  struct sd_host_adapter *host;
  bool used;
};

struct sd_media_source
{
  os_sd_media_event event;
  struct sd_host_adapter *host;
};

struct sd_card_context
{
  os_sd_card_info info;
  os_descriptor_id descriptor;
};

static spinlock_t g_sd_hosts_lock = SP_UNLOCKED;
static struct sd_host_adapter *g_sd_hosts;

static os_result sd_result(uint32_t code);
static os_result sd_media_retain(const void *source, const void **owned)
{
  const struct sd_media_source *from = source;
  struct sd_host_adapter *host = from->host;
  irqstate_t flags;
  uint32_t i;
  flags = spin_lock_irqsave(&host->lock);
  for (i = 0; i < host->media_receipt_count; i++)
    {
      if (!host->media_receipts[i].used)
        {
          host->media_receipts[i].used = true;
          host->media_receipts[i].host = host;
          host->media_receipts[i].event = from->event;
          *owned = &host->media_receipts[i].event;
          spin_unlock_irqrestore(&host->lock, flags);
          return sd_result(OS_OK);
        }
    }

  spin_unlock_irqrestore(&host->lock, flags);
  return sd_result(OS_NO_MEMORY);
}

static void sd_media_release(const void *owned)
{
  struct sd_media_receipt *receipt = (struct sd_media_receipt *)owned;
  irqstate_t flags = spin_lock_irqsave(&receipt->host->lock);
  receipt->used = false;
  spin_unlock_irqrestore(&receipt->host->lock, flags);
}

static os_result sd_media_emit(struct sd_host_adapter *host, uint32_t kind,
                                os_sd_card_info card, os_result status)
{
  struct sd_media_source source;
  memset(&source, 0, sizeof(source));
  source.host = host;
  source.event.kind = kind;
  source.event.card_id = card.card_id;
  source.event.media_generation = card.media_generation;
  source.event.status = status;
  return os_typed_subscription_publish_session(host->session, 1u, &source,
                                                sd_media_retain,
                                                sd_media_release);
}
static os_result sd_card_retire(void *context, os_descriptor_id descriptor,
                                os_epoch epoch)
{
  struct sd_card_context *card = context;
  (void)epoch;
  if (card == NULL || card->descriptor != descriptor)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  kmm_free(card);
  return sd_result(OS_OK);
}

static os_result sd_card_factory(
    void *context, const struct os_typed_dynamic_child_row *row,
    const struct os_sd_card_info *candidate,
    void **out_immutable_context)
{
  struct sd_host_adapter *host = context;
  struct sd_card_context *card;
  irqstate_t flags;
  if (context == NULL || row == NULL || candidate == NULL ||
      out_immutable_context == NULL ||
      row->device_id != candidate->card_id ||
      candidate->media_generation == 0 ||
      candidate->block_bytes != 512 || candidate->block_count == 0)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&host->lock);
  if (host->active_kind != 1 || host->ready ||
      host->card.media_generation != candidate->media_generation ||
      host->card.protocol != candidate->protocol ||
      host->card.block_count != candidate->block_count ||
      host->card.block_bytes != candidate->block_bytes ||
      host->card.bus_hz != candidate->bus_hz ||
      host->card.bus_width_bits != candidate->bus_width_bits ||
      host->card.timing != candidate->timing ||
      host->card.write_protected != candidate->write_protected)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_CONFIG_CONFLICT);
    }

  spin_unlock_irqrestore(&host->lock, flags);

  card = kmm_malloc(sizeof(*card));
  if (card == NULL)
    {
      return sd_result(OS_NO_MEMORY);
    }

  card->info = *candidate;
  card->descriptor = row->descriptor_id;
  *out_immutable_context = card;
  return sd_result(OS_OK);
}
static void sd_probe_worker(void *context);
static void sd_sector_worker(void *context);
static void sd_media_worker(void *context);
static os_result sd_publish_card(struct sd_host_adapter *host);
static os_result sd_remove_card(struct sd_host_adapter *host);
static os_result sd_start_sector_data(struct sd_host_adapter *host);
static os_result sd_prepare_sector_transport(struct sd_host_adapter *host);
static os_result sd_release_sector_transport(struct sd_host_adapter *host,
                                              os_result status);
static void sd_sector_deferred_failure(struct sd_host_adapter *host,
                                        os_result reason);
static os_result sd_prepare_metadata(struct sd_host_adapter *host);
static os_result sd_release_metadata(struct sd_host_adapter *host,
                                      os_result status);
static os_result sd_cleanup_unpublished_build(struct sd_host_adapter *host);
static void sd_poll_wake(wdparm_t arg);

static os_result sd_defer_poll(struct sd_host_adapter *host,
                                unsigned int delay_ms)
{
  clock_t ticks = MSEC2TICK(delay_ms);
  int arm_result;
  irqstate_t flags = spin_lock_irqsave(&host->lock);
  host->poll_waiting = true;
  spin_unlock_irqrestore(&host->lock, flags);
  if (ticks < 1)
    {
      ticks = 1;
    }
  else if (ticks > WDOG_MAX_DELAY)
    {
      ticks = WDOG_MAX_DELAY;
    }

  /* Static non-null timer/callback; wd_start_abstick only rejects NULL. */
  arm_result = wd_start_abstick(&host->poll_wdog,
                                 clock_delay2abstick(ticks), sd_poll_wake,
                                 (wdparm_t)(uintptr_t)host);
  DEBUGASSERT(arm_result == 0);
  (void)arm_result;

  return sd_result(OS_OK);
}

static void sd_schedule(struct sd_host_adapter *host)
{
  irqstate_t flags = spin_lock_irqsave(&host->lock);
  if (host->active_kind == 1 && host->probe != NULL)
    {
      os_typed_request_schedule(host->probe, sd_probe_worker, host);
    }
  else if (host->active_kind == 2 && host->session != NULL)
    {
      os_typed_session_producer_notify(host->session);
    }
  else if (host->active_kind == 0 && host->media_pending &&
           host->session != NULL)
    {
      os_typed_session_producer_notify(host->session);
    }

  spin_unlock_irqrestore(&host->lock, flags);
}

static void sd_poll_wake(wdparm_t arg)
{
  struct sd_host_adapter *host = (struct sd_host_adapter *)(uintptr_t)arg;
  irqstate_t flags = spin_lock_irqsave(&host->lock);
  host->poll_waiting = false;
  spin_unlock_irqrestore(&host->lock, flags);
  sd_schedule(host);
}

static os_result sd_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_STORAGE, 0, 0};
  return result;
}

static struct sd_host_adapter *sd_find(os_descriptor_id descriptor)
{
  struct sd_host_adapter *host;
  irqstate_t flags = spin_lock_irqsave(&g_sd_hosts_lock);
  for (host = g_sd_hosts; host != NULL; host = host->next)
    {
      if (host->descriptor == descriptor)
        {
          break;
        }
    }

  spin_unlock_irqrestore(&g_sd_hosts_lock, flags);
  return host;
}

os_result sd_host_bind_dynamic_template(os_descriptor_id descriptor,
                                         uint32_t block_binding_id,
                                         const char *card_path,
                                         const char *block_path)
{
  struct sd_host_adapter *host = sd_find(descriptor);
  char *card_copy;
  char *block_copy;
  size_t card_bytes;
  size_t block_bytes;
  irqstate_t flags;
  if (host == NULL || block_binding_id == 0 || card_path == NULL ||
      block_path == NULL ||
      !os_typed_registry_path_valid(card_path, false) ||
      !os_typed_registry_path_valid(block_path, false))
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  card_bytes = strlen(card_path) + 1;
  block_bytes = strlen(block_path) + 1;
  card_copy = kmm_malloc(card_bytes);
  block_copy = kmm_malloc(block_bytes);
  if (card_copy == NULL || block_copy == NULL)
    {
      kmm_free(card_copy);
      kmm_free(block_copy);
      return sd_result(OS_NO_MEMORY);
    }

  memcpy(card_copy, card_path, card_bytes);
  memcpy(block_copy, block_path, block_bytes);
  flags = spin_lock_irqsave(&host->lock);
  if (host->block_binding_id != 0 || host->active_kind != 0 || host->ready)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      kmm_free(card_copy);
      kmm_free(block_copy);
      return sd_result(OS_BUSY);
    }

  host->block_binding_id = block_binding_id;
  host->card_path = card_copy;
  host->block_path = block_copy;
  spin_unlock_irqrestore(&host->lock, flags);
  return sd_result(OS_OK);
}

static os_result sd_view(os_sd_host_session *view,
                         struct sd_host_adapter **out,
                         struct os_session_core **session_out)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  os_result result = os_typed_view_session(view, OS_FAMILY_SD_HOST,
                                           &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_backend(session, OS_FAMILY_SD_HOST, &backend);
  if (result.code == OS_OK)
    {
      *out = backend->context;
      if (session_out != NULL)
        {
          *session_out = session;
        }
    }

  return result;
}

static os_result sd_open_backend(void *context,
                                 struct os_session_core *session,
                                 const os_device_open_options *options)
{
  struct sd_host_adapter *host = context;
  os_sd_host_caps caps;
  os_result result;
  irqstate_t flags;

  (void)options;
  flags = spin_lock_irqsave(&host->lock);
  if (host->opened != 0)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_BUSY);
    }

  host->opened = 1;
  spin_unlock_irqrestore(&host->lock, flags);
  memset(&caps, 0, sizeof(caps));
  caps.abi.abi_size = sizeof(caps);
  caps.abi.abi_major = 1;
  result = host->ops->describe(host->context, &caps);
  if (result.code == OS_OK &&
      (caps.abi.abi_size < sizeof(caps) || caps.abi.abi_major != 1 ||
       (caps.protocol_mask & 1u) == 0 ||
       (caps.bus_width_mask & 1u) == 0 || caps.max_bus_hz == 0 ||
       caps.media_event_capacity == 0 ||
       caps.media_event_capacity > SIZE_MAX /
                                   sizeof(struct sd_media_receipt)))
    {
      result = sd_result(OS_CONFIG_CONFLICT);
    }

  if (result.code == OS_OK)
    {
      host->media_receipts = kmm_zalloc(
          caps.media_event_capacity * sizeof(struct sd_media_receipt));
      if (host->media_receipts == NULL)
        {
          result = sd_result(OS_NO_MEMORY);
        }
      else
        {
          host->media_receipt_count = caps.media_event_capacity;
        }
    }

  if (result.code == OS_OK)
    {
      result = host->ops->initialize(host->context,
                                     os_typed_session_descriptor(session));
    }

  if (result.code == OS_OK)
    {
      result = os_typed_session_producer_bind(session, sd_media_worker, host);
      if (result.code != OS_OK)
        {
          host->ops->shutdown(host->context);
        }
    }

  flags = spin_lock_irqsave(&host->lock);
  if (result.code == OS_OK)
    {
      host->caps = caps;
      host->epoch = os_typed_registry_published_epoch();
      host->device = os_typed_session_device_id(session);
      host->session = session;
      host->initialized = true;
    }
  else
    {
      host->opened = 0;
      kmm_free(host->media_receipts);
      host->media_receipts = NULL;
      host->media_receipt_count = 0;
    }

  spin_unlock_irqrestore(&host->lock, flags);
  return result;
}

static os_result sd_close_backend(void *context,
                                  struct os_session_core *session)
{
  struct sd_host_adapter *host = context;
  os_result result;
  irqstate_t flags;
  uint32_t i;

  flags = spin_lock_irqsave(&host->lock);
  if (host->active_kind != 0 || host->starting || host->ready ||
      host->faulted ||
      host->media_pending)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_BUSY);
    }

  for (i = 0; i < host->media_receipt_count; i++)
    {
      if (host->media_receipts[i].used)
        {
          spin_unlock_irqrestore(&host->lock, flags);
          return sd_result(OS_BUSY);
        }
    }

  host->closing = true;

  spin_unlock_irqrestore(&host->lock, flags);
  result = os_typed_session_producer_unbind(session);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&host->lock);
      host->closing = false;
      spin_unlock_irqrestore(&host->lock, flags);
      return result;
    }

  result = host->ops->shutdown(host->context);
  if (result.code == OS_OK)
    {
      wd_cancel(&host->poll_wdog);
      flags = spin_lock_irqsave(&host->lock);
      host->opened = 0;
      host->initialized = false;
      host->configured = false;
      host->ready = false;
      host->session = NULL;
      spin_unlock_irqrestore(&host->lock, flags);
      kmm_free(host->media_receipts);
      host->media_receipts = NULL;
      host->media_receipt_count = 0;
    }
  else
    {
      os_typed_session_producer_bind(session, sd_media_worker, host);
      flags = spin_lock_irqsave(&host->lock);
      host->closing = false;
      spin_unlock_irqrestore(&host->lock, flags);
    }

  return result;
}

os_result sd_host_backend_report_media(os_descriptor_id descriptor,
                                        bool present)
{
  struct sd_host_adapter *host = sd_find(descriptor);
  struct os_session_core *session;
  irqstate_t flags;
  if (host == NULL)
    {
      return sd_result(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&host->lock);
  if (!host->initialized || host->closing || host->session == NULL)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_UNAVAILABLE);
    }

  if (host->media_present == present && !host->media_pending)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_OK);
    }

  host->media_present = present;
  host->media_pending = true;
  if (!present)
    {
      host->ready = false;
      host->media_removed_latched = true;
    }

  session = host->session;
  spin_unlock_irqrestore(&host->lock, flags);
  return os_typed_session_producer_notify(session);
}

static void sd_media_worker(void *context)
{
  struct sd_host_adapter *host = context;
  os_request *request = NULL;
  os_request_id marker;
  uint32_t kind;
  bool present;
  irqstate_t flags;

  flags = spin_lock_irqsave(&host->lock);
  if (!host->media_pending)
    {
      kind = host->active_kind;
      spin_unlock_irqrestore(&host->lock, flags);
      if (kind == 2)
        {
          sd_sector_worker(host);
        }

      return;
    }

  present = host->media_present && !host->media_removed_latched;
  marker = host->active_marker;
  kind = host->active_kind;
  if (kind == 1)
    {
      request = host->probe;
    }
  if (present)
    {
      host->media_pending = false;
    }

  spin_unlock_irqrestore(&host->lock, flags);
  if (!present && marker != 0)
    {
      if (kind == 2 &&
          os_typed_request_lookup(marker, OS_FAMILY_BLOCK,
                                  &request).code == OS_OK)
        {
          os_typed_request_stop_intent(request, sd_result(OS_REMOVED));
          os_typed_request_unpin(request);
        }
      else if (kind == 1 && request != NULL)
        {
          os_typed_request_stop_intent(request, sd_result(OS_REMOVED));
        }

      sd_stop_backend(host, marker);
    }
  else if (!present && marker == 0 && host->pair_active)
    {
      os_result result = sd_remove_card(host);
      if (result.code != OS_OK && !host->faulted)
        {
          sd_defer_poll(host, 1000);
        }
    }
  else if (!present && marker == 0)
    {
      flags = spin_lock_irqsave(&host->lock);
      host->media_pending = false;
      host->media_removed_latched = false;
      spin_unlock_irqrestore(&host->lock, flags);
    }

  if (kind == 2)
    {
      sd_sector_worker(host);
    }

  /* Removal remains pending until the Core pair publisher retires both IDs. */
}

static os_result sd_stop_backend(void *context, os_request_id marker)
{
  struct sd_host_adapter *host = context;
  irqstate_t flags = spin_lock_irqsave(&host->lock);
  bool active = host->active_marker == marker && host->active_kind != 0;
  bool polling = active && host->poll_waiting;
  if (polling)
    {
      host->poll_waiting = false;
    }

  spin_unlock_irqrestore(&host->lock, flags);
  if (polling)
    {
      wd_cancel(&host->poll_wdog);
      sd_schedule(host);
      return sd_result(OS_OK);
    }

  return active ? host->ops->request_stop(host->context, marker) :
                  sd_result(OS_NOT_FOUND);
}

os_result os_sd_host_backend_register(os_descriptor_id descriptor,
                                       const os_sd_host_backend_ops *ops,
                                       void *context)
{
  struct sd_host_adapter *host;
  struct os_typed_registration_info identity;
  struct os_typed_backend backend;
  os_result result;
  irqstate_t flags;

  if (descriptor == 0 || ops == NULL ||
      ops->abi.abi_size < sizeof(*ops) || ops->abi.abi_major != 1 ||
      ops->describe == NULL || ops->initialize == NULL ||
      ops->start == NULL || ops->request_stop == NULL ||
      ops->configure == NULL || ops->apply_bus_settings == NULL ||
      ops->shutdown == NULL)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  if (sd_find(descriptor) != NULL)
    {
      return sd_result(OS_BUSY);
    }

  host = kmm_zalloc(sizeof(*host));
  if (host == NULL)
    {
      return sd_result(OS_NO_MEMORY);
    }

  host->lock = SP_UNLOCKED;
  host->descriptor = descriptor;
  host->ops = ops;
  host->context = context;
  result = os_typed_registry_registration_info(descriptor, &identity);
  if (result.code == OS_OK &&
      (identity.family_id != OS_FAMILY_SD_HOST ||
       identity.role != OS_DEVICE_ROLE_PRIMARY ||
       identity.binding_id == 0))
    {
      result = sd_result(OS_TYPE_MISMATCH);
    }

  if (result.code == OS_OK)
    {
      memset(&backend, 0, sizeof(backend));
      backend.descriptor_id = descriptor;
      backend.family_id = OS_FAMILY_SD_HOST;
      backend.binding_id = identity.binding_id;
      backend.role = identity.role;
      backend.context = host;
      backend.open = sd_open_backend;
      backend.request_stop = sd_stop_backend;
      backend.close = sd_close_backend;
      backend.metadata_child_factory = sd_card_factory;
      backend.metadata_child_retire = sd_card_retire;
      result = os_typed_backend_register(&backend);
    }
  if (result.code != OS_OK)
    {
      kmm_free(host);
      return result;
    }

  flags = spin_lock_irqsave(&g_sd_hosts_lock);
  host->next = g_sd_hosts;
  g_sd_hosts = host;
  spin_unlock_irqrestore(&g_sd_hosts_lock, flags);
  return sd_result(OS_OK);
}

os_result os_sd_host_open(const char *path, uint32_t open_flags,
                          os_sd_host_session **out)
{
  os_device_open_options options;
  if (out == NULL)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (path == NULL || open_flags != OS_OPEN_CONFIG_OWNER)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  memset(&options, 0, sizeof(options));
  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.flags = open_flags;
  return os_typed_view_open_path(path, OS_FAMILY_SD_HOST, &options,
                                 (void **)out);
}

os_result os_sd_host_get_caps(os_sd_host_session *view,
                               os_sd_host_caps *out)
{
  struct sd_host_adapter *host;
  os_result result;
  irqstate_t flags;
  if (out == NULL)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return sd_result(OS_VERSION_MISMATCH);
    }

  result = sd_view(view, &host, NULL);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&host->lock);
  *out = host->caps;
  spin_unlock_irqrestore(&host->lock, flags);
  return sd_result(OS_OK);
}

os_result os_sd_host_configure(os_sd_host_session *view,
                                const os_sd_host_config *config)
{
  struct sd_host_adapter *host;
  struct os_session_core *session;
  struct os_control_call_guard *guard;
  os_result result;
  irqstate_t flags;

  if (config == NULL || config->abi.abi_size < sizeof(*config) ||
      config->abi.abi_major != 1)
    {
      return sd_result(OS_VERSION_MISMATCH);
    }

  result = sd_view(view, &host, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (config->maximum_bus_hz == 0 ||
      config->maximum_bus_hz > host->caps.max_bus_hz ||
      (config->allowed_bus_width_mask & 1u) == 0 ||
      (config->allowed_bus_width_mask & ~host->caps.bus_width_mask) != 0 ||
      (config->allowed_timing_mask & 1u) == 0 ||
      (config->allowed_timing_mask & ~host->caps.timing_mask) != 0)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  result = os_session_control_enter(session, &guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&host->lock);
  if (host->active_kind != 0 || host->ready || host->media_pending ||
      host->faulted)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      result = sd_result(OS_BUSY);
    }
  else
    {
      host->starting = true;
      spin_unlock_irqrestore(&host->lock, flags);
      result = host->ops->configure(host->context, config);
      flags = spin_lock_irqsave(&host->lock);
      if (result.code == OS_OK)
        {
          host->config = *config;
          host->configured = true;
        }

      host->starting = false;
      spin_unlock_irqrestore(&host->lock, flags);
    }

  os_session_control_mark_quiesced(guard);
  os_session_control_leave(guard);
  return result;
}

os_result os_sd_host_get_card(os_sd_host_session *view,
                               os_sd_card_info *out)
{
  struct sd_host_adapter *host;
  os_result result;
  irqstate_t flags;
  if (out == NULL)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  result = sd_view(view, &host, NULL);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&host->lock);
  result = host->ready ? sd_result(OS_OK) :
           host->active_kind == 1 ? sd_result(OS_PENDING) :
                                    sd_result(OS_NOT_FOUND);
  if (result.code == OS_OK)
    {
      *out = host->card;
    }

  spin_unlock_irqrestore(&host->lock, flags);
  return result;
}

os_result sd_host_card_snapshot(os_descriptor_id descriptor,
                                 os_sd_card_info *out)
{
  struct sd_host_adapter *host = sd_find(descriptor);
  irqstate_t flags;
  if (host == NULL || out == NULL)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&host->lock);
  if (!host->ready)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_UNAVAILABLE);
    }

  *out = host->card;
  spin_unlock_irqrestore(&host->lock, flags);
  return sd_result(OS_OK);
}

os_result os_sd_host_close(os_sd_host_session *view, os_deadline deadline)
{
  return os_typed_view_close(view, deadline);
}

os_result os_sd_host_release(os_sd_host_session *view)
{
  return os_typed_view_release(view);
}

static void sd_media_deliver(void *context, const void *event)
{
  struct sd_media_receiver *receiver = context;
  receiver->callback(receiver->context, event);
}

os_result os_sd_host_subscribe_media(os_sd_host_session *view,
                                     os_sd_media_callback callback,
                                     void *context, os_subscription **out)
{
  struct os_session_core *session;
  struct sd_host_adapter *host;
  struct sd_media_receiver *receiver;
  os_result result;

  if (callback == NULL || out == NULL)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  result = sd_view(view, &host, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  receiver = kmm_malloc(sizeof(*receiver));
  if (receiver == NULL)
    {
      return sd_result(OS_NO_MEMORY);
    }

  receiver->callback = callback;
  receiver->context = context;
  result = os_typed_subscription_create(session, 1u,
                                         sd_media_deliver, receiver,
                                         kmm_free, out);
  if (result.code != OS_OK)
    {
      kmm_free(receiver);
    }

  return result;
}

static void sd_probe_deliver(void *context, os_request *request)
{
  struct sd_probe_payload *payload = context;
  os_sd_probe_result result;
  if (payload->callback == NULL)
    {
      return;
    }

  memset(&result, 0, sizeof(result));
  result.completion.abi.abi_size = sizeof(result);
  result.completion.abi.abi_major = 1;
  if (os_sd_host_request_get_result(request, &result).code == OS_OK)
    {
      payload->callback(payload->callback_context,
                        os_typed_request_id(request), &result);
    }
}

static void sd_probe_finish(struct sd_host_adapter *host, os_result status)
{
  struct sd_probe_payload *payload;
  os_request *request = host->probe;
  const void *data;
  irqstate_t flags;

  if (request == NULL ||
      os_typed_request_peek_payload(request, SD_PROBE_OPERATION,
                                    &data).code != OS_OK)
    {
      return;
    }

  payload = (struct sd_probe_payload *)data;
  wd_cancel(&host->poll_wdog);
  payload->result.completion.result = status;
  if (status.code == OS_OK)
    {
      payload->result.card = host->card;
    }
  else
    {
      memset(&payload->result.card, 0, sizeof(payload->result.card));
    }

  flags = spin_lock_irqsave(&host->lock);
  host->active_kind = 0;
  host->active_marker = 0;
  host->probe = NULL;
  spin_unlock_irqrestore(&host->lock, flags);
  os_typed_request_mark_quiesced(request, status);
  os_typed_request_publish_terminal(request);
  if (host->media_pending && host->session != NULL)
    {
      os_typed_session_producer_notify(host->session);
    }
}

static os_result sd_start_command(struct sd_host_adapter *host,
                                   const struct sd_protocol_command *command)
{
  os_result result;
  os_sd_host_backend_plan *plan = &host->command_plan;

  memset(plan, 0, sizeof(*plan));
  plan->abi.abi_size = sizeof(*plan);
  plan->abi.abi_major = 1;
  plan->marker = host->active_marker;
  plan->report_epoch = host->epoch;
  plan->route = command->metadata_bytes != 0 ?
                host->metadata_route : host->command_route;
  plan->direction = command->metadata_bytes != 0 ? 2 : 0;
  plan->cpu_bytes = command->metadata_bytes != 0 ?
                    host->protocol.scr : NULL;
  plan->length_bytes = command->metadata_bytes;
  plan->command_index = command->index;
  plan->command_argument = command->argument;
  plan->response_kind = command->response_kind;
  host->response_pending = false;
  host->complete_pending = false;
  host->quiesced_pending = false;
  host->command_complete = false;
  host->command_quiesced = false;
  host->command_status = sd_result(OS_OK);
  if (command->metadata_bytes != 0 &&
      host->metadata_route == OS_TRANSPORT_MODE_DMA)
    {
      result = sd_prepare_metadata(host);
      if (result.code != OS_OK)
        {
          return result;
        }

      plan->cpu_bytes = NULL;
    }

  host->command_live = true;
  result = host->ops->start(host->context, plan);
  if (result.code != OS_OK)
    {
      host->command_live = false;
      sd_release_metadata(host, result);
    }
  return result;
}

static os_result sd_prepare_metadata(struct sd_host_adapter *host)
{
  os_transport_path_desc path;
  os_dma_channel_info channel;
  os_resource_claim claim;
  os_resource_group_description group;
  os_dma_prepare_options options;
  os_cpu_buffer_range range;
  os_master_id cpu;
  os_deadline now;
  os_result result;

  memset(&path, 0, sizeof(path));
  result = os_typed_transport_path_get(host->metadata_path, host->epoch,
                                       &path, &cpu);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (path.id != host->metadata_path || path.channel_group_id == 0 ||
      path.master_id == 0 || path.maximum_bytes < 8)
    {
      return sd_result(OS_CONFIG_CONFLICT);
    }

  result = os_dma_buffer_allocate(path.id, OS_TRANSPORT_DIRECTION_RX, 8,
                                  &host->metadata_buffer);
  if (result.code != OS_OK)
    {
      return result;
    }

  memset(&range, 0, sizeof(range));
  result = os_dma_buffer_get_range(host->metadata_buffer, &range);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  host->metadata_bytes = range.data;
  memset(&claim, 0, sizeof(claim));
  claim.abi.abi_size = sizeof(claim);
  claim.abi.abi_major = 1;
  claim.consumer = host->device;
  claim.epoch = host->epoch;
  claim.resource.kind = OS_RESOURCE_DMA_ROUTE;
  claim.resource.id = path.channel_group_id;
  claim.use = OS_RESOURCE_USE_RUN;
  claim.constraint_index = host->metadata_constraint;
  memset(&group, 0, sizeof(group));
  group.abi.abi_size = sizeof(group);
  group.abi.abi_major = 1;
  group.claims = &claim;
  group.claim_count = 1;
  now.monotonic_ns = os_typed_now_ns();
  result = os_resource_group_acquire(&group, now,
                                     &host->metadata_channel);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  memset(&channel, 0, sizeof(channel));
  channel.abi.abi_size = sizeof(channel);
  channel.abi.abi_major = 1;
  result = os_dma_resource_group_get_channel(host->metadata_channel,
                                              path.channel_group_id,
                                              &channel);
  if (result.code != OS_OK || channel.epoch != host->epoch ||
      channel.path_id != path.id || channel.master_id != path.master_id ||
      channel.route_id != path.route_id)
    {
      result = result.code == OS_OK ?
               sd_result(OS_CONFIG_CONFLICT) : result;
      goto fail;
    }

  memset(&options, 0, sizeof(options));
  options.device_id = host->device;
  options.cpu_id = cpu;
  options.path_id = path.id;
  options.direction = OS_TRANSPORT_DIRECTION_RX;
  options.allow_bounce = host->metadata_allow_bounce;
  options.range = range;
  result = os_dma_prepare(&options, &host->metadata_mapping);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  result = os_dma_mapping_get_info(host->metadata_mapping,
                                   &host->command_plan.dma);
  if (result.code != OS_OK ||
      host->command_plan.dma.report_epoch != host->epoch ||
      host->command_plan.dma.path_id != path.id ||
      host->command_plan.dma.master_id != channel.master_id ||
      host->command_plan.dma.route != path.route_id ||
      host->command_plan.dma.length < 8)
    {
      result = result.code == OS_OK ?
               sd_result(OS_CONFIG_CONFLICT) : result;
      goto fail;
    }

  result = os_dma_mapping_mark_submitted(host->metadata_mapping);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  host->metadata_submitted = true;
  return sd_result(OS_OK);

fail:
  sd_release_metadata(host, result);
  return result;
}

static os_result sd_release_metadata(struct sd_host_adapter *host,
                                      os_result status)
{
  os_dma_completion_info done;
  os_result result;
  if (host->metadata_mapping != NULL)
    {
      if (host->metadata_submitted)
        {
          memset(&done, 0, sizeof(done));
          done.hardware_quiesced = 1;
          done.status = status;
          done.valid_bytes = status.code == OS_OK ? 8 : 0;
          result = os_dma_mapping_complete(host->metadata_mapping, &done);
          if (result.code != OS_OK)
            {
              return result;
            }

          host->metadata_submitted = false;
        }

      result = os_dma_mapping_release(host->metadata_mapping);
      if (result.code != OS_OK)
        {
          return result;
        }

      host->metadata_mapping = NULL;
    }

  if (status.code == OS_OK && host->metadata_bytes != NULL)
    {
      memcpy(host->protocol.scr, host->metadata_bytes, 8);
    }

  if (host->metadata_buffer != NULL)
    {
      result = os_dma_buffer_release(host->metadata_buffer);
      if (result.code != OS_OK)
        {
          return result;
        }

      host->metadata_buffer = NULL;
      host->metadata_bytes = NULL;
    }

  if (host->metadata_channel != NULL)
    {
      result = os_resource_group_release(host->metadata_channel);
      if (result.code != OS_OK)
        {
          return result;
        }

      host->metadata_channel = NULL;
    }

  return sd_result(OS_OK);
}

static os_result sd_publish_card(struct sd_host_adapter *host)
{
  const os_typed_dynamic_child_type card_type = {OS_FAMILY_NONE, 0, 0};
  os_typed_dynamic_child_type block_type;
  os_device_info card_info;
  os_device_info block_info;
  os_registry_publication_result publication;
  const os_platform_snapshot *borrowed_snapshot;
  os_platform_report *actual = NULL;
  os_result result;
  os_result end_result;
  os_epoch source = host->epoch;
  irqstate_t flags;
  bool snapshot_retained = false;

  if (host->block_binding_id == 0 || host->card_path == NULL ||
      host->block_path == NULL || host->faulted || host->pair_active ||
      host->next_media_generation == UINT64_MAX)
    {
      return sd_result(OS_UNAVAILABLE);
    }

  block_type.family_id = OS_FAMILY_BLOCK;
  block_type.binding_id = host->block_binding_id;
  block_type.role = OS_DEVICE_ROLE_PRIMARY;
  memset(&card_info, 0, sizeof(card_info));
  card_info.abi.abi_size = sizeof(card_info);
  card_info.abi.abi_major = 1;
  memset(&block_info, 0, sizeof(block_info));
  block_info.abi.abi_size = sizeof(block_info);
  block_info.abi.abi_major = 1;
  result = os_typed_dynamic_pair_reserve(source, host->device,
                                         &card_type, &block_type,
                                         &card_info, &block_info);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&host->lock);
  host->next_media_generation++;
  host->card.card_id = card_info.device_id;
  host->card.media_generation = host->next_media_generation;
  spin_unlock_irqrestore(&host->lock, flags);
  memset(host->children, 0, sizeof(host->children));
  host->children[0].device_id = card_info.device_id;
  host->children[0].generation = card_info.generation;
  host->children[0].descriptor_id = card_info.descriptor_id;
  host->children[0].parent_device_id = host->device;
  host->children[0].family_id = OS_FAMILY_NONE;
  host->children[0].path = host->card_path;
  host->children[1].device_id = block_info.device_id;
  host->children[1].generation = block_info.generation;
  host->children[1].descriptor_id = block_info.descriptor_id;
  host->children[1].parent_device_id = card_info.device_id;
  host->children[1].family_id = OS_FAMILY_BLOCK;
  host->children[1].binding_id = host->block_binding_id;
  host->children[1].role = OS_DEVICE_ROLE_PRIMARY;
  host->children[1].path = host->block_path;

  result = os_typed_dynamic_pair_registration_begin(
      source, host->children, 2, &host->card, &borrowed_snapshot);
  if (result.code != OS_OK)
    {
      host->faulted = true;
      return result;
    }

  result = os_typed_snapshot_retain(borrowed_snapshot);
  if (result.code == OS_OK)
    {
      snapshot_retained = true;
      result = sd_block_register_instance(block_info.descriptor_id,
                                           host->descriptor, &host->card);
    }

  end_result = os_typed_publication_registration_end(borrowed_snapshot);
  if (result.code == OS_OK)
    {
      result = end_result;
    }

  if (result.code == OS_OK)
    {
      result = os_typed_platform_actual_candidate_collect(
          borrowed_snapshot, &actual);
    }

  if (snapshot_retained &&
      os_platform_snapshot_release((os_platform_snapshot *)
                                   borrowed_snapshot).code != OS_OK)
    {
      host->faulted = true;
      return sd_result(OS_UNAVAILABLE);
    }

  if (result.code != OS_OK)
    {
      host->faulted = true;
      host->retained_report = actual;
      return result;
    }

  flags = spin_lock_irqsave(&host->lock);
  if (host->active_kind != 1 || host->epoch != source ||
      host->media_removed_latched || host->card.card_id != card_info.device_id ||
      host->card.media_generation != host->next_media_generation)
    {
      host->faulted = true;
      host->retained_report = actual;
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_REMOVED);
    }

  spin_unlock_irqrestore(&host->lock, flags);

  memset(&publication, 0, sizeof(publication));
  publication.abi.abi_size = sizeof(publication);
  publication.abi.abi_major = 1;
  result = os_typed_dynamic_children_publish(
      source, OS_TYPED_DYNAMIC_ADD, host->children, 2, actual,
      &publication);
  if (result.code != OS_OK)
    {
      host->faulted = true;
      host->retained_report = actual;
      return result;
    }

  os_platform_report_release(actual);
  flags = spin_lock_irqsave(&host->lock);
  host->epoch = publication.effective_epoch;
  host->ready = true;
  host->pair_active = true;
  spin_unlock_irqrestore(&host->lock, flags);
  result = os_typed_dynamic_publish_finish(source,
                                            card_info.device_id,
                                            block_info.device_id);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&host->lock);
      host->ready = false;
      host->faulted = true;
      spin_unlock_irqrestore(&host->lock, flags);
      return result;
    }

  sd_media_emit(host, 3, host->card, sd_result(OS_OK));
  return sd_result(OS_OK);
}

static os_result sd_remove_card(struct sd_host_adapter *host)
{
  os_typed_publication_frame *frame;
  os_request *draining_request;
  const os_platform_snapshot *snapshot;
  os_registry_publication_result publication;
  os_platform_report *actual = NULL;
  os_sd_card_info old_card;
  os_epoch source;
  os_result result;
  irqstate_t flags;
  os_request_id draining_marker;

  flags = spin_lock_irqsave(&host->lock);
  draining_marker = host->draining_block_marker;
  spin_unlock_irqrestore(&host->lock, flags);
  if (draining_marker != 0 &&
      os_typed_request_lookup(draining_marker, OS_FAMILY_BLOCK,
                              &draining_request).code == OS_OK)
    {
      os_typed_request_unpin(draining_request);
      return sd_result(OS_BUSY);
    }

  flags = spin_lock_irqsave(&host->lock);
  host->draining_block_marker = 0;
  spin_unlock_irqrestore(&host->lock, flags);

  result = os_typed_session_execution_acquire(host->session, &frame,
                                               &source);
  if (result.code != OS_OK)
    {
      return result;
    }

  snapshot = os_typed_publication_snapshot(frame);
  result = os_typed_platform_actual_candidate_collect(snapshot, &actual);
  os_typed_publication_release(frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&host->lock);
  if (!host->pair_active || host->active_kind != 0 ||
      !host->media_removed_latched || host->faulted)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      os_platform_report_release(actual);
      return sd_result(OS_BUSY);
    }

  old_card = host->card;
  spin_unlock_irqrestore(&host->lock, flags);
  memset(&publication, 0, sizeof(publication));
  publication.abi.abi_size = sizeof(publication);
  publication.abi.abi_major = 1;
  result = os_typed_dynamic_children_publish(
      source, OS_TYPED_DYNAMIC_REMOVE, host->children, 2, actual,
      &publication);
  if (result.code != OS_OK)
    {
      host->faulted = true;
      host->retained_report = actual;
      return result;
    }

  os_platform_report_release(actual);
  flags = spin_lock_irqsave(&host->lock);
  host->epoch = publication.effective_epoch;
  host->pair_active = false;
  host->ready = false;
  spin_unlock_irqrestore(&host->lock, flags);
  result = os_typed_dynamic_publish_finish(source,
                                            host->children[0].device_id,
                                            host->children[1].device_id);
  if (result.code != OS_OK)
    {
      host->faulted = true;
      return result;
    }

  flags = spin_lock_irqsave(&host->lock);
  host->media_removed_latched = false;
  host->media_pending = false;
  spin_unlock_irqrestore(&host->lock, flags);
  sd_media_emit(host, 2, old_card, sd_result(OS_REMOVED));
  return sd_result(OS_OK);
}

static void sd_probe_worker(void *context)
{
  struct sd_host_adapter *host = context;
  struct sd_protocol_command command;
  os_sd_bus_settings settings;
  os_sd_bus_observed observed;
  os_sd_command_response response;
  os_result result;
  os_result stop_reason;
  irqstate_t flags;
  bool complete;
  bool quiesced;
  bool response_ready;

  if (host->probe == NULL)
    {
      return;
    }

  if (host->ready)
    {
      sd_probe_finish(host, sd_result(OS_OK));
      return;
    }

  if (host->poll_waiting)
    {
      return;
    }

  if (host->probe_failure.code != OS_OK)
    {
      result = sd_release_metadata(host, host->probe_failure);
      if (result.code != OS_OK)
        {
          sd_defer_poll(host, 10);
          return;
        }

      sd_probe_finish(host, host->probe_failure);
      return;
    }

  if (os_typed_request_stop_reason(host->probe, &stop_reason).code == OS_OK)
    {
      flags = spin_lock_irqsave(&host->lock);
      quiesced = host->quiesced_pending || host->command_quiesced ||
                 !host->command_live;
      spin_unlock_irqrestore(&host->lock, flags);
      if (!quiesced)
        {
          host->ops->request_stop(host->context, host->active_marker);
          return;
        }

      if (sd_release_metadata(host, stop_reason).code != OS_OK)
        {
          sd_defer_poll(host, 10);
          return;
        }

      sd_probe_finish(host, stop_reason);
      return;
    }

  if (os_typed_now_ns() >= host->probe_deadline.monotonic_ns)
    {
      flags = spin_lock_irqsave(&host->lock);
      quiesced = host->quiesced_pending || host->command_quiesced ||
                 !host->command_live;
      spin_unlock_irqrestore(&host->lock, flags);
      if (!quiesced)
        {
          host->ops->request_stop(host->context, host->active_marker);
          return;
        }

      if (sd_release_metadata(host, sd_result(OS_TIMEOUT)).code != OS_OK)
        {
          sd_defer_poll(host, 10);
          return;
        }

      sd_probe_finish(host, sd_result(OS_TIMEOUT));
      return;
    }

  if (!host->starting && host->protocol.stage == 0 &&
      host->bus.actual_bus_hz == 0)
    {
      memset(&settings, 0, sizeof(settings));
      settings.abi.abi_size = sizeof(settings);
      settings.abi.abi_major = 1;
      settings.requested_bus_hz = host->config.maximum_bus_hz < 400000 ?
                                  host->config.maximum_bus_hz : 400000;
      settings.bus_width_bits = 1;
      settings.timing = 1;
      settings.signal_microvolt = 3300000;
      memset(&observed, 0, sizeof(observed));
      result = host->ops->apply_bus_settings(host->context, &settings,
                                              &observed);
      if (result.code != OS_OK || observed.actual_bus_hz == 0 ||
          observed.actual_bus_hz > settings.requested_bus_hz ||
          observed.bus_width_bits != 1 || observed.timing != 1 ||
          observed.signal_microvolt != settings.signal_microvolt)
        {
          sd_probe_finish(host, result.code == OS_OK ?
                          sd_result(OS_CONFIG_CONFLICT) : result);
          return;
        }

      host->bus = observed;
      result = os_typed_request_mark_prepared(host->probe);
      if (result.code != OS_OK)
        {
          sd_probe_finish(host, result);
          return;
        }

      result = os_typed_request_mark_started(host->probe);
      if (result.code != OS_OK)
        {
          sd_probe_finish(host, result);
          return;
        }
    }

  flags = spin_lock_irqsave(&host->lock);
  complete = host->complete_pending;
  quiesced = host->quiesced_pending;
  response_ready = host->response_pending;
  response = host->response;
  if (complete)
    {
      host->command_complete = true;
      host->complete_pending = false;
    }

  if (quiesced)
    {
      host->command_quiesced = true;
      host->quiesced_pending = false;
      host->starting = false;
    }

  spin_unlock_irqrestore(&host->lock, flags);
  if (host->command_complete && host->command_quiesced)
    {
      if (host->metadata_buffer != NULL ||
          host->metadata_mapping != NULL ||
          host->metadata_channel != NULL)
        {
          result = sd_release_metadata(host, host->command_status);
          if (result.code != OS_OK)
            {
              sd_defer_poll(host, 10);
              return;
            }
        }

      if (!response_ready && host->command_status.code != OS_OK)
        {
          memset(&response, 0, sizeof(response));
          response.status = host->command_status;
          response_ready = true;
        }
      else if (!response_ready &&
               sd_protocol_next(&host->protocol, &command).code == OS_OK &&
               command.response_kind == 0)
        {
          memset(&response, 0, sizeof(response));
          response.status = sd_result(OS_OK);
          response_ready = true;
        }

      if (!response_ready)
        {
          return;
        }

      flags = spin_lock_irqsave(&host->lock);
      host->response_pending = false;
      spin_unlock_irqrestore(&host->lock, flags);
      result = sd_protocol_accept(&host->protocol, &response);
      if (result.code != OS_OK && result.code != OS_PENDING)
        {
          sd_probe_finish(host, result);
          return;
        }

      /* OCR bit 21 covers the 3.3-3.4 V window actually applied above. */
      if ((host->protocol.ocr & UINT32_C(0x80000000)) != 0 &&
          (host->protocol.ocr & (UINT32_C(1) << 21)) == 0)
        {
          sd_probe_finish(host, sd_result(OS_UNSUPPORTED));
          return;
        }

      host->command_complete = false;
      host->command_quiesced = false;
      host->command_live = false;
      if (result.code == OS_PENDING)
        {
          result = sd_defer_poll(host, 10);
          if (result.code != OS_OK)
            {
              sd_probe_finish(host, result);
            }

          return;
        }
    }

  if (host->starting || host->command_live)
    {
      return;
    }

  result = sd_protocol_next(&host->protocol, &command);
  if (result.code == OS_NOT_FOUND)
    {
      result = sd_protocol_card(&host->protocol, &host->card);
      if (result.code == OS_OK)
        {
          if (host->card.bus_width_bits != host->bus.bus_width_bits)
            {
              memset(&settings, 0, sizeof(settings));
              settings.abi.abi_size = sizeof(settings);
              settings.abi.abi_major = 1;
              settings.requested_bus_hz = host->bus.actual_bus_hz;
              settings.bus_width_bits = host->card.bus_width_bits;
              settings.timing = host->bus.timing;
              settings.signal_microvolt = host->bus.signal_microvolt;
              result = host->ops->apply_bus_settings(host->context,
                                                      &settings, &observed);
              if (result.code == OS_OK &&
                  (observed.actual_bus_hz == 0 ||
                   observed.actual_bus_hz > settings.requested_bus_hz ||
                   observed.bus_width_bits != settings.bus_width_bits ||
                   observed.timing != settings.timing ||
                   observed.signal_microvolt != settings.signal_microvolt))
                {
                  result = sd_result(OS_CONFIG_CONFLICT);
                }

              if (result.code == OS_OK)
                {
                  host->bus = observed;
                }
            }

          if (result.code == OS_OK)
            {
              if ((host->config.allowed_timing_mask & 2u) == 0 ||
                  (host->caps.timing_mask & 2u) == 0)
                {
                  result = sd_result(OS_UNSUPPORTED);
                }
              else
                {
                  memset(&settings, 0, sizeof(settings));
                  settings.abi.abi_size = sizeof(settings);
                  settings.abi.abi_major = 1;
                  settings.requested_bus_hz = host->config.maximum_bus_hz <
                                              25000000 ?
                                              host->config.maximum_bus_hz :
                                              25000000;
                  settings.bus_width_bits = host->card.bus_width_bits;
                  settings.timing = 2;
                  settings.signal_microvolt = host->bus.signal_microvolt;
                  result = host->ops->apply_bus_settings(host->context,
                                                          &settings, &observed);
                  if (result.code == OS_OK &&
                      (observed.actual_bus_hz == 0 ||
                       observed.actual_bus_hz > settings.requested_bus_hz ||
                       observed.bus_width_bits != settings.bus_width_bits ||
                       observed.timing != settings.timing ||
                       observed.signal_microvolt !=
                       settings.signal_microvolt))
                    {
                      result = sd_result(OS_CONFIG_CONFLICT);
                    }

                  if (result.code == OS_OK)
                    {
                      host->bus = observed;
                    }
                }
            }

          host->card.bus_hz = host->bus.actual_bus_hz;
          host->card.timing = host->bus.timing;
        }

      if (result.code == OS_OK)
        {
          result = sd_publish_card(host);
        }

      sd_probe_finish(host, result);
      return;
    }

  if (result.code != OS_OK)
    {
      sd_probe_finish(host, result);
      return;
    }

  flags = spin_lock_irqsave(&host->lock);
  host->starting = true;
  spin_unlock_irqrestore(&host->lock, flags);
  result = sd_start_command(host, &command);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&host->lock);
      host->starting = false;
      spin_unlock_irqrestore(&host->lock, flags);
      if (host->metadata_mapping != NULL ||
          host->metadata_buffer != NULL ||
          host->metadata_channel != NULL)
        {
          host->probe_failure = result;
          sd_defer_poll(host, 10);
        }
      else
        {
          sd_probe_finish(host, result);
        }
    }
}

os_result os_sd_host_submit_probe(os_sd_host_session *view,
                                   const os_submit_options *options,
                                   os_sd_probe_completion completion,
                                   void *context, os_request **out)
{
  struct sd_host_adapter *host;
  struct os_session_core *session;
  struct sd_probe_payload *payload;
  os_typed_publication_frame *execution_frame;
  os_epoch execution_epoch;
  os_transport_policy_entry command_policy;
  os_transport_policy_entry metadata_policy;
  os_result result;
  irqstate_t flags;
  uint32_t constraint;

  if (out == NULL || options == NULL)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      return sd_result(OS_VERSION_MISMATCH);
    }

  if (options->flags != 0 || options->reserved != 0 ||
      options->buffer_policy != OS_BUFFER_BORROW ||
      options->deadline.monotonic_ns <= os_typed_now_ns())
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  result = sd_view(view, &host, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_execution_acquire(session, &execution_frame,
                                               &execution_epoch);
  if (result.code != OS_OK)
    {
      return result;
    }

  os_typed_publication_release(execution_frame);
  flags = spin_lock_irqsave(&host->lock);
  if (host->active_kind == 0)
    {
      host->epoch = execution_epoch;
    }

  spin_unlock_irqrestore(&host->lock, flags);

  memset(&command_policy, 0, sizeof(command_policy));
  result = os_typed_transport_get(host->descriptor, 1,
                                  OS_TRANSPORT_DIRECTION_NONE, host->epoch,
                                  &command_policy, &constraint);
  if (result.code != OS_OK)
    {
      return result;
    }

  memset(&metadata_policy, 0, sizeof(metadata_policy));
  result = os_typed_transport_get(host->descriptor, 2,
                                  OS_TRANSPORT_DIRECTION_RX, host->epoch,
                                  &metadata_policy, &constraint);
  if (result.code != OS_OK)
    {
      return result;
    }

  if ((command_policy.mode != OS_TRANSPORT_MODE_PIO &&
       command_policy.mode != OS_TRANSPORT_MODE_IRQ) ||
      (metadata_policy.mode != OS_TRANSPORT_MODE_PIO &&
       metadata_policy.mode != OS_TRANSPORT_MODE_IRQ &&
       metadata_policy.mode != OS_TRANSPORT_MODE_DMA))
    {
      return sd_result(OS_UNSUPPORTED);
    }

  flags = spin_lock_irqsave(&host->lock);
  result = !host->configured ? sd_result(OS_CONFIG_CONFLICT) :
           host->faulted ? sd_result(OS_UNAVAILABLE) :
           host->media_removed_latched ? sd_result(OS_REMOVED) :
           host->active_kind != 0 || host->starting ? sd_result(OS_BUSY) :
           sd_result(OS_OK);
  if (result.code == OS_OK)
    {
      host->starting = true;
    }

  spin_unlock_irqrestore(&host->lock, flags);
  if (result.code != OS_OK)
    {
      return result;
    }

  payload = kmm_zalloc(sizeof(*payload));
  if (payload == NULL)
    {
      result = sd_result(OS_NO_MEMORY);
      goto reject;
    }

  payload->host = host;
  payload->callback = completion;
  payload->callback_context = context;
  payload->result.completion.abi.abi_size = sizeof(payload->result);
  payload->result.completion.abi.abi_major = 1;
  result = os_typed_request_admit(session, SD_PROBE_OPERATION, 0, 0, options,
                                  false, completion != NULL ?
                                  sd_probe_deliver : NULL, payload, out);
  if (result.code != OS_OK)
    {
      kmm_free(payload);
      goto reject;
    }

  payload->result.completion.request_id = os_typed_request_id(*out);
  result = os_typed_request_set_payload(*out, payload, kmm_free);
  if (result.code != OS_OK)
    {
      payload->result.completion.result = result;
      os_typed_request_mark_quiesced(*out, result);
      os_typed_request_publish_terminal(*out);
      goto reject;
    }

  flags = spin_lock_irqsave(&host->lock);
  host->probe = *out;
  host->command_route = command_policy.mode;
  host->metadata_route = metadata_policy.mode;
  host->metadata_path = metadata_policy.path_id;
  host->metadata_allow_bounce = metadata_policy.allow_bounce;
  host->metadata_constraint = constraint;
  host->active_marker = os_typed_request_id(*out);
  host->active_kind = 1;
  host->probe_deadline = options->deadline;
  host->probe_failure = sd_result(OS_OK);
  if (!host->ready)
    {
      host->bus.actual_bus_hz = 0;
    }
  host->starting = false;
  spin_unlock_irqrestore(&host->lock, flags);
  result = host->ready ? sd_result(OS_OK) :
           sd_protocol_begin(&host->protocol,
                             host->config.allowed_bus_width_mask & 3u,
                             3300000);
  if (result.code != OS_OK)
    {
      sd_probe_finish(host, result);
      return sd_result(OS_OK);
    }

  os_typed_request_schedule(*out, sd_probe_worker, host);
  return sd_result(OS_OK);

reject:
  flags = spin_lock_irqsave(&host->lock);
  host->starting = false;
  spin_unlock_irqrestore(&host->lock, flags);
  return result;
}

os_result os_sd_host_backend_report_response(os_descriptor_id descriptor,
                                              const os_sd_command_response *response)
{
  struct sd_host_adapter *host = sd_find(descriptor);
  irqstate_t flags;

  if (host == NULL || response == NULL ||
      (response->valid_response_bits != 0 &&
       response->valid_response_bits != 32 &&
       response->valid_response_bits != 128))
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&host->lock);
  if (host->active_marker != response->marker ||
      host->active_kind == 0 || host->response_pending)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_NOT_FOUND);
    }

  host->response = *response;
  host->response_pending = true;
  spin_unlock_irqrestore(&host->lock, flags);
  sd_schedule(host);
  return sd_result(OS_OK);
}

os_result os_sd_host_backend_report(os_descriptor_id descriptor,
                                     const os_sd_host_backend_notice *notice)
{
  struct sd_host_adapter *host = sd_find(descriptor);
  irqstate_t flags;

  if (host == NULL || notice == NULL || notice->unit_kind != 1 ||
      (notice->notice_kind != 1 && notice->notice_kind != 2 &&
       notice->notice_kind != 3))
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&host->lock);
  if (host->active_kind == 0 || host->active_marker != notice->marker ||
      (host->active_kind == 1 &&
       (notice->completed_units != 0 || notice->uncertain_units != 0)) ||
      (host->active_kind == 2 &&
       (notice->completed_units > 1 || notice->uncertain_units > 1)) ||
      (notice->notice_kind == 2 && host->complete_pending) ||
      (notice->notice_kind == 3 && host->quiesced_pending))
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_NOT_FOUND);
    }

  if (notice->notice_kind == 2)
    {
      host->notice = *notice;
      host->command_status = notice->status;
      host->complete_pending = true;
    }
  else if (notice->notice_kind == 3)
    {
      host->quiesced_pending = true;
    }

  spin_unlock_irqrestore(&host->lock, flags);
  sd_schedule(host);
  return sd_result(OS_OK);
}

os_result sd_host_sector_start(os_descriptor_id descriptor,
                                const os_block_backend_plan *plan,
                                os_descriptor_id block_descriptor)
{
  struct sd_host_adapter *host = sd_find(descriptor);
  os_typed_publication_frame *execution_frame;
  os_epoch execution_epoch;
  os_result result;
  irqstate_t flags;
  uint32_t argument;
  if (host == NULL || plan == NULL || block_descriptor == 0)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  if (plan->abi.abi_size < sizeof(*plan) ||
      plan->abi.abi_major != 1 || plan->marker == 0 ||
      plan->route != OS_BLOCK_ROUTE_FORWARDED ||
      plan->block_count != 1 || plan->block_bytes != 512 ||
      plan->length_bytes != 512 || plan->reserved != 0 ||
      plan->cpu_bytes == NULL ||
      (plan->operation != SD_BLOCK_READ &&
       plan->operation != SD_BLOCK_WRITE))
    {
      return sd_result(OS_UNSUPPORTED);
    }

  result = os_typed_session_execution_acquire(host->session,
                                               &execution_frame,
                                               &execution_epoch);
  if (result.code != OS_OK)
    {
      return result;
    }

  os_typed_publication_release(execution_frame);

  flags = spin_lock_irqsave(&host->lock);
  if (!host->ready || plan->report_epoch != execution_epoch)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_UNAVAILABLE);
    }

  host->epoch = execution_epoch;

  if (host->active_kind != 0 || host->starting)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_BUSY);
    }

  if (plan->lba >= host->card.block_count ||
      (plan->operation == SD_BLOCK_WRITE && host->card.write_protected))
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_INVALID_ARGUMENT);
    }

  if (plan->direction != (plan->operation == SD_BLOCK_READ ?
                          OS_TRANSPORT_DIRECTION_RX :
                          OS_TRANSPORT_DIRECTION_TX))
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_INVALID_ARGUMENT);
    }

  result = sd_protocol_sector_argument(plan->lba,
                                        host->protocol.block_addressed,
                                        &argument);
  if (result.code != OS_OK)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return result;
    }

  host->block_plan = *plan;
  host->block_descriptor = block_descriptor;
  host->active_marker = plan->marker;
  host->active_kind = 2;
  host->sector_operation = plan->operation;
  host->sector_stage = 1;
  host->status_polls = 0;
  host->block_complete_reported = false;
  host->block_quiesced_reported = false;
  memset(&host->sector_data_notice, 0, sizeof(host->sector_data_notice));
  host->starting = true;
  spin_unlock_irqrestore(&host->lock, flags);
  result = sd_prepare_sector_transport(host);
  if (result.code != OS_OK)
    {
      if (host->mapping != NULL || host->channel != NULL)
        {
          sd_sector_deferred_failure(host, result);
          return sd_result(OS_OK);
        }

      flags = spin_lock_irqsave(&host->lock);
      host->active_kind = 0;
      host->active_marker = 0;
      host->starting = false;
      spin_unlock_irqrestore(&host->lock, flags);
      return result;
    }

  result = sd_start_sector_data(host);
  if (result.code != OS_OK)
    {
      os_result cleanup = sd_release_sector_transport(host, result);
      if (cleanup.code != OS_OK)
        {
          sd_sector_deferred_failure(host, result);
          return sd_result(OS_OK);
        }

      flags = spin_lock_irqsave(&host->lock);
      host->active_kind = 0;
      host->active_marker = 0;
      host->starting = false;
      spin_unlock_irqrestore(&host->lock, flags);
    }

  return result;
}

static void sd_sector_deferred_failure(struct sd_host_adapter *host,
                                        os_result reason)
{
  irqstate_t flags = spin_lock_irqsave(&host->lock);
  host->command_status = reason;
  host->command_complete = true;
  host->command_quiesced = true;
  host->starting = false;
  host->command_live = false;
  spin_unlock_irqrestore(&host->lock, flags);
  sd_schedule(host);
}

os_result sd_host_sector_stop(os_descriptor_id descriptor,
                               os_request_id marker)
{
  struct sd_host_adapter *host = sd_find(descriptor);
  irqstate_t flags;
  bool polling;
  if (host == NULL || marker == 0)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&host->lock);
  if (host->active_kind != 2 || host->active_marker != marker)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return sd_result(OS_NOT_FOUND);
    }

  polling = host->poll_waiting;
  if (polling)
    {
      host->poll_waiting = false;
    }

  spin_unlock_irqrestore(&host->lock, flags);
  if (polling)
    {
      wd_cancel(&host->poll_wdog);
      sd_schedule(host);
      return sd_result(OS_OK);
    }

  return host->ops->request_stop(host->context, marker);
}

static os_result sd_start_sector_data(struct sd_host_adapter *host)
{
  os_sd_host_backend_plan *plan = &host->command_plan;
  os_result result;
  uint32_t argument;

  result = sd_protocol_sector_argument(host->block_plan.lba,
                                        host->protocol.block_addressed,
                                        &argument);
  if (result.code != OS_OK)
    {
      return result;
    }

  memset(plan, 0, sizeof(*plan));
  plan->abi.abi_size = sizeof(*plan);
  plan->abi.abi_major = 1;
  plan->marker = host->active_marker;
  plan->report_epoch = host->epoch;
  plan->route = host->block_plan.route;
  plan->direction = host->block_plan.direction;
  plan->cpu_bytes = host->block_plan.cpu_bytes;
  plan->length_bytes = 512;
  plan->dma = host->block_plan.dma;
  plan->command_index = host->sector_operation == SD_BLOCK_READ ? 17 : 24;
  plan->command_argument = argument;
  plan->response_kind = 1;
  plan->block_bytes = 512;
  plan->block_count = 1;
  host->response_pending = false;
  host->complete_pending = false;
  host->quiesced_pending = false;
  host->command_complete = false;
  host->command_quiesced = false;
  host->command_status = sd_result(OS_OK);
  host->command_live = true;
  result = host->ops->start(host->context, plan);
  if (result.code != OS_OK)
    {
      host->command_live = false;
    }

  return result;
}

static os_result sd_prepare_sector_transport(struct sd_host_adapter *host)
{
  os_transport_policy_entry policy;
  os_transport_path_desc path;
  os_resource_claim claim;
  os_resource_group_description group;
  os_dma_channel_info channel;
  os_dma_prepare_options options;
  os_master_id cpu;
  os_deadline now;
  os_result result;
  uint32_t constraint;

  memset(&policy, 0, sizeof(policy));
  result = os_typed_transport_get(host->descriptor, 3,
                                  host->block_plan.direction, host->epoch,
                                  &policy, &constraint);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (policy.mode == OS_TRANSPORT_MODE_PIO ||
      policy.mode == OS_TRANSPORT_MODE_IRQ)
    {
      host->block_plan.route = policy.mode;
      return sd_result(OS_OK);
    }

  if (policy.mode != OS_TRANSPORT_MODE_DMA)
    {
      return sd_result(OS_CONFIG_CONFLICT);
    }

  memset(&path, 0, sizeof(path));
  result = os_typed_transport_path_get(policy.path_id, host->epoch,
                                       &path, &cpu);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (path.id != policy.path_id || path.channel_group_id == 0 ||
      path.master_id == 0 || path.maximum_bytes < 512)
    {
      return sd_result(OS_CONFIG_CONFLICT);
    }

  memset(&claim, 0, sizeof(claim));
  claim.abi.abi_size = sizeof(claim);
  claim.abi.abi_major = 1;
  claim.consumer = host->device;
  claim.epoch = host->epoch;
  claim.resource.kind = OS_RESOURCE_DMA_ROUTE;
  claim.resource.id = path.channel_group_id;
  claim.use = OS_RESOURCE_USE_RUN;
  claim.constraint_index = constraint;
  memset(&group, 0, sizeof(group));
  group.abi.abi_size = sizeof(group);
  group.abi.abi_major = 1;
  group.claims = &claim;
  group.claim_count = 1;
  now.monotonic_ns = os_typed_now_ns();
  result = os_resource_group_acquire(&group, now, &host->channel);
  if (result.code != OS_OK)
    {
      return result;
    }

  memset(&channel, 0, sizeof(channel));
  channel.abi.abi_size = sizeof(channel);
  channel.abi.abi_major = 1;
  result = os_dma_resource_group_get_channel(host->channel,
                                              path.channel_group_id,
                                              &channel);
  if (result.code != OS_OK || channel.epoch != host->epoch ||
      channel.path_id != path.id || channel.master_id != path.master_id ||
      channel.route_id != path.route_id)
    {
      result = result.code == OS_OK ?
               sd_result(OS_CONFIG_CONFLICT) : result;
      goto fail;
    }

  memset(&options, 0, sizeof(options));
  options.device_id = host->device;
  options.cpu_id = cpu;
  options.path_id = policy.path_id;
  options.direction = host->block_plan.direction;
  options.allow_bounce = policy.allow_bounce;
  options.range.data = host->block_plan.cpu_bytes;
  options.range.length = 512;
  options.range.allocation_base = options.range.data;
  options.range.allocation_length = 512;
  result = os_dma_prepare(&options, &host->mapping);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  result = os_dma_mapping_get_info(host->mapping, &host->block_plan.dma);
  if (result.code != OS_OK ||
      host->block_plan.dma.report_epoch != host->epoch ||
      host->block_plan.dma.path_id != path.id ||
      host->block_plan.dma.master_id != channel.master_id ||
      host->block_plan.dma.route != path.route_id ||
      host->block_plan.dma.length < 512)
    {
      result = result.code == OS_OK ?
               sd_result(OS_CONFIG_CONFLICT) : result;
      goto fail;
    }

  result = os_dma_mapping_mark_submitted(host->mapping);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  host->mapping_submitted = true;
  host->block_plan.cpu_bytes = NULL;
  host->block_plan.route = OS_TRANSPORT_MODE_DMA;
  return sd_result(OS_OK);

fail:
  sd_release_sector_transport(host, result);
  return result;
}

static os_result sd_release_sector_transport(struct sd_host_adapter *host,
                                              os_result status)
{
  os_dma_completion_info done;
  os_result result;
  if (host->mapping != NULL)
    {
      if (host->mapping_submitted)
        {
          memset(&done, 0, sizeof(done));
          done.hardware_quiesced = 1;
          done.status = status;
          done.valid_bytes = host->sector_operation == SD_BLOCK_READ &&
                             status.code == OS_OK ? 512 : 0;
          result = os_dma_mapping_complete(host->mapping, &done);
          if (result.code != OS_OK)
            {
              return result;
            }

          host->mapping_submitted = false;
        }

      result = os_dma_mapping_release(host->mapping);
      if (result.code != OS_OK)
        {
          return result;
        }

      host->mapping = NULL;
    }

  if (host->channel != NULL)
    {
      result = os_resource_group_release(host->channel);
      if (result.code != OS_OK)
        {
          return result;
        }

      host->channel = NULL;
    }

  return sd_result(OS_OK);
}

static os_result sd_start_status(struct sd_host_adapter *host)
{
  os_sd_host_backend_plan *plan = &host->command_plan;
  os_result result;
  memset(plan, 0, sizeof(*plan));
  plan->abi.abi_size = sizeof(*plan);
  plan->abi.abi_major = 1;
  plan->marker = host->active_marker;
  plan->report_epoch = host->epoch;
  plan->route = host->command_route;
  plan->command_index = 13;
  plan->command_argument = host->protocol.rca << 16;
  plan->response_kind = 1;
  host->response_pending = false;
  host->complete_pending = false;
  host->quiesced_pending = false;
  host->command_complete = false;
  host->command_quiesced = false;
  host->command_status = sd_result(OS_OK);
  host->command_live = true;
  result = host->ops->start(host->context, plan);
  if (result.code != OS_OK)
    {
      host->command_live = false;
    }

  return result;
}

static void sd_sector_finish(struct sd_host_adapter *host, os_result status)
{
  os_block_backend_notice notice;
  os_descriptor_id block_descriptor = host->block_descriptor;
  os_result cleanup;
  irqstate_t flags;

  cleanup = sd_release_sector_transport(host, status);
  if (cleanup.code != OS_OK)
    {
      /* Keep the accepted request and its borrowed buffer until cleanup. */
      sd_defer_poll(host, 10);
      return;
    }

  wd_cancel(&host->poll_wdog);

  memset(&notice, 0, sizeof(notice));
  notice.marker = host->active_marker;
  notice.status = status;
  notice.unit_kind = 1;
  notice.completed_units = status.code == OS_OK ? 1 : 0;
  notice.uncertain_units = status.code != OS_OK &&
                           host->sector_operation == SD_BLOCK_WRITE ? 1 : 0;

  if (!host->block_complete_reported)
    {
      notice.notice_kind = 2;
      cleanup = os_block_backend_report(block_descriptor, &notice);
      if (cleanup.code != OS_OK)
        {
          sd_defer_poll(host, 10);
          return;
        }

      host->block_complete_reported = true;
    }

  if (!host->block_quiesced_reported)
    {
      notice.notice_kind = 3;
      cleanup = os_block_backend_report(block_descriptor, &notice);
      if (cleanup.code != OS_OK)
        {
          sd_defer_poll(host, 10);
          return;
        }

      host->block_quiesced_reported = true;
    }
  flags = spin_lock_irqsave(&host->lock);
  if (status.code == OS_IO_ERROR || status.code == OS_TIMEOUT)
    {
      host->ready = false;
    }

  host->draining_block_marker = notice.marker;
  host->active_kind = 0;
  host->active_marker = 0;
  host->starting = false;
  host->command_live = false;
  spin_unlock_irqrestore(&host->lock, flags);
  if (host->media_pending && host->session != NULL)
    {
      os_typed_session_producer_notify(host->session);
    }
}

static void sd_sector_worker(void *context)
{
  struct sd_host_adapter *host = context;
  os_sd_command_response response;
  os_request *block_request;
  os_result stop_reason;
  os_result result;
  irqstate_t flags;
  bool response_ready;

  flags = spin_lock_irqsave(&host->lock);
  if (host->active_kind != 2)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return;
    }

  if (host->poll_waiting)
    {
      spin_unlock_irqrestore(&host->lock, flags);
      return;
    }

  if (host->complete_pending)
    {
      host->command_complete = true;
      host->complete_pending = false;
      if (host->sector_stage == 1)
        {
          host->sector_data_notice = host->notice;
        }
    }

  if (host->quiesced_pending)
    {
      host->command_quiesced = true;
      host->quiesced_pending = false;
      host->starting = false;
    }

  response_ready = host->response_pending;
  response = host->response;
  spin_unlock_irqrestore(&host->lock, flags);

  result = os_typed_request_lookup(host->active_marker, OS_FAMILY_BLOCK,
                                    &block_request);
  if (result.code == OS_OK)
    {
      result = os_typed_request_stop_reason(block_request, &stop_reason);
      os_typed_request_unpin(block_request);
      if (result.code == OS_OK)
        {
          if (host->sector_stage == 3 || host->command_quiesced)
            {
              sd_sector_finish(host, stop_reason);
            }
          else
            {
              host->ops->request_stop(host->context, host->active_marker);
            }

          return;
        }
    }

  if (host->sector_stage == 3)
    {
      host->sector_stage = 2;
      host->starting = true;
      result = sd_start_status(host);
      if (result.code != OS_OK)
        {
          sd_sector_finish(host, result);
        }

      return;
    }

  if (!host->command_complete || !host->command_quiesced)
    {
      return;
    }

  if (host->command_status.code != OS_OK)
    {
      sd_sector_finish(host, host->command_status);
      return;
    }

  if (!response_ready)
    {
      return;
    }

  if (response.status.code != OS_OK || response.valid_response_bits != 32 ||
      (response.response_words[0] & UINT32_C(0xfdffe008)) != 0)
    {
      sd_sector_finish(host, response.status.code == OS_OK ?
                       sd_result(OS_IO_ERROR) : response.status);
      return;
    }

  if (host->sector_stage == 1 &&
      (host->sector_data_notice.completed_units != 1 ||
       host->sector_data_notice.uncertain_units != 0))
    {
      sd_sector_finish(host, sd_result(OS_IO_ERROR));
      return;
    }

  host->response_pending = false;
  host->command_live = false;
  if (host->sector_stage == 1 &&
      host->sector_operation == SD_BLOCK_READ)
    {
      sd_sector_finish(host, sd_result(OS_OK));
      return;
    }

  if (host->sector_stage == 1)
    {
      host->sector_stage = 2;
    }
  else
    {
      uint32_t r1 = response.response_words[0];
      if ((r1 & (1u << 8)) != 0 && ((r1 >> 9) & 15u) == 4)
        {
          sd_sector_finish(host, sd_result(OS_OK));
          return;
        }

      if (++host->status_polls >= 1000)
        {
          result = sd_result(OS_TIMEOUT);
          result.detail = 0x0104;
          sd_sector_finish(host, result);
          return;
        }
    }

  if (host->status_polls != 0)
    {
      host->sector_stage = 3;
      result = sd_defer_poll(host, 1);
      if (result.code != OS_OK)
        {
          sd_sector_finish(host, result);
        }

      return;
    }

  host->starting = true;
  result = sd_start_status(host);
  if (result.code != OS_OK)
    {
      sd_sector_finish(host, result);
    }
}

os_result os_sd_host_request_get_result(os_request *request,
                                         os_sd_probe_result *out)
{
  const void *data;
  os_request_result base;
  os_result result;
  if (out == NULL)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  if (out->completion.abi.abi_size < sizeof(*out) ||
      out->completion.abi.abi_major != 1)
    {
      return sd_result(OS_VERSION_MISMATCH);
    }

  result = os_typed_request_get_payload(request, SD_PROBE_OPERATION,
                                        &data);
  if (result.code != OS_OK)
    {
      return result;
    }

  memset(&base, 0, sizeof(base));
  base.completion.abi.abi_size = sizeof(base);
  base.completion.abi.abi_major = 1;
  result = os_request_get_result(request, &base);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (base.family_operation != SD_PROBE_OPERATION)
    {
      return sd_result(OS_TYPE_MISMATCH);
    }

  *out = ((const struct sd_probe_payload *)data)->result;
  out->completion = base.completion;
  return sd_result(OS_OK);
}

os_result os_sd_host_probe(os_sd_host_session *view, os_deadline deadline,
                            os_sd_probe_result *out)
{
  os_submit_options options;
  os_request_result base;
  os_request *request;
  os_result result;
  if (out == NULL)
    {
      return sd_result(OS_INVALID_ARGUMENT);
    }

  if (out->completion.abi.abi_size < sizeof(*out) ||
      out->completion.abi.abi_major != 1)
    {
      return sd_result(OS_VERSION_MISMATCH);
    }

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      result = sd_result(OS_INVALID_CONTEXT);
      goto reject;
    }

  memset(&options, 0, sizeof(options));
  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.deadline = deadline;
  result = os_sd_host_submit_probe(view, &options, NULL, NULL, &request);
  if (result.code != OS_OK)
    {
      goto reject;
    }

  memset(&base, 0, sizeof(base));
  base.completion.abi.abi_size = sizeof(base);
  base.completion.abi.abi_major = 1;
  result = os_request_wait(request, deadline, &base);
  if (result.code == OS_TIMEOUT)
    {
      os_request_cancel(request);
      result = os_request_wait(request, (os_deadline){UINT64_MAX}, &base);
    }

  if (result.code == OS_OK)
    {
      result = os_sd_host_request_get_result(request, out);
      if (result.code == OS_OK)
        {
          result = out->completion.result;
        }
    }

  os_request_release(request);
  return result;

reject:
  memset(out, 0, sizeof(*out));
  out->completion.abi.abi_size = sizeof(*out);
  out->completion.abi.abi_major = 1;
  out->completion.result = result;
  return result;
}
