#ifndef __DRIVERS_TYPED_FMC_INTERNAL_H
#define __DRIVERS_TYPED_FMC_INTERNAL_H

#include <nuttx/typed/backend/fmc-memory.h>
#include <nuttx/typed/platform.h>


#define OS_TYPED_FMC_INIT_RESET_WIRE_ROLE 2u

/* These values are real clock periods, not register encodings.  The port
 * converts them only after the whole controller plan has been accepted. */
os_result os_fmc_wait_cycles(uint64_t ns, uint32_t minimum,
                             uint64_t clock_hz, uint32_t maximum,
                             uint32_t *out);
os_result os_fmc_refresh_cycles(uint64_t maximum_interval_ns,
                                uint64_t clock_hz, uint32_t fixed_latency,
                                uint32_t safety, uint32_t minimum,
                                uint32_t maximum, uint32_t *out);
os_result os_fmc_validate_geometry(const os_fmc_target_desc *target);
os_result os_fmc_validate_caps(const os_fmc_caps *caps);
os_result os_fmc_validate_options(const os_fmc_options *options,
                                  uint32_t available_bytes);
os_result os_fmc_solve_plan(const os_fmc_target_desc *target,
                            const os_sdram_timing *sdram,
                            const os_fmc_async_timing *async_timing,
                            uint64_t clock_hz, const os_fmc_caps *caps,
                            os_fmc_register_plan *out);
os_result os_fmc_merge_shared_plans(const os_fmc_caps *caps,
                                    os_fmc_register_plan *plans,
                                    uint32_t count);

/* Candidate registration identity is descriptor+generation; execution epoch
 * is observed only after the sole Core frame publisher commits. */
os_result os_typed_fmc_controller_attach(
    os_descriptor_id descriptor, const os_fmc_options *options,
    uint32_t byte_length,
    const os_platform_snapshot *snapshot);
os_result os_typed_fmc_controller_discard(os_descriptor_id descriptor);
os_result os_typed_fmc_initialize(os_descriptor_id controller,
                                   os_epoch epoch,
                                   uint64_t observed_clock_hz,
                                   os_deadline deadline);
os_result os_typed_fmc_controller_targets(
    os_descriptor_id controller, os_epoch epoch,
    const os_fmc_target_desc **targets, uint32_t *count);
/* Call only after the report and allocator eligibility gate commit together. */
os_result os_typed_fmc_report_published(os_epoch epoch);

#endif
