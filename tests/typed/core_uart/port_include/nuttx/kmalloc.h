#ifndef N1_HOST_NUTTX_KMALLOC_H
#define N1_HOST_NUTTX_KMALLOC_H

#include <stdlib.h>
void *kmm_malloc(size_t size);
void *kmm_zalloc(size_t size);
void kmm_free(void *ptr);

#endif
