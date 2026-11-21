/* Private provider registry. Resource keys use platform02's fixed kind IDs. */
#ifndef __DRIVERS_TYPED_PROVIDERS_PROVIDER_INTERNAL_H
#define __DRIVERS_TYPED_PROVIDERS_PROVIDER_INTERNAL_H

#include <nuttx/typed/platform_provider.h>
#include <nuttx/typed/memory.h>
#include <stdbool.h>

enum os_typed_provider_kind
{
  OS_TYPED_CLOCK = 1,
  OS_TYPED_RESET = 2,
  OS_TYPED_POWER = 3,
  OS_TYPED_PIN = 4,
  OS_TYPED_IRQ = 5,
  OS_TYPED_DMA_ROUTE = 6,
  OS_TYPED_REGULATOR = 9
};

struct os_resource_node_ops;
struct os_platform_snapshot;
struct os_platform_report;
struct os_registry_epoch_transition;
struct os_typed_clock_boot_plan;

/* One reference per enabled frame row; release on stage abort or retirement. */
os_result os_typed_provider_stage_acquire(
    os_resource_key key, const struct os_platform_snapshot *snapshot,
    os_provider **out_provider,
    const struct os_resource_node_ops **out_ops);
void os_typed_provider_stage_release(os_provider *provider);
os_result os_typed_clock_output_observe(
    const struct os_platform_snapshot *snapshot, os_clock_output_id output_id,
    os_epoch epoch, os_clock_observed *out);
/* The sole Boot coordinator holds pointers to Platform-owned bounded plans. */
os_result os_typed_clock_boot_prepare(
    struct os_registry_epoch_transition *transition,
    const struct os_platform_snapshot *snapshot,
    os_resource_id clock_node_id,
    struct os_typed_clock_boot_plan **out);
os_result os_typed_clock_boot_plan_list(
    struct os_registry_epoch_transition *transition,
    os_clock_prepared_plan *const **plans, uint32_t *count);
os_result os_typed_clock_boot_apply_prepared(os_clock_prepared_plan *plan);
os_result os_typed_clock_boot_observe(
    struct os_typed_clock_boot_plan *owned);
os_result os_typed_clock_boot_undo(
    struct os_typed_clock_boot_plan *owned);
os_result os_typed_clock_boot_release(
    struct os_typed_clock_boot_plan *owned);
os_result os_typed_clock_boot_observe_all(
    struct os_registry_epoch_transition *transition);
os_result os_typed_clock_boot_undo_all(
    struct os_registry_epoch_transition *transition);
os_result os_typed_clock_boot_release_all(
    struct os_registry_epoch_transition *transition);
os_result os_typed_reset_boot_pulse(
    os_provider *provider, const struct os_platform_snapshot *snapshot,
    os_resource_key key, os_provider_transaction *transaction);
os_result os_typed_dma_route_reserve(
    os_provider *provider, const struct os_platform_snapshot *snapshot,
    os_resource_key key, os_device_id consumer, uint32_t constraint_index,
    os_epoch epoch, os_dma_channel_info *out_info, void **out_token);
os_result os_typed_dma_route_observe_idle(os_provider *provider,
    void *token, bool *out_idle);
os_result os_typed_dma_route_release(os_provider *provider, void *token);

os_result os_clock_validate_output_default(const os_clock_output_desc *,
                                           uint32_t view_bytes);
os_result os_clock_validate_plan_default(const os_clock_switch_plan *,
                                         uint32_t view_bytes);
os_result os_irq_validate_descriptor(const os_irq_descriptor *,
                                     uint32_t view_bytes);
os_result os_pin_validate_state_options(const os_pin_state_descriptor *,
                                        uint32_t view_bytes);
os_result os_power_validate_descriptor(const os_power_domain_descriptor *,
                                       uint32_t view_bytes);
os_result os_regulator_validate_descriptor(const os_regulator_descriptor *,
                                           uint32_t view_bytes);
os_result os_reset_validate_descriptor(const os_reset_descriptor *,
                                       uint32_t view_bytes);

#endif
