/****************************************************************************
 * sched/task/task_freeze.c
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Licensed to the Apache Software Foundation (ASF) under one or more
 * contributor license agreements.  See the NOTICE file distributed with
 * this work for additional information regarding copyright ownership.  The
 * ASF licenses this file to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance with the
 * License.  You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS, WITHOUT
 * WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.  See the
 * License for the specific language governing permissions and limitations
 * under the License.
 *
 ****************************************************************************/

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <errno.h>
#include <sched.h>

#include <nuttx/irq.h>

#include "sched/sched.h"
#include "group/group.h"
#include "task/task.h"

#ifndef HAVE_GROUP_MEMBERS
static int task_freezethaw_single(pid_t pid, bool thaw)
{
  FAR struct tcb_s *ctcb;
  FAR struct tcb_s *tcb;
  irqstate_t flags;
  bool switch_needed;
  int ret;

  flags = enter_critical_section();
  ctcb = this_task();
  tcb = nxsched_get_tcb(pid);
  if (ctcb == NULL || tcb == NULL)
    {
      ret = -ESRCH;
      goto out;
    }

  switch_needed = thaw ? nxsched_thaw_thread(tcb) : nxsched_freeze_thread(tcb);
  if (switch_needed)
    {
      up_switch_context(this_task(), ctcb);
    }

  ret = OK;

out:
  leave_critical_section(flags);
  return ret;
}
#endif

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: task_freeze
 *
 * Description:
 *   Freeze all threads in the task group that contains the specified thread.
 *
 * Input Parameters:
 *   pid - The task ID used to locate the task group.
 *
 * Returned Value:
 *   Zero on success; a negated errno value on failure.
 *
 ****************************************************************************/

int task_freeze(pid_t pid)
{
#ifdef HAVE_GROUP_MEMBERS
  FAR struct task_group_s *group = task_getgroup(pid);

  if (group == NULL)
    {
      return -ESRCH;
    }

  return group_freeze(group);
#else
  return task_freezethaw_single(pid, false);
#endif
}

/****************************************************************************
 * Name: task_thaw
 *
 * Description:
 *   Thaw all threads in the task group that contains the specified thread.
 *
 * Input Parameters:
 *   pid - The task ID used to locate the task group.
 *
 * Returned Value:
 *   Zero on success; a negated errno value on failure.
 *
 ****************************************************************************/

int task_thaw(pid_t pid)
{
#ifdef HAVE_GROUP_MEMBERS
  FAR struct task_group_s *group = task_getgroup(pid);

  if (group == NULL)
    {
      return -ESRCH;
    }

  return group_thaw(group);
#else
  return task_freezethaw_single(pid, true);
#endif
}
