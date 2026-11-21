#include <nuttx/typed/spi.h>
#include <nuttx/typed/backend/spi.h>
#include <nuttx/typed/device.h>

#include "private.h"
#include "../core/internal.h"
#include "../core/publication_internal.h"

#include <nuttx/kmalloc.h>
#include <nuttx/spinlock.h>
#include <generated/typed/product_profile.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#ifdef CONFIG_TYPED_SPI_W25_HOSTED_TEST
extern void nspi_probe_config_before_control(os_descriptor_id descriptor,
                                              const os_spi_config *config);
#endif

static spinlock_t g_spi_lock = SP_UNLOCKED;
static uint32_t g_spi_target_count;

static os_result spi_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_SPI, 0, 0};
  return result;
}

static os_result spi_retain_event(const void *event, const void **owned)
{
  os_spi_event *copy = kmm_malloc(sizeof(*copy));
  if (copy == NULL)
    {
      return spi_result(OS_NO_MEMORY);
    }

  *copy = *(const os_spi_event *)event;
  *owned = copy;
  return spi_result(OS_OK);
}

static void spi_release_event(const void *event)
{
  kmm_free((void *)event);
}

static void spi_publish_event(struct os_session_core *session,
                               const struct os_typed_backend *backend,
                               uint32_t kind, os_result result,
                               const os_spi_state *state)
{
  os_spi_event event;

  memset(&event, 0, sizeof(event));
  event.abi.abi_size = sizeof(event);
  event.abi.abi_major = 1;
  event.kind = kind;
  event.result = result;
  event.state = *state;
  os_typed_subscription_publish_device(
      os_typed_session_device_id(session), backend->epoch, OS_FAMILY_SPI,
      1u << (kind - 1), &event, spi_retain_event, spi_release_event);
}

static struct spi_target *spi_find_target(struct spi_adapter *adapter,
                                           os_descriptor_id descriptor)
{
  struct spi_target *target;

  for (target = adapter->targets; target != NULL; target = target->next)
    {
      if (target->descriptor == descriptor)
        {
          return target;
        }
    }

  return NULL;
}

os_result spi_claim_controller(struct spi_adapter *adapter,
                               os_descriptor_id descriptor,
                               uint64_t expected_config_epoch)
{
  struct spi_target *target;
  irqstate_t flags = spin_lock_irqsave(&g_spi_lock);
  target = spi_find_target(adapter, descriptor);
  if (adapter->unavailable)
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_UNAVAILABLE);
    }

  if (target == NULL || target->state.state != OS_SPI_STATE_READY)
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_UNAVAILABLE);
    }

  if (target->state.config_epoch != expected_config_epoch)
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_BUSY);
    }

  if (adapter->busy || adapter->control_busy || adapter->shutting_down)
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_BUSY);
    }

  adapter->busy = true;
  target->state.state = OS_SPI_STATE_BUSY;
  spin_unlock_irqrestore(&g_spi_lock, flags);
  return spi_result(OS_OK);
}

void spi_release_controller(struct spi_adapter *adapter,
                             os_descriptor_id descriptor)
{
  struct spi_target *target;
  irqstate_t flags = spin_lock_irqsave(&g_spi_lock);
  target = spi_find_target(adapter, descriptor);
  adapter->busy = false;
  if (target != NULL && target->state.state == OS_SPI_STATE_BUSY &&
      !adapter->unavailable)
    {
      target->state.state = OS_SPI_STATE_READY;
    }
  spin_unlock_irqrestore(&g_spi_lock, flags);
}

os_result spi_target_snapshot(struct spi_adapter *adapter,
                              os_descriptor_id descriptor,
                              os_spi_config *config,
                              os_spi_capabilities *caps,
                              uint32_t *configured_frequency_hz,
                              uint64_t *config_epoch)
{
  struct spi_target *target;
  irqstate_t flags = spin_lock_irqsave(&g_spi_lock);
  target = spi_find_target(adapter, descriptor);
  if (adapter->unavailable)
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_UNAVAILABLE);
    }

  if (target == NULL || target->state.state != OS_SPI_STATE_READY)
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_UNAVAILABLE);
    }

  *config = target->config;
  *caps = adapter->caps;
  *configured_frequency_hz = target->state.configured_frequency_hz;
  *config_epoch = target->state.config_epoch;
  spin_unlock_irqrestore(&g_spi_lock, flags);
  return spi_result(OS_OK);
}

