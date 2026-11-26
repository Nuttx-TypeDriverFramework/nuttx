#ifndef __DRIVERS_TYPED_CORE_INTERNAL_H
#define __DRIVERS_TYPED_CORE_INTERNAL_H

#include "drivers/typed/core/typed_defaults.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <nuttx/config.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/init.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/request.h>

struct os_session_core;

static inline os_result os_typed_res(uint32_t code, uint16_t domain,
                                     uint16_t flags, uint32_t detail)
{
  os_result r = { code, domain, flags, detail };
  return r;
}

static inline os_result os_core_res(uint32_t code)
{
  return os_typed_res(code, OS_DOMAIN_CORE, 0u, 0u);
}

static inline os_result os_plat_res(uint32_t code)
{
  return os_typed_res(code, OS_DOMAIN_PLATFORM, 0u, 0u);
}

/* Monotonic semaphore wait helper */

os_result os_typed_wait_sem(sem_t *sem, os_deadline deadline);

/* Device registry internal APIs (core/device_registry.c) */

void os_typed_registry_reset(void);
os_result os_typed_registry_add(const os_device_boot_desc *dev);
os_result os_typed_registry_set_state(os_device_id device_id, uint16_t state,
                                      os_result status);
os_result os_typed_registry_get_state(os_device_id device_id,
                                      uint16_t *out_state,
                                      os_result *out_status);
const os_device_boot_desc *os_typed_registry_find_by_id(os_device_id device_id);
const os_device_boot_desc *os_typed_registry_find_by_path(const char *path,
                                                          uint16_t *out_state);
uint32_t os_typed_registry_count(void);
const os_device_boot_desc *os_typed_registry_at(uint32_t index,
                                                uint16_t *out_state);
bool os_typed_registry_path_valid(const char *path, bool allow_root);
bool os_typed_registry_path_overlaps(const char *path);

/* Provider & device resource hooks (providers/provider.c & platform/boot.c) */

void os_typed_providers_reset(void);
os_result os_typed_provider_clock_enable(os_device_id provider_id,
                                         const void *config);
os_result os_typed_provider_clock_disable(os_device_id provider_id,
                                          const void *config);
os_result os_typed_provider_pin_apply(os_device_id provider_id,
                                      const void *config);
os_result os_typed_provider_pin_release(os_device_id provider_id,
                                        const void *config);
os_result os_typed_device_clock_enable(const os_device_boot_desc *dev);
void os_typed_device_clock_disable(const os_device_boot_desc *dev);
os_result os_typed_device_irq_enable(const os_device_boot_desc *dev);
void os_typed_device_irq_disable(const os_device_boot_desc *dev);

/* Session & Local-COM internal contracts (core/session.c) */

typedef struct os_family_backend_ops
{
  os_result (*open)(struct os_session_core *session, const void *open_opts);
  void (*request_close)(struct os_session_core *session);
  bool (*can_finalize_close)(struct os_session_core *session);
  void (*finalize_close)(struct os_session_core *session);
  void (*pump_producer)(struct os_session_core *session);
} os_family_backend_ops;

void os_typed_sessions_reset(void);
bool os_typed_has_family_binding(os_device_id device_id);
bool os_typed_has_active_session(os_device_id device_id);
os_result os_typed_family_register(os_device_id device_id,
                                   os_family_id family_id,
                                   const os_interface_id *primary_iid,
                                   const os_family_backend_ops *ops,
                                   void *context);
os_result os_typed_family_open_handle(const char *path,
                                      os_family_id expected_family,
                                      uint32_t open_flags,
                                      os_deadline deadline,
                                      const void *family_open_opts,
                                      uint16_t iid_kind,
                                      void **out_handle);
os_result os_typed_handle_resolve(void *handle, uint16_t expected_iid_kind,
                                  struct os_session_core **out_session,
                                  void **out_backend_ctx);
os_result os_typed_handle_retain(void *handle, uint16_t expected_iid_kind);
os_result os_typed_handle_release(void *handle, uint16_t expected_iid_kind);
os_result os_typed_handle_close(void *handle, uint16_t expected_iid_kind,
                                os_deadline deadline);

os_device_id os_typed_session_device_id(const struct os_session_core *session);
os_session_id os_typed_session_id(const struct os_session_core *session);
uint32_t os_typed_session_open_flags(const struct os_session_core *session);
bool os_typed_session_is_closing(const struct os_session_core *session);

os_result os_typed_session_acquire_lease(struct os_session_core *session);
void os_typed_session_release_lease(struct os_session_core *session);
void os_typed_session_notify_close_progress(struct os_session_core *session);
os_result os_typed_session_schedule_producer(struct os_session_core *session);
bool os_typed_sessions_pump_once(void);

/* Request & subscription engine internal contracts (core/request.c) */

typedef void (*os_subscription_deliver_fn)(void *user_cb, void *user_ctx,
                                           const void *event_bytes);

void os_typed_requests_reset(void);
os_result os_typed_request_create(struct os_session_core *session,
                                  uint32_t family_op,
                                  const os_submit_options *options,
                                  bool borrows_buffer,
                                  void (*work_fn)(void *ctx),
                                  void (*cancel_fn)(void *ctx, uint32_t reason),
                                  void (*deliver_fn)(void *ctx, os_request *req),
                                  void *ctx,
                                  void (*destroy_fn)(void *ctx),
                                  os_request **out);
os_request_id os_typed_request_id(const os_request *request);
void *os_typed_request_context(const os_request *request);
bool os_typed_request_cancel_requested(const os_request *request);
os_result os_typed_request_schedule(os_request *request);
void os_typed_request_complete(os_request *request, os_result status);
void os_typed_session_cancel_requests(struct os_session_core *session);
bool os_typed_session_has_active_requests(
    const struct os_session_core *session);

os_result os_typed_subscription_create(struct os_session_core *session,
                                       uint32_t mask,
                                       os_subscription_deliver_fn deliver_fn,
                                       void *user_cb, void *user_ctx,
                                       os_subscription **out);
void os_typed_subscription_publish(struct os_session_core *session,
                                   uint32_t event_bit,
                                   const void *event_bytes,
                                   size_t event_size);
void os_typed_session_close_subscriptions(struct os_session_core *session);
bool os_typed_session_has_active_subscriptions(
    const struct os_session_core *session);

bool os_typed_engine_pump_once(void);
os_deadline os_typed_engine_next_deadline(void);
bool os_typed_dispatch_pump_once(void);

/* Worker runtime (core/workers.c) */

os_result os_typed_workers_ensure_started(void);
void os_typed_engine_notify(void);
void os_typed_dispatch_notify(void);
bool os_typed_in_engine(void);
bool os_typed_in_dispatcher(void);

/* Namespace enumerator reset (core/namespace_enum.c) */

void os_typed_namespace_reset(void);

#endif /* __DRIVERS_TYPED_CORE_INTERNAL_H */
