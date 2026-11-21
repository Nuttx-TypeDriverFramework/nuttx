#ifndef __DRIVERS_TYPED_CORE_WORKERS_H
#define __DRIVERS_TYPED_CORE_WORKERS_H

#include <nuttx/typed/types.h>
#include <sys/types.h>
#include <stddef.h>

/* Called only by the boot coordinator while KMM/UMM still cover internal RAM.
 * The coordinator accounts kmm_delta_bytes and the full concurrent pool peak
 * against the generated InternalCriticalBytes budget before adding external
 * RAM to either allocator. A timeout after a PID was created retains its
 * caller stack and control objects; the coordinator must keep admission
 * closed and retry quiesce_delete rather than advancing boot. */
struct os_typed_worker_boot_report
{
  os_abi_header abi;
  uint32_t engine_pid;
  uint32_t dispatcher_pid;
  uint32_t kmm_before_used;
  uint32_t kmm_after_used;
  uint32_t kmm_delta_bytes;
  uint32_t placement_verified;
};

os_result os_typed_workers_create_parked(
    struct os_typed_worker_boot_report *out);
os_result os_typed_workers_activate(void);
os_result os_typed_workers_quiesce_delete(os_deadline deadline);
os_result os_typed_worker_tcb_placement_check(pid_t pid,
    const void *caller_stack, size_t stack_bytes);

#endif
