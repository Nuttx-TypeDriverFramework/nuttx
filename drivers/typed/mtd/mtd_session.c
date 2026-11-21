#include "private.h"
#include "../core/publication_internal.h"

#include <nuttx/clock.h>
#include <nuttx/irq.h>
#include <nuttx/kmalloc.h>
#include <nuttx/signal.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/platform.h>

#include <string.h>

os_result mtd_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_STORAGE, 0, 0};
  return result;
}

bool mtd_geometry_valid(const os_mtd_caps *caps,
                        const os_mtd_geometry *geometry)
{
  return caps->abi.abi_size >= sizeof(*caps) &&
         caps->abi.abi_major == 1 && caps->max_transfer_bytes != 0 &&
         geometry->capacity_bytes != 0 &&
         geometry->erase_bytes != 0 &&
         geometry->erase_block_count != 0 &&
         geometry->erase_block_count <=
             UINT64_MAX / geometry->erase_bytes &&
         geometry->capacity_bytes ==
             geometry->erase_block_count * geometry->erase_bytes &&
         geometry->program_bytes != 0 &&
         geometry->program_alignment_bytes != 0 &&
         geometry->program_alignment_bytes % geometry->program_bytes == 0 &&
         caps->max_transfer_bytes >= geometry->program_alignment_bytes &&
         caps->max_transfer_bytes % geometry->program_alignment_bytes == 0 &&
         (geometry->program_page_bytes == 0 ||
          (geometry->program_page_bytes >= geometry->program_alignment_bytes &&
           geometry->program_page_bytes % geometry->program_alignment_bytes == 0 &&
           geometry->program_page_bytes % geometry->program_bytes == 0)) &&
         geometry->erased_byte_value <= UINT8_MAX;
}

static os_result mtd_adapter_open(void *context,
                                  struct os_session_core *session,
                                  const os_device_open_options *options)
{
  struct mtd_adapter *adapter = context;
  irqstate_t flags;
  (void)session;
  (void)options;

  flags = spin_lock_irqsave(&adapter->lock);
  if (!adapter->initialized || adapter->initializing || adapter->retiring)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return mtd_result(OS_UNAVAILABLE);
    }

  if (adapter->opened == UINT32_MAX)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return mtd_result(OS_NO_MEMORY);
    }

  adapter->opened++;
  spin_unlock_irqrestore(&adapter->lock, flags);
  return mtd_result(OS_OK);
}

static os_result mtd_adapter_stop(void *context, os_request_id marker)
{
  struct mtd_adapter *adapter = context;
  struct mtd_transfer *transfer;
  bool started;
  os_result result;
  irqstate_t flags = spin_lock_irqsave(&adapter->lock);

  for (transfer = adapter->head; transfer != NULL;
       transfer = transfer->next)
    {
      if (os_typed_request_id(transfer->request) == marker)
        {
          break;
        }
    }

  if (transfer == NULL)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return mtd_result(OS_NOT_FOUND);
    }

  started = transfer->chunk_started;
  spin_unlock_irqrestore(&adapter->lock, flags);
  result = started ? adapter->ops->request_stop(adapter->context, marker) :
                     mtd_result(OS_OK);
  os_typed_request_schedule(transfer->request, mtd_worker, transfer);
  return result;
}

static os_result mtd_adapter_close(void *context,
                                   struct os_session_core *session)
{
  struct mtd_adapter *adapter = context;
  irqstate_t flags;
  (void)session;

  flags = spin_lock_irqsave(&adapter->lock);
  if (adapter->opened == 0 ||
      (adapter->opened == 1 && adapter->head != NULL))
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return mtd_result(OS_BUSY);
    }

  adapter->opened--;
  spin_unlock_irqrestore(&adapter->lock, flags);
  return mtd_result(OS_OK);
}

static os_result mtd_shutdown_once(struct mtd_adapter *adapter)
{
  void *context;
  os_result result;
  irqstate_t flags = spin_lock_irqsave(&adapter->lock);

  if (adapter->shutdown_done)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return mtd_result(OS_OK);
    }

  if (adapter->shutdown_running || adapter->initializing ||
      adapter->opened != 0 || adapter->head != NULL)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return mtd_result(OS_BUSY);
    }

  adapter->shutdown_running = true;
  context = adapter->context;
  spin_unlock_irqrestore(&adapter->lock, flags);
  result = adapter->ops->shutdown(context);
  flags = spin_lock_irqsave(&adapter->lock);
  if (result.code == OS_OK)
    {
      /* Raw shutdown consumes its context exactly once. */
      adapter->context = NULL;
      adapter->shutdown_done = true;
      adapter->initialized = false;
    }

  adapter->shutdown_running = false;
  spin_unlock_irqrestore(&adapter->lock, flags);
  return result;
}

