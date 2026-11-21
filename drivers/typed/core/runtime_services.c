#include "service_private.h"
#include "runtime_services_layout.h"
#include "publication_internal.h"
#include "session_private.h"
#include "../platform/memory_internal.h"
#include <generated/typed/product_profile.h>
#include <nuttx/typed/memory.h>
#include <nuttx/typed/platform.h>
#include <string.h>

#if OS_CFG_SERVICES_TRANSITIONS != 1
#  error Runtime services require exactly one transition slot
#endif

#define SERVICE_STORAGE 1u
#define SERVICE_OTHER 5u
#define CAP_SAFE_FREEZE 1u
#define CAP_SAFE_RESUME 2u
#define CAP_NEEDS_UNMOUNT 4u
#define CAP_PRESERVES_FD 8u
#define ACTION_RECONFIGURE 1u
#define ACTION_RESUME 4u
#define PHASE_PREPARED 1u
#define PHASE_FROZEN 2u
#define PHASE_COMMITTED 3u
#define PHASE_RESTORED 4u
#define PHASE_FAILED 5u
#define CLEAN_NONE 0u
#define CLEAN_PENDING 1u
#define CLEAN_RUNNING 2u
#define CLEAN_FAULT 3u
#define CLEAN_MAX_ATTEMPT 7u

#if OS_CFG_SERVICES_REGISTRATIONS > 0
static struct service_registration
  g_registrations[OS_CFG_SERVICES_REGISTRATIONS];
#else
#define g_registrations ((struct service_registration *)NULL)
#endif
#if OS_CFG_SERVICES_CONSUMER_REFS > 0
static os_device_id g_consumers[OS_CFG_SERVICES_CONSUMER_REFS];
#else
#define g_consumers ((os_device_id *)NULL)
#endif
#if OS_CFG_CORE_STATIC_DEVICES + OS_CFG_CORE_DYNAMIC_DEVICES > 0
static os_device_id g_transition_affected[
    OS_CFG_CORE_STATIC_DEVICES + OS_CFG_CORE_DYNAMIC_DEVICES];
#define TYPED_TRANSITION_AFFECTED g_transition_affected
#else
#define TYPED_TRANSITION_AFFECTED NULL
#endif
#if OS_CFG_SERVICES_REGISTRATIONS > 0
static struct transition_service g_transition_services[
    OS_CFG_SERVICES_REGISTRATIONS];
#define TYPED_TRANSITION_SERVICES g_transition_services
#else
#define TYPED_TRANSITION_SERVICES NULL
#endif
static struct os_runtime_service_transition g_transition =
{
  .affected = TYPED_TRANSITION_AFFECTED,
  .services = TYPED_TRANSITION_SERVICES
};
static uint32_t g_registration_count;
static uint32_t g_consumer_count;
static bool g_registration_closed;

os_result os_typed_services_placement_check(void)
{
  os_result result = os_typed_internal_range_check(&g_transition,
                                                    sizeof(g_transition));
  if (result.code != OS_OK)
    {
      return result;
    }

#if OS_CFG_CORE_STATIC_DEVICES + OS_CFG_CORE_DYNAMIC_DEVICES > 0
  result = os_typed_internal_range_check(g_transition_affected,
                                          sizeof(g_transition_affected));
  if (result.code != OS_OK)
    {
      return result;
    }
#endif
#if OS_CFG_SERVICES_REGISTRATIONS > 0
  result = os_typed_internal_range_check(g_transition_services,
                                          sizeof(g_transition_services));
  if (result.code != OS_OK)
    {
      return result;
    }
#endif
#if OS_CFG_SERVICES_REGISTRATIONS > 0
  result = os_typed_internal_range_check(g_registrations,
                                          sizeof(g_registrations));
  if (result.code != OS_OK)
    {
      return result;
    }
#endif
#if OS_CFG_SERVICES_CONSUMER_REFS > 0
  return os_typed_internal_range_check(g_consumers,
                                        sizeof(g_consumers));
#else
  return os_typed_result(OS_OK);
#endif
}

static bool valid_abi(const os_abi_header *abi, size_t size)
{
  return abi->abi_size >= size && abi->abi_major == 1;
}

static bool selected(const struct service_registration *registration,
                     const os_runtime_service_options *options)
{
  uint32_t i;
  uint32_t j;

  if (registration->desc.kind == SERVICE_STORAGE)
    {
      return true;
    }

  for (i = 0; i < registration->desc.consumer_count; i++)
    {
      for (j = 0; j < options->affected_count; j++)
        {
          if (g_consumers[registration->consumer_offset + i] ==
              options->affected_devices[j])
            {
              return true;
            }
        }
    }

  return false;
}