static os_result spi_adapter_open(void *context,
                                  struct os_session_core *session,
                                  const os_device_open_options *options)
{
  struct spi_adapter *adapter = context;
  struct spi_target *target;
  struct spi_target *candidate;
  os_spi_capabilities caps;
  os_result result;
  irqstate_t flags;

  candidate = NULL;
  memset(&caps, 0, sizeof(caps));
  caps.abi.abi_size = sizeof(caps);
  caps.abi.abi_major = 1;
  result = adapter->ops->describe(adapter->context, &caps);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (caps.max_segments == 0 || caps.max_words_per_segment == 0 ||
      caps.max_requests == 0 || caps.word_bits_mask == 0 ||
      caps.frequency_max_hz == 0 ||
      caps.frequency_min_hz > caps.frequency_max_hz)
    {
      return spi_result(OS_CONFIG_CONFLICT);
    }

  if (os_typed_session_descriptor(session) == adapter->controller)
    {
      flags = spin_lock_irqsave(&g_spi_lock);
      if (adapter->shutting_down || adapter->opened == UINT32_MAX)
        {
          spin_unlock_irqrestore(&g_spi_lock, flags);
          return spi_result(OS_BUSY);
        }

      adapter->opened++;
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_OK);
    }

  flags = spin_lock_irqsave(&g_spi_lock);
  target = spi_find_target(adapter, os_typed_session_descriptor(session));
  spin_unlock_irqrestore(&g_spi_lock, flags);
  if (target == NULL)
    {
      candidate = kmm_zalloc(sizeof(*candidate));
      if (candidate == NULL)
        {
          return spi_result(OS_NO_MEMORY);
        }
    }

  flags = spin_lock_irqsave(&g_spi_lock);
  target = spi_find_target(adapter, os_typed_session_descriptor(session));
  if (adapter->shutting_down || adapter->opened == UINT32_MAX ||
      ((options->flags & OS_OPEN_CONFIG_OWNER) != 0 &&
       target != NULL && target->owner_open))
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      kmm_free(candidate);
      return spi_result(OS_BUSY);
    }

  if (target == NULL)
    {
      if (g_spi_target_count >= OS_CFG_SPI_TARGETS)
        {
          spin_unlock_irqrestore(&g_spi_lock, flags);
          kmm_free(candidate);
          return spi_result(OS_NO_MEMORY);
        }

      target = candidate;
      candidate = NULL;
      target->descriptor = os_typed_session_descriptor(session);
      target->state.abi.abi_size = sizeof(target->state);
      target->state.abi.abi_major = 1;
      target->state.state = adapter->unavailable ?
                            OS_SPI_STATE_UNAVAILABLE : OS_SPI_STATE_STOPPED;
      target->next = adapter->targets;
      adapter->targets = target;
      g_spi_target_count++;
    }

  adapter->caps = caps;
  if (adapter->unavailable)
    {
      target->state.state = OS_SPI_STATE_UNAVAILABLE;
      target->state.frequency_valid = 0;
      target->state.configured_frequency_hz = 0;
    }
  if (adapter->caps.max_segments > OS_CFG_SPI_MAX_SEGMENTS)
    {
      adapter->caps.max_segments = OS_CFG_SPI_MAX_SEGMENTS;
    }

  adapter->caps.max_requests = 1;
  adapter->opened++;
  target->opened++;
  if ((options->flags & OS_OPEN_CONFIG_OWNER) != 0)
    {
      target->owner_open = true;
    }
  spin_unlock_irqrestore(&g_spi_lock, flags);
  kmm_free(candidate);
  return spi_result(OS_OK);
}

static os_result spi_adapter_stop(void *context, os_request_id request_id)
{
  struct spi_adapter *adapter = context;
  os_result result = spi_transfer_fault_retry(adapter, request_id);
  if (result.code != OS_NOT_FOUND)
    {
      return result;
    }

  return adapter->ops->request_stop(adapter->context, request_id);
}

