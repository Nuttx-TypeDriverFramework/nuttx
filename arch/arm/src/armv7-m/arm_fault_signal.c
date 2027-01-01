/****************************************************************************
 * arch/arm/src/armv7-m/arm_fault_signal.c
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
#include <stdint.h>
#include <string.h>
#include <signal.h>

#include <nuttx/arch.h>
#include <nuttx/irq.h>
#include <nuttx/sched.h>
#include <nuttx/signal.h>
#include <arch/barriers.h>
#include <arch/irq.h>

#include "sched/sched.h"
#include "signal/signal.h"
#include "exc_return.h"
#include "nvic.h"
#include "psr.h"
#include "arm_internal.h"

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: arm_fault_dispatch_signal
 *
 * Description:
 *   Single fail-closed gate converting synchronous, non-escalated,
 *   non-nested user-thread ARMv7-M hardware faults (MemManage / BusFault /
 *   UsageFault) into POSIX signals for registered custom signal handlers.
 *
 *   If any of the ten safety invariants fails, CFSR is left completely
 *   untouched and false is returned so the caller proceeds to fatal panic.
 *
 ****************************************************************************/

bool arm_fault_dispatch_signal(void *context, int signo, int si_code,
                               void *si_addr, uint32_t cfsr_clear_mask)
{
  uint32_t *regs = (uint32_t *)context;
  uint32_t ipsr = getipsr();
  FAR struct tcb_s *tcb;
  FAR sigactq_t *sigact;
  uintptr_t stack_lo;
  uintptr_t stack_hi;
  uintptr_t regs_addr;
  siginfo_t info;
  int ret;

  /* 1. Reject escalated HardFaults and FAULTMASK-active contexts. */

  if ((ipsr != NVIC_IRQ_MEMFAULT &&
       ipsr != NVIC_IRQ_BUSFAULT &&
       ipsr != NVIC_IRQ_USAGEFAULT) ||
      getfaultmask() != 0u ||
      (getreg32(NVIC_HFAULTS) & NVIC_HFAULTS_FORCED) != 0u)
    {
      return false;
    }

  /* 2. Require non-nested Thread Mode exception entry. */

  if (regs == NULL ||
      (regs[REG_EXC_RETURN] & EXC_RETURN_THREAD_MODE) == 0u ||
      (getreg32(NVIC_INTCTRL) & NVIC_INTCTRL_RETTOBASE) == 0u ||
      (regs[REG_XPSR] & ARMV7M_XPSR_ISR_MASK) != 0u)
    {
      return false;
    }

  /* 3. Require interrupts unmasked prior to the fault. */

  if (regs[REG_BASEPRI] != 0u || getprimask() != 0u)
    {
      return false;
    }

  /* 4. Require a valid, active, non-idle, non-kernel, unlocked user task. */

  tcb = running_task();
  if (tcb == NULL ||
      tcb->group == NULL ||
      is_idle_task(tcb) ||
      tcb->lockcount != 0 ||
      (tcb->flags & TCB_FLAG_TTYPE_MASK) == TCB_FLAG_TTYPE_KERNEL ||
      (tcb->flags & TCB_FLAG_EXIT_PROCESSING) != 0u ||
      tcb->xcp.regs != regs)
    {
      return false;
    }

  /* 5. Verify thread stack headroom (protect against stack-overflow faults). */

  if (tcb->stack_base_ptr == NULL ||
      tcb->adj_stack_size <= 2u * XCPTCONTEXT_SIZE)
    {
      return false;
    }

  regs_addr = (uintptr_t)regs;
  stack_lo = (uintptr_t)tcb->stack_base_ptr;
  stack_hi = stack_lo + (uintptr_t)tcb->adj_stack_size;
  if (stack_hi < stack_lo ||
      regs_addr < stack_lo + 2u * XCPTCONTEXT_SIZE ||
      regs_addr > stack_hi - XCPTCONTEXT_SIZE)
    {
      return false;
    }

  /* 6. Reject reentrant / recursive faults during active signal delivery. */

  if (tcb->sigdeliver != NULL ||
      tcb->xcp.saved_regs != NULL ||
      (tcb->flags & TCB_FLAG_SIGNAL_ACTION) != 0u)
    {
      return false;
    }

  /* 7. Require the signal to be unmasked and not deferred by a syscall. */

  if (nxsig_ismember(&tcb->sigprocmask, signo) != 0)
    {
      return false;
    }

#ifdef CONFIG_LIB_SYSCALL
  if ((tcb->flags & TCB_FLAG_SYSCALL) != 0u)
    {
      return false;
    }
#endif

  /* 8. Require a custom, non-ignored, non-kernel signal handler. */

  sigact = nxsig_find_action(tcb->group, signo);
  if (sigact == NULL ||
      sigact->act.sa_u._sa_sigaction == NULL ||
      sigact->act.sa_u._sa_sigaction == (_sa_sigaction_t)SIG_IGN ||
      (sigact->act.sa_flags & SA_KERNELHAND) != 0)
    {
      return false;
    }

#ifdef CONFIG_SIG_DEFAULT
  if (nxsig_isdefault(tcb, signo))
    {
      return false;
    }
#endif

  /* 9. Dispatch signal using zero-initialized siginfo_t without altering
   *    nuttx/include/signal.h ABI (diagnostic address in si_value.sival_ptr).
   */

  memset(&info, 0, sizeof(info));
  info.si_signo = (uint8_t)signo;
  info.si_code = (uint8_t)si_code;
  info.si_value.sival_ptr = si_addr;

  ret = nxsig_tcbdispatch(tcb, &info, false);
  if (ret != OK || tcb->sigdeliver == NULL || tcb->xcp.saved_regs != regs)
    {
      return false;
    }

  /* 10. Clear the exact fault sub-register bits (W1C) only after dispatch
   *     has succeeded.
   */

  putreg32(cfsr_clear_mask, NVIC_CFAULTS);
  UP_DSB();
  UP_ISB();
  return true;
}
