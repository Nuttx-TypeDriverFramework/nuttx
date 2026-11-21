#ifndef __DRIVERS_TYPED_CORE_SERVICE_PRIVATE_H
#define __DRIVERS_TYPED_CORE_SERVICE_PRIVATE_H

#include <nuttx/typed/runtime_services.h>
#include <stdbool.h>

struct os_typed_publication_frame;

/* Coordinator dispatches one retained prepare-failure cleanup action per call. */
struct os_typed_service_cleanup_status
{
  os_epoch source_epoch;
  os_runtime_service_id failed_service;
  os_result last_result;
  uint32_t phase;
  uint32_t attempt;
};

bool os_typed_services_cleanup_pending(os_deadline *next_due);
bool os_typed_services_runtime_drained(void);
os_result os_typed_services_cleanup_step(os_deadline *next_due, bool *done);
bool os_typed_services_cleanup_fault(
    struct os_typed_service_cleanup_status *out);
os_result os_typed_services_transition_frozen(
    const os_runtime_service_transition *transition,
    const struct os_typed_publication_frame *source_frame,
    const os_device_id *affected, uint32_t affected_count);
os_result os_typed_services_transition_restore_ready(
    const os_runtime_service_transition *transition,
    const struct os_typed_publication_frame *original_source_frame,
    const os_device_id *affected, uint32_t affected_count);
os_result os_typed_services_current_frozen(
    const struct os_typed_publication_frame *source_frame,
    const os_device_id *affected, uint32_t affected_count,
    os_runtime_service_transition **out);

#endif
