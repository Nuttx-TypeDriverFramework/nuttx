#ifndef N1_HOST_ARCH_BARRIERS_H
#define N1_HOST_ARCH_BARRIERS_H

#include <windows.h>
#define UP_MB() MemoryBarrier()
#define UP_DSB() MemoryBarrier()
#define UP_ISB() MemoryBarrier()

#endif
