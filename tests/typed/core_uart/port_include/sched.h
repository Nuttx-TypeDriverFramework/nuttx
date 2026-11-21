#ifndef N1_HOST_SCHED_H
#define N1_HOST_SCHED_H

#include <windows.h>
#define sched_yield() (SwitchToThread() ? 0 : 0)

#endif