static void write_result(os_runtime_service_result *out, os_result result,
                         os_epoch epoch, os_runtime_service_id service,
                         uint32_t phase)
{
  out->result = result;
  out->effective_epoch = epoch;
  out->failed_service = service;
  out->phase = phase;
}

static void clear_transition(void)
{
#if OS_CFG_CORE_STATIC_DEVICES + OS_CFG_CORE_DYNAMIC_DEVICES > 0
  memset(g_transition_affected, 0, sizeof(g_transition_affected));
#endif
#if OS_CFG_SERVICES_REGISTRATIONS > 0
  memset(g_transition_services, 0, sizeof(g_transition_services));
#endif
  memset(&g_transition, 0, sizeof(g_transition));
  g_transition.affected = TYPED_TRANSITION_AFFECTED;
  g_transition.services = TYPED_TRANSITION_SERVICES;
}

static uint64_t retry_delay(uint32_t attempt)
{
  uint64_t delay = 10000000ull << attempt;
  return delay > 1000000000ull ? 1000000000ull : delay;
}

static void cleanup_failed_locked(uint32_t index, os_result result)
{
  uint64_t now = os_typed_now_ns();
  uint64_t delay;

  g_transition.cleanup_next = index;
  g_transition.cleanup_failed_service =
      index < g_transition.count ?
      g_registrations[g_transition.services[index].registration]
          .desc.service_id : 0;
  g_transition.cleanup_last_result = result;
  if (result.code == OS_BUSY || result.code == OS_TIMEOUT)
    {
      delay = retry_delay(g_transition.cleanup_attempt);
      if (g_transition.cleanup_attempt < CLEAN_MAX_ATTEMPT)
        {
          g_transition.cleanup_attempt++;
        }

      g_transition.cleanup_due.monotonic_ns =
          UINT64_MAX - now < delay ? UINT64_MAX : now + delay;
      g_transition.cleanup_state = CLEAN_PENDING;
    }
  else
    {
      g_transition.cleanup_state = CLEAN_FAULT;
    }
}

