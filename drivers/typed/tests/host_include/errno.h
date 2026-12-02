#ifndef __HOST_INCLUDE_ERRNO_H
#define __HOST_INCLUDE_ERRNO_H

#if defined(__clang__)
#  pragma clang system_header
#endif

#include_next <errno.h>

#ifndef ENOMEDIUM
#  define ENOMEDIUM 123
#endif

#endif /* __HOST_INCLUDE_ERRNO_H */
