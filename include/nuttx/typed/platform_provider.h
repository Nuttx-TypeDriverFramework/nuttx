/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_PLATFORM_PROVIDER_H
#define __INCLUDE_NUTTX_TYPED_PLATFORM_PROVIDER_H

typedef struct os_clock_capabilities os_clock_capabilities;
typedef struct os_clock_observed os_clock_observed;
typedef struct os_clock_output_desc os_clock_output_desc;
typedef struct os_clock_prepared_plan os_clock_prepared_plan;
typedef struct os_clock_private_config os_clock_private_config;
typedef struct os_clock_provider_ops os_clock_provider_ops;
typedef struct os_clock_switch_plan os_clock_switch_plan;
typedef struct os_irq_capabilities os_irq_capabilities;
typedef struct os_irq_context os_irq_context;
typedef struct os_irq_descriptor os_irq_descriptor;
typedef struct os_irq_observed os_irq_observed;
typedef struct os_irq_provider_ops os_irq_provider_ops;
typedef struct os_pin_capabilities os_pin_capabilities;
typedef struct os_pin_observed os_pin_observed;
typedef struct os_pin_provider_ops os_pin_provider_ops;
typedef struct os_pin_setting os_pin_setting;
typedef struct os_pin_state_descriptor os_pin_state_descriptor;
typedef struct os_pin_state_options os_pin_state_options;
typedef struct os_pin_state_pair_options os_pin_state_pair_options;
typedef struct os_power_domain_capabilities os_power_domain_capabilities;
typedef struct os_power_domain_descriptor os_power_domain_descriptor;
typedef struct os_power_domain_observed os_power_domain_observed;
typedef struct os_power_domain_provider_ops os_power_domain_provider_ops;
typedef struct os_provider os_provider;
typedef struct os_provider_lifecycle_ops os_provider_lifecycle_ops;
typedef struct os_provider_transaction os_provider_transaction;
typedef struct os_regulator_capabilities os_regulator_capabilities;
typedef struct os_regulator_descriptor os_regulator_descriptor;
typedef struct os_regulator_observed os_regulator_observed;
typedef struct os_regulator_provider_ops os_regulator_provider_ops;
typedef struct os_reset_capabilities os_reset_capabilities;
typedef struct os_reset_descriptor os_reset_descriptor;
typedef struct os_reset_observed os_reset_observed;
typedef struct os_reset_provider_ops os_reset_provider_ops;

#include <nuttx/typed/resource.h>
#include <nuttx/typed/types.h>

