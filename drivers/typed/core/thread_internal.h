#ifndef __DRIVERS_TYPED_CORE_THREAD_INTERNAL_H
#define __DRIVERS_TYPED_CORE_THREAD_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Private intrusive thread seam shared inside nuttx/drivers/typed/
 * (zero bare void *, zero OS headers leaked to callers).
 * NuttX bindings reside in core/core.c; host Win32 bindings reside in
 * tests/host_runtime.c.
 */
typedef struct os_typed_thread_task
{
  void (*run)(struct os_typed_thread_task *self);
} os_typed_thread_task;

typedef struct os_typed_thread
{
  _Alignas(uint64_t) uint64_t opaque[sizeof(uintptr_t) == 4u ? 6u : 12u]; /* NuttX: exit_sem + task ptr + exited; host: OS thread handle */
  bool     active;
} os_typed_thread;

_Static_assert(sizeof(((struct os_typed_thread *)0)->opaque) ==
                 (sizeof(uintptr_t) == 4u ? 6u : 12u) * sizeof(uint64_t),
               "os_typed_thread.opaque size mismatch");

bool      os_typed_thread_priority_valid(int priority);
bool      os_typed_thread_spawn(os_typed_thread *th,
                                const char *name,
                                int priority,
                                uint32_t stack_bytes,
                                os_typed_thread_task *task);
void      os_typed_thread_join(os_typed_thread *th);
uintptr_t os_typed_thread_self(void);

#ifdef __cplusplus
}
#endif

#endif /* __DRIVERS_TYPED_CORE_THREAD_INTERNAL_H */
