#ifndef __NETDEV_BRIDGE_HOST_INCLUDE_NUTTX_WQUEUE_H
#define __NETDEV_BRIDGE_HOST_INCLUDE_NUTTX_WQUEUE_H

#include <nuttx/clock.h>
#include <nuttx/compiler.h>
#include <stdbool.h>

#ifdef CONFIG_SCHED_HPWORK
#  define HPWORK 1
#endif
#ifdef CONFIG_SCHED_LPWORK
#  ifdef CONFIG_SCHED_HPWORK
#    define LPWORK 2
#  else
#    define LPWORK 1
#  endif
#endif

typedef CODE void (*worker_t)(FAR void *arg);

struct work_s
{
  worker_t  worker;
  FAR void *arg;
  int       qid;
  bool      queued;
};

int work_queue(int qid, FAR struct work_s *work, worker_t worker,
               FAR void *arg, clock_t delay);
int work_cancel_sync(int qid, FAR struct work_s *work);

#endif /* __NETDEV_BRIDGE_HOST_INCLUDE_NUTTX_WQUEUE_H */
