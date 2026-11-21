/* TargetAbi fixed hardware-provider and clock-output identity rows. */
#ifndef __DRIVERS_TYPED_PROVIDERS_PROVIDER_LAYOUT_H
#define __DRIVERS_TYPED_PROVIDERS_PROVIDER_LAYOUT_H

#include <nuttx/typed/platform_provider.h>
#include <stdbool.h>

struct os_registry_epoch_transition;
struct os_platform_snapshot;

struct os_provider
{
  os_resource_key key;
  uint32_t frame_refs;
  bool occupied;
  bool registering;
  os_device_id binding_device_id;
  uint32_t binding_index;
  uint32_t binding_id;
  uint16_t binding_major;
  uint16_t binding_minor;
  void *backend_context;
  const void *ops;
  union
  {
    os_clock_switch_plan clock;
    os_reset_descriptor reset;
    os_pin_state_descriptor pin[2];
    os_irq_descriptor irq;
    os_power_domain_descriptor power;
    os_regulator_descriptor regulator;
  } descriptor;
  uint32_t output_count;
  uint32_t pin_state_count;
};

struct clock_output_owner
{
  os_clock_output_id id;
  os_provider *provider;
};

struct os_typed_clock_boot_plan
{
  struct os_registry_epoch_transition *transition;
  const struct os_platform_snapshot *snapshot;
  os_provider *provider;
  os_clock_prepared_plan *plan;
  os_resource_key key;
  os_resource_id clock_node_id;
  os_result cause;
  os_result cleanup_error;
  bool used;
  bool attempted;
  bool observed_goal;
};

#endif
