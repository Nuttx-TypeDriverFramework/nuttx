/****************************************************************************
 * sched/sched/sched_freezethread.c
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

#include <stdbool.h>

#include <nuttx/queue.h>

#include "sched/queue.h"
#include "sched/sched.h"

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: nxsched_freeze_thread
 *
 * Description:
 *   Freeze a thread. Runnable threads are moved to the frozen blocked state.
 *   Threads already blocked on another wait object keep their current wait
 *   state and only carry the hold flag so they will be diverted to frozen if
 *   they later become runnable.
 *
 * Input Parameters:
 *   tcb - Thread to freeze
 *
 * Returned Value:
 *   true if the current running task has changed.
 *
 * Assumptions:
 *   The caller has established a critical section before calling this
 *   function.
 *
 ****************************************************************************/

bool nxsched_freeze_thread(FAR struct tcb_s *tcb)
{
  bool switch_needed = false;

  if (tcb == NULL || tcb->task_state == TSTATE_TASK_INVALID ||
      (tcb->flags & TCB_FLAG_EXIT_PROCESSING) != 0 || is_idle_task(tcb))
    {
      return false;
    }

  tcb->flags |= TCB_FLAG_DEBUG_HOLD;

  if (tcb->task_state == TSTATE_TASK_DEBUG_FROZEN)
    {
      return false;
    }

  if (tcb->task_state == TSTATE_TASK_RUNNING && tcb == this_task())
    {
      nxsched_remove_self(tcb);
      nxsched_add_blocked(tcb, TSTATE_TASK_DEBUG_FROZEN);
      return true;
    }

  if (tcb->task_state == TSTATE_TASK_READYTORUN)
    {
      switch_needed = nxsched_remove_readytorun(tcb);
      nxsched_add_blocked(tcb, TSTATE_TASK_DEBUG_FROZEN);
      return switch_needed;
    }

#ifndef CONFIG_SMP
  if (tcb->task_state == TSTATE_TASK_PENDING)
    {
      dq_rem((FAR dq_entry_t *)tcb, list_pendingtasks());
      tcb->task_state = TSTATE_TASK_INVALID;
      nxsched_add_blocked(tcb, TSTATE_TASK_DEBUG_FROZEN);
    }
#else
  if (tcb->task_state == TSTATE_TASK_RUNNING ||
      tcb->task_state == TSTATE_TASK_ASSIGNED)
    {
      return false;
    }
#endif

  return false;
}

/****************************************************************************
 * Name: nxsched_thaw_thread
 *
 * Description:
 *   Thaw a frozen thread. Threads that are currently in the frozen blocked
 *   state are moved back to ready-to-run. Threads still blocked on another
 *   wait object only have their hold flag cleared.
 *
 * Input Parameters:
 *   tcb - Thread to thaw
 *
 * Returned Value:
 *   true if the current running task has changed.
 *
 * Assumptions:
 *   The caller has established a critical section before calling this
 *   function.
 *
 ****************************************************************************/

bool nxsched_thaw_thread(FAR struct tcb_s *tcb)
{
  if (tcb == NULL || tcb->task_state == TSTATE_TASK_INVALID ||
      (tcb->flags & TCB_FLAG_EXIT_PROCESSING) != 0)
    {
      return false;
    }

  tcb->flags &= ~TCB_FLAG_DEBUG_HOLD;

  if (tcb->task_state == TSTATE_TASK_DEBUG_FROZEN)
    {
      nxsched_remove_blocked(tcb);
      return nxsched_add_readytorun(tcb);
    }

  return false;
}
