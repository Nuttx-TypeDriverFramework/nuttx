/****************************************************************************
 * sched/group/group_freezethaw.c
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
#include <stdbool.h>
#include <stdint.h>

#include <nuttx/irq.h>
#include <nuttx/sched.h>

#include "sched/sched.h"
#include "group/group.h"

#ifdef HAVE_GROUP_MEMBERS

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct group_freezethaw_op_s
{
  FAR struct task_group_s *group;
  bool switch_needed;
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static int group_freeze_handler(pid_t pid, FAR void *arg)
{
  FAR struct group_freezethaw_op_s *op = arg;
  FAR struct tcb_s *tcb = nxsched_get_tcb(pid);

  if (tcb == NULL || tcb->group != op->group)
    {
      return OK;
    }

  op->switch_needed |= nxsched_freeze_thread(tcb);
  return OK;
}

static int group_thaw_handler(pid_t pid, FAR void *arg)
{
  FAR struct group_freezethaw_op_s *op = arg;
  FAR struct tcb_s *tcb = nxsched_get_tcb(pid);

  if (tcb == NULL || tcb->group != op->group)
    {
      return OK;
    }

  op->switch_needed |= nxsched_thaw_thread(tcb);
  return OK;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

int group_freeze(FAR struct task_group_s *group)
{
  FAR struct tcb_s *ctcb;
  struct group_freezethaw_op_s op;
  irqstate_t flags;
  int ret;

  flags = enter_critical_section();
  ctcb = this_task();
  if (group == NULL)
    {
      ret = -EINVAL;
      goto out;
    }

  if (ctcb != NULL && ctcb->group == group && group->tg_pid == 0) 
    {
      ret = -EINVAL;
      goto out;
    }

  op.group = group;
  op.switch_needed = false;

  ret = group_foreachchild(group, group_freeze_handler, &op);
  if (ret >= 0)
    {
      ret = OK;
    }

out:
  leave_critical_section(flags);
  return ret;
}

int group_thaw(FAR struct task_group_s *group)
{
  FAR struct tcb_s *ctcb;
  struct group_freezethaw_op_s op;
  irqstate_t flags;
  int ret;

  flags = enter_critical_section();
  ctcb = this_task();
  if (ctcb == NULL || group == NULL)
    {
      ret = -EINVAL;
      goto out;
    }

  op.group = group;
  op.switch_needed = false;

  ret = group_foreachchild(group, group_thaw_handler, &op);
  if (ret >= 0)
    {
      ret = OK;
    }

  if (ret == OK && op.switch_needed)
    {
      up_switch_context(this_task(), ctcb);
    }

out:
  leave_critical_section(flags);
  return ret;
}

#endif /* HAVE_GROUP_MEMBERS */
