/* Fixed-shape transition rows for the target ABI layout catalog. */
#ifndef __DRIVERS_TYPED_CORE_RUNTIME_SERVICES_LAYOUT_H
#define __DRIVERS_TYPED_CORE_RUNTIME_SERVICES_LAYOUT_H

#include <nuttx/typed/runtime_services.h>
#include <nuttx/typed/platform.h>
#include <stdbool.h>

struct transition_service
{
  uint32_t registration;
  os_runtime_service_cookie *cookie;
  bool prepared;
  bool frozen;
  bool committed;
  bool restored;
  bool released;
};

struct service_registration
{
  os_runtime_service_desc desc;
  const os_runtime_service_ops *ops;
  void *context;
  uint32_t consumer_offset;
};

struct os_runtime_service_transition
{
  os_runtime_service_options options;
  os_device_id *affected;
  struct transition_service *services;
  const os_platform_snapshot *old_snapshot;
  os_platform_report *old_report;
  os_epoch actual_epoch;
  os_epoch commit_epoch;
  os_epoch restore_epoch;
  uint32_t count;
  uint32_t cleanup_state;
  uint32_t cleanup_next;
  uint32_t cleanup_attempt;
  os_deadline cleanup_due;
  os_runtime_service_id cleanup_failed_service;
  os_result cleanup_last_result;
  bool active;
  bool in_call;
};

#endif
