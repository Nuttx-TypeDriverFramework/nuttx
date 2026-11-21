#include "private.h"
#include "frame.h"
#include "../core/internal.h"

#include <nuttx/kmalloc.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/device.h>
#include <string.h>

spinlock_t g_can_lock = SP_UNLOCKED;

os_result can_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_CAN, 0, 0};
  return result;
}

static os_result can_backend_open(void *context,
                                  struct os_session_core *session,
                                  const os_device_open_options *options)
{
  struct can_adapter *adapter = context;
  os_can_capabilities caps;
  os_result result;
  irqstate_t flags;

  memset(&caps, 0, sizeof(caps));
  caps.abi.abi_size = sizeof(caps);
  caps.abi.abi_major = 1;
  result = adapter->ops->describe(adapter->context, &caps);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (caps.abi.abi_size < sizeof(caps) || caps.abi.abi_major != 1 ||
      caps.max_sessions == 0 || caps.max_requests == 0 ||
      caps.tx_mailboxes == 0 || caps.tx_mailboxes > 64 ||
      caps.rx_queue_max == 0)
    {
      return can_result(OS_CONFIG_CONFLICT);
    }

  flags = spin_lock_irqsave(&g_can_lock);
  if (adapter->opened >= caps.max_sessions ||
      ((options->flags & OS_OPEN_CONFIG_OWNER) != 0 &&
       adapter->owner_open))
    {
      spin_unlock_irqrestore(&g_can_lock, flags);
      return can_result(OS_BUSY);
    }

  adapter->caps = caps;
  adapter->opened++;
  if ((options->flags & OS_OPEN_CONFIG_OWNER) != 0)
    {
      adapter->owner_open = true;
    }

  spin_unlock_irqrestore(&g_can_lock, flags);
  return can_result(OS_OK);
}

static os_result can_backend_stop(void *context, os_request_id marker)
{
  struct can_adapter *adapter = context;
  return adapter->ops->request_stop(adapter->context, marker);
}

static os_result can_backend_close(void *context,
                                   struct os_session_core *session)
{
  struct can_adapter *adapter = context;
  irqstate_t flags;
  bool last;
  os_result result;

  flags = spin_lock_irqsave(&g_can_lock);
  if (adapter->opened == 0 ||
      (adapter->opened == 1 && adapter->active != 0))
    {
      spin_unlock_irqrestore(&g_can_lock, flags);
      return can_result(OS_BUSY);
    }

  last = adapter->opened == 1;
  spin_unlock_irqrestore(&g_can_lock, flags);
  if (last)
    {
      result = adapter->ops->shutdown(adapter->context);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  flags = spin_lock_irqsave(&g_can_lock);
  adapter->opened--;
  if ((os_typed_session_open_flags(session) & OS_OPEN_CONFIG_OWNER) != 0)
    {
      adapter->owner_open = false;
    }

  if (last)
    {
      adapter->configured = false;
      adapter->state.state = OS_CAN_STATE_STOPPED;
    }

  spin_unlock_irqrestore(&g_can_lock, flags);
  return can_result(OS_OK);
}

os_result os_can_backend_register(os_descriptor_id descriptor,
                                  const os_can_backend_ops *ops,
                                  void *context)
{
  struct can_adapter *adapter;
  os_result result;

  if (descriptor == 0 || ops == NULL ||
      ops->abi.abi_size < sizeof(*ops) || ops->abi.abi_major != 1 ||
      ops->describe == NULL || ops->configure == NULL ||
      ops->start == NULL || ops->request_stop == NULL ||
      ops->query_progress == NULL || ops->restart == NULL ||
      ops->shutdown == NULL)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  adapter = kmm_zalloc(sizeof(*adapter));
  if (adapter == NULL)
    {
      return can_result(OS_NO_MEMORY);
    }

  adapter->ops = ops;
  adapter->context = context;
  adapter->state.abi.abi_size = sizeof(adapter->state);
  adapter->state.abi.abi_major = 1;
  result = os_typed_backend_register_descriptor(
      descriptor, OS_FAMILY_CAN, adapter, can_backend_open,
      can_backend_stop, NULL, can_backend_close);
  if (result.code != OS_OK)
    {
      kmm_free(adapter);
    }

  return result;
}

os_result os_can_open(const char *path, const os_can_open_options *options,
                      os_can_session **out)
{
  os_device_open_options common;

  if (out == NULL)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (path == NULL || options == NULL)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      return can_result(OS_VERSION_MISMATCH);
    }