static os_result release_one(uint32_t index)
{
  struct transition_service *item = &g_transition.services[index];
  struct service_registration *registration =
      &g_registrations[item->registration];
  os_result result = registration->ops->release(registration->context,
                                               item->cookie);
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  if (result.code == OS_OK)
    {
      item->released = true;
      item->cookie = NULL;
      g_transition.cleanup_attempt = 0;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return result;
}

os_result os_runtime_service_register(const os_runtime_service_desc *desc,
                                      const os_runtime_service_ops *ops,
                                      void *context)
{
  irqstate_t flags;
  os_epoch epoch;
  uint64_t generation;
  os_result identity_result;
  uint32_t index;
  uint32_t i;

  if (desc == NULL || ops == NULL || desc->service_id == 0 ||
      desc->kind < SERVICE_STORAGE || desc->kind > SERVICE_OTHER ||
      desc->reserved != 0 ||
      (desc->capabilities & ~(CAP_SAFE_FREEZE | CAP_SAFE_RESUME |
                              CAP_NEEDS_UNMOUNT | CAP_PRESERVES_FD)) != 0 ||
      (desc->consumer_count != 0 && desc->consumers == NULL) ||
      ops->prepare == NULL || ops->freeze == NULL || ops->commit == NULL ||
      ops->restore == NULL || ops->release == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (!valid_abi(&desc->abi, sizeof(*desc)) ||
      !valid_abi(&ops->abi, sizeof(*ops)))
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  epoch = os_typed_registry_published_epoch();
  if (epoch == 0)
    {
      return os_typed_result(OS_UNAVAILABLE);
    }

  for (i = 0; i < desc->consumer_count; i++)
    {
      if (desc->consumers[i] == 0)
        {
          return os_typed_result(OS_INVALID_ARGUMENT);
        }

      for (uint32_t j = 0; j < i; j++)
        {
          if (desc->consumers[j] == desc->consumers[i])
            {
              return os_typed_result(OS_CONFIG_CONFLICT);
            }
        }

      identity_result = os_typed_registry_current_generation(
          desc->consumers[i], epoch, &generation);
      if (identity_result.code != OS_OK)
        {
          return identity_result.code == OS_NOT_FOUND ?
                 os_typed_result(OS_CONFIG_CONFLICT) : identity_result;
        }
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_registration_closed)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  index = 0;
  while (index < g_registration_count &&
         g_registrations[index].desc.service_id < desc->service_id)
    {
      index++;
    }

  if ((index < g_registration_count &&
       g_registrations[index].desc.service_id == desc->service_id))
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  if (desc->kind == SERVICE_STORAGE)
    {
      for (i = 0; i < g_registration_count; i++)
        {
          if (g_registrations[i].desc.kind == SERVICE_STORAGE)
            {
              spin_unlock_irqrestore(&g_typed_core_lock, flags);
              return os_typed_result(OS_CONFIG_CONFLICT);
            }
        }
    }

  if (g_registration_count >= OS_CFG_SERVICES_REGISTRATIONS ||
      desc->consumer_count >
          OS_CFG_SERVICES_CONSUMER_REFS - g_consumer_count)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_NO_MEMORY);
    }

  for (i = g_registration_count; i > index; i--)
    {
      g_registrations[i] = g_registrations[i - 1];
    }

  if (desc->consumer_count != 0)
    {
      memcpy(&g_consumers[g_consumer_count], desc->consumers,
             desc->consumer_count * sizeof(os_device_id));
    }
  g_registrations[index].desc = *desc;
  g_registrations[index].desc.consumers =
      &g_consumers[g_consumer_count];
  g_registrations[index].ops = ops;
  g_registrations[index].context = context;
  g_registrations[index].consumer_offset = g_consumer_count;
  g_consumer_count += desc->consumer_count;
  g_registration_count++;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_runtime_services_prepare(const os_runtime_service_options *options,
                                      os_runtime_service_transition **out)
{
  const os_platform_snapshot *snapshot;
  os_platform_report *report;
  os_epoch epoch;
  os_result result;
  os_result first_failure;
  irqstate_t flags;
  uint32_t i;
  uint32_t count;

  if (out == NULL || options == NULL || options->source_epoch == 0 ||
      options->action < ACTION_RECONFIGURE ||
      options->action > ACTION_RESUME ||
      options->affected_count >
          OS_CFG_CORE_STATIC_DEVICES + OS_CFG_CORE_DYNAMIC_DEVICES ||
      (options->affected_count != 0 && options->affected_devices == NULL))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (!valid_abi(&options->abi, sizeof(*options)))
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  for (i = 0; i < options->affected_count; i++)
    {
      if (options->affected_devices[i] == 0)
        {
          return os_typed_result(OS_INVALID_ARGUMENT);
        }
    }

  result = os_typed_registry_gate_validate_closed(options->source_epoch);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_transition.active)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  g_transition.active = true;
  g_transition.in_call = true;
  g_transition.options.source_epoch = options->source_epoch;
  g_registration_closed = true;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);

  result = os_typed_registry_active_snapshot_acquire(&snapshot, &epoch);
  if (result.code != OS_OK)
    {
      goto fail_empty;
    }

  g_transition.old_snapshot = snapshot;
  if (epoch != options->source_epoch)
    {
      result = os_typed_result(OS_INVALID_CONTEXT);
      goto fail_empty;
    }

  result = os_platform_report_acquire(&report);
  if (result.code != OS_OK)
    {
      goto fail_empty;
    }

  g_transition.old_report = report;
  g_transition.options = *options;
  if (options->affected_count != 0)
    {
      memcpy(g_transition.affected, options->affected_devices,
             options->affected_count * sizeof(os_device_id));
    }
  g_transition.options.affected_devices = g_transition.affected;

  count = 0;
  for (i = 0; i < g_registration_count; i++)
    {
      if (!selected(&g_registrations[i], &g_transition.options))
        {
          continue;
        }

      if ((g_registrations[i].desc.capabilities & CAP_SAFE_FREEZE) == 0 ||
          (options->action == ACTION_RESUME &&
           (g_registrations[i].desc.capabilities & CAP_SAFE_RESUME) == 0))
        {
          result = os_typed_result(OS_UNSUPPORTED);
          result.detail = 0x0501;
          goto fail_empty;
        }

      g_transition.services[count].registration = i;
      count++;
    }

  g_transition.count = count;
  for (i = 0; i < count; i++)
    {
      struct transition_service *item = &g_transition.services[i];
      struct service_registration *registration =
          &g_registrations[item->registration];
      os_runtime_service_cookie *cookie = NULL;

      result = registration->ops->prepare(registration->context,
                                          &g_transition.options, &cookie);
      if (result.code != OS_OK)
        {
          goto fail_prepared;
        }

      if (cookie == NULL)
        {
          result = os_typed_result(OS_CONFIG_CONFLICT);
          goto fail_prepared;
        }

      item->cookie = cookie;
      item->prepared = true;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  g_transition.in_call = false;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  *out = &g_transition;
  return os_typed_result(OS_OK);

fail_prepared:
  first_failure = result;
  while (i > 0)
    {
      i--;
      result = release_one(i);
      if (result.code != OS_OK)
        {
          flags = spin_lock_irqsave(&g_typed_core_lock);
          cleanup_failed_locked(i, result);
          g_transition.in_call = false;
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          os_typed_engine_notify();
          return first_failure;
        }
    }

  result = first_failure;
fail_empty:
  if (g_transition.old_report != NULL)
    {
      os_result released = os_platform_report_release(g_transition.old_report);
      if (released.code != OS_OK)
        {
          flags = spin_lock_irqsave(&g_typed_core_lock);
          cleanup_failed_locked(g_transition.count, released);
          g_transition.in_call = false;
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          os_typed_engine_notify();
          return result;
        }

      g_transition.old_report = NULL;
    }

  if (g_transition.old_snapshot != NULL)
    {
      os_result released =
          os_platform_snapshot_release(
              (os_platform_snapshot *)g_transition.old_snapshot);
      if (released.code != OS_OK)
        {
          flags = spin_lock_irqsave(&g_typed_core_lock);
          cleanup_failed_locked(g_transition.count, released);
          g_transition.in_call = false;
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          os_typed_engine_notify();
          return result;
        }

      g_transition.old_snapshot = NULL;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  clear_transition();
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return result;
}

static os_result enter_transition(os_runtime_service_transition *transition,
                                  os_runtime_service_result *out)
{
  irqstate_t flags;
  if (transition != &g_transition || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (!valid_abi(&out->abi, sizeof(*out)))
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (!g_transition.active || g_transition.cleanup_state != CLEAN_NONE)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (g_transition.in_call)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  g_transition.in_call = true;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

static void leave_transition(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  g_transition.in_call = false;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
}

os_result os_runtime_services_freeze(os_runtime_service_transition *transition,
                                     os_deadline deadline,
                                     os_runtime_service_result *out)
{
  os_result result = enter_transition(transition, out);
  uint32_t i;
  if (result.code != OS_OK)
    {
      return result;
    }

  for (i = 0; i < g_transition.count; i++)
    {
      struct transition_service *item = &g_transition.services[i];
      struct service_registration *registration =
          &g_registrations[item->registration];
      if (item->committed || item->restored || item->released)
        {
          result = os_typed_result(OS_INVALID_CONTEXT);
          break;
        }

      if (item->frozen)
        {
          continue;
        }

      if (deadline.monotonic_ns != 0 &&
          os_typed_now_ns() >= deadline.monotonic_ns)
        {
          result = os_typed_result(OS_TIMEOUT);
          break;
        }

      result = registration->ops->freeze(registration->context,
                                         item->cookie, deadline);
      if (result.code != OS_OK)
        {
          break;
        }

      item->frozen = true;
    }

  write_result(out, result, g_transition.options.source_epoch,
               i < g_transition.count ?
               g_registrations[g_transition.services[i].registration]
                   .desc.service_id : 0,
               result.code == OS_OK ? PHASE_FROZEN : PHASE_FAILED);
  leave_transition();
  return result;
}

os_result os_runtime_services_commit(os_runtime_service_transition *transition,
                                     os_epoch applied_epoch,
                                     os_runtime_service_result *out)
{
  os_result result;
  uint32_t i;
  if (applied_epoch == 0 ||
      applied_epoch != os_typed_registry_published_epoch())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  result = enter_transition(transition, out);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (g_transition.commit_epoch != 0 &&
      g_transition.commit_epoch != applied_epoch)
    {
      leave_transition();
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  for (i = 0; i < g_transition.count; i++)
    {
      if (!g_transition.services[i].frozen ||
          g_transition.services[i].restored ||
          g_transition.services[i].released)
        {
          leave_transition();
          return os_typed_result(OS_INVALID_CONTEXT);
        }
    }

  g_transition.commit_epoch = applied_epoch;

  for (i = 0; i < g_transition.count; i++)
    {
      struct transition_service *item = &g_transition.services[i];
      struct service_registration *registration =
          &g_registrations[item->registration];
      if (item->committed)
        {
          continue;
        }

      if (!item->frozen || item->restored || item->released)
        {
          result = os_typed_result(OS_INVALID_CONTEXT);
          break;
        }

      result = registration->ops->commit(registration->context,
                                         item->cookie, applied_epoch);
      if (result.code != OS_OK)
        {
          break;
        }

      item->committed = true;
    }

  if (result.code == OS_OK)
    {
      g_transition.actual_epoch = applied_epoch;
    }

  write_result(out, result, applied_epoch,
               i < g_transition.count ?
               g_registrations[g_transition.services[i].registration]
                   .desc.service_id : 0,
               result.code == OS_OK ? PHASE_COMMITTED : PHASE_FAILED);
  leave_transition();
  return result;
}

os_result os_runtime_services_restore(os_runtime_service_transition *transition,
                                      os_epoch actual_epoch,
                                      os_runtime_service_result *out)
{
  os_result result;
  uint32_t i;
  if (actual_epoch == 0 ||
      actual_epoch != os_typed_registry_published_epoch())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  result = enter_transition(transition, out);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (g_transition.restore_epoch != 0 &&
      g_transition.restore_epoch != actual_epoch)
    {
      leave_transition();
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  g_transition.restore_epoch = actual_epoch;

  for (i = g_transition.count; i > 0;)
    {
      struct transition_service *item;
      struct service_registration *registration;
      i--;
      item = &g_transition.services[i];
      registration = &g_registrations[item->registration];
      if (item->restored)
        {
          continue;
        }

      if (item->released)
        {
          result = os_typed_result(OS_INVALID_CONTEXT);
          break;
        }

      result = registration->ops->restore(registration->context,
                                          item->cookie, actual_epoch);
      if (result.code != OS_OK)
        {
          break;
        }

      item->restored = true;
    }

  if (result.code == OS_OK)
    {
      g_transition.actual_epoch = actual_epoch;
    }

  write_result(out, result, actual_epoch,
               result.code != OS_OK ?
               g_registrations[g_transition.services[i].registration]
                   .desc.service_id : 0,
               result.code == OS_OK ? PHASE_RESTORED : PHASE_FAILED);
  leave_transition();
  return result;
}

os_result os_runtime_services_release(os_runtime_service_transition *transition)
{
  irqstate_t flags;
  uint32_t i;
  os_result result;

  if (transition != &g_transition)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (!g_transition.active || g_transition.cleanup_state != CLEAN_NONE ||
      g_transition.in_call)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  for (i = 0; i < g_transition.count; i++)
    {
      if (!g_transition.services[i].committed &&
          !g_transition.services[i].restored)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_BUSY);
        }
    }

  g_transition.in_call = true;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);

  for (i = g_transition.count; i > 0;)
    {
      i--;
      if (g_transition.services[i].released)
        {
          continue;
        }

      result = release_one(i);
      if (result.code != OS_OK)
        {
          leave_transition();
          return result;
        }
    }

  if (g_transition.old_report != NULL)
    {
      result = os_platform_report_release(g_transition.old_report);
      if (result.code != OS_OK)
        {
          leave_transition();
          return result;
        }

      g_transition.old_report = NULL;
    }

  if (g_transition.old_snapshot != NULL)
    {
      result = os_platform_snapshot_release(
          (os_platform_snapshot *)g_transition.old_snapshot);
      if (result.code != OS_OK)
        {
          leave_transition();
          return result;
        }

      g_transition.old_snapshot = NULL;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  clear_transition();
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

bool os_typed_services_cleanup_pending(os_deadline *next_due)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  bool pending = g_transition.active &&
                 g_transition.cleanup_state != CLEAN_NONE;
  if (next_due != NULL)
    {
      next_due->monotonic_ns = g_transition.cleanup_due.monotonic_ns;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return pending;
}

bool os_typed_services_runtime_drained(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  bool drained = !g_transition.active;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return drained;
}

static os_result typed_services_transition_check(
    const os_runtime_service_transition *transition,
    const os_typed_publication_frame *source_frame,
    const os_device_id *affected, uint32_t affected_count,
    bool allow_committed)
{
  irqstate_t flags;
  uint32_t i;

  if (transition != &g_transition || source_frame == NULL ||
      (affected_count != 0 && affected == NULL))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (!g_transition.active || g_transition.in_call ||
      g_transition.cleanup_state != CLEAN_NONE ||
      g_transition.options.source_epoch !=
          os_typed_publication_epoch(source_frame) ||
      g_transition.old_snapshot !=
          os_typed_publication_snapshot(source_frame) ||
      g_transition.old_report !=
          os_typed_publication_report(source_frame) ||
      g_transition.options.affected_count != affected_count)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_UNAVAILABLE);
    }

  for (i = 0; i < affected_count; i++)
    {
      if (g_transition.affected[i] != affected[i])
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_CONFIG_CONFLICT);
        }
    }

  for (i = 0; i < g_transition.count; i++)
    {
      if (!g_transition.services[i].prepared ||
          !g_transition.services[i].frozen ||
          (!allow_committed && g_transition.services[i].committed) ||
          g_transition.services[i].restored ||
          g_transition.services[i].released)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_BUSY);
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_services_transition_frozen(
    const os_runtime_service_transition *transition,
    const os_typed_publication_frame *source_frame,
    const os_device_id *affected, uint32_t affected_count)
{
  return typed_services_transition_check(transition, source_frame,
                                         affected, affected_count, false);
}

os_result os_typed_services_transition_restore_ready(
    const os_runtime_service_transition *transition,
    const os_typed_publication_frame *original_source_frame,
    const os_device_id *affected, uint32_t affected_count)
{
  return typed_services_transition_check(transition, original_source_frame,
                                         affected, affected_count, true);
}

os_result os_typed_services_current_frozen(
    const os_typed_publication_frame *source_frame,
    const os_device_id *affected, uint32_t affected_count,
    os_runtime_service_transition **out)
{
  os_result result;

  if (out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  result = os_typed_services_transition_frozen(&g_transition, source_frame,
                                                affected, affected_count);
  if (result.code == OS_OK)
    {
      *out = &g_transition;
    }

  return result;
}

bool os_typed_services_cleanup_fault(
    struct os_typed_service_cleanup_status *out)
{
  irqstate_t flags;
  bool fault;
  if (out == NULL)
    {
      return false;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  fault = g_transition.active &&
          g_transition.cleanup_state == CLEAN_FAULT;
  if (fault)
    {
      out->source_epoch = g_transition.options.source_epoch;
      out->failed_service = g_transition.cleanup_failed_service;
      out->last_result = g_transition.cleanup_last_result;
      out->phase = PHASE_FAILED;
      out->attempt = g_transition.cleanup_attempt;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return fault;
}

os_result os_typed_services_cleanup_step(os_deadline *next_due, bool *done)
{
  irqstate_t flags;
  uint32_t index;
  os_result result;

  if (next_due == NULL || done == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *done = false;
  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_transition.cleanup_state == CLEAN_FAULT)
    {
      result = g_transition.cleanup_last_result;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return result;
    }

  if (g_transition.cleanup_state != CLEAN_PENDING ||
      g_transition.in_call)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  *next_due = g_transition.cleanup_due;
  if (os_typed_now_ns() < g_transition.cleanup_due.monotonic_ns)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_PENDING);
    }

  g_transition.cleanup_state = CLEAN_RUNNING;
  g_transition.in_call = true;
  index = g_transition.cleanup_next;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);

  while (index < g_transition.count && g_transition.services[index].released)
    {
      if (index == 0)
        {
          break;
        }

      index--;
    }

  if (index < g_transition.count &&
      !g_transition.services[index].released)
    {
      result = release_one(index);
      flags = spin_lock_irqsave(&g_typed_core_lock);
      if (result.code != OS_OK)
        {
          cleanup_failed_locked(index, result);
          g_transition.in_call = false;
          *next_due = g_transition.cleanup_due;
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return result;
        }

      g_transition.cleanup_next = index == 0 ? 0 : index - 1;
      g_transition.cleanup_due.monotonic_ns = 0;
      g_transition.cleanup_state = CLEAN_PENDING;
      g_transition.in_call = false;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return result;
    }

  if (g_transition.old_report != NULL)
    {
      result = os_platform_report_release(g_transition.old_report);
      if (result.code != OS_OK)
        {
          goto ref_failed;
        }

      g_transition.old_report = NULL;
    }

  if (g_transition.old_snapshot != NULL)
    {
      result = os_platform_snapshot_release(
          (os_platform_snapshot *)g_transition.old_snapshot);
      if (result.code != OS_OK)
        {
          goto ref_failed;
        }

      g_transition.old_snapshot = NULL;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  clear_transition();
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  *done = true;
  return os_typed_result(OS_OK);

ref_failed:
  flags = spin_lock_irqsave(&g_typed_core_lock);
  cleanup_failed_locked(index, result);
  g_transition.in_call = false;
  *next_due = g_transition.cleanup_due;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return result;
}
