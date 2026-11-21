#ifndef __DRIVERS_TYPED_CAN_PRIVATE_H
#define __DRIVERS_TYPED_CAN_PRIVATE_H

#include <nuttx/typed/backend/can.h>
#include <nuttx/typed/resource.h>
#include <nuttx/spinlock.h>

#include <stdbool.h>

#define CAN_SEND_OPERATION ((OS_DOMAIN_CAN << 16) | 1u)

struct can_adapter
{
  const os_can_backend_ops *ops;
  void *context;
  os_can_capabilities caps;
  os_can_config config;
  os_can_state state;
  uint32_t opened;
  uint32_t active;
  uint64_t slots;
  bool owner_open;
  bool configured;
};

struct can_transfer
{
  os_can_event event;
  os_can_backend_plan plan;
  os_can_backend_progress reported;
  os_can_send_result result;
  os_can_completion completion;
  void *completion_context;
  os_request *request;
  struct can_adapter *adapter;
  os_dma_mapping *mapping;
  os_resource_group *channel;
  os_descriptor_id descriptor;
  bool report_seen;
  bool settled;
  bool mapping_submitted;
  bool mapping_done;
};

extern spinlock_t g_can_lock;
os_result can_result(uint32_t code);
os_result can_publish_state(os_descriptor_id descriptor,
                            struct can_adapter *adapter);
void can_transfer_destroy(void *payload);

#endif