  if (options->flags == 0 ||
      (options->flags & ~(OS_OPEN_CONFIG_OWNER | OS_OPEN_SHARED)) != 0 ||
      options->rx_queue_frames == 0)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  memset(&common, 0, sizeof(common));
  common.abi.abi_size = sizeof(common);
  common.abi.abi_major = 1;
  common.flags = options->flags;
  return os_typed_view_open_path(path, OS_FAMILY_CAN, &common,
                                 (void **)out);
}

static os_result can_session_adapter(os_can_session *can,
                                     struct os_session_core **session,
                                     const struct os_typed_backend **backend,
                                     struct can_adapter **adapter)
{
  os_result result = os_typed_view_session(can, OS_FAMILY_CAN, session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_backend(*session, OS_FAMILY_CAN, backend);
  if (result.code == OS_OK)
    {
      *adapter = (*backend)->context;
    }

  return result;
}

os_result os_can_get_capabilities(os_can_session *can,
                                  os_can_capabilities *out)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  struct can_adapter *adapter;
  irqstate_t flags;
  os_result result;

  if (out == NULL)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return can_result(OS_VERSION_MISMATCH);
    }

  result = can_session_adapter(can, &session, &backend, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_can_lock);
  *out = adapter->caps;
  spin_unlock_irqrestore(&g_can_lock, flags);
  return can_result(OS_OK);
}

os_result os_can_get_state(os_can_session *can, os_can_state *out)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  struct can_adapter *adapter;
  irqstate_t flags;
  os_result result;

  if (out == NULL)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return can_result(OS_VERSION_MISMATCH);
    }

  result = can_session_adapter(can, &session, &backend, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_can_lock);
  *out = adapter->state;
  spin_unlock_irqrestore(&g_can_lock, flags);
  return can_result(OS_OK);
}

