#ifndef N1_HOST_NUTTX_KTHREAD_H
#define N1_HOST_NUTTX_KTHREAD_H

#include <stddef.h>

int kthread_create_with_stack(const char *name, int priority, void *stack,
                               size_t stack_size,
                               int (*entry)(int argc, char *argv[]),
                               char *const argv[]);

#endif
