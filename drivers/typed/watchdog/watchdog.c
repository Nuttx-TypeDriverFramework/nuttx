#include <nuttx/typed/watchdog.h>
#include <nuttx/typed/backend/watchdog.h>
#include <nuttx/typed/device.h>

#include "../core/internal.h"

#include <nuttx/clock.h>
#include <nuttx/mutex.h>
#include <nuttx/spinlock.h>
#include <generated/typed/product_profile.h>
#include <stdbool.h>
#include <string.h>

#ifndef OS_CFG_WATCHDOG_INSTANCES
#error "Host product profile must define OS_CFG_WATCHDOG_INSTANCES"
#endif

/* The Host profile derives this bound from actual watchdog descriptors. */
#if OS_CFG_WATCHDOG_INSTANCES > 0
struct watchdog_adapter
{
  const os_watchdog_backend_ops *ops;
  void *context;
  os_watchdog_capabilities caps;
  os_watchdog_state state;
  mutex_t operation;
  os_descriptor_id descriptor;
  uint32_t owner_count;
  bool operation_busy;
  bool used;
};

static struct watchdog_adapter g_watchdogs[OS_CFG_WATCHDOG_INSTANCES];
static spinlock_t g_watchdog_lock = SP_UNLOCKED;

static os_result watchdog_result(uint32_t code, uint32_t detail)
{
  os_result result = {code, OS_DOMAIN_WDT, 0, detail};
  return result;
}

static os_result watchdog_reserve(struct watchdog_adapter *adapter)
{
  if (nxmutex_trylock(&adapter->operation) < 0)
    {
      return watchdog_result(OS_BUSY, 0);
    }

  if (adapter->operation_busy)
    {
      nxmutex_unlock(&adapter->operation);
      return watchdog_result(OS_BUSY, 0);
    }

  adapter->operation_busy = true;
  nxmutex_unlock(&adapter->operation);
  return watchdog_result(OS_OK, 0);
}

static void watchdog_unreserve(struct watchdog_adapter *adapter)
{
  nxmutex_lock(&adapter->operation);
  adapter->operation_busy = false;
  nxmutex_unlock(&adapter->operation);
}

static os_result watchdog_refresh(struct watchdog_adapter *adapter)
{
  os_watchdog_state state;
  os_result result;
  irqstate_t flags;

  memset(&state, 0, sizeof(state));
  state.abi.abi_size = sizeof(state);
  state.abi.abi_major = 1;
  result = adapter->ops->get_state(adapter->context, &state);
  if (result.code == OS_OK)
    {
      if (state.abi.abi_size < sizeof(state) || state.abi.abi_major != 1 ||
          state.running > 1 || state.time_bounds_valid > 1 ||
          (state.time_bounds_valid != 0 &&
           state.next_feed_earliest_ns >= state.next_feed_latest_ns))
        {
          adapter->state.time_bounds_valid = 0;
          return watchdog_result(OS_VERSION_MISMATCH, 0);
        }

      flags = spin_lock_irqsave(&g_watchdog_lock);
      state.owner_present = adapter->owner_count != 0;
      spin_unlock_irqrestore(&g_watchdog_lock, flags);
      adapter->state = state;
    }
  else
    {
      adapter->state.time_bounds_valid = 0;
    }

  return result;
}

