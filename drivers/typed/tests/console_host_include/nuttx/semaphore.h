#ifndef __CONSOLE_HOST_INCLUDE_NUTTX_SEMAPHORE_H
#define __CONSOLE_HOST_INCLUDE_NUTTX_SEMAPHORE_H

#include <drivers/typed/tests/host_include/nuttx/semaphore.h>
#include <stddef.h>

#ifndef SEM_INITIALIZER
#  define SEM_INITIALIZER(v) { { (uintptr_t)(v), 0u } }
#endif

static inline int nxsem_get_value(sem_t *sem, int *sval)
{
  (void)sem;
  if (sval != NULL)
    {
      *sval = 0;
    }
  return 0;
}

#endif /* __CONSOLE_HOST_INCLUDE_NUTTX_SEMAPHORE_H */
