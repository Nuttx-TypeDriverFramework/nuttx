#ifndef N1_HOST_NUTTX_SCHED_H
#define N1_HOST_NUTTX_SCHED_H

#include <windows.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

struct fd { int unused; };
struct fdlist
{
  struct fd *fl_prefd;
  struct fd **fl_fds;
  size_t fl_rows;
};
struct task_group_s
{
  void *tg_info;
  struct fdlist tg_fdlist;
};
struct tcb_s
{
  struct task_group_s *group;
  uint32_t flags;
  void *stack_alloc_ptr;
  void *stack_base_ptr;
  size_t adj_stack_size;
  DWORD native_tid;
  HANDLE native_handle;
};
#define TCB_FLAG_FREE_STACK 1u

pid_t nxsched_getpid(void);
pid_t nxsched_gettid(void);
struct tcb_s *nxsched_get_tcb(pid_t pid);
int nxtask_delete(pid_t pid);

#endif
