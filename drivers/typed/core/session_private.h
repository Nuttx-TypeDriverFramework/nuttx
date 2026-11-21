#ifndef __DRIVERS_TYPED_CORE_SESSION_PRIVATE_H
#define __DRIVERS_TYPED_CORE_SESSION_PRIVATE_H

#include "internal.h"
#include <sys/types.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>

enum os_typed_session_state
{
  TYPED_SESSION_FREE = 0,
  TYPED_SESSION_OPENING,
  TYPED_SESSION_OPEN,
  TYPED_SESSION_PREFLIGHT,
  TYPED_SESSION_CLOSING,
  TYPED_SESSION_CLOSED
};

struct os_session_core
{
  uint32_t state;
  uint32_t references;
  uint32_t management_refs;
  uint32_t active_requests;
  uint32_t callback_pending;
  uint32_t active_controls;
  uint32_t active_leases;
  bool close_claimed;
  bool producer_pending;
  bool producer_running;
  bool producer_wait_event_slot;
  bool close_wait_event_slot;
  bool producer_lease_held;
  bool close_finalized;
  bool failed_open;
  bool failed_open_pending;
  bool failed_open_running;
  void (*producer_worker)(void *context);
  void *producer_context;
  os_result (*failed_open_cleanup)(void *context,
                                   struct os_session_core *session);
  void *failed_open_context;
  os_result (*close_finalize)(void *context,
                              struct os_session_core *session);
  void *close_finalize_context;
  void (*final_release)(void *context);
  void *final_release_context;
  os_session_id id;
  pid_t owner_process;
  os_device_id device_id;
  uint64_t generation;
  os_epoch epoch;
  os_descriptor_id descriptor_id;
  os_family_id family_id;
  uint32_t binding_id;
  uint32_t role;
  uint32_t open_flags;
  const struct os_typed_backend *backend;
  struct os_device_binding_ref *binding_ref;
  struct os_typed_publication_frame *lease_frame;
  sem_t changed;
};

extern spinlock_t g_typed_core_lock;

void os_typed_session_request_done(struct os_session_core *session);
void os_typed_session_callback_done(struct os_session_core *session);
void os_typed_session_request_added(struct os_session_core *session,
                                    bool has_callback);
os_result os_typed_session_producer_pump_once(void);
bool os_typed_session_producers_event_slot_available_locked(void);
void os_typed_session_event_slot_wake_waiters(void);
os_result os_typed_session_event_slot_wait(struct os_session_core *session,
                                            os_deadline deadline);
os_result os_typed_request_stop_session(struct os_session_core *session);
uint16_t os_typed_request_session_retained_flags_locked(
    struct os_session_core *session);
void os_typed_subscription_close_session(struct os_session_core *session);
os_result os_typed_subscription_drain_session(struct os_session_core *session,
                                               os_deadline deadline);
uint64_t os_typed_now_ns(void);
os_result os_typed_wait_changed(sem_t *changed, os_deadline deadline);
os_result os_typed_result(uint32_t code);

#endif
