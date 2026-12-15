#ifndef __CONSOLE_HOST_INCLUDE_NUTTX_SCHED_H
#define __CONSOLE_HOST_INCLUDE_NUTTX_SCHED_H

#include <drivers/typed/tests/host_include/nuttx/sched.h>
#include <stdbool.h>

static inline int sched_lockcount(void)
{
  return 0;
}

static inline bool sched_idletask(void)
{
  return false;
}

#endif /* __CONSOLE_HOST_INCLUDE_NUTTX_SCHED_H */