#define OS_CLOCK_APPLY_BOOT 1u
#define OS_CLOCK_APPLY_RUNTIME 2u
#define OS_CLOCK_CAP_ALWAYS_ON 128u
#define OS_CLOCK_CAP_CRITICAL_SWITCH 8u
#define OS_CLOCK_CAP_DISABLE 16u
#define OS_CLOCK_CAP_ENABLE 32u
#define OS_CLOCK_CAP_FIXED_RATE 256u
#define OS_CLOCK_CAP_SELECT_PARENT 2u
#define OS_CLOCK_CAP_SELF_STARTED 64u
#define OS_CLOCK_CAP_SET_RATE 1u
#define OS_CLOCK_CONFIG_RESET_FACTORY 4u
#define OS_CLOCK_RUNTIME_REQUESTED 1u
#define OS_IRQ_EDGE_FALLING 2u
#define OS_IRQ_EDGE_RISING 1u
#define OS_IRQ_LEVEL_HIGH 3u
#define OS_IRQ_LEVEL_LOW 4u
#define OS_PIN_DRIVE_OPEN_DRAIN 2u
#define OS_PIN_DRIVE_PUSH_PULL 1u
#define OS_PIN_PULL_DOWN 2u
#define OS_PIN_PULL_NONE 0u
#define OS_PIN_PULL_UP 1u
#define OS_PIN_STATE_ACTIVE 1u
#define OS_PIN_STATE_SLEEP 2u
#define OS_POWER_OFF 1u
#define OS_POWER_ON 3u
#define OS_POWER_RETENTION 2u
#define OS_RESET_PULSE_SUPPORTED 2u
#define OS_RESET_SHARED 1u
#ifdef __cplusplus
extern "C" {
#define OS_TYPED_HEADER_ASSERT(e, m) static_assert(e, m)
#define OS_TYPED_HEADER_ALIGNOF(t) alignof(t)
#define OS_TYPED_HEADER_ALIGNAS(n) alignas(n)
#else
#define OS_TYPED_HEADER_ASSERT(e, m) _Static_assert(e, m)
#define OS_TYPED_HEADER_ALIGNOF(t) _Alignof(t)
#define OS_TYPED_HEADER_ALIGNAS(n) _Alignas(n)
#endif

typedef uint32_t os_clock_output_id;
typedef struct os_clock_capabilities { os_abi_header abi; os_clock_output_id output_id; uint32_t flags; uint64_t minimum_rate_hz; uint64_t maximum_rate_hz; const os_clock_output_id *parents; uint32_t parent_count; uint32_t apply_phase_mask; } os_clock_capabilities;
typedef struct os_clock_observed { os_abi_header abi; os_clock_output_id output_id; uint32_t ready; uint64_t actual_hz; os_clock_output_id source_output_id; uint32_t enabled; os_result status; uint32_t reserved; } os_clock_observed;
typedef struct os_clock_output_desc { os_abi_header abi; os_clock_output_id output_id; os_resource_id clock_id; OS_TYPED_HEADER_ALIGNAS(8) uint64_t desired_hz; uint32_t tolerance_ppm; uint32_t enabled; } os_clock_output_desc;
typedef struct os_clock_prepared_plan os_clock_prepared_plan;
typedef struct os_clock_provider_ops { os_abi_header abi; os_result (*initialize)(os_provider *); os_result (*shutdown)(os_provider *); os_result (*get_capabilities)(os_provider *, os_clock_output_id, os_clock_capabilities *out); os_result (*prepare)(os_provider *, os_epoch source_epoch, const os_clock_switch_plan *goal, const os_clock_output_desc *outputs, uint32_t output_count, const os_clock_private_config *candidate_config, os_clock_prepared_plan **out); os_result (*apply)(os_provider *, os_provider_transaction *, os_clock_prepared_plan *plan); os_result (*observe)(os_provider *, os_clock_output_id, os_clock_observed *out); os_result (*release_plan)(os_provider *, os_clock_prepared_plan *plan); } os_clock_provider_ops;
typedef struct os_clock_switch_plan { os_abi_header abi; os_resource_id resource_id; os_clock_output_id source_output_id; os_resource_id power_id; uint32_t enabled; OS_TYPED_HEADER_ALIGNAS(8) uint64_t ready_timeout_ns; uint32_t output_first; uint32_t output_count; uint32_t apply_flags; uint32_t reserved; } os_clock_switch_plan;
typedef struct os_irq_capabilities { os_abi_header abi; uint32_t priority_count; uint32_t cpu_count; uint32_t trigger_mask; uint32_t supports_shared; } os_irq_capabilities;
typedef struct os_irq_context os_irq_context;
typedef struct os_irq_descriptor { os_abi_header abi; os_resource_id resource_id; uint32_t interrupt_id; uint32_t trigger; uint32_t priority; uint32_t cpu_index; uint32_t shared; } os_irq_descriptor;
typedef void (*os_irq_kernel_handler)(os_irq_context *context);
typedef struct os_irq_observed { os_abi_header abi; uint32_t enabled; uint32_t active_handlers; uint32_t pending; uint32_t priority; os_result status; uint32_t reserved; } os_irq_observed;
typedef struct os_irq_provider_ops { os_provider_lifecycle_ops lifecycle; os_result (*get_capabilities)(os_provider *, os_irq_capabilities *out); os_result (*bind)(os_provider *, os_provider_transaction *, const os_irq_descriptor *, os_irq_kernel_handler, os_irq_context *); os_result (*mask)(os_provider *, os_provider_transaction *); os_result (*unmask)(os_provider *, os_provider_transaction *); os_result (*drain)(os_provider *, os_deadline deadline); os_result (*observe)(os_provider *, os_irq_observed *out); } os_irq_provider_ops;
typedef struct os_pin_capabilities { os_abi_header abi; uint32_t supports_readback; uint32_t supports_sleep; uint32_t maximum_pin_count; uint32_t reserved; } os_pin_capabilities;
typedef struct os_pin_observed { os_abi_header abi; uint32_t state; uint32_t verified; os_result status; uint32_t reserved; } os_pin_observed;
typedef struct os_pin_provider_ops { os_provider_lifecycle_ops lifecycle; os_result (*get_capabilities)(os_provider *, os_pin_capabilities *out); os_result (*preflight)(os_provider *, const os_pin_state_descriptor *); os_result (*apply)(os_provider *, os_provider_transaction *, const os_pin_state_descriptor *); os_result (*observe)(os_provider *, os_pin_observed *out); } os_pin_provider_ops;
typedef struct os_pin_setting { uint32_t pin_id; uint32_t function_id; uint32_t pull; uint32_t drive; uint32_t slew_id; uint32_t output_initial; uint32_t flags; uint32_t reserved; } os_pin_setting;
typedef struct os_pin_state_descriptor { os_abi_header abi; os_resource_id resource_id; uint32_t state; const os_pin_setting *pins; uint32_t pin_count; uint32_t shared_identical; } os_pin_state_descriptor;
typedef struct os_pin_state_options { os_abi_header abi; os_resource_id resource_id; uint32_t state; uint32_t shared_identical; uint32_t settings_offset; uint32_t settings_count; uint32_t reserved; } os_pin_state_options;
typedef struct os_pin_state_pair_options { OS_TYPED_HEADER_ALIGNAS(4) os_abi_header abi; os_pin_state_options active; uint32_t has_sleep; os_pin_state_options sleep; } os_pin_state_pair_options;
OS_TYPED_HEADER_ASSERT(sizeof(os_pin_state_pair_options) == 76, "os_pin_state_pair_options size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_pin_state_pair_options) == 4, "os_pin_state_pair_options alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_pin_state_pair_options, abi) == 0, "os_pin_state_pair_options.abi offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_pin_state_pair_options, active) == 8, "os_pin_state_pair_options.active offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_pin_state_pair_options, has_sleep) == 40, "os_pin_state_pair_options.has_sleep offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_pin_state_pair_options, sleep) == 44, "os_pin_state_pair_options.sleep offset");
typedef struct os_power_domain_capabilities { os_abi_header abi; uint32_t state_mask; uint32_t preserves_memory; uint64_t minimum_transition_ns; } os_power_domain_capabilities;
typedef struct os_power_domain_descriptor { os_abi_header abi; os_resource_id resource_id; os_resource_id parent_id; os_resource_id regulator_id; uint32_t initial_state; uint32_t retention_required; uint32_t reserved; OS_TYPED_HEADER_ALIGNAS(8) uint64_t ready_timeout_ns; } os_power_domain_descriptor;
typedef struct os_power_domain_observed { os_abi_header abi; uint32_t state; uint32_t ready; uint32_t memory_preserved; uint32_t reserved; os_result status; uint32_t reserved2; } os_power_domain_observed;
typedef struct os_power_domain_provider_ops { os_provider_lifecycle_ops lifecycle; os_result (*get_capabilities)(os_provider *, os_power_domain_capabilities *out); os_result (*preflight)(os_provider *, uint32_t requested_state); os_result (*set_state)(os_provider *, os_provider_transaction *, uint32_t requested_state, os_deadline deadline); os_result (*observe)(os_provider *, os_power_domain_observed *out); } os_power_domain_provider_ops;
typedef struct os_provider_transaction os_provider_transaction;
typedef struct os_regulator_capabilities { os_abi_header abi; uint32_t minimum_uv; uint32_t maximum_uv; uint32_t step_uv; uint32_t can_disable; uint32_t can_change_while_enabled; uint32_t supports_readback; const uint32_t *supported_uv; uint32_t supported_uv_count; uint32_t reserved; } os_regulator_capabilities;
typedef struct os_regulator_descriptor { os_abi_header abi; os_resource_id resource_id; os_resource_id parent_id; uint32_t minimum_uv; uint32_t maximum_uv; uint32_t initial_uv; uint32_t initially_enabled; OS_TYPED_HEADER_ALIGNAS(8) uint64_t startup_delay_ns; OS_TYPED_HEADER_ALIGNAS(8) uint64_t ready_timeout_ns; } os_regulator_descriptor;
typedef struct os_regulator_observed { os_abi_header abi; uint32_t enabled; uint32_t ready; uint32_t actual_uv; uint32_t verified; os_result status; uint32_t reserved; } os_regulator_observed;
typedef struct os_regulator_provider_ops { os_provider_lifecycle_ops lifecycle; os_result (*get_capabilities)(os_provider *, os_regulator_capabilities *out); os_result (*preflight)(os_provider *, uint32_t requested_uv, uint32_t enabled); os_result (*set_voltage)(os_provider *, os_provider_transaction *, uint32_t requested_uv, os_deadline deadline); os_result (*set_enabled)(os_provider *, os_provider_transaction *, uint32_t enabled, os_deadline deadline); os_result (*observe)(os_provider *, os_regulator_observed *out); } os_regulator_provider_ops;
typedef struct os_reset_capabilities { os_abi_header abi; uint32_t can_assert; uint32_t can_pulse; uint64_t minimum_pulse_ns; uint64_t maximum_pulse_ns; } os_reset_capabilities;
typedef struct os_reset_descriptor { os_abi_header abi; os_resource_id resource_id; os_resource_id clock_output_id; uint32_t reserved; uint32_t flags; OS_TYPED_HEADER_ALIGNAS(8) uint64_t minimum_pulse_ns; } os_reset_descriptor;
typedef struct os_reset_observed { os_abi_header abi; uint32_t asserted; uint32_t observable; os_result status; uint32_t reserved; } os_reset_observed;
typedef struct os_reset_provider_ops { os_provider_lifecycle_ops lifecycle; os_result (*get_capabilities)(os_provider *, os_reset_capabilities *out); os_result (*set_asserted)(os_provider *, os_provider_transaction *, uint32_t asserted); os_result (*pulse)(os_provider *, os_provider_transaction *, uint64_t duration_ns); os_result (*observe)(os_provider *, os_reset_observed *out); } os_reset_provider_ops;

os_result os_clock_provider_register(const os_clock_switch_plan *descriptor, const os_clock_output_desc *outputs, uint32_t output_count, const os_clock_provider_ops *ops, void *backend_context, os_provider **out);
os_result os_irq_provider_register(const os_irq_descriptor *, const os_irq_provider_ops *, void *backend_context, os_provider **out);
os_result os_pin_provider_register(const os_pin_state_descriptor *active, const os_pin_state_descriptor *sleep, const os_pin_provider_ops *, void *backend_context, os_provider **out);
os_result os_power_domain_provider_register(const os_power_domain_descriptor *, const os_power_domain_provider_ops *, void *backend_context, os_provider **out);
void *os_provider_backend_context(os_provider *provider);
os_result os_regulator_provider_register(const os_regulator_descriptor *, const os_regulator_provider_ops *, void *backend_context, os_provider **out);
os_result os_reset_provider_register(const os_reset_descriptor *, const os_reset_provider_ops *, void *backend_context, os_provider **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
