#ifndef __DRIVERS_TYPED_TESTS_HOST_RUNTIME_H
#define __DRIVERS_TYPED_TESTS_HOST_RUNTIME_H

#include <stdint.h>
#include <time.h>

typedef int (*host_clock_settime_hook_fn)(int64_t unix_sec, uint32_t nsec);
typedef int (*host_fs_mount_hook_fn)(const char *source,
                                     const char *target,
                                     const char *fstype,
                                     unsigned long mountflags,
                                     const void *data);
typedef int (*host_fs_umount2_hook_fn)(const char *target, unsigned int flags);

uint64_t host_qpc_now_ns(void);
uint32_t host_abstime_to_timeout_ms_at(const struct timespec *abstime,
                                       uint64_t now_ns);

void host_set_clock_settime_hook(host_clock_settime_hook_fn fn);
void host_fs_set_mount_hooks(host_fs_mount_hook_fn mount_fn,
                             host_fs_umount2_hook_fn umount2_fn);
uint32_t host_thread_spawn_count(const char *name);
void host_thread_reset_spawn_count(void);

#endif /* __DRIVERS_TYPED_TESTS_HOST_RUNTIME_H */
