#ifndef __WQUEUE_HOST_INCLUDE_NUTTX_WQUEUE_H
#define __WQUEUE_HOST_INCLUDE_NUTTX_WQUEUE_H

#include <nuttx/clock.h>
#include <nuttx/compiler.h>
#include <stdbool.h>
#include <stdint.h>

#define HPWORK 0
#define LPWORK 1

typedef CODE void (*worker_t)(FAR void *arg);

struct work_s
{
  struct work_s *next;
  worker_t       worker;
  FAR void      *arg;
  clock_t        delay;
  int            qid;
  uint32_t       running;
  bool           queued;
};

int work_queue(int qid, FAR struct work_s *work, worker_t worker,
               FAR void *arg, clock_t delay);
int work_cancel_sync(int qid, FAR struct work_s *work);

#endif /* __WQUEUE_HOST_INCLUDE_NUTTX_WQUEUE_H */
