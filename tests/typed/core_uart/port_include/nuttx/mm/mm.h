#ifndef N1_HOST_NUTTX_MM_H
#define N1_HOST_NUTTX_MM_H

struct mallinfo { int uordblks; };
struct mallinfo kmm_mallinfo(void);

#endif