static os_result watchdog_backend_open(void *context,
                                       struct os_session_core *session,
                                       const os_device_open_options *options)
{
  struct watchdog_adapter *adapter = context;
  os_result result;
  irqstate_t flags;

  result = watchdog_reserve(adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = watchdog_refresh(adapter);
  if (result.code == OS_OK &&
      (options->flags & OS_OPEN_CONFIG_OWNER) != 0)
    {
      flags = spin_lock_irqsave(&g_watchdog_lock);
      adapter->owner_count++;
      spin_unlock_irqrestore(&g_watchdog_lock, flags);
    }

  watchdog_unreserve(adapter);
  (void)session;
  return result;
}

static os_result watchdog_backend_preclose(void *context,
                                           struct os_session_core *session)
{
  struct watchdog_adapter *adapter = context;
  os_result result;

  if ((os_typed_session_open_flags(session) & OS_OPEN_CONFIG_OWNER) == 0)
    {
      return watchdog_result(OS_OK, 0);
    }

  result = watchdog_reserve(adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = watchdog_refresh(adapter);
  if (result.code == OS_OK && adapter->state.running != 0)
    {
      result = watchdog_result(OS_BUSY, adapter->caps.stoppable ? 0 : 3);
    }

  watchdog_unreserve(adapter);
  return result;
}

static os_result watchdog_backend_close(void *context,
                                        struct os_session_core *session)
{
  struct watchdog_adapter *adapter = context;
  irqstate_t flags;

  if ((os_typed_session_open_flags(session) & OS_OPEN_CONFIG_OWNER) != 0)
    {
      flags = spin_lock_irqsave(&g_watchdog_lock);
      adapter->owner_count--;
      spin_unlock_irqrestore(&g_watchdog_lock, flags);
    }

  return watchdog_result(OS_OK, 0);
}

static os_result watchdog_session(os_watchdog_session *view,
                                  bool require_owner,
                                  struct os_session_core **session,
                                  struct watchdog_adapter **adapter)
{
  const struct os_typed_backend *backend;
  os_result result;

  result = os_typed_view_session(view, OS_FAMILY_WATCHDOG, session);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (require_owner &&
      (os_typed_session_open_flags(*session) & OS_OPEN_CONFIG_OWNER) == 0)
    {
      return watchdog_result(OS_PERMISSION_DENIED, 0);
    }

  result = os_typed_session_backend(*session, OS_FAMILY_WATCHDOG, &backend);
  if (result.code == OS_OK)
    {
      *adapter = backend->context;
    }

  return result;
}

static os_result watchdog_begin(os_watchdog_session *view,
                                bool require_owner,
                                struct watchdog_adapter **adapter,
                                struct os_control_call_guard **guard)
{
  struct os_session_core *session;
  os_result result;

  result = watchdog_session(view, require_owner, &session, adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_session_control_enter(session, guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = watchdog_reserve(*adapter);
  if (result.code != OS_OK)
    {
      os_session_control_mark_quiesced(*guard);
      os_session_control_leave(*guard);
      return result;
    }

  return watchdog_result(OS_OK, 0);
}

static os_result watchdog_end(struct watchdog_adapter *adapter,
                              struct os_control_call_guard *guard,
                              os_result result)
{
  os_result released;

  watchdog_unreserve(adapter);
  os_session_control_mark_quiesced(guard);
  released = os_session_control_leave(guard);
  return released.code == OS_OK ? result : released;
}

static os_result watchdog_config_valid(struct watchdog_adapter *adapter,
                                       const os_watchdog_config *config)
{
  uint64_t remainder;
  uint64_t error;

  if (config == NULL)
    {
      return watchdog_result(OS_INVALID_ARGUMENT, 0);
    }

  if (config->abi.abi_size < sizeof(*config) || config->abi.abi_major != 1)
    {
      return watchdog_result(OS_VERSION_MISMATCH, 0);
    }

  if (config->timeout_ns < adapter->caps.minimum_timeout_ns ||
      config->timeout_ns > adapter->caps.maximum_timeout_ns ||
      config->earliest_feed_ns >= config->timeout_ns ||
      (config->earliest_feed_ns != 0 &&
       adapter->caps.window_supported == 0))
    {
      return watchdog_result(OS_INVALID_ARGUMENT, 0);
    }

  if (adapter->caps.resolution_ns == 0)
    {
      return watchdog_result(OS_CONFIG_CONFLICT, 0);
    }

  remainder = config->timeout_ns % adapter->caps.resolution_ns;
  error = remainder < adapter->caps.resolution_ns - remainder ? remainder :
          adapter->caps.resolution_ns - remainder;
  return watchdog_result(error > config->maximum_error_ns ? OS_UNSUPPORTED :
                         OS_OK, 0);
}

os_result os_watchdog_backend_register(os_descriptor_id descriptor,
                                        const os_watchdog_backend_ops *ops,
                                        void *context)
{
  struct watchdog_adapter *adapter = NULL;
  os_watchdog_capabilities caps;
  os_result result;
  irqstate_t flags;
  uint32_t i;

  if (descriptor == 0 || ops == NULL ||
      ops->abi.abi_size < sizeof(*ops) || ops->abi.abi_major != 1 ||
      ops->get_capabilities == NULL || ops->get_state == NULL ||
      ops->start == NULL || ops->feed == NULL ||
      ops->reconfigure == NULL || ops->stop == NULL)
    {
      return watchdog_result(OS_INVALID_ARGUMENT, 0);
    }

  flags = spin_lock_irqsave(&g_watchdog_lock);
  for (i = 0; i < OS_CFG_WATCHDOG_INSTANCES; i++)
    {
      if (!g_watchdogs[i].used)
        {
          adapter = &g_watchdogs[i];
          adapter->used = true;
          break;
        }
    }

  spin_unlock_irqrestore(&g_watchdog_lock, flags);
  if (adapter == NULL)
    {
      return watchdog_result(OS_NO_MEMORY, 0);
    }

  nxmutex_init(&adapter->operation);
  adapter->ops = ops;
  adapter->context = context;
  adapter->descriptor = descriptor;
  memset(&caps, 0, sizeof(caps));
  caps.abi.abi_size = sizeof(caps);
  caps.abi.abi_major = 1;
  result = ops->get_capabilities(context, &caps);
  if (result.code == OS_OK &&
      (caps.abi.abi_size < sizeof(caps) || caps.abi.abi_major != 1 ||
       caps.minimum_timeout_ns == 0 ||
       caps.minimum_timeout_ns > caps.maximum_timeout_ns ||
       caps.resolution_ns == 0 || caps.stoppable > 1 ||
       caps.window_supported > 1))
    {
      result = watchdog_result(OS_CONFIG_CONFLICT, 0);
    }

  if (result.code == OS_OK)
    {
      adapter->caps = caps;
      result = watchdog_refresh(adapter);
    }

  if (result.code == OS_OK)
    {
      result = os_typed_backend_register_descriptor(
          descriptor, OS_FAMILY_WATCHDOG, adapter,
          watchdog_backend_open, NULL, watchdog_backend_preclose,
          watchdog_backend_close);
    }

  if (result.code != OS_OK)
    {
      nxmutex_destroy(&adapter->operation);
      flags = spin_lock_irqsave(&g_watchdog_lock);
      memset(adapter, 0, sizeof(*adapter));
      spin_unlock_irqrestore(&g_watchdog_lock, flags);
    }

  return result;
}

os_result os_watchdog_open(const char *path, uint32_t open_flags,
                           os_watchdog_session **out)
{
  os_device_open_options options;

  if (out == NULL)
    {
      return watchdog_result(OS_INVALID_ARGUMENT, 0);
    }

  *out = NULL;
  if (path == NULL || (open_flags != OS_OPEN_CONFIG_OWNER &&
                       open_flags != OS_OPEN_SHARED))
    {
      return watchdog_result(OS_INVALID_ARGUMENT, 0);
    }

  memset(&options, 0, sizeof(options));
  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.deadline.monotonic_ns = UINT64_MAX;
  options.flags = open_flags;
  return os_typed_view_open_path(path, OS_FAMILY_WATCHDOG,
                                 &options, (void **)out);
}

os_result os_watchdog_get_capabilities(os_watchdog_session *view,
                                        os_watchdog_capabilities *out)
{
  struct watchdog_adapter *adapter;
  struct os_control_call_guard *guard;
  os_result result;

  if (out == NULL)
    {
      return watchdog_result(OS_INVALID_ARGUMENT, 0);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return watchdog_result(OS_VERSION_MISMATCH, 0);
    }

  result = watchdog_begin(view, false, &adapter, &guard);
  if (result.code == OS_OK)
    {
      os_watchdog_capabilities caps = adapter->caps;
      result = watchdog_end(adapter, guard, result);
      if (result.code == OS_OK)
        {
          *out = caps;
        }
    }

  return result;
}

os_result os_watchdog_get_state(os_watchdog_session *view,
                                 os_watchdog_state *out)
{
  struct watchdog_adapter *adapter;
  struct os_control_call_guard *guard;
  os_result result;

  if (out == NULL)
    {
      return watchdog_result(OS_INVALID_ARGUMENT, 0);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return watchdog_result(OS_VERSION_MISMATCH, 0);
    }

  result = watchdog_begin(view, false, &adapter, &guard);
  if (result.code == OS_OK)
    {
      os_watchdog_state state;
      result = watchdog_refresh(adapter);
      if (result.code == OS_OK)
        {
          state = adapter->state;
        }

      result = watchdog_end(adapter, guard, result);
      if (result.code == OS_OK)
        {
          *out = state;
        }
    }

  return result;
}

os_result os_watchdog_start(os_watchdog_session *view,
                             const os_watchdog_config *config)
{
  struct watchdog_adapter *adapter;
  struct os_control_call_guard *guard;
  os_result result;

  result = watchdog_begin(view, true, &adapter, &guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = watchdog_config_valid(adapter, config);
  if (result.code == OS_OK)
    {
      result = watchdog_refresh(adapter);
    }

  if (result.code == OS_OK && adapter->state.running != 0)
    {
      result = watchdog_result(OS_BUSY, 0);
    }

  if (result.code == OS_OK)
    {
      os_result observed;
      result = adapter->ops->start(adapter->context, config);
      if (result.code == OS_OK)
        {
          adapter->state.running = 1;
        }

      observed = watchdog_refresh(adapter);
      if (result.code == OS_OK)
        {
          result = observed;
        }
      else if (observed.code != OS_OK)
        {
          adapter->state.running = 1;
          adapter->state.time_bounds_valid = 0;
        }
    }

  return watchdog_end(adapter, guard, result);
}

os_result os_watchdog_feed(os_watchdog_session *view)
{
  struct watchdog_adapter *adapter;
  struct os_control_call_guard *guard;
  uint64_t now;
  os_result result;

  result = watchdog_begin(view, true, &adapter, &guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = watchdog_refresh(adapter);
  if (result.code == OS_OK && adapter->state.running == 0)
    {
      result = watchdog_result(OS_UNAVAILABLE, 0);
    }

  if (result.code == OS_OK && adapter->state.time_bounds_valid == 0)
    {
      result = watchdog_result(OS_UNAVAILABLE, 5);
    }

  if (result.code == OS_OK)
    {
      now = clock_systime_nsec();
      if (now < adapter->state.next_feed_earliest_ns)
        {
          result = watchdog_result(OS_INVALID_ARGUMENT, 1);
        }
      else if (now >= adapter->state.next_feed_latest_ns)
        {
          result = watchdog_result(OS_IO_ERROR, 2);
        }
    }

  if (result.code == OS_OK)
    {
      result = adapter->ops->feed(adapter->context);
      if (result.code == OS_OK)
        {
          result = watchdog_refresh(adapter);
        }
      else
        {
          /* Hardware may have consumed the feed before reporting failure. */
          if (watchdog_refresh(adapter).code != OS_OK)
            {
              adapter->state.time_bounds_valid = 0;
            }
        }
    }

  return watchdog_end(adapter, guard, result);
}

os_result os_watchdog_reconfigure(os_watchdog_session *view,
                                   const os_watchdog_config *config)
{
  struct watchdog_adapter *adapter;
  struct os_control_call_guard *guard;
  os_result result;

  result = watchdog_begin(view, true, &adapter, &guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = watchdog_config_valid(adapter, config);
  if (result.code == OS_OK)
    {
      result = watchdog_refresh(adapter);
    }

  if (result.code == OS_OK && adapter->state.running != 0 &&
      adapter->caps.reconfigure_while_running == 0)
    {
      result = watchdog_result(OS_UNSUPPORTED, 0);
    }

  if (result.code == OS_OK && adapter->state.running != 0 &&
      (adapter->state.time_bounds_valid == 0 ||
       clock_systime_nsec() >= adapter->state.next_feed_latest_ns))
    {
      result = watchdog_result(OS_BUSY, 4);
    }

  if (result.code == OS_OK)
    {
      result = adapter->ops->reconfigure(adapter->context, config);
      /* A failed apply can still have changed the hardware window. */
      if (watchdog_refresh(adapter).code != OS_OK)
        {
          adapter->state.time_bounds_valid = 0;
        }
    }

  return watchdog_end(adapter, guard, result);
}

os_result os_watchdog_stop(os_watchdog_session *view, os_deadline deadline)
{
  struct watchdog_adapter *adapter;
  struct os_control_call_guard *guard;
  os_result result;

  result = watchdog_begin(view, true, &adapter, &guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = watchdog_refresh(adapter);
  if (result.code == OS_OK && adapter->state.running != 0 &&
      adapter->caps.stoppable == 0)
    {
      result = watchdog_result(OS_UNSUPPORTED, 3);
    }

  if (result.code == OS_OK && adapter->state.running != 0)
    {
      result = adapter->ops->stop(adapter->context, deadline);
      if (result.code == OS_OK)
        {
          result = watchdog_refresh(adapter);
          if (result.code == OS_OK && adapter->state.running != 0)
            {
              result = watchdog_result(OS_BUSY, 0);
            }
        }
      else
        {
          watchdog_refresh(adapter);
        }
    }

  return watchdog_end(adapter, guard, result);
}

os_result os_watchdog_close(os_watchdog_session *view, os_deadline deadline)
{
  struct os_session_core *session;
  struct watchdog_adapter *adapter;
  os_result result;

  result = watchdog_session(view, false, &session, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  if ((os_typed_session_open_flags(session) & OS_OPEN_CONFIG_OWNER) != 0)
    {
      result = watchdog_backend_preclose(adapter, session);
      if (result.code == OS_BUSY && adapter->caps.stoppable != 0)
        {
          result = os_watchdog_stop(view, deadline);
        }

      if (result.code != OS_OK)
        {
          return result;
        }
    }

  return os_typed_view_close(view, deadline);
}

os_result os_watchdog_release(os_watchdog_session *view)
{
  return os_typed_view_release(view);
}
#else
/* A disabled profile omits the family object; no runtime placeholder is built. */
#endif
