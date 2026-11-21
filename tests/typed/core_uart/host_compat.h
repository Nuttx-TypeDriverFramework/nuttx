#ifndef N1_HOST_COMPAT_H
#define N1_HOST_COMPAT_H

#define _WIN32_WINNT 0x0a00
#define WIN32_LEAN_AND_MEAN 1
#define NOMINMAX 1
#define __FS_INODE_INODE_H 1

#include <nuttx/config.h>
#include <stdbool.h>
#include <time.h>
#include <Windows.h>

#ifdef interface
#undef interface
#endif

typedef int pid_t;

#ifndef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 1
#endif

int clock_gettime(int clock_id, struct timespec *value);

#endif