static os_result spi_adapter_close(void *context,
                                   struct os_session_core *session)
{
  struct spi_adapter *adapter = context;
  struct spi_target *target;
  irqstate_t flags;
  bool last;
  os_result result;

  flags = spin_lock_irqsave(&g_spi_lock);
  target = spi_find_target(adapter, os_typed_session_descriptor(session));
  if (adapter->opened == 0 ||
      (os_typed_session_descriptor(session) != adapter->controller &&
       (target == NULL || target->opened == 0)))
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_INVALID_ARGUMENT);
    }

  adapter->opened--;
  if (target != NULL)
    {
      target->opened--;
      if ((os_typed_session_open_flags(session) & OS_OPEN_CONFIG_OWNER) != 0)
        {
          target->owner_open = false;
        }
    }
  last = adapter->opened == 0;
  if (last)
    {
      adapter->shutting_down = true;
    }

  spin_unlock_irqrestore(&g_spi_lock, flags);
  if (last)
    {
      result = adapter->ops->shutdown(adapter->context);
      if (result.code != OS_OK)
        {
          flags = spin_lock_irqsave(&g_spi_lock);
          adapter->opened++;
          if (target != NULL)
            {
              target->opened++;
              if ((os_typed_session_open_flags(session) & OS_OPEN_CONFIG_OWNER) != 0)
                {
                  target->owner_open = true;
                }
            }
          adapter->shutting_down = false;
          spin_unlock_irqrestore(&g_spi_lock, flags);
          return result;
        }
    }

  flags = spin_lock_irqsave(&g_spi_lock);
  if (last)
    {
      adapter->shutting_down = false;
    }

  if (target != NULL && target->opened == 0)
    {
      target->state.state = OS_SPI_STATE_STOPPED;
      target->state.frequency_valid = 0;
      target->state.configured_frequency_hz = 0;
    }
  spin_unlock_irqrestore(&g_spi_lock, flags);
  return spi_result(OS_OK);
}

os_result os_spi_backend_register(os_descriptor_id controller,
                                  const os_spi_backend_ops *ops,
                                  void *context)
{
  struct spi_adapter *adapter;
  os_result result;

  if (controller == 0 || ops == NULL ||
      ops->abi.abi_size < sizeof(*ops) || ops->abi.abi_major != 1 ||
      ops->describe == NULL || ops->prepare_config == NULL ||
      ops->configure == NULL || ops->start == NULL ||
      ops->request_stop == NULL || ops->query_progress == NULL ||
      ops->shutdown == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  adapter = kmm_zalloc(sizeof(*adapter));
  if (adapter == NULL)
    {
      return spi_result(OS_NO_MEMORY);
    }

  adapter->ops = ops;
  adapter->context = context;
  adapter->controller = controller;
  result = os_typed_backend_register_descriptor(
      controller, OS_FAMILY_SPI, adapter, spi_adapter_open,
      spi_adapter_stop, NULL, spi_adapter_close, NULL);
  if (result.code != OS_OK)
    {
      kmm_free(adapter);
    }

  return result;
}

os_result os_spi_open(const char *path, const os_spi_open_options *options,
                      os_spi_session **out)
{
  os_device_open_options common;

  if (out == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (path == NULL || options == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      return spi_result(OS_VERSION_MISMATCH);
    }

  if (options->reserved != 0 ||
      (options->flags & ~(OS_OPEN_CONFIG_OWNER | OS_OPEN_SHARED)) != 0 ||
      options->flags == 0)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  memset(&common, 0, sizeof(common));
  common.abi.abi_size = sizeof(common);
  common.abi.abi_major = 1;
  common.flags = options->flags;
  return os_typed_view_open_path(path, OS_FAMILY_SPI, &common,
                                 (void **)out);
}

os_result os_spi_get_capabilities(os_spi_session *spi,
                                   os_spi_capabilities *out)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  struct spi_adapter *adapter;
  os_spi_capabilities snapshot;
  os_result result;
  irqstate_t flags;

  if (out == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return spi_result(OS_VERSION_MISMATCH);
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
  flags = spin_lock_irqsave(&g_spi_lock);
  snapshot = adapter->caps;
  spin_unlock_irqrestore(&g_spi_lock, flags);
  *out = snapshot;
  return spi_result(OS_OK);
}

os_result os_spi_get_state(os_spi_session *spi, os_spi_state *out)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  struct spi_adapter *adapter;
  struct spi_target *target;
  os_spi_state snapshot;
  os_result result;
  irqstate_t flags;

  if (out == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return spi_result(OS_VERSION_MISMATCH);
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
  flags = spin_lock_irqsave(&g_spi_lock);
  target = spi_find_target(adapter, os_typed_session_descriptor(session));
  if (target == NULL)
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_NOT_FOUND);
    }

  snapshot = target->state;
  if (adapter->unavailable)
    {
      snapshot.state = OS_SPI_STATE_UNAVAILABLE;
    }
  spin_unlock_irqrestore(&g_spi_lock, flags);
  *out = snapshot;
  return spi_result(OS_OK);
}

