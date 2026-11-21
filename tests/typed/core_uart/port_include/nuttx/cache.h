#ifndef N1_HOST_NUTTX_CACHE_H
#define N1_HOST_NUTTX_CACHE_H

#include <stdint.h>
void up_invalidate_icache(uintptr_t start, uintptr_t end);

#endif
