#include "private.h"

#include <nuttx/typed/device.h>
#include <nuttx/kmalloc.h>

#include <string.h>

os_result block_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_STORAGE, 0, 0};
  return result;
}

static bool block_geometry_valid(const os_block_geometry *geometry)
{
  return geometry->block_count != 0 && geometry->block_bytes != 0 &&
         geometry->physical_block_bytes >= geometry->block_bytes &&
         geometry->physical_block_bytes % geometry->block_bytes == 0 &&
         geometry->write_protected <= 1;
}

static os_result block_adapter_open(void *context,
                                    struct os_session_core *session,
                                    const os_device_open_options *options)
{
  struct block_adapter *adapter = context;
  os_block_caps caps;
  os_block_geometry geometry;
  os_result result;
  irqstate_t flags;

  (void)options;
  memset(&caps, 0, sizeof(caps));
  caps.abi.abi_size = sizeof(caps);
  caps.abi.abi_major = 1;
  flags = spin_lock_irqsave(&adapter->lock);
  if (adapter->shutting_down || adapter->opened == UINT32_MAX)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return block_result(OS_BUSY);
    }

  if (adapter->initialized)
    {
      adapter->opened++;
      spin_unlock_irqrestore(&adapter->lock, flags);
      return block_result(OS_OK);
    }

  adapter->shutting_down = true;
  spin_unlock_irqrestore(&adapter->lock, flags);
  result = adapter->ops->describe(adapter->context, &caps);
  if (result.code == OS_OK &&
      (caps.abi.abi_size < sizeof(caps) || caps.abi.abi_major != 1 ||
       caps.max_blocks_per_request == 0 ||
       (caps.capability_mask & BLOCK_CAP_READ) == 0))
    {
      result = block_result(OS_CONFIG_CONFLICT);
    }

  if (result.code == OS_OK)
    {
      result = adapter->ops->get_geometry(adapter->context, &geometry);
      if (result.code == OS_OK && !block_geometry_valid(&geometry))
        {
          result = block_result(OS_CONFIG_CONFLICT);
        }
    }

  if (result.code == OS_OK)
    {
      result = adapter->ops->initialize(adapter->context,
                                        os_typed_session_descriptor(session));
    }

  flags = spin_lock_irqsave(&adapter->lock);
  if (result.code == OS_OK)
    {
      adapter->caps = caps;
      adapter->geometry = geometry;
      adapter->initialized = true;
      adapter->opened = 1;
      adapter->next_sequence = 0;
      adapter->failed_write_sequence = 0;
    }

  adapter->shutting_down = false;
  spin_unlock_irqrestore(&adapter->lock, flags);
  return result;
}

static os_result block_adapter_stop(void *context, os_request_id marker)
{
  struct block_adapter *adapter = context;
  struct block_transfer *transfer;
  irqstate_t flags;
  bool started = false;
  bool cleanup_ready = false;

  flags = spin_lock_irqsave(&adapter->lock);
  for (transfer = adapter->head; transfer != NULL; transfer = transfer->next)
    {
      if (os_typed_request_id(transfer->request) == marker)
        {
          started = transfer->started;
          cleanup_ready = transfer->completed && transfer->quiesced;
          break;
        }
    }

  spin_unlock_irqrestore(&adapter->lock, flags);
  if (transfer == NULL)
    {
      return block_result(OS_NOT_FOUND);
    }

  if (cleanup_ready)
    {
      return os_typed_request_schedule(transfer->request,
                                       block_start_worker, transfer);
    }

  if (!started)
    {
      return os_typed_request_schedule(transfer->request,
                                       block_start_worker, transfer);
    }

  return adapter->ops->request_stop(adapter->context, marker);
}

static os_result block_adapter_close(void *context,
                                     struct os_session_core *session)
{
  struct block_adapter *adapter = context;
  irqstate_t flags;
  os_result result;

  (void)session;
  flags = spin_lock_irqsave(&adapter->lock);
  if (adapter->opened == 0 || adapter->shutting_down)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return block_result(OS_BUSY);
    }

  if (adapter->opened > 1)
    {
      adapter->opened--;
      spin_unlock_irqrestore(&adapter->lock, flags);
      return block_result(OS_OK);
    }

  if (adapter->head != NULL)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return block_result(OS_BUSY);
    }

  adapter->shutting_down = true;
  spin_unlock_irqrestore(&adapter->lock, flags);
  result = adapter->ops->shutdown(adapter->context);
  flags = spin_lock_irqsave(&adapter->lock);
  if (result.code == OS_OK)
    {
      adapter->opened = 0;
      adapter->initialized = false;
      adapter->failed_write_sequence = 0;
    }

  adapter->shutting_down = false;
  spin_unlock_irqrestore(&adapter->lock, flags);
  return result;
}