os_result os_spi_parent_get_active_config(os_spi_session *parent,
                                          os_spi_config *out_actual,
                                          os_spi_state *out_state,
                                          os_epoch *out_execution_epoch)
{
  struct os_session_core *session;
  struct os_typed_publication_frame *frame;
  const struct os_typed_backend *backend;
  struct spi_adapter *adapter;
  struct spi_target *target;
  os_spi_config actual;
  os_spi_state state;
  os_epoch epoch;
  os_result result;
  irqstate_t flags;

  if (out_actual == NULL || out_state == NULL ||
      out_execution_epoch == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  if (out_actual->abi.abi_size < sizeof(*out_actual) ||
      out_actual->abi.abi_major != 1 ||
      out_state->abi.abi_size < sizeof(*out_state) ||
      out_state->abi.abi_major != 1)
    {
      return spi_result(OS_VERSION_MISMATCH);
    }

  result = os_typed_view_session(parent, OS_FAMILY_SPI, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_execution_acquire(session, &frame, &epoch);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_backend(session, OS_FAMILY_SPI, &backend);
  if (result.code == OS_OK)
    {
      adapter = backend->context;
      flags = spin_lock_irqsave(&g_spi_lock);
      target = spi_find_target(adapter,
                               os_typed_session_descriptor(session));
      if (adapter->unavailable || target == NULL ||
          target->state.state != OS_SPI_STATE_READY ||
          target->state.frequency_valid == 0 ||
          target->observed.abi.abi_size < sizeof(target->observed) ||
          target->observed.abi.abi_major != 1 ||
          target->observed.frequency_hz == 0 ||
          target->observed.frequency_hz !=
              target->state.configured_frequency_hz)
        {
          result = spi_result(OS_UNAVAILABLE);
        }
      else
        {
          actual = target->observed;
          state = target->state;
        }

      spin_unlock_irqrestore(&g_spi_lock, flags);
    }

  if (result.code == OS_OK)
    {
      result = os_typed_registry_validate(
          os_typed_session_descriptor(session), epoch, OS_FAMILY_SPI,
          OS_DEVICE_ROLE_PRIMARY, NULL);
    }

  os_typed_publication_release(frame);
  if (result.code == OS_OK)
    {
      *out_actual = actual;
      *out_state = state;
      *out_execution_epoch = epoch;
    }

  return result;
}

static bool spi_config_observed(const os_spi_config *desired,
                                const os_spi_config *observed,
                                uint32_t frequency_hz)
{
  return observed->abi.abi_size >= sizeof(*observed) &&
         observed->abi.abi_major == 1 &&
         observed->frequency_hz == frequency_hz &&
         observed->mode == desired->mode &&
         observed->word_bits == desired->word_bits &&
         observed->bit_order == desired->bit_order &&
         observed->cs_setup_ns >= desired->cs_setup_ns &&
         observed->cs_hold_ns >= desired->cs_hold_ns &&
         observed->cs_inactive_ns >= desired->cs_inactive_ns;
}

static bool spi_restore_confirmed(const os_spi_config *previous,
                                   const os_spi_config *restored)
{
  return spi_config_observed(previous, restored, previous->frequency_hz) &&
         restored->cs_setup_ns == previous->cs_setup_ns &&
         restored->cs_hold_ns == previous->cs_hold_ns &&
         restored->cs_inactive_ns == previous->cs_inactive_ns;
}

os_result spi_prepare_config(struct spi_adapter *adapter,
                              os_descriptor_id descriptor,
                              const os_spi_config *desired,
                              const os_spi_capabilities *caps,
                              os_spi_config *resolved)
{
  os_result result;
  memset(resolved, 0, sizeof(*resolved));
  resolved->abi.abi_size = sizeof(*resolved);
  resolved->abi.abi_major = 1;
  result = adapter->ops->prepare_config(adapter->context, descriptor,
                                         desired, resolved);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (resolved->frequency_hz < caps->frequency_min_hz ||
      resolved->frequency_hz > caps->frequency_max_hz ||
      (desired->rate_goal_kind == OS_RATE_GOAL_EXACT &&
       resolved->frequency_hz != desired->frequency_hz) ||
      (desired->rate_goal_kind == OS_RATE_GOAL_CEILING &&
       resolved->frequency_hz > desired->frequency_hz) ||
      !spi_config_observed(desired, resolved, resolved->frequency_hz))
    {
      return spi_result(OS_UNSUPPORTED);
    }

  return spi_result(OS_OK);
}

os_result spi_apply_prepared(struct spi_adapter *adapter,
                              os_descriptor_id descriptor,
                              const os_spi_config *desired,
                              const os_spi_config *resolved,
                              os_spi_config *actual, bool *observed)
{
  os_result result;
  *observed = false;
  memset(actual, 0, sizeof(*actual));
  actual->abi.abi_size = sizeof(*actual);
  actual->abi.abi_major = 1;
  result = adapter->ops->configure(adapter->context, descriptor,
                                    desired, actual);
  if (result.code != OS_OK)
    {
      return result;
    }

  *observed = actual->abi.abi_size >= sizeof(*actual) &&
              actual->abi.abi_major == 1 && actual->frequency_hz != 0;
  return spi_config_observed(desired, actual, resolved->frequency_hz) ?
         spi_result(OS_OK) : spi_result(OS_CONFIG_CONFLICT);
}

static os_result spi_apply_config(struct spi_adapter *adapter,
                                  os_descriptor_id descriptor,
                                  const os_spi_config *desired,
                                  const os_spi_capabilities *caps,
                                  os_spi_config *actual,
                                  bool *configured, bool *observed)
{
  os_spi_config resolved;
  os_result result;
  *configured = false;
  *observed = false;
  result = spi_prepare_config(adapter, descriptor, desired, caps, &resolved);
  if (result.code == OS_OK)
    {
      *configured = true;
      result = spi_apply_prepared(adapter, descriptor, desired, &resolved,
                                  actual, observed);
    }

  return result;
}

static void spi_mark_unavailable(struct spi_adapter *adapter,
                                 struct spi_target *failed,
                                 const os_spi_config *observation,
                                 bool observed)
{
  struct spi_target *target;
  irqstate_t flags = spin_lock_irqsave(&g_spi_lock);
  for (target = adapter->targets; target != NULL; target = target->next)
    {
      if (!adapter->unavailable)
        {
          target->recover_ready = target->state.state ==
                                  OS_SPI_STATE_READY;
        }

      target->recover_confirmed = false;
      target->state.state = OS_SPI_STATE_UNAVAILABLE;
      target->state.frequency_valid = 0;
      target->state.configured_frequency_hz = 0;
    }

  failed->recover_ready = true;
  if (observed && observation->frequency_hz != 0)
    {
      failed->state.frequency_valid = 1;
      failed->state.configured_frequency_hz = observation->frequency_hz;
    }

  adapter->unavailable = true;
  spin_unlock_irqrestore(&g_spi_lock, flags);
}

static os_result spi_control_leave(struct spi_adapter *adapter,
                                   struct os_control_call_guard *guard)
{
  os_result result = os_session_control_mark_quiesced(guard);
  if (result.code == OS_OK)
    {
      result = os_session_control_leave(guard);
    }

  if (result.code == OS_OK)
    {
      irqstate_t flags = spin_lock_irqsave(&g_spi_lock);
      adapter->control_busy = false;
      spin_unlock_irqrestore(&g_spi_lock, flags);
    }

  return result;
}

static void spi_clear_observation(struct spi_adapter *adapter)
{
  struct spi_target *target;
  irqstate_t flags = spin_lock_irqsave(&g_spi_lock);
  for (target = adapter->targets; target != NULL; target = target->next)
    {
      target->state.frequency_valid = 0;
      target->state.configured_frequency_hz = 0;
    }

  spin_unlock_irqrestore(&g_spi_lock, flags);
}

static void spi_retain_control(struct spi_adapter *adapter,
                               struct os_session_core *session,
                               struct os_control_call_guard *guard)
{
  irqstate_t flags = spin_lock_irqsave(&g_spi_lock);
  adapter->recovery_guard = guard;
  adapter->recovery_session = session;
  spin_unlock_irqrestore(&g_spi_lock, flags);
}

static os_result spi_resume_control(struct spi_adapter *adapter,
                                    struct os_session_core *session)
{
  struct os_control_call_guard *guard;
  os_result result;
  irqstate_t flags = spin_lock_irqsave(&g_spi_lock);
  guard = adapter->recovery_guard;
  if (guard == NULL)
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_OK);
    }

  if (adapter->recovery_session != session || adapter->recovery_attempting)
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_BUSY);
    }

  adapter->recovery_attempting = true;
  spin_unlock_irqrestore(&g_spi_lock, flags);
  result = adapter->ops->shutdown(adapter->context);
  if (result.code == OS_OK)
    {
      spi_clear_observation(adapter);
      result = spi_control_leave(adapter, guard);
    }

  flags = spin_lock_irqsave(&g_spi_lock);
  if (result.code == OS_OK)
    {
      adapter->recovery_guard = NULL;
      adapter->recovery_session = NULL;
    }

  adapter->recovery_attempting = false;
  spin_unlock_irqrestore(&g_spi_lock, flags);
  return result.code == OS_OK ? result : spi_result(OS_BUSY);
}

