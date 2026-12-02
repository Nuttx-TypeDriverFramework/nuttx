#ifndef __HOST_INCLUDE_SYS_TYPES_H
#define __HOST_INCLUDE_SYS_TYPES_H

#if defined(__clang__)
#  pragma clang system_header
#endif

#define blkcnt_t  __host_sys_blkcnt_t
#define blksize_t __host_sys_blksize_t
#define mode_t    __host_sys_mode_t
#define ssize_t   __host_sys_ssize_t

#include_next <sys/types.h>

#undef blkcnt_t
#undef blksize_t
#undef mode_t
#undef ssize_t

#include <nuttx/compiler.h>
#include <nuttx/config.h>
#include <stddef.h>
#include <stdint.h>

typedef unsigned int mode_t;
typedef intptr_t     ssize_t;

#ifndef SSIZE_MAX
#  define SSIZE_MAX INTPTR_MAX
#endif

#if defined(CONFIG_FS_LARGEFILE)
typedef uint64_t blkcnt_t;
#else
typedef uint32_t blkcnt_t;
#endif

typedef int16_t blksize_t;

#endif /* __HOST_INCLUDE_SYS_TYPES_H */