static os_result block_adapter_retire(void *context,
                                      os_descriptor_id descriptor,
                                      os_epoch epoch)
{
  struct block_adapter *adapter = context;
  irqstate_t flags;

  (void)epoch;
  flags = spin_lock_irqsave(&adapter->lock);
  if (adapter->descriptor != descriptor || adapter->opened != 0 ||
      adapter->head != NULL || adapter->initialized ||
      adapter->shutting_down)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return block_result(OS_BUSY);
    }

  spin_unlock_irqrestore(&adapter->lock, flags);
  wd_cancel(&adapter->cleanup_wdog);
  flags = spin_lock_irqsave(&adapter->lock);
  if (adapter->head != NULL)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return block_result(OS_BUSY);
    }

  adapter->cleanup_waiting = false;
  spin_unlock_irqrestore(&adapter->lock, flags);
  if (adapter->retire_context != NULL)
    {
      adapter->retire_context(adapter->context);
    }

  kmm_free(adapter);
  return block_result(OS_OK);
}

static os_result block_register(os_descriptor_id descriptor,
                                const os_block_backend_ops *ops,
                                void *context, bool forwarded,
                                void (*retire_context)(void *))
{
  struct block_adapter *adapter;
  os_result result;

  if (descriptor == 0 || ops == NULL ||
      ops->abi.abi_size < sizeof(*ops) || ops->abi.abi_major != 1 ||
      ops->describe == NULL || ops->initialize == NULL ||
      ops->start == NULL || ops->request_stop == NULL ||
      ops->get_geometry == NULL || ops->shutdown == NULL)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  adapter = kmm_zalloc(sizeof(*adapter));
  if (adapter == NULL)
    {
      return block_result(OS_NO_MEMORY);
    }

  adapter->ops = ops;
  adapter->context = context;
  adapter->retire_context = retire_context;
  adapter->descriptor = descriptor;
  adapter->forwarded = forwarded;
  adapter->lock = SP_UNLOCKED;
  result = os_typed_backend_register_descriptor(
      descriptor, OS_FAMILY_BLOCK, adapter, block_adapter_open,
      block_adapter_stop, NULL, block_adapter_close,
      block_adapter_retire);
  if (result.code != OS_OK)
    {
      kmm_free(adapter);
    }

  return result;
}

os_result os_block_backend_register(os_descriptor_id descriptor,
                                    const os_block_backend_ops *ops,
                                    void *context)
{
  return block_register(descriptor, ops, context, false, NULL);
}

os_result block_backend_register_forwarded(os_descriptor_id descriptor,
    const os_block_backend_ops *ops, void *context,
    void (*retire_context)(void *))
{
  return block_register(descriptor, ops, context, true, retire_context);
}

os_result os_block_open(const char *path, uint32_t open_flags,
                        os_block_session **out)
{
  os_device_open_options options;

  if (out == NULL)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (path == NULL || open_flags != OS_OPEN_SHARED)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  memset(&options, 0, sizeof(options));
  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.flags = open_flags;
  return os_typed_view_open_path(path, OS_FAMILY_BLOCK, &options,
                                 (void **)out);
}

static os_result block_view_adapter(os_block_session *block,
                                    struct block_adapter **out)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  os_result result = os_typed_view_session(block, OS_FAMILY_BLOCK, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_backend(session, OS_FAMILY_BLOCK, &backend);
  if (result.code == OS_OK)
    {
      *out = backend->context;
    }

  return result;
}

os_result os_block_get_caps(os_block_session *block, os_block_caps *out)
{
  struct block_adapter *adapter;
  os_result result;
  irqstate_t flags;

  if (out == NULL)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return block_result(OS_VERSION_MISMATCH);
    }

  result = block_view_adapter(block, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&adapter->lock);
  *out = adapter->caps;
  spin_unlock_irqrestore(&adapter->lock, flags);
  return block_result(OS_OK);
}

os_result os_block_get_geometry(os_block_session *block,
                                os_block_geometry *out)
{
  struct block_adapter *adapter;
  os_result result;
  irqstate_t flags;

  if (out == NULL)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  result = block_view_adapter(block, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&adapter->lock);
  *out = adapter->geometry;
  spin_unlock_irqrestore(&adapter->lock, flags);
  return block_result(OS_OK);
}

os_result os_block_close(os_block_session *block, os_deadline deadline)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  struct block_adapter *adapter;
  struct block_transfer *transfer;
  irqstate_t flags;

  if (os_typed_view_session(block, OS_FAMILY_BLOCK, &session).code == OS_OK &&
      os_typed_session_backend(session, OS_FAMILY_BLOCK,
                               &backend).code == OS_OK)
    {
      adapter = backend->context;
      flags = spin_lock_irqsave(&adapter->lock);
      for (transfer = adapter->head; transfer != NULL;
           transfer = transfer->next)
        {
          if (transfer->completed && transfer->quiesced)
            {
              os_typed_request_schedule(transfer->request,
                                         block_start_worker, transfer);
            }
        }

      spin_unlock_irqrestore(&adapter->lock, flags);
    }

  return os_typed_view_close(block, deadline);
}

os_result os_block_release(os_block_session *block)
{
  return os_typed_view_release(block);
}