bool spi_transfer_fault_pending(struct spi_adapter *adapter)
{
  irqstate_t flags = spin_lock_irqsave(&g_spi_lock);
  bool pending = adapter->fault_transfer != NULL;
  spin_unlock_irqrestore(&g_spi_lock, flags);
  return pending;
}

os_result spi_transfer_fault_begin(struct spi_transfer *transfer,
                                    const os_spi_config *observation,
                                    bool observed, os_result reason)
{
  struct spi_adapter *adapter = transfer->adapter;
  struct spi_target *target;
  os_result quiet;
  irqstate_t flags = spin_lock_irqsave(&g_spi_lock);
  target = spi_find_target(adapter, transfer->plan.target);
  spin_unlock_irqrestore(&g_spi_lock, flags);
  if (target == NULL)
    {
      return spi_result(OS_CONFIG_CONFLICT);
    }

  spi_mark_unavailable(adapter, target, observation, observed);
  transfer->fault_reason = reason;
  quiet = adapter->ops->shutdown(adapter->context);
  if (quiet.code == OS_OK)
    {
      spi_clear_observation(adapter);
      return quiet;
    }

  flags = spin_lock_irqsave(&g_spi_lock);
  adapter->fault_transfer = transfer;
  adapter->fault_retrying = false;
  spin_unlock_irqrestore(&g_spi_lock, flags);
  return spi_result(OS_BUSY);
}

