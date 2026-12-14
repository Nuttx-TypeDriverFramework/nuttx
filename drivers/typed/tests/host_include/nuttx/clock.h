#ifndef __HOST_INCLUDE_NUTTX_CLOCK_H
#define __HOST_INCLUDE_NUTTX_CLOCK_H

#include <stdint.h>
#include <time.h>

#ifndef MSEC2TICK
#  define MSEC2TICK(msec) ((uint32_t)(msec))
#endif

#endif /* __HOST_INCLUDE_NUTTX_CLOCK_H */