static os_result mtd_adapter_retire(void *context,
                                    os_descriptor_id descriptor,
                                    os_epoch epoch)
{
  struct mtd_adapter *adapter = context;
  os_result result;
  irqstate_t flags;
  (void)epoch;

  flags = spin_lock_irqsave(&adapter->lock);
  if (descriptor != adapter->descriptor || adapter->opened != 0 ||
      adapter->head != NULL || adapter->initializing || adapter->retiring ||
      adapter->cleanup_running)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return mtd_result(OS_BUSY);
    }

  adapter->retiring = true;
  spin_unlock_irqrestore(&adapter->lock, flags);
  result = mtd_shutdown_once(adapter);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&adapter->lock);
      adapter->retiring = false;
      spin_unlock_irqrestore(&adapter->lock, flags);
      return result;
    }

  kmm_free(adapter);
  return mtd_result(OS_OK);
}

os_result os_mtd_backend_registration_identity(
    os_descriptor_id child_descriptor, uint32_t expected_binding_id,
    os_device_id *out_child_device, uint64_t *out_generation)
{
  struct os_typed_registration_info info;
  os_result result;

  if (child_descriptor == 0 || expected_binding_id == 0 ||
      out_child_device == NULL || out_generation == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_registry_registration_info(child_descriptor, &info);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (info.family_id != OS_FAMILY_MTD ||
      info.role != OS_DEVICE_ROLE_PRIMARY ||
      info.binding_id != expected_binding_id ||
      info.device_id == 0 || info.generation == 0)
    {
      return mtd_result(OS_TYPE_MISMATCH);
    }

  *out_child_device = info.device_id;
  *out_generation = info.generation;
  return mtd_result(OS_OK);
}

os_result os_mtd_backend_register(os_descriptor_id descriptor,
                                   const os_mtd_backend_ops *ops,
                                   void *context)
{
  struct os_typed_registration_info info;
  os_platform_binding_entry binding;
  struct mtd_adapter *adapter;
  spinlock_t initial_lock = SP_UNLOCKED;
  os_result result;

  if (descriptor == 0 || ops == NULL || context == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  if (ops->abi.abi_size < sizeof(*ops) || ops->abi.abi_major != 1 ||
      ops->abi.abi_minor < 1)
    {
      return mtd_result(OS_VERSION_MISMATCH);
    }

  if (ops->describe == NULL || ops->initialize == NULL ||
      ops->start == NULL || ops->request_stop == NULL ||
      ops->get_geometry == NULL || ops->shutdown == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_registry_registration_info(descriptor, &info);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (info.family_id != OS_FAMILY_MTD ||
      info.role != OS_DEVICE_ROLE_PRIMARY)
    {
      return mtd_result(OS_TYPE_MISMATCH);
    }

  memset(&binding, 0, sizeof(binding));
  binding.abi.abi_size = sizeof(binding);
  binding.abi.abi_major = 1;
  result = os_platform_binding_get(info.binding_id, &binding);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (binding.binding_id != info.binding_id ||
      binding.family_id != OS_FAMILY_MTD || binding.reserved != 0 ||
      (binding.flags & ~OS_PLATFORM_BINDING_FLAG_FORWARDED) != 0 ||
      ((binding.flags & OS_PLATFORM_BINDING_FLAG_FORWARDED) != 0 &&
       ops->resume == NULL))
    {
      return mtd_result(OS_CONFIG_CONFLICT);
    }

  adapter = kmm_zalloc(sizeof(*adapter));
  if (adapter == NULL)
    {
      return mtd_result(OS_NO_MEMORY);
    }

  adapter->ops = ops;
  adapter->context = context;
  adapter->descriptor = descriptor;
  adapter->device_id = info.device_id;
  adapter->generation = info.generation;
  adapter->binding_id = info.binding_id;
  adapter->forwarded =
      (binding.flags & OS_PLATFORM_BINDING_FLAG_FORWARDED) != 0;
  adapter->lock = initial_lock;
  result = os_typed_backend_register_descriptor(descriptor,
      OS_FAMILY_MTD, adapter, mtd_adapter_open, mtd_adapter_stop,
      NULL, mtd_adapter_close, mtd_adapter_retire);
  if (result.code != OS_OK)
    {
      kmm_free(adapter);
    }

  return result;
}

os_result os_typed_mtd_start_device(os_descriptor_id descriptor)
{
  struct os_typed_startup_claim claim;
  os_typed_publication_frame *current_frame;
  const struct os_typed_registry_instance *device;
  const struct os_typed_registry_instance *current;
  const struct os_typed_backend *backend;
  const struct os_typed_backend *current_backend;
  struct mtd_adapter *adapter;
  os_mtd_caps caps;
  os_mtd_geometry geometry;
  os_result result;
  irqstate_t flags;

  if (descriptor == 0 || up_interrupt_context() ||
      os_typed_in_dispatcher() || os_typed_in_engine())
    {
      return mtd_result(descriptor == 0 ? OS_INVALID_ARGUMENT :
                        OS_INVALID_CONTEXT);
    }

  result = os_typed_registry_startup_claim_enter(descriptor, 0, 0,
      OS_FAMILY_MTD, OS_DEVICE_STATE_INITIALIZING, 0, &claim);
  if (result.code != OS_OK)
    {
      return result;
    }

  device = claim.child;
  if (device->role != OS_DEVICE_ROLE_PRIMARY)
    {
      result = mtd_result(OS_INVALID_CONTEXT);
    }

  if (result.code == OS_OK)
    {
      result = os_typed_publication_backend(claim.frame, descriptor,
                                             OS_FAMILY_MTD, &backend);
    }

  if (result.code != OS_OK)
    {
      os_typed_registry_startup_claim_leave(&claim);
      return result;
    }

  adapter = backend->context;
  flags = spin_lock_irqsave(&adapter->lock);
  if (adapter->initialized || adapter->initializing ||
      adapter->shutdown_running || adapter->shutdown_done ||
      adapter->cleanup_running || adapter->retiring ||
      adapter->descriptor != descriptor ||
      adapter->device_id != device->device_id ||
      adapter->generation != device->generation)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      os_typed_registry_startup_claim_leave(&claim);
      return mtd_result(OS_BUSY);
    }

  adapter->initializing = true;
  adapter->initialize_attempted = true;
  spin_unlock_irqrestore(&adapter->lock, flags);
  result = adapter->ops->initialize(adapter->context, descriptor);
  if (result.code == OS_OK)
    {
      memset(&caps, 0, sizeof(caps));
      caps.abi.abi_size = sizeof(caps);
      caps.abi.abi_major = 1;
      result = adapter->ops->describe(adapter->context, &caps);
    }

  if (result.code == OS_OK)
    {
      memset(&geometry, 0, sizeof(geometry));
      result = adapter->ops->get_geometry(adapter->context, &geometry);
    }

  if (result.code == OS_OK &&
      (!mtd_geometry_valid(&caps, &geometry) ||
       (caps.capability_mask & MTD_CAP_UNIFORM) == 0 ||
       ((caps.capability_mask & MTD_CAP_BAD_QUERY) != 0 &&
        adapter->ops->query_bad_block == NULL) ||
       ((caps.capability_mask & MTD_CAP_BAD_MARK) != 0 &&
        adapter->ops->mark_bad_block == NULL)))
    {
      result = mtd_result(OS_CONFIG_CONFLICT);
    }

  if (result.code == OS_OK)
    {
      result = os_typed_registry_startup_claim_validate(&claim, NULL);
    }

  if (result.code == OS_OK)
    {
      result = os_typed_publication_acquire(&current_frame);
      if (result.code == OS_OK)
        {
          result = os_typed_publication_find_descriptor(current_frame,
              descriptor, &current);
          if (result.code == OS_OK)
            {
              result = os_typed_publication_backend(current_frame,
                  descriptor, OS_FAMILY_MTD, &current_backend);
            }

          if (result.code == OS_OK &&
              (current->device_id != device->device_id ||
               current->generation != device->generation ||
               current->state != OS_DEVICE_STATE_INITIALIZING ||
               current_backend->context != adapter))
            {
              result = mtd_result(OS_REMOVED);
            }

          os_typed_publication_release(current_frame);
        }
    }

  flags = spin_lock_irqsave(&adapter->lock);
  if (result.code == OS_OK && !adapter->retiring &&
      !adapter->shutdown_done)
    {
      adapter->caps = caps;
      adapter->geometry = geometry;
      adapter->initialized = true;
    }
  else if (result.code == OS_OK)
    {
      result = mtd_result(OS_REMOVED);
    }

  adapter->initializing = false;
  spin_unlock_irqrestore(&adapter->lock, flags);
  os_typed_registry_startup_claim_leave(&claim);
  return result;
}

os_result os_typed_mtd_cleanup_failed_device(
    os_descriptor_id descriptor, os_device_id expected_child_device,
    uint64_t expected_generation, os_deadline deadline)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *device;
  const struct os_typed_backend *backend;
  struct mtd_adapter *adapter;
  struct timespec pause;
  uint64_t now;
  uint64_t remaining;
  os_result result;
  irqstate_t flags;

  if (descriptor == 0 || expected_child_device == 0 ||
      expected_generation == 0 || up_interrupt_context() ||
      os_typed_in_dispatcher() || os_typed_in_engine())
    {
      return mtd_result(descriptor == 0 || expected_child_device == 0 ||
                        expected_generation == 0 ? OS_INVALID_ARGUMENT :
                        OS_INVALID_CONTEXT);
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_descriptor(frame, descriptor, &device);
  if (result.code == OS_OK &&
      (device->device_id != expected_child_device ||
       device->generation != expected_generation ||
       device->family_id != OS_FAMILY_MTD ||
       device->role != OS_DEVICE_ROLE_PRIMARY ||
       device->state != OS_DEVICE_STATE_FAILED))
    {
      result = mtd_result(OS_REMOVED);
    }

  if (result.code == OS_OK)
    {
      result = os_typed_publication_backend(frame, descriptor,
                                             OS_FAMILY_MTD, &backend);
    }

  if (result.code != OS_OK)
    {
      os_typed_publication_release(frame);
      return result;
    }

  adapter = backend->context;
  flags = spin_lock_irqsave(&adapter->lock);
  if (adapter->cleanup_running || adapter->retiring ||
      adapter->initializing)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      os_typed_publication_release(frame);
      return mtd_result(OS_BUSY);
    }

  adapter->cleanup_running = true;
  spin_unlock_irqrestore(&adapter->lock, flags);
  for (;;)
    {
      if (!os_typed_publication_is_active(frame))
        {
          result = mtd_result(OS_REMOVED);
          break;
        }

      result = mtd_shutdown_once(adapter);
      if (result.code != OS_BUSY)
        {
          break;
        }

      now = os_typed_now_ns();
      if (deadline.monotonic_ns != UINT64_MAX &&
          (now == 0 || now >= deadline.monotonic_ns))
        {
          result = mtd_result(OS_TIMEOUT);
          break;
        }

      remaining = deadline.monotonic_ns == UINT64_MAX ?
          (uint64_t)NSEC_PER_TICK : deadline.monotonic_ns - now;
      if (remaining > (uint64_t)NSEC_PER_TICK)
        {
          remaining = (uint64_t)NSEC_PER_TICK;
        }

      pause.tv_sec = 0;
      pause.tv_nsec = (long)remaining;
      if (nxsig_nanosleep(&pause, NULL) < 0)
        {
          result = mtd_result(OS_IO_ERROR);
          break;
        }
    }

  flags = spin_lock_irqsave(&adapter->lock);
  adapter->cleanup_running = false;
  spin_unlock_irqrestore(&adapter->lock, flags);
  os_typed_publication_release(frame);
  return result;
}

os_result mtd_view_adapter(os_mtd_session *mtd,
                           struct mtd_adapter **out)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  os_result result;

  if (out == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  result = os_typed_view_session(mtd, OS_FAMILY_MTD, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_backend(session, OS_FAMILY_MTD, &backend);
  if (result.code == OS_OK)
    {
      *out = backend->context;
    }

  return result;
}

os_result os_mtd_open(const char *path, uint32_t open_flags,
                       os_mtd_session **out)
{
  os_device_open_options options;

  if (out == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (path == NULL ||
      (open_flags != OS_OPEN_SHARED &&
       open_flags != OS_OPEN_CONFIG_OWNER))
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  memset(&options, 0, sizeof(options));
  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.flags = open_flags;
  options.deadline.monotonic_ns = UINT64_MAX;
  return os_typed_view_open_path(path, OS_FAMILY_MTD, &options,
                                 (void **)out);
}

os_result os_mtd_get_caps(os_mtd_session *mtd, os_mtd_caps *out)
{
  struct mtd_adapter *adapter;
  os_result result;
  irqstate_t flags;

  if (out == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return mtd_result(OS_VERSION_MISMATCH);
    }

  result = mtd_view_adapter(mtd, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&adapter->lock);
  if (!adapter->initialized)
    {
      result = mtd_result(OS_UNAVAILABLE);
    }
  else
    {
      *out = adapter->caps;
      result = mtd_result(OS_OK);
    }

  spin_unlock_irqrestore(&adapter->lock, flags);
  return result;
}

os_result os_mtd_get_geometry(os_mtd_session *mtd,
                               os_mtd_geometry *out)
{
  struct mtd_adapter *adapter;
  os_result result;
  irqstate_t flags;

  if (out == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  result = mtd_view_adapter(mtd, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&adapter->lock);
  if (!adapter->initialized)
    {
      result = mtd_result(OS_UNAVAILABLE);
    }
  else
    {
      *out = adapter->geometry;
      result = mtd_result(OS_OK);
    }

  spin_unlock_irqrestore(&adapter->lock, flags);
  return result;
}

os_result os_mtd_query_bad_block(os_mtd_session *mtd,
                                  uint64_t erase_block, uint32_t *out_bad)
{
  struct os_session_core *session;
  struct os_control_call_guard *guard;
  struct mtd_adapter *adapter;
  uint32_t bad;
  os_result result;
  os_result cleanup;
  irqstate_t flags;

  if (out_bad == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_view_session(mtd, OS_FAMILY_MTD, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = mtd_view_adapter(mtd, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&adapter->lock);
  if (!adapter->initialized)
    {
      result = mtd_result(OS_UNAVAILABLE);
    }
  else if (erase_block >= adapter->geometry.erase_block_count)
    {
      result = mtd_result(OS_INVALID_ARGUMENT);
    }
  else if ((adapter->caps.capability_mask & MTD_CAP_BAD_QUERY) == 0 ||
           adapter->ops->query_bad_block == NULL)
    {
      result = mtd_result(OS_UNSUPPORTED);
    }
  else
    {
      result = mtd_result(OS_OK);
    }

  spin_unlock_irqrestore(&adapter->lock, flags);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_session_control_enter(session, &guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = adapter->ops->query_bad_block(adapter->context, erase_block,
                                          &bad);
  cleanup = os_session_control_mark_quiesced(guard);
  if (cleanup.code == OS_OK)
    {
      cleanup = os_session_control_leave(guard);
    }

  if (cleanup.code != OS_OK)
    {
      return cleanup;
    }

  if (result.code == OS_OK)
    {
      if (bad > 1)
        {
          return mtd_result(OS_CONFIG_CONFLICT);
        }

      *out_bad = bad;
    }

  return result;
}

os_result os_mtd_mark_bad_block(os_mtd_session *mtd,
                                 uint64_t erase_block)
{
  struct os_session_core *session;
  struct os_control_call_guard *guard;
  struct mtd_adapter *adapter;
  os_result result;
  os_result cleanup;
  irqstate_t flags;

  result = os_typed_view_session(mtd, OS_FAMILY_MTD, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  if ((os_typed_session_open_flags(session) & OS_OPEN_CONFIG_OWNER) == 0)
    {
      return mtd_result(OS_PERMISSION_DENIED);
    }

  result = mtd_view_adapter(mtd, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&adapter->lock);
  if (!adapter->initialized)
    {
      result = mtd_result(OS_UNAVAILABLE);
    }
  else if (erase_block >= adapter->geometry.erase_block_count)
    {
      result = mtd_result(OS_INVALID_ARGUMENT);
    }
  else if ((adapter->caps.capability_mask & MTD_CAP_BAD_MARK) == 0 ||
           adapter->ops->mark_bad_block == NULL)
    {
      result = mtd_result(OS_UNSUPPORTED);
    }
  else if (adapter->head != NULL || adapter->opened != 1 ||
           adapter->maintenance)
    {
      result = mtd_result(OS_BUSY);
    }
  else
    {
      adapter->maintenance = true;
      result = mtd_result(OS_OK);
    }

  spin_unlock_irqrestore(&adapter->lock, flags);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_session_control_enter(session, &guard);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&adapter->lock);
      adapter->maintenance = false;
      spin_unlock_irqrestore(&adapter->lock, flags);
      return result;
    }

  result = adapter->ops->mark_bad_block(adapter->context, erase_block);
  cleanup = os_session_control_mark_quiesced(guard);
  if (cleanup.code == OS_OK)
    {
      cleanup = os_session_control_leave(guard);
    }

  if (cleanup.code != OS_OK)
    {
      return cleanup;
    }

  flags = spin_lock_irqsave(&adapter->lock);
  adapter->maintenance = false;
  spin_unlock_irqrestore(&adapter->lock, flags);
  return result;
}

os_result os_mtd_close(os_mtd_session *mtd, os_deadline deadline)
{
  return os_typed_view_close(mtd, deadline);
}

os_result os_mtd_release(os_mtd_session *mtd)
{
  return os_typed_view_release(mtd);
}