os_result spi_transfer_fault_retry(struct spi_adapter *adapter,
                                    os_request_id marker)
{
  struct spi_transfer *transfer;
  os_request *pinned;
  os_result result;
  irqstate_t flags = spin_lock_irqsave(&g_spi_lock);
  transfer = adapter->fault_transfer;
  if (transfer == NULL ||
      (marker != 0 && marker != transfer->plan.marker))
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_NOT_FOUND);
    }

  if (adapter->fault_retrying)
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_BUSY);
    }

  adapter->fault_retrying = true;
  spin_unlock_irqrestore(&g_spi_lock, flags);
  result = os_typed_request_lookup(transfer->plan.marker, OS_FAMILY_SPI,
                                    &pinned);
  if (result.code == OS_OK && pinned != transfer->request)
    {
      os_typed_request_unpin(pinned);
      result = spi_result(OS_CONFIG_CONFLICT);
    }

  if (result.code == OS_OK)
    {
      result = adapter->ops->shutdown(adapter->context);
      if (result.code == OS_OK)
        {
          spi_clear_observation(adapter);
          result = spi_reject_started(transfer, transfer->fault_reason);
        }

      os_typed_request_unpin(pinned);
    }

  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&g_spi_lock);
      adapter->fault_retrying = false;
      spin_unlock_irqrestore(&g_spi_lock, flags);
    }

  return result;
}

