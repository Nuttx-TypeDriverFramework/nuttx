#ifndef __HOST_INCLUDE_NUTTX_WDOG_H
#define __HOST_INCLUDE_NUTTX_WDOG_H

#include <stdbool.h>
#include <stdint.h>

typedef uintptr_t wdparm_t;
typedef void (*wdentry_t)(wdparm_t arg);

#ifndef WDOG_MAX_DELAY
#  define WDOG_MAX_DELAY (INT32_MAX / 2)
#endif

struct wdog_s
{
  struct wdog_s *next;
  wdentry_t      cb;
  wdparm_t       arg;
  uint64_t       expire_tick;
  bool           active;
};

int wd_start(struct wdog_s *wdog, int32_t delay, wdentry_t wdentry,
             wdparm_t arg);
int wd_cancel(struct wdog_s *wdog);
void host_wdog_advance_ticks(uint32_t ticks);

#endif /* __HOST_INCLUDE_NUTTX_WDOG_H */
