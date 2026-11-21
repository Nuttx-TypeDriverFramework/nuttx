/* Fixed-shape Request/Subscription rows for target ABI probing. */
#ifndef __DRIVERS_TYPED_CORE_REQUEST_LAYOUT_H
#define __DRIVERS_TYPED_CORE_REQUEST_LAYOUT_H

#include "internal.h"
#include <nuttx/typed/device.h>
#include <nuttx/typed/backend/request.h>
#include <nuttx/semaphore.h>

enum typed_request_state
{
  TYPED_REQUEST_FREE = 0,
  TYPED_REQUEST_SUBMITTED,
  TYPED_REQUEST_PREPARED,
  TYPED_REQUEST_IN_FLIGHT,
  TYPED_REQUEST_STOPPING,
  TYPED_REQUEST_QUIESCED,
  TYPED_REQUEST_TERMINAL,
  TYPED_REQUEST_RELEASING
};

enum typed_subscription_state
{
  TYPED_SUBSCRIPTION_FREE = 0,
  TYPED_SUBSCRIPTION_ARMED,
  TYPED_SUBSCRIPTION_ACTIVE,
  TYPED_SUBSCRIPTION_DRAINING,
  TYPED_SUBSCRIPTION_INACTIVE,
  TYPED_SUBSCRIPTION_RELEASING
};

struct os_subscription
{
  uint32_t state;
  uint32_t event_mask;
  uint32_t pending;
  uint32_t management_pins;
  struct os_session_core *session;
  os_typed_subscription_delivery callback;
  os_registry_callback registry_callback;
  os_result (*on_close)(void *context);
  void (*destroy_context)(void *context);
  bool detached;
  bool detaching;
  void *context;
  sem_t changed;
};

struct typed_subscription_event
{
  bool used;
  bool ready;
  bool running;
  uint64_t batch_id;
  os_subscription *subscription;
  const void *event;
  void (*release_event)(const void *);
  os_registry_event registry_event;
};

struct os_request
{
  uint32_t state;
  uint32_t family_operation;
  os_request_id id;
  os_device_id device_id;
  os_epoch epoch;
  os_deadline operation_deadline;
  struct os_session_core *session;
  struct os_typed_publication_frame *execution_frame;
  os_request_result result;
  os_result stop_reason;
  os_result stop_last_result;
  bool borrow_active;
  bool callback_pending;
  bool callback_running;
  uint32_t receiver_count;
  uint32_t receiver_next;
  os_subscription **receivers;
  bool stop_called;
  uint32_t pins;
  bool worker_queued;
  bool worker_pending;
  bool worker_running;
  void (*worker)(void *);
  void *worker_context;
  os_typed_delivery completion;
  void *completion_context;
  void *payload;
  void (*payload_release)(void *payload);
  os_backend_drain_resume receipt_resume;
  void *receipt_context;
  bool receipt_armed;
  uint32_t waiters;
  sem_t changed;
};

#endif