void spi_transfer_fault_clear(struct spi_transfer *transfer)
{
  struct spi_adapter *adapter = transfer->adapter;
  irqstate_t flags = spin_lock_irqsave(&g_spi_lock);
  if (adapter->fault_transfer == transfer)
    {
      adapter->fault_transfer = NULL;
      adapter->fault_retrying = false;
    }

  spin_unlock_irqrestore(&g_spi_lock, flags);
}

os_result os_spi_configure(os_spi_session *owner,
                           const os_spi_config *config)
{
  struct os_session_core *session;
  struct os_control_call_guard *guard;
  const struct os_typed_backend *backend;
  struct spi_adapter *adapter;
  struct spi_target *target;
  struct spi_target *other;
  os_spi_config actual;
  os_spi_config previous;
  os_spi_config previous_observed;
  os_spi_config restored;
  os_spi_capabilities caps;
  os_result result;
  os_result rollback;
  os_result quiet;
  irqstate_t flags;
  bool had_previous;
  bool configure_called = false;
  bool observation_valid = false;
  bool rollback_called = false;
  bool rollback_observed = false;
  bool recovering;
  bool confirmed;
  os_spi_state published_state;

  if (config == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  if (config->abi.abi_size < sizeof(*config) ||
      config->abi.abi_major != 1)
    {
      return spi_result(OS_VERSION_MISMATCH);
    }

  result = os_typed_view_session(owner, OS_FAMILY_SPI, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  if ((os_typed_session_open_flags(session) & OS_OPEN_CONFIG_OWNER) == 0)
    {
      return spi_result(OS_PERMISSION_DENIED);
    }

  result = os_typed_session_backend(session, OS_FAMILY_SPI, &backend);
  if (result.code != OS_OK)
    {
      return result;
    }

  adapter = backend->context;
  if (spi_transfer_fault_pending(adapter))
    {
      spi_transfer_fault_retry(adapter, 0);
      return spi_result(OS_BUSY);
    }

  flags = spin_lock_irqsave(&g_spi_lock);
  target = spi_find_target(adapter, os_typed_session_descriptor(session));
  if (target == NULL)
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      return spi_result(OS_NOT_FOUND);
    }

  spin_unlock_irqrestore(&g_spi_lock, flags);
  result = os_spi_validate_default_config(config, sizeof(*config));
  if (result.code != OS_OK)
    {
      return result;
    }

#ifdef CONFIG_TYPED_SPI_W25_HOSTED_TEST
  nspi_probe_config_before_control(os_typed_session_descriptor(session),
                                    config);
#endif

  result = spi_resume_control(adapter, session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_session_control_enter(session, &guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_spi_lock);
  if (adapter->busy || adapter->control_busy || adapter->shutting_down)
    {
      spin_unlock_irqrestore(&g_spi_lock, flags);
      os_session_control_mark_quiesced(guard);
      os_session_control_leave(guard);
      return spi_result(OS_BUSY);
    }

  adapter->control_busy = true;
  recovering = adapter->unavailable;
  caps = adapter->caps;
  previous = target->config;
  previous_observed = target->observed;
  had_previous = target->state.frequency_valid != 0;
  spin_unlock_irqrestore(&g_spi_lock, flags);

  if ((caps.word_bits_mask & (UINT64_C(1) <<
                              (config->word_bits - 1))) == 0 ||
      (config->bit_order == OS_SPI_LSB_FIRST &&
       (caps.flags & OS_SPI_CAP_LSB_FIRST) == 0))
    {
      result = spi_result(OS_UNSUPPORTED);
      goto finish_control;
    }

  result = spi_apply_config(adapter, os_typed_session_descriptor(session),
                             config, &caps, &actual, &configure_called,
                             &observation_valid);

  if (result.code == OS_OK)
    {
      flags = spin_lock_irqsave(&g_spi_lock);
      target->config = *config;
      target->observed = actual;
      if (recovering)
        {
          target->recover_ready = true;
          target->recover_confirmed = true;
          target->state.configured_frequency_hz = actual.frequency_hz;
          target->state.frequency_valid = 1;
          confirmed = true;
          for (other = adapter->targets; other != NULL;
               other = other->next)
            {
              if (other->opened != 0 && other->recover_ready &&
                  !other->recover_confirmed)
                {
                  confirmed = false;
                }
            }

          if (confirmed)
            {
              for (other = adapter->targets; other != NULL;
                   other = other->next)
                {
                  if (other->opened != 0 && other->recover_ready)
                    {
                      other->state.state = OS_SPI_STATE_READY;
                      other->state.configured_frequency_hz =
                          other->observed.frequency_hz;
                      other->state.frequency_valid = 1;
                      other->state.config_epoch++;
                    }
                  else
                    {
                      other->state.state = OS_SPI_STATE_STOPPED;
                      other->state.configured_frequency_hz = 0;
                      other->state.frequency_valid = 0;
                    }

                  other->recover_ready = false;
                  other->recover_confirmed = false;
                }

              adapter->unavailable = false;
            }
        }
      else
        {
          target->state.configured_frequency_hz = actual.frequency_hz;
          target->state.frequency_valid = 1;
          target->state.config_epoch++;
          target->state.state = OS_SPI_STATE_READY;
        }

      spin_unlock_irqrestore(&g_spi_lock, flags);
    }
  else if (configure_called && had_previous && !recovering)
    {
      rollback = spi_apply_config(adapter,
          os_typed_session_descriptor(session), &previous, &caps,
          &restored, &rollback_called, &rollback_observed);
      if (rollback.code == OS_OK &&
          spi_restore_confirmed(&previous_observed, &restored))
        {
          goto finish_control;
        }
    }

  if (result.code != OS_OK && (configure_called || rollback_called))
    {
      const os_spi_config *last = rollback_observed ? &restored : &actual;
      spi_mark_unavailable(adapter, target, last,
                            rollback_observed || observation_valid);
      /* A failed lower stop retains the Core control guard and bus owner. */
      quiet = adapter->ops->shutdown(adapter->context);
      if (quiet.code == OS_OK)
        {
          spi_clear_observation(adapter);
          quiet = spi_control_leave(adapter, guard);
        }
      if (quiet.code != OS_OK)
        {
          spi_retain_control(adapter, session, guard);
        }

      result = spi_result(OS_UNAVAILABLE);
      goto publish;
    }

finish_control:
  quiet = spi_control_leave(adapter, guard);
  if (quiet.code != OS_OK)
    {
      spi_mark_unavailable(adapter, target, &actual, observation_valid);
      spi_retain_control(adapter, session, guard);
      result = spi_result(OS_UNAVAILABLE);
    }

publish:
  flags = spin_lock_irqsave(&g_spi_lock);
  published_state = target->state;
  spin_unlock_irqrestore(&g_spi_lock, flags);
  spi_publish_event(session, backend,
                    result.code == OS_OK ? OS_SPI_EVENT_STATE :
                                           OS_SPI_EVENT_ERROR,
                    result, &published_state);
  return result;
}

os_result os_spi_close(os_spi_session *spi, os_deadline deadline)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  if (os_typed_view_session(spi, OS_FAMILY_SPI, &session).code == OS_OK &&
      os_typed_session_backend(session, OS_FAMILY_SPI, &backend).code ==
          OS_OK && spi_transfer_fault_pending(backend->context))
    {
      spi_transfer_fault_retry(backend->context, 0);
    }

  return os_typed_view_close(spi, deadline);
}

os_result os_spi_release(os_spi_session *spi)
{
  return os_typed_view_release(spi);
}
