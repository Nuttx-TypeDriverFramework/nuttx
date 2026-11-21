/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_ARCH_CRITICAL_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_ARCH_CRITICAL_H

typedef struct os_arch_critical_ops os_arch_critical_ops;
typedef struct os_arch_critical_plan os_arch_critical_plan;
typedef struct os_arch_critical_result os_arch_critical_result;
typedef struct os_arch_memory_step os_arch_memory_step;
typedef struct os_clock_prepared_plan os_clock_prepared_plan;
typedef struct os_fmc_register_plan os_fmc_register_plan;
typedef struct os_mapped_memory_options os_mapped_memory_options;

#include <nuttx/typed/backend/fmc-memory.h>
#include <nuttx/typed/platform_provider.h>
#include <nuttx/typed/qspi.h>
#include <nuttx/typed/types.h>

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

typedef struct os_arch_critical_ops { os_abi_header abi; os_result (*preflight)(void *context, const os_arch_critical_plan *plan); os_result (*execute)(void *context, const os_arch_critical_plan *plan, os_arch_critical_result *out); } os_arch_critical_ops;
typedef struct os_arch_critical_plan { os_abi_header abi; os_epoch source_epoch; uint32_t cpu_mask; uint32_t flags; os_clock_prepared_plan *const *clocks; uint32_t clock_count; const os_arch_memory_step *memories; uint32_t memory_count; const os_resource_key *dependency_resources; uint32_t dependency_count; os_deadline deadline; } os_arch_critical_plan;
typedef struct os_arch_critical_result { os_abi_header abi; os_result result; uint32_t last_completed_stage; uint32_t memory_valid; uint32_t cpus_restored; uint32_t reserved; } os_arch_critical_result;
typedef struct os_arch_memory_step { os_device_id target; uint32_t operation; uint32_t reserved; os_fmc_register_plan fmc_plan; os_mapped_memory_options mapped_options; } os_arch_memory_step;

os_result os_arch_critical_execute(const os_arch_critical_plan *plan, os_arch_critical_result *out);
os_result os_arch_critical_preflight(const os_arch_critical_plan *plan);
os_result os_arch_critical_register(const os_arch_critical_ops *ops, void *context);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
