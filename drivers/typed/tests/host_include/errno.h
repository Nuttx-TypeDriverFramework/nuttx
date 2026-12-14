#ifndef __HOST_INCLUDE_ERRNO_H
#define __HOST_INCLUDE_ERRNO_H

#if defined(__clang__)
#  pragma clang system_header
#endif

#include_next <errno.h>

#ifndef ENOMEDIUM
#  define ENOMEDIUM 123
#endif
#ifndef ENOTSUP
#  define ENOTSUP 129
#endif
#ifndef ENOTTY
#  define ENOTTY 25
#endif
#ifndef ETIMEDOUT
#  define ETIMEDOUT 138
#endif
#ifndef ECANCELED
#  define ECANCELED 105
#endif

#endif /* __HOST_INCLUDE_ERRNO_H */