os_result os_can_configure(os_can_session *owner,
                           const os_can_config *config)
{
  struct os_session_core *session;
  struct os_control_call_guard *guard;
  const struct os_typed_backend *backend;
  struct can_adapter *adapter;
  os_can_config actual;
  os_can_config prior;
  os_result result;
  irqstate_t flags;
  bool configured;

  if (config == NULL)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  if (config->abi.abi_size < sizeof(*config) ||
      config->abi.abi_major != 1)
    {
      return can_result(OS_VERSION_MISMATCH);
    }

  result = can_session_adapter(owner, &session, &backend, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  if ((os_typed_session_open_flags(session) & OS_OPEN_CONFIG_OWNER) == 0)
    {
      return can_result(OS_PERMISSION_DENIED);
    }

  if (config->nominal_bitrate == 0 ||
      config->nominal_sample_permille == 0 ||
      config->nominal_sample_permille >= 1000 ||
      config->mode > OS_CAN_MODE_LOOPBACK_SILENT ||
      config->restart_policy > OS_CAN_RESTART_AUTOMATIC)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  if (config->data_bitrate == 0 && config->data_sample_permille != 0)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  if (config->data_bitrate != 0 &&
      (config->data_sample_permille == 0 ||
       config->data_sample_permille >= 1000 ||
       (adapter->caps.flags & OS_CAN_CAP_FD) == 0))
    {
      return can_result(OS_UNSUPPORTED);
    }

  if (config->restart_policy == OS_CAN_RESTART_AUTOMATIC &&
      (adapter->caps.flags & OS_CAN_CAP_AUTO_RESTART) == 0)
    {
      return can_result(OS_UNSUPPORTED);
    }

  result = os_session_control_enter(session, &guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_can_lock);
  if (adapter->active != 0)
    {
      spin_unlock_irqrestore(&g_can_lock, flags);
      os_session_control_mark_quiesced(guard);
      os_session_control_leave(guard);
      return can_result(OS_BUSY);
    }

  prior = adapter->config;
  configured = adapter->configured;
  spin_unlock_irqrestore(&g_can_lock, flags);
  memset(&actual, 0, sizeof(actual));
  actual.abi.abi_size = sizeof(actual);
  actual.abi.abi_major = 1;
  result = adapter->ops->configure(adapter->context, config, &actual);
  if (result.code == OS_OK &&
      (actual.nominal_bitrate == 0 || actual.mode != config->mode ||
       actual.restart_policy != config->restart_policy))
    {
      result = can_result(OS_CONFIG_CONFLICT);
    }

  if (result.code == OS_OK)
    {
      flags = spin_lock_irqsave(&g_can_lock);
      adapter->config = actual;
      adapter->configured = true;
      adapter->state.state = OS_CAN_STATE_ACTIVE;
      adapter->state.config_epoch++;
      spin_unlock_irqrestore(&g_can_lock, flags);
    }
  else if (configured)
    {
      os_can_config restored;
      memset(&restored, 0, sizeof(restored));
      restored.abi.abi_size = sizeof(restored);
      restored.abi.abi_major = 1;
      if (adapter->ops->configure(adapter->context, &prior,
                                  &restored).code != OS_OK)
        {
          flags = spin_lock_irqsave(&g_can_lock);
          adapter->configured = false;
          adapter->state.state = OS_CAN_STATE_STOPPED;
          spin_unlock_irqrestore(&g_can_lock, flags);
          result = can_result(OS_UNAVAILABLE);
        }
    }

  os_session_control_mark_quiesced(guard);
  os_session_control_leave(guard);
  if (result.code == OS_OK)
    {
      can_publish_state(backend->descriptor_id, adapter);
    }

  return result;
}

os_result os_can_restart(os_can_session *owner)
{
  struct os_session_core *session;
  struct os_control_call_guard *guard;
  const struct os_typed_backend *backend;
  struct can_adapter *adapter;
  irqstate_t flags;
  os_result result = can_session_adapter(owner, &session, &backend,
                                          &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  if ((os_typed_session_open_flags(session) & OS_OPEN_CONFIG_OWNER) == 0)
    {
      return can_result(OS_PERMISSION_DENIED);
    }

  result = os_session_control_enter(session, &guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_can_lock);
  if (adapter->state.state != OS_CAN_STATE_BUS_OFF || adapter->active != 0)
    {
      spin_unlock_irqrestore(&g_can_lock, flags);
      os_session_control_mark_quiesced(guard);
      os_session_control_leave(guard);
      return can_result(OS_BUSY);
    }

  spin_unlock_irqrestore(&g_can_lock, flags);
  result = adapter->ops->restart(adapter->context);
  if (result.code == OS_OK)
    {
      flags = spin_lock_irqsave(&g_can_lock);
      adapter->state.state = OS_CAN_STATE_ACTIVE;
      spin_unlock_irqrestore(&g_can_lock, flags);
    }

  os_session_control_mark_quiesced(guard);
  os_session_control_leave(guard);
  if (result.code == OS_OK)
    {
      can_publish_state(backend->descriptor_id, adapter);
    }

  return result;
}

os_result os_can_close(os_can_session *can, os_deadline deadline)
{
  return os_typed_view_close(can, deadline);
}

os_result os_can_release(os_can_session *can)
{
  return os_typed_view_release(can);
}
