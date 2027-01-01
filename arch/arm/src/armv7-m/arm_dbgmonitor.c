/****************************************************************************
 * arch/arm/src/armv7-m/arm_dbgmonitor.c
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
#include <nuttx/arch.h>

#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <debug.h>
#include <syslog.h>
#include <sched.h>

#include <arch/irq.h>
#include <arch/barriers.h>

#include <nuttx/sched.h>

#include <sched/sched.h>
#include <group/group.h>

#include "nvic.h"
#include "fpb.h"
#include "dwt.h"
#include "arm_internal.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* 4 watchpoint, 8 hardware breakpoint, 32 software breakpoint,
 * 1 single step
 */

#define ARM_SWBREAK_MAX 32
#define ARM_DEBUG_MAX   (4 + 8 + ARM_SWBREAK_MAX + 1)

#define ARM_FPB_NUM() \
        (((getreg32(FPB_CTRL) & FPB_CTRL_NUM_CODE2_MASK) >> \
          FPB_CTRL_NUM_CODE2_SHIFT << FPB_CTRL_NUM_CODE1_SHIFT) | \
         ((getreg32(FPB_CTRL) & FPB_CTRL_NUM_CODE1_MASK) >> \
          FPB_CTRL_NUM_CODE1_SHIFT))

#define ARM_FPB_REVISION() \
        ((getreg32(FPB_CTRL) & FPB_CTRL_REV_MASK) >> FPB_CTRL_REV_SHIFT)

#define ARM_DWT_NUM() \
        ((getreg32(DWT_CTRL) & DWT_CTRL_NUMCOMP_MASK) >> \
         DWT_CTRL_NUMCOMP_SHIFT)

#define ARM_THUMB_BREAKPOINT_INSN 0xbe00

#define KERNEL_GROUP_ID 0

/* DebugMonitor 断点诊断日志默认关闭。
 * 需要排查断点/单步/interrupt 问题时，把 DBG_MON_LOG_ENABLE 改成 1 即可。
 */

#ifndef DBG_MON_LOG_ENABLE
#  define DBG_MON_LOG_ENABLE 0
#endif

#if DBG_MON_LOG_ENABLE
#  define DBG_MON_LOG(...) syslog(LOG_INFO, __VA_ARGS__)
#else
#  define DBG_MON_LOG(...) do { } while (0)
#endif

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct arm_debug_s
{
  int type;
  void *addr;
  size_t size;
  debug_callback_t callback;
  void *arg;
  uint16_t original_insn;
  bool patched;
};

struct arm_step_state_s
{
  bool breakpoint_active;
  bool breakpoint_step_armed;
  int breakpoint_type;
  uintptr_t breakpoint_addr;
  /* breakpoint step-over 会话的所有者线程。HALTED 阶段用它来判断当前
   * 这次 MON_STEP 是不是真的属于这次会话的目标线程（避免 IRQ 或被调度
   * 切到的其它线程的第一条指令被错认为目标线程的 step 完成）。 */
  FAR struct tcb_s *breakpoint_tcb;
  bool explicit_step_requested;
  bool explicit_step_armed;
  bool explicit_step_window_frozen;
  /* 非目标线程（如 Debug Group）命中断点时执行静默跨越：
   * 临时恢复原始指令 + hidden MONSTEP，跨越完成后重新 patch，
   * 全程不消费 T1 的 step-over 会话，也不向上层上报。
   * passthrough_addr/passthrough_original_insn 独立存储，
   * 避免与 T1 会话的 breakpoint_addr 互相污染。 */
  bool      passthrough_active;
  uintptr_t passthrough_addr;          /* 本次 passthrough 要跨越的断点地址 */
  uint16_t  passthrough_original_insn; /* 软件断点对应的原始 Thumb 指令 */
  bool      passthrough_is_hwbp;       /* true = 硬件断点跨越, false = 软件断点跨越 */
};

/* arm_breakpoint_step_complete() 的三态返回值：
 *   STEP_COMPLETE_NONE     - 当前没有 step-over 会话，本次 HALTED 不归我处理。
 *   STEP_COMPLETE_HIDDEN   - hidden step-over（T1 跨越断点）完成，不上报。
 *   STEP_COMPLETE_EXPLICIT - 用户显式 step（explicit_step_armed=T）完成，必须上报 STEPPOINT。
 *
 * 引入这个枚举是为了消除"先抓 explicit_step_armed 再 memset"的隐式协议：
 * 调用方不再读 g_arm_step_state.explicit_step_armed（memset 之后永远为 0），
 * 改为根据返回的枚举值选择动作（参见 D-12 / I-5）。
 */
enum arm_step_complete_result_e
{
  STEP_COMPLETE_NONE = 0,
  STEP_COMPLETE_HIDDEN,
  STEP_COMPLETE_EXPLICIT,
};

/* GDB 异步 interrupt（Ctrl-C）回调签名。
 * 当前 DebugMonitor 异常现场可通过 arm_dbgmonitor_get_context() 读取；
 * arg 是 stub 注册时传入的不透明上下文。
 */

typedef CODE void (*arm_interrupt_callback_t)(FAR void *arg);

/****************************************************************************
 * Private Data
 ****************************************************************************/

static struct arm_debug_s g_arm_debug[ARM_DEBUG_MAX];
static struct arm_step_state_s g_arm_step_state =
{
  .breakpoint_type = -1,
};
static bool g_arm_dbgmonitor_initialized;
static FAR struct tcb_s *g_arm_dbgmonitor_stopped_tcb;
static FAR struct task_group_s *g_arm_dbgmonitor_debug_group;
static FAR void *g_arm_dbgmonitor_context[CONFIG_SMP_NCPUS];

/* GDB 异步 interrupt 状态。详见 I-11（state_machine.md 第 8 节）。
 * - 通过 arm_dbgmonitor_request_interrupt() 置位 + set DEMCR.MONPEND；
 * - arm_dbgmonitor() 末尾的 Branch D 在确认当前线程是合法用户线程
 *   （非 IRQ、非 idle、非 KernelGroup、非 DebugGroup）时消费一次；
 * - Branch D 守卫不命中时**不重 pend** MONPEND（DemMon 优先级 16 高于
 *   PendSV/SysTick 的 0xFF，在 IRQ 路径上紧密重 pend 会饿死调度器）；
 * - 改为由 arm_dbgmonitor_on_context_switch() 在每次调度尾部主动补发：
 *   只要 incoming tcb 是合法用户线程，就重新 set MONPEND，由异常返回
 *   到 thread mode 时硬件投递。这样把"何时命中"从随机变成确定
 *   (≤ 一个 SysTick)，且不会抢占 PendSV/SysTick。
 */

static volatile bool g_arm_dbgmonitor_interrupt_pending;
static arm_interrupt_callback_t g_arm_dbgmonitor_interrupt_cb;
static FAR void *g_arm_dbgmonitor_interrupt_arg;

struct arm_dbgmonitor_group_op_s
{
  FAR struct task_group_s *group;
  FAR struct tcb_s *stopped_tcb;
  bool switch_needed;
};

struct arm_dbgmonitor_global_op_s
{
  FAR struct tcb_s *excluded_tcb;
  bool switch_needed;
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: arm_fpb_init
 ****************************************************************************/

static void arm_fpb_init(void)
{
  uint32_t num = ARM_FPB_NUM();
  uint32_t i;

  for (i = 0; i < num; i++)
    {
      putreg32(0, FPB_COMP0 + i * 4);
    }

  modifyreg32(FPB_CTRL, 0, FPB_CTRL_ENABLE_MASK | FPB_CTRL_KEY_MASK);
}

/****************************************************************************
 * Name: arm_dwt_init
 ****************************************************************************/

static void arm_dwt_init(void)
{
  uint32_t num = ARM_DWT_NUM();
  uint32_t i;

  for (i = 0; i < num; i++)
    {
      putreg32(0, DWT_COMP0 + 16 * i);
      putreg32(0, DWT_MASK0 + 16 * i);
      putreg32(0, DWT_FUNCTION0 + 16 * i);
    }
}

/****************************************************************************
 * Name: arm_dbgmonitor_ensure_enabled
 *
 * Description:
 *   Idempotently ensure the DebugMonitor exception and FPB/DWT units are
 *   enabled when no external halting debugger (DHCSR.C_DEBUGEN) owns the
 *   debug hardware.  Uses up_irq_save()/up_irq_restore() rather than
 *   enter_critical_section() because this helper is also reachable from
 *   up_irqinitialize() before nx_start() initializes g_readytorun.
 *
 * Returned Value:
 *   OK on success; -EBUSY if an external halting debugger is active.
 *
 ****************************************************************************/

static int arm_dbgmonitor_ensure_enabled(void)
{
  irqstate_t flags;
  uint32_t i;
  bool has_active = false;

  flags = up_irq_save();

  if ((getreg32(NVIC_DHCSR) & NVIC_DHCSR_C_DEBUGEN) != 0)
    {
      up_irq_restore(flags);
      return -EBUSY;
    }

  if (g_arm_dbgmonitor_initialized &&
      (getreg32(NVIC_DEMCR) & NVIC_DEMCR_MONEN) != 0)
    {
      up_irq_restore(flags);
      return OK;
    }

  for (i = 0; i < ARM_DEBUG_MAX; i++)
    {
      if (g_arm_debug[i].type != DEBUGPOINT_NONE)
        {
          has_active = true;
          break;
        }
    }

  if (!has_active)
    {
      memset(&g_arm_step_state, 0, sizeof(g_arm_step_state));
      g_arm_step_state.breakpoint_type = -1;
      putreg32(FPB_CTRL_KEY, FPB_CTRL);
      modifyreg32(NVIC_DEMCR,
                  NVIC_DEMCR_MONEN | NVIC_DEMCR_MONPEND | NVIC_DEMCR_MONSTEP,
                  NVIC_DEMCR_TRCENA);
      UP_DSB();
      UP_ISB();
      arm_fpb_init();
      arm_dwt_init();
      putreg32(getreg32(NVIC_DFAULTS), NVIC_DFAULTS);
    }

  modifyreg32(NVIC_DEMCR, 0, NVIC_DEMCR_MONEN | NVIC_DEMCR_TRCENA);
  UP_DSB();
  UP_ISB();
  g_arm_dbgmonitor_initialized = true;

  up_irq_restore(flags);
  return OK;
}

/****************************************************************************
 * Name: up_watchpoint_add
 *
 * Description:
 *   Add a watchpoint on the address.
 *
 * Input Parameters:
 *  type - The type of the watchpoint
 *  addr - The address to be watched
 *  size - The size of the address to be watched
 *
 * Returned Value:
 *  Zero on success; a negated errno value on failure
 *
 * Notes:
 *  The size of the watchpoint is determined by the hardware.
 *  armv7-m supports only support 4 bytes.
 *
 ****************************************************************************/

static int arm_watchpoint_add(int type, uint32_t addr, size_t size)
{
  uint32_t num = ARM_DWT_NUM();

  // DWT watchpoint 的思路比较直接：找一个空槽，把访问类型和地址写进去。
  // 真正触发时，硬件会把 MATCHED 位置起来，DebugMonitor 再回来扫描是哪一个槽命中了。
  uint32_t i;

  for (i = 0; i < num; i++)
    {
      uint32_t fun;

      if (getreg32(DWT_COMP0 + 16 * i) == 0)
        {
          switch (type)
            {
              case DEBUGPOINT_WATCHPOINT_RO:
                fun = DWT_FUNCTION_WATCHPOINT_RO;
                break;
              case DEBUGPOINT_WATCHPOINT_WO:
                fun = DWT_FUNCTION_WATCHPOINT_WO;
                break;
              case DEBUGPOINT_WATCHPOINT_RW:
                fun = DWT_FUNCTION_WATCHPOINT_RW;
                break;
              default:
                return -EINVAL;
            }

          putreg32(fun, DWT_FUNCTION0 + 16 * i);
          putreg32(addr, DWT_COMP0 + 16 * i);
          putreg32(0, DWT_MASK0 + 16 * i);
          return 0;
        }
    }

  return -ENOSPC;
}

/****************************************************************************
 * Name: arm_watchpoint_remove
 *
 * Description:
 *   Remove a watchpoint on the address.
 *
 * Input Parameters:
 *   type - The type of the watchpoint.
 *   addr - The address to be watched.
 *   size - The size of the address to be watched.
 *
 * Returned Value:
 *  Zero on success; a negated errno value on failure
 *
 ****************************************************************************/

static int arm_watchpoint_remove(int type, uint32_t addr, size_t size)
{
  uint32_t num = ARM_DWT_NUM();
  uint32_t i;

  for (i = 0; i < num; i++)
    {
      uint32_t fun_type = (getreg32(DWT_FUNCTION0 + 16 * i) &
                          DWT_FUNCTION_FUNCTION_MASK) >>
                          DWT_FUNCTION_FUNCTION_SHIFT;

      switch (fun_type)
        {
          case DWT_FUNCTION_WATCHPOINT_RO:
            if (type == DEBUGPOINT_WATCHPOINT_RO)
              {
                break;
              }

            continue;
          case DWT_FUNCTION_WATCHPOINT_WO:
            if (type == DEBUGPOINT_WATCHPOINT_WO)
              {
                break;
              }

            continue;
          case DWT_FUNCTION_WATCHPOINT_RW:
            if (type == DEBUGPOINT_WATCHPOINT_RW)
              {
                break;
              }

            continue;

          default:
            continue;
        }

      if (getreg32(DWT_COMP0 + 16 * i) != addr)
        {
          continue;
        }

      putreg32(0, DWT_COMP0 + 16 * i);
      putreg32(0, DWT_FUNCTION0 + 16 * i);
      putreg32(0, DWT_MASK0 + 16 * i);
      return 0;
    }

  return -EINVAL;
}

/****************************************************************************
 * Name: arm_watchpoint_match
 *
 * Description:
 *   This function will be called when watchpoint match.
 *
 ****************************************************************************/

static void arm_watchpoint_match(void)
{
  uint32_t num = ARM_DWT_NUM();

  // watchpoint 触发后，先从 DWT 槽里找出哪一个 comparator 命中了。
  // 然后再回到 g_arm_debug[] 里找到对应的回调并通知上层。
  uint32_t addr = 0;
  uint32_t i;
  int type = 0;

  for (i = 0; i < num; i++)
    {
      uint32_t fun = getreg32(DWT_FUNCTION0 + 16 * i);
      if ((fun & DWT_FUNCTION_MATCHED_MASK) != 0)
        {
          uint32_t fun_type = (fun & DWT_FUNCTION_FUNCTION_MASK) >>
                              DWT_FUNCTION_FUNCTION_SHIFT;

          addr = getreg32(DWT_COMP0 + 16 * i);
          switch (fun_type)
            {
              case DWT_FUNCTION_WATCHPOINT_RO:
                type = DEBUGPOINT_WATCHPOINT_RO;
                break;
              case DWT_FUNCTION_WATCHPOINT_WO:
                type = DEBUGPOINT_WATCHPOINT_WO;
                break;
              case DWT_FUNCTION_WATCHPOINT_RW:
                type = DEBUGPOINT_WATCHPOINT_RW;
                break;

              default:
                continue;
            }
        }
    }

  for (i = 0; i < ARM_DEBUG_MAX; i++)
    {
      if (g_arm_debug[i].addr == (void *)addr &&
          g_arm_debug[i].type == type && g_arm_debug[i].callback)
        {
          g_arm_debug[i].callback(g_arm_debug[i].type,
                                  g_arm_debug[i].addr,
                                  g_arm_debug[i].size,
                                  g_arm_debug[i].arg);
          break;
        }
    }
}

/****************************************************************************
 * Name: arm_breakpoint_add
 *
 * Description:
 *   Add a breakpoint on addr.
 *
 * Input Parameters:
 *  addr - The address to break.
 *
 * Returned Value:
 *  Zero on success; a negated errno value on failure
 *
 * Notes:
 *  1. If breakpoint is already set, it will do nothing.
 *  2. If all comparators are in use, it will return -1.
 *  3. When the breakpoint trigger, if enable monitor exception already ,
 *     will cause a debug monitor exception, otherwise will cause
 *     a hard fault.
 *
 ****************************************************************************/

static int arm_breakpoint_add(uintptr_t addr)
{
  uint32_t revision = ARM_FPB_REVISION();
  DBG_MON_LOG("arm_breakpoint_add: addr=%p revision=%u\n",
              (void *)addr, revision);
  // 硬件断点本质上就是往 FPB comparator 里写一个地址匹配项。
  // rev0 和后续版本的编码方式略有不同，所以这里要先按版本拼出寄存器值。
  uint32_t num = ARM_FPB_NUM();
  uint32_t fpb_comp;
  uint32_t replace;
  uint32_t comp;
  uint32_t i;

  if (revision == 0)
    {
      if (addr >= 0x20000000u)
        {
          return -ENOTSUP;
        }

      replace = (addr & 0x2) == 0 ? 1 : 2;
      fpb_comp = (addr & ~0x3) | FPB_COMP0_ENABLE_MASK |
                 (replace << FPB_COMP0_REPLACE_SHIFT);
    }
  else
    {
      fpb_comp = addr | FPB_COMP0_ENABLE_MASK;
    }

  for (i = 0; i < num; i++)
    {
      comp = getreg32(FPB_COMP0 + i * 4);

      if (comp == fpb_comp)
        {
          return 0; // 已经设置过同一个 comparator 了。
        }
      else if (comp & FPB_COMP0_ENABLE_MASK)
        {
          continue; // 这个 comparator 已被占用，继续找下一个槽。
        }
      else
        {
          putreg32(fpb_comp, FPB_COMP0 + i * 4); // 找到空槽后直接写入。
          return 0;
        }
    }

  return -ENOSPC;
}

/****************************************************************************
 * Name: arm_breakpoint_remove
 *
 * Description:
 *   Remove a breakpoint on addr.
 *
 * Input Parameters:
 *  addr - The address to remove.
 *
 * Returned Value:
 *  Zero on success; a negated errno value on failure
 *
 ****************************************************************************/

static int arm_breakpoint_remove(uintptr_t addr)
{
  uint32_t revision = ARM_FPB_REVISION();
  uint32_t num = ARM_FPB_NUM();
  uint32_t fpb_comp;
  uint32_t replace;
  uint32_t i;

  if (revision == 0)
    {
      if (addr >= 0x20000000u)
        {
          return -ENOTSUP;
        }

      replace = (addr & 0x2) == 0 ? 1 : 2;
      fpb_comp = (addr & ~0x3) | FPB_COMP0_ENABLE_MASK |
                 (replace << FPB_COMP0_REPLACE_SHIFT);
    }
  else
    {
      fpb_comp = addr | FPB_COMP0_ENABLE_MASK;
    }

  for (i = 0; i < num; i++)
    {
      if (fpb_comp == getreg32(FPB_COMP0 + i * 4))
        {
          putreg32(0, FPB_COMP0 + i * 4);
          return 0;
        }
    }

  return -EINVAL;
}

/****************************************************************************
 * Name: arm_breakpoint_match
 *
 * Description:
 *   This function will be called when breakpoint match.
 *
 ****************************************************************************/

static void arm_breakpoint_match(uint32_t pc)
{
  uint32_t i;

  // 这是最朴素的“硬件断点命中通知”路径。
  // 如果当前 BKPT 事件没有被 step-over 逻辑接管，就回到 g_arm_debug[] 里找对应断点并通知上层。
  for (i = 0; i < ARM_DEBUG_MAX; i++)
    {
      if (g_arm_debug[i].type == DEBUGPOINT_BREAKPOINT &&
          g_arm_debug[i].addr == (void *)pc &&
          g_arm_debug[i].callback != NULL)
        {
          g_arm_debug[i].callback(g_arm_debug[i].type,
                                  g_arm_debug[i].addr,
                                  g_arm_debug[i].size,
                                  g_arm_debug[i].arg);
          break;
        }
    }
}

static int arm_monstep_enable(bool enable);
static int arm_dbgmonitor_step_arm(void);

static void arm_dbgmonitor_freeze_all_handler(FAR struct tcb_s *tcb,
                                               FAR void *arg)
{
  FAR struct arm_dbgmonitor_global_op_s *op = arg;

  if (tcb == NULL || tcb == op->excluded_tcb ||
      tcb->task_state == TSTATE_TASK_INVALID ||
      tcb->group == NULL ||
      tcb->group->tg_pid == KERNEL_GROUP_ID ||
      (g_arm_dbgmonitor_debug_group != NULL &&
       tcb->group->tg_pid == g_arm_dbgmonitor_debug_group->tg_pid))
    {
      return;
    }

  op->switch_needed |= nxsched_freeze_thread(tcb);
}

static void arm_dbgmonitor_thaw_all_handler(FAR struct tcb_s *tcb,
                                            FAR void *arg)
{
  FAR struct arm_dbgmonitor_global_op_s *op = arg;

  if (tcb == NULL || tcb == op->excluded_tcb ||
      tcb->task_state == TSTATE_TASK_INVALID ||
      tcb->group == NULL ||
      tcb->group->tg_pid == KERNEL_GROUP_ID ||
      (g_arm_dbgmonitor_debug_group != NULL &&
       tcb->group->tg_pid == g_arm_dbgmonitor_debug_group->tg_pid))
    {
      return;
    }

  op->switch_needed |= nxsched_thaw_thread(tcb);
}

static void arm_dbgmonitor_freeze_group_handler(FAR struct tcb_s *tcb,
                                                FAR void *arg)
{
  FAR struct arm_dbgmonitor_group_op_s *op = arg;

  if (tcb == NULL || tcb == op->stopped_tcb ||
      tcb->task_state == TSTATE_TASK_INVALID ||
      tcb->group == NULL || tcb->group != op->group)
    {
      return;
    }

  op->switch_needed |= nxsched_freeze_thread(tcb);
}

static void arm_dbgmonitor_thaw_group_handler(FAR struct tcb_s *tcb,
                                              FAR void *arg)
{
  FAR struct arm_dbgmonitor_group_op_s *op = arg;

  if (tcb == NULL || tcb == op->stopped_tcb ||
      tcb->task_state == TSTATE_TASK_INVALID ||
      tcb->group == NULL || tcb->group != op->group)
    {
      return;
    }

  op->switch_needed |= nxsched_thaw_thread(tcb);
}

static void arm_dbgmonitor_step_window_freeze_debug_group(void)
{
  struct arm_dbgmonitor_group_op_s op;

  if (g_arm_dbgmonitor_debug_group == NULL ||
      g_arm_step_state.explicit_step_window_frozen)
    {
      return;
    }

  op.group = g_arm_dbgmonitor_debug_group;
  op.stopped_tcb = g_arm_dbgmonitor_stopped_tcb;
  op.switch_needed = false;
  nxsched_foreach(arm_dbgmonitor_freeze_group_handler, &op);
  g_arm_step_state.explicit_step_window_frozen = true;
}

static void arm_dbgmonitor_step_window_thaw_debug_group(void)
{
  struct arm_dbgmonitor_group_op_s op;

  if (g_arm_dbgmonitor_debug_group == NULL ||
      !g_arm_step_state.explicit_step_window_frozen)
    {
      return;
    }

  op.group = g_arm_dbgmonitor_debug_group;
  op.stopped_tcb = g_arm_dbgmonitor_stopped_tcb;
  op.switch_needed = false;
  nxsched_foreach(arm_dbgmonitor_thaw_group_handler, &op);
  g_arm_step_state.explicit_step_window_frozen = false;
}

void arm_dbgmonitor_set_debug_group(FAR struct task_group_s *group)
{
  irqstate_t flags = enter_critical_section();

  g_arm_dbgmonitor_debug_group = group;

  leave_critical_section(flags);
}

FAR struct task_group_s *arm_dbgmonitor_get_debug_group(void)
{
  return g_arm_dbgmonitor_debug_group;
}

/****************************************************************************
 * Name: arm_dbgmonitor_set_interrupt_callback
 *
 * Description:
 *   注册 GDB 异步 interrupt 命中时的回调。stub 在 initialize 时调用。
 *   传 NULL 解除注册。
 ****************************************************************************/

void arm_dbgmonitor_set_interrupt_callback(arm_interrupt_callback_t cb,
                                           FAR void *arg)
{
  irqstate_t flags = enter_critical_section();
  g_arm_dbgmonitor_interrupt_cb = cb;
  g_arm_dbgmonitor_interrupt_arg = arg;
  leave_critical_section(flags);
}

/****************************************************************************
 * Name: arm_dbgmonitor_request_interrupt
 *
 * Description:
 *   请求异步 interrupt：set flag + set DEMCR.MONPEND 让 DemMon 在下次合适
 *   时机触发。命中条件见不变式 I-11。
 ****************************************************************************/

void arm_dbgmonitor_request_interrupt(void)
{
  irqstate_t flags = enter_critical_section();

  if (arm_dbgmonitor_ensure_enabled() < 0)
    {
      leave_critical_section(flags);
      return;
    }

  g_arm_dbgmonitor_interrupt_pending = true;
  putreg32(getreg32(NVIC_DEMCR) | NVIC_DEMCR_MONPEND, NVIC_DEMCR);
  leave_critical_section(flags);
}

/****************************************************************************
 * Name: arm_dbgmonitor_clear_interrupt
 *
 * Description:
 *   清除 pending 的 interrupt 请求（detach / 命中 callback 之后由 stub 调，
 *   或 stub 主动撤销 ctrl-c）。注意：不清 DEMCR.MONPEND（硬件已自动清，
 *   或本来就要由下次 DemMon 自然消费）。
 ****************************************************************************/

void arm_dbgmonitor_clear_interrupt(void)
{
  irqstate_t flags = enter_critical_section();
  g_arm_dbgmonitor_interrupt_pending = false;
  leave_critical_section(flags);
}

static FAR volatile uint16_t *arm_swbreakpoint_ptr(uintptr_t addr)
{
  addr &= ~((uintptr_t)0x1);
  return (FAR volatile uint16_t *)addr;
}

/* Cortex-M7 有独立的 I-Cache 和 D-Cache（Harvard 结构）。
 * 对指令内存的写入只进 D-Cache；I-Cache 仍然缓存旧指令，导致 BKPT 写入后
 * CPU 依然取指命中旧值，软件断点永远不会触发。
 * 正确的序列：
 *   1. 写指令内存（D-side）
 *   2. up_clean_dcache  → 把脏 D-Cache 行刷到主存
 *   3. up_invalidate_icache → 使对应 I-Cache 行失效，下次取指从主存获取
 *   4. DSB + ISB        → 确保流水线刷新
 */
static void arm_swbreakpoint_sync_cache(uintptr_t addr)
{
  uintptr_t aligned = addr & ~((uintptr_t)0x1);
  up_clean_dcache(aligned, aligned + sizeof(uint16_t));
  up_invalidate_icache(aligned, aligned + sizeof(uint16_t));
  UP_DSB();
  UP_ISB();
}

static int arm_swbreakpoint_add(uintptr_t addr, uint16_t *original_insn)
{
  FAR volatile uint16_t *insn;
  // 软件断点的底层动作就是：先保存原始 Thumb 指令，再把该地址改写成 BKPT。
  if (original_insn == NULL)
    {
      return -EINVAL;
    }

  insn = arm_swbreakpoint_ptr(addr);
  *original_insn = *insn;
  *insn = ARM_THUMB_BREAKPOINT_INSN;
  arm_swbreakpoint_sync_cache(addr);
  DBG_MON_LOG("arm_swbreakpoint_add: addr=%p orig=0x%04x patched=0x%04x\n",
              (void *)addr, *original_insn, *insn);
  return 0;
}

static int arm_swbreakpoint_remove(uintptr_t addr, uint16_t original_insn)
{
  FAR volatile uint16_t *insn = arm_swbreakpoint_ptr(addr);

  *insn = original_insn;
  arm_swbreakpoint_sync_cache(addr);
  return 0;
}

static FAR struct arm_debug_s *arm_find_debugpoint(int type, FAR void *addr,
                                                   size_t size)
{
  uint32_t i;

  // g_arm_debug[] 是所有 debugpoint 的软件登记表。
  // 不管底层是 FPB、DWT 还是内存里的 BKPT，最终都要回到这里找元信息和回调。
  for (i = 0; i < ARM_DEBUG_MAX; i++)
    {
      if (g_arm_debug[i].type == type &&
          g_arm_debug[i].size == size &&
          g_arm_debug[i].addr == addr)
        {
          return &g_arm_debug[i];
        }
    }

  return NULL;
}

static FAR struct arm_debug_s *arm_find_swbreakpoint(uintptr_t addr)
{
  return arm_find_debugpoint(DEBUGPOINT_SWBREAKPOINT,
                             (FAR void *)(addr & ~((uintptr_t)0x1)),
                             sizeof(uint16_t));
}

static FAR struct arm_debug_s *arm_find_breakpoint(uintptr_t addr)
{
  return arm_find_debugpoint(DEBUGPOINT_BREAKPOINT,
                             (FAR void *)(addr & ~((uintptr_t)0x1)),
                             sizeof(uint16_t));
}

static bool arm_has_steppoint(void)
{
  uint32_t i;

  for (i = 0; i < ARM_DEBUG_MAX; i++)
    {
      if (g_arm_debug[i].type == DEBUGPOINT_STEPPOINT)
        {
          return true;
        }
    }

  return false;
}


static bool arm_breakpoint_step_match(int type, uintptr_t addr)
{
  // BKPT/HALTED 回来时，只要类型和地址一致，就算同一轮全局 step-over。
  return g_arm_step_state.breakpoint_active &&
         g_arm_step_state.breakpoint_type == type &&
         g_arm_step_state.breakpoint_addr == (addr & ~((uintptr_t)0x1));
}

static void arm_breakpoint_step_begin(int type, uintptr_t addr,
                                      FAR struct tcb_s *owner)
{
  // 从这里开始，后续的 resume / HALTED 都围绕这次全局断点 step-over 会话展开。
  g_arm_step_state.breakpoint_active = true;
  g_arm_step_state.breakpoint_step_armed = false;
  g_arm_step_state.breakpoint_type = type;
  g_arm_step_state.breakpoint_addr = addr & ~((uintptr_t)0x1);
  // 记录所有者：HALTED 时用它判断这次 step 完成是否真的属于本会话目标线程。
  g_arm_step_state.breakpoint_tcb = owner;
}

/* 判断当前 DebugMonitor 是不是在 IRQ 上下文里被进入的（即被中断的代码本身
 * 已经在某个异常里）。HALTED 时如果 IPSR 非零，说明这次 step 完成不是
 * 来自被调试线程的 thread mode 执行，必须当成"虚假 step"处理，否则会把
 * IRQ Handler 里调用 memcpy 等 patch 函数误当成目标线程的 step 完成。
 */
static inline bool arm_dbgmonitor_in_irq_context(FAR uint32_t *regs)
{
  return regs != NULL && (regs[REG_XPSR] & 0x1FFu) != 0u;
}

static int arm_breakpoint_step_arm_resume(void)
{
  int ret;

  // 用户显式要求 step，就转成 explicit step；否则只开 hidden step 跨过断点本身。
  if (g_arm_step_state.explicit_step_requested)
    {
      ret = arm_dbgmonitor_step_arm();
    }
  else
    {
      ret = arm_monstep_enable(true);
    }

  if (ret < 0)
    {
      return ret;
    }

  g_arm_step_state.breakpoint_step_armed = true; // 记录这次 step-over 已经真正打开了 MONSTEP。
  return 0;
}

static void arm_breakpoint_step_remove_state(int type, uintptr_t addr)
{
  addr &= ~((uintptr_t)0x1);

  // 如果用户在 step-over 过程中删掉这个断点，会话也必须一起作废。
  if (g_arm_step_state.breakpoint_active && g_arm_step_state.breakpoint_type == type &&
      g_arm_step_state.breakpoint_addr == addr)
    {
      if (g_arm_step_state.breakpoint_step_armed)
        {
          arm_monstep_enable(false); // 避免后面带着旧的 MONSTEP 状态继续跑。
        }

      memset(&g_arm_step_state, 0, sizeof(g_arm_step_state));
      g_arm_step_state.breakpoint_type = -1;
    }
}

static int arm_dbgmonitor_step_arm(void)
{
  int ret;

  // 到这里才说明内核已经确定下一次真正恢复执行的上下文要接管这次全局 step。
  ret = arm_monstep_enable(true);
  if (ret < 0)
    {
      memset(&g_arm_step_state, 0, sizeof(g_arm_step_state));
      g_arm_step_state.breakpoint_type = -1;
      return ret;
    }

  g_arm_step_state.explicit_step_requested = false;
  g_arm_step_state.explicit_step_armed = true;
  return 0;
}

static void arm_dbgmonitor_step_disarm(void)
{
  arm_dbgmonitor_step_window_thaw_debug_group();

  if (g_arm_step_state.explicit_step_armed)
    {
      arm_monstep_enable(false);
    }

  memset(&g_arm_step_state, 0, sizeof(g_arm_step_state));
  g_arm_step_state.breakpoint_type = -1;
}

/* 判断当前 BKPT 命中是不是"非目标"场景，必须走 passthrough 静默跨越。
 * 三种情况都视为非目标：
 *   1. 命中发生在 IRQ/异常上下文内（被中断的代码碰到了 patch 函数，
 *      此时跟"哪个线程"无关，绝不能消费 T1 的 step-over 会话）。
 *   2. 已有调试停止线程 stopped_tcb，且当前并非 stopped_tcb 自己
 *      （调度切到另一个非目标线程，可能是 Debug Group/Kernel，也
 *      可能是某个未完成 freeze 的普通线程）。
 *   3. 当前线程属于 KernelGroup 或 Debug Group（这两类线程从设计
 *      上就不被冻结，必须无声跨越）。
 * 注意：第一次命中且 stopped_tcb==NULL && !in_irq && current 是普通
 * 线程时，仍走正常路径建立会话并上报上层。
 */
static bool arm_dbgmonitor_should_passthrough(FAR struct tcb_s *current,
                                              bool in_irq)
{
  if (in_irq)
    {
      DBG_MON_LOG("[dbg] passthrough: in_irq\n");
      return true;
    }

  if (g_arm_dbgmonitor_stopped_tcb != NULL &&
      g_arm_dbgmonitor_stopped_tcb != current)
    {
      DBG_MON_LOG("[dbg] passthrough: stopped_tcb=%p cur=%p\n",
                  g_arm_dbgmonitor_stopped_tcb, current);
      return true;
    }

  if (current != NULL && current->group != NULL &&
      (current->group->tg_pid == KERNEL_GROUP_ID ||
       (g_arm_dbgmonitor_debug_group != NULL &&
        current->group->tg_pid == g_arm_dbgmonitor_debug_group->tg_pid)))
    {
      DBG_MON_LOG("[dbg] passthrough: group pid=%d debug_grp_pid=%d\n",
                  current->group->tg_pid,
                  g_arm_dbgmonitor_debug_group ? g_arm_dbgmonitor_debug_group->tg_pid : -1);
      return true;
    }

  return false;
}

static bool arm_swbreakpoint_resume_match(uint32_t pc,
                                          uint32_t *current_pc,
                                          bool in_irq)
{
  FAR struct arm_debug_s *debug;
  FAR struct tcb_s *current;
  int ret;

  // 这里处理"同一个软件断点第二次进入 DebugMonitor"的场景。
  if (!arm_breakpoint_step_match(DEBUGPOINT_SWBREAKPOINT, pc))
    {
      return false;
    }

  debug = arm_find_swbreakpoint(pc);
  if (debug == NULL || debug->callback == NULL)
    {
      return false;
    }

  // 检查当前线程是否为调试目标。
  // 若是非目标线程命中了处于 step-over 会话中的断点（包括 IRQ 抢占
  // 上下文），执行静默跨越：恢复原始指令 + hidden MONSTEP，但绝不
  // 消费 explicit_step_requested，保留 T1 的 step-over 会话完好无损。
  current = this_task();
  if (arm_dbgmonitor_should_passthrough(current, in_irq))
    {
      if (debug->patched)
        {
          *arm_swbreakpoint_ptr((uintptr_t)debug->addr) = debug->original_insn;
          arm_swbreakpoint_sync_cache((uintptr_t)debug->addr);
          debug->patched = false;
        }

      if (current_pc != NULL)
        {
          *current_pc = pc;
        }

      // 直接开 hidden MONSTEP，不触碰 explicit_step_requested/explicit_step_armed/breakpoint_step_armed。
      // HALTED 触发后由 passthrough 路径重新 patch 并退出，T1 会话保持不变。
      g_arm_step_state.passthrough_addr = (uintptr_t)debug->addr & ~((uintptr_t)0x1);
      g_arm_step_state.passthrough_original_insn = debug->original_insn;
      g_arm_step_state.passthrough_is_hwbp = false;
      arm_monstep_enable(true);
      g_arm_step_state.passthrough_active = true;
      return true;
    }

  /* 非 owner 线程命中了 T1 step-over 窗口中的同一个 swbp：
   * 不能让 T2 走 passthrough 静默跨越——那会丢失 T2 的断点命中事件，GDB 永远看不到
   * T2 停在 A。正确做法：中止 T1 的会话，返回 false，由 arm_swbreakpoint_match
   * 以 T2 为 owner 重建会话并通知上层。
   * T1 的 PC 仍在 A，下次被调度时 prepare_resume 会为它重新建立 step-over 会话。
   */
  if (g_arm_step_state.breakpoint_tcb != NULL &&
      g_arm_step_state.breakpoint_tcb != current)
    {
      if (g_arm_step_state.breakpoint_step_armed)
        {
          arm_monstep_enable(false);
        }

      g_arm_step_state.breakpoint_active     = false;
      g_arm_step_state.breakpoint_step_armed = false;
      g_arm_step_state.breakpoint_type       = -1;
      g_arm_step_state.breakpoint_tcb        = NULL;
      g_arm_step_state.breakpoint_addr       = 0;
      return false;
    }

  // 正常路径：T1 的第二次命中，执行真正的 step-over。
  if (debug->patched)
    {
      // 先把 BKPT 恢复成原始指令，否则后面的 step 只会再次撞回 BKPT。
      *arm_swbreakpoint_ptr((uintptr_t)debug->addr) = debug->original_insn;
      arm_swbreakpoint_sync_cache((uintptr_t)debug->addr);
      debug->patched = false;
    }

  if (current_pc != NULL)
    {
      *current_pc = pc; // 对外仍然保持"当前停在断点地址"的语义。
    }

  ret = arm_breakpoint_step_arm_resume();
  if (ret < 0)
    {
      return false;
    }

  return true; // 第二次 BKPT 只做跨越，不再向上层重复上报 breakpoint。
}

static bool arm_swbreakpoint_match(uint32_t pc, uint32_t *current_pc,
                                   bool in_irq)
{
  FAR struct arm_debug_s *debug;
  FAR struct tcb_s *current;

  // 第一次命中软件断点时，只建 step-over 会话，不立即恢复原指令，也不立即开 MONSTEP。
  debug = arm_find_swbreakpoint(pc);
  if (debug == NULL || debug->callback == NULL)
    {
      return false;
    }

  if (current_pc != NULL)
    {
      *current_pc = pc; // 软件断点异常返回的 PC 会落在 BKPT 后面，这里改回断点地址。
    }

  current = this_task();
  DBG_MON_LOG("[dbg] swbp_match: pc=%p cur=%p pid=%d dbggrp=%p\n",
              (void *)(uintptr_t)pc, current,
              (current && current->group) ? current->group->tg_pid : -1,
              g_arm_dbgmonitor_debug_group);

  /* 非目标场景（IRQ 上下文 / 已有 stopped_tcb 但当前非 stopped_tcb /
   * KernelGroup / Debug Group）首次命中此软件断点时，执行静默跨越：
   * 恢复原始指令 + hidden MONSTEP，不上报给上层，不建立 step-over 会话，
   * 避免污染 T1 的调试上下文。
   * 注意：passthrough_addr 独立于 breakpoint_addr，不会破坏已有的 T1 会话。 */
  if (arm_dbgmonitor_should_passthrough(current, in_irq))
    {
      if (debug->patched)
        {
          *arm_swbreakpoint_ptr((uintptr_t)debug->addr) = debug->original_insn;
          arm_swbreakpoint_sync_cache((uintptr_t)debug->addr);
          debug->patched = false;
        }

      g_arm_step_state.passthrough_addr =
        (uintptr_t)debug->addr & ~((uintptr_t)0x1);
      g_arm_step_state.passthrough_original_insn = debug->original_insn;
      g_arm_step_state.passthrough_is_hwbp = false;
      arm_monstep_enable(true);
      g_arm_step_state.passthrough_active = true;
      return true;
    }

  /* 只有当前线程是调试目标（或尚无停止线程）时才建立 step-over 会话。
   * 经过上面的 passthrough 过滤，到这里 stopped_tcb 必然是 NULL（首次
   * 命中），或 stopped_tcb == current（理论上不会发生，因为停止线程
   * 处于 frozen 状态不会再跑）。 */
  arm_breakpoint_step_begin(DEBUGPOINT_SWBREAKPOINT,
                            (uintptr_t)debug->addr,
                            current);

  DBG_MON_LOG("[dbg] swbp_match: calling callback cur=%p\n", current);
  // 第一次命中只通知上层停住，后续 continue 还是 step 由 resume_request 再决定。
  debug->callback(debug->type,
                  debug->addr,
                  debug->size,
                  debug->arg);
  DBG_MON_LOG("[dbg] swbp_match: callback done stopped_tcb=%p\n",
              g_arm_dbgmonitor_stopped_tcb);
  return true;
}

static bool arm_hwbreakpoint_hit(uint32_t pc, bool in_irq)
{
  FAR struct arm_debug_s *debug;
  FAR struct tcb_s *current;

  // 硬件断点首次命中也先建立 step-over 会话。
  // 区别只是后续跨越时它走 remove/add comparator，而不是恢复/重打 BKPT。
  debug = arm_find_breakpoint(pc);
  if (debug == NULL || debug->callback == NULL)
    {
      return false;
    }

  current = this_task();

  /* 非目标场景命中硬件断点：静默跨越（移除 comparator + hidden MONSTEP），
   * HALTED 后重新 add comparator，不上报给上层，不污染 T1 会话。 */
  if (arm_dbgmonitor_should_passthrough(current, in_irq))
    {
      (void)arm_breakpoint_remove((uintptr_t)debug->addr);
      g_arm_step_state.passthrough_addr =
        (uintptr_t)debug->addr & ~((uintptr_t)0x1);
      g_arm_step_state.passthrough_original_insn = 0;
      g_arm_step_state.passthrough_is_hwbp = true;
      arm_monstep_enable(true);
      g_arm_step_state.passthrough_active = true;
      return true;
    }

  /* 同软件断点：到这里只剩首次命中目标线程的情况。 */
  arm_breakpoint_step_begin(DEBUGPOINT_BREAKPOINT,
                            (uintptr_t)debug->addr,
                            current);

  debug->callback(debug->type,
                  debug->addr,
                  debug->size,
                  debug->arg);
  return true;
}

static bool arm_breakpoint_hit(uint32_t pc, uint32_t *current_pc,
                               bool in_irq)
{
  uint32_t swpc = pc;

  /* 这个目标上 BKPT 进入 DebugMonitor 时，PC 已经稳定指向 BKPT 本身。
   * 因此软件断点必须按当前 PC 精确匹配；不要再回退到 pc-2，
   * 否则相邻两个 16-bit Thumb 软件断点会存在误判风险。 */
  // 命中阶段先看软件断点第二次回来跨越，再看软件断点首次命中，最后看硬件断点。
  if (arm_swbreakpoint_resume_match(swpc, current_pc, in_irq))
    {
      DBG_MON_LOG("[dbg] bkpt: swbp_resume pc=%p swpc=%p\n",
                  (void *)(uintptr_t)pc, (void *)(uintptr_t)swpc);
      return true;
    }

  if (arm_swbreakpoint_match(swpc, current_pc, in_irq))
    {
      DBG_MON_LOG("[dbg] bkpt: swbp_first pc=%p swpc=%p\n",
                  (void *)(uintptr_t)pc, (void *)(uintptr_t)swpc);
      return true;
    }

  if (arm_hwbreakpoint_hit(pc, in_irq))
    {
      DBG_MON_LOG("[dbg] bkpt: hwbp pc=%p\n", (void *)(uintptr_t)pc);
      return true;
    }

  DBG_MON_LOG("[dbg] bkpt: no_match pc=%p swpc=%p dfsr_bkpt=1\n",
              (void *)(uintptr_t)pc,
              (void *)(uintptr_t)swpc);
  return false;
}

static bool arm_breakpoint_begin_at_pc(uint32_t pc, FAR struct tcb_s *owner)
{
  FAR struct arm_debug_s *debug;

  // 当前 PC 已经正好停在断点地址上时，恢复前先补建 step-over 会话。
  // 典型场景就是 A、B 都是断点，用户从 A step 到 B 后再次 step。
  debug = arm_find_swbreakpoint(pc);
  if (debug != NULL && debug->callback != NULL)
    {
      arm_breakpoint_step_begin(DEBUGPOINT_SWBREAKPOINT,
                                (uintptr_t)debug->addr,
                                owner);
      return true;
    }

  debug = arm_find_breakpoint(pc);
  if (debug != NULL && debug->callback != NULL)
    {
      arm_breakpoint_step_begin(DEBUGPOINT_BREAKPOINT,
                                (uintptr_t)debug->addr,
                                owner);
      return true;
    }

  return false;
}

static void arm_breakpoint_prepare_resume(FAR struct tcb_s *tcb)
{
  uint32_t *regs;
  int ret;

  // 恢复前这里只判断当前是否已经处在某个全局 breakpoint step-over 会话里。
  if (tcb == NULL)
    {
      return;
    }

  regs = tcb->xcp.regs;

  if (!g_arm_step_state.breakpoint_active && regs != NULL)
    {
      // 如果当前 PC 已经落在断点地址上，恢复前先补建会话，避免再次 step 先被同一断点拦住。
      (void)arm_breakpoint_begin_at_pc(regs[REG_PC], tcb);
    }

  if (!g_arm_step_state.breakpoint_active)
    {
      return;
    }

  /* 只有 step-over 会话的 owner（breakpoint_tcb）被切入时才 remove FPB / arm MONSTEP。
   * 若对非 owner 线程也执行，MONSTEP 会在 T2/T3 的第一条指令后立即触发 HALTED，
   * 被 "spurious step" 路径重新 add FPB，再对下一个切入线程重复，
   * 造成无限循环导致 step-over 永远无法完成。
   */
  if (g_arm_step_state.breakpoint_tcb != NULL &&
      g_arm_step_state.breakpoint_tcb != tcb)
    {
      return;
    }

  if (g_arm_step_state.breakpoint_type == DEBUGPOINT_BREAKPOINT &&
      !g_arm_step_state.breakpoint_step_armed)
    {
      // 硬件断点没有“再次执行到 BKPT 再回来”的第二次入口，
      // 所以必须在异常返回前就先 remove 用户自己的 comparator。
      (void)arm_breakpoint_remove(g_arm_step_state.breakpoint_addr);

      // 如果用户显式请求了 step，这里会转成 explicit step；否则只开 hidden step 跨过断点。
      (void)arm_breakpoint_step_arm_resume();
    }
  else if (g_arm_step_state.breakpoint_type == DEBUGPOINT_SWBREAKPOINT &&
           !g_arm_step_state.breakpoint_step_armed)
    {
      /* 软件断点的单步若被非 owner 线程偷跑消费，不需要先重打 BKPT 再让
       * owner 二次命中。保持原始指令不变，等 owner 真正被调度时重新 arm
       * MONSTEP，让它直接执行断点地址上的原始指令即可。这样 Debug Group
       * 线程不会在 owner 的 in-flight step-over 期间反复撞回同址 BKPT。 */
      ret = arm_breakpoint_step_arm_resume();
      if (ret < 0)
        {
          arm_dbgmonitor_step_disarm();
        }
    }
}

static enum arm_step_complete_result_e arm_breakpoint_step_complete(void)
{
  FAR struct arm_debug_s *debug;
  bool was_explicit;
  bool step_window_frozen;

  /* 在任何状态变更之前抓住 explicit_step_armed —— 这是判定"显式 step vs hidden step-over"
   * 的唯一依据。无论是否存在 step-over 会话（BA=F 时也可能是用户纯 step），
   * 都以这次 HALTED 入口的 explicit_step_armed 决定上报语义。
   */
  was_explicit = g_arm_step_state.explicit_step_armed;
  step_window_frozen = g_arm_step_state.explicit_step_window_frozen;

  if (!g_arm_step_state.breakpoint_active)
    {
      /* 没有 step-over 会话：MS 与 explicit_step_armed 的清理交给上层
       * （EXPLICIT 走 arm_dbgmonitor_step_disarm，HIDDEN 通常不可达，保守不动）。
       */
      DBG_MON_LOG("[dbg] step_complete: no_ba was_explicit=%d ewf=%d\n",
                  was_explicit, step_window_frozen);
      return was_explicit ? STEP_COMPLETE_EXPLICIT : STEP_COMPLETE_HIDDEN;
    }

  // 单步完成阶段统一负责恢复断点，再决定这次是否要向上层上报 step。
  if (g_arm_step_state.breakpoint_type == DEBUGPOINT_SWBREAKPOINT)
    {
      debug = arm_find_swbreakpoint(g_arm_step_state.breakpoint_addr);
      if (debug != NULL && !debug->patched)
        {
          // 软件断点跨越完成后，要把原地址重新 patch 回 BKPT，否则这个断点后面就丢了。
          *arm_swbreakpoint_ptr((uintptr_t)debug->addr) = ARM_THUMB_BREAKPOINT_INSN;
          arm_swbreakpoint_sync_cache((uintptr_t)debug->addr);
          debug->patched = true;
        }
    }
  else if (g_arm_step_state.breakpoint_type == DEBUGPOINT_BREAKPOINT)
    {
      debug = arm_find_breakpoint(g_arm_step_state.breakpoint_addr);
      if (debug != NULL)
        {
          (void)arm_breakpoint_add((uintptr_t)debug->addr); // 硬件断点这里是把之前临时关掉的 comparator 加回去。
        }
    }

  if (g_arm_step_state.breakpoint_step_armed || was_explicit)
    {
      /* 两种情况都要关 MONSTEP：
       *   1. 正常 step-over 路径：breakpoint_step_armed=true（由 arm_breakpoint_step_arm_resume 设置）。
       *   2. transfer_stop 路径：bsa=false，但 MONSTEP 由 arm_dbgmonitor_step_arm 开启，
       *      was_explicit=true。若不关，debug group 线程会被 MONSTEP 反复触发 HALTED 死循环。
       */
      arm_monstep_enable(false);
    }

  memset(&g_arm_step_state, 0, sizeof(g_arm_step_state));
  g_arm_step_state.explicit_step_window_frozen = step_window_frozen;
  g_arm_step_state.breakpoint_type = -1;

  return was_explicit ? STEP_COMPLETE_EXPLICIT : STEP_COMPLETE_HIDDEN;
}

/****************************************************************************
 * Name: arm_monstep_enable
 *
 * Description:
 *   Enable/disable single step.
 *
 * Input Parameters:
 *  enable - True: enable single step; False: disable single step.
 *
 * Returned Value:
 *  Zero on success; a negated errno value on failure
 *
 ****************************************************************************/

static int arm_monstep_enable(bool enable)
{
  if (enable)
    {
      modifyreg32(NVIC_DEMCR, 0, NVIC_DEMCR_MONSTEP);
    }
  else
    {
      modifyreg32(NVIC_DEMCR, NVIC_DEMCR_MONSTEP, 0);
    }

  return 0;
}

/****************************************************************************
 * Name: arm_steppoint_match
 *
 * Description:
 *   This function will be called when single step match.
 *
 ****************************************************************************/

static void arm_steppoint_match(void)
{
  uint32_t i;

  for (i = 0; i < ARM_DEBUG_MAX; i++)
    {
      if (g_arm_debug[i].type == DEBUGPOINT_STEPPOINT &&
          g_arm_debug[i].callback != NULL)
        {
          g_arm_debug[i].callback(g_arm_debug[i].type,
                                  g_arm_debug[i].addr,
                                  g_arm_debug[i].size,
                                  g_arm_debug[i].arg);
          break;
        }
    }
}

/****************************************************************************
 * Name: arm_dbgmonitor_suspend_current
 ****************************************************************************/

int arm_dbgmonitor_suspend_current(void)
{
  FAR struct tcb_s *rtcb;
  struct arm_dbgmonitor_global_op_s op;

  // 这个函数在 DebugMonitor 回调链里把“当前被调试线程”真正挂起来。
  DEBUGASSERT(up_interrupt_context());

  rtcb = this_task();
  DBG_MON_LOG("[dbg] suspend: rtcb=%p dbggrp=%p regs=%p\n",
              rtcb, g_arm_dbgmonitor_debug_group,
              rtcb ? rtcb->xcp.regs : NULL);
  if (g_arm_dbgmonitor_debug_group == NULL)
    {
      DBG_MON_LOG("[dbg] suspend: EINVAL debug_group==NULL\n");
      return -EINVAL;
    }

  if (rtcb == NULL || is_idle_task(rtcb) || rtcb->xcp.regs == NULL ||
      rtcb->group == NULL)
    {
      DBG_MON_LOG("[dbg] suspend: EINVAL bad rtcb\n");
      return -EINVAL;
    }

  if (rtcb->group->tg_pid == KERNEL_GROUP_ID)
    {
      DBG_MON_LOG("[dbg] suspend: EINVAL kernel group\n");
      return -EINVAL;
    }

  if (rtcb->group->tg_pid == g_arm_dbgmonitor_debug_group->tg_pid)
    {
      DBG_MON_LOG("[dbg] suspend: EINVAL is debug group pid=%d\n",
                  rtcb->group->tg_pid);
      return -EINVAL;
    }

  if (g_arm_dbgmonitor_stopped_tcb != NULL &&
      g_arm_dbgmonitor_stopped_tcb != rtcb)
    {
      DBG_MON_LOG("[dbg] suspend: EBUSY stopped=%p rtcb=%p\n",
                  g_arm_dbgmonitor_stopped_tcb, rtcb);
      return -EBUSY;
    }

  op.excluded_tcb = NULL;
  op.switch_needed = false;
  nxsched_foreach(arm_dbgmonitor_freeze_all_handler, &op);
  g_arm_dbgmonitor_stopped_tcb = rtcb;

  if (op.switch_needed)
    {
      //sys_call0(SYS_switch_context);
    }

  return OK;
}

/****************************************************************************
 * Name: arm_dbgmonitor_transfer_stop
 *
 * Description:
 *   将当前停止会话的单步目标从原始停止线程迁移到 new_pid 指定的线程。
 *   调用前必须已通过 up_debugpoint_add(DEBUGPOINT_STEPPOINT, ...) 注册
 *   步进回调（即 arm_has_steppoint() 返回 true）。
 *
 *   迁移完成后，new_pid 对应线程被解冻并等待被调度；arm_dbgmonitor_on_context_switch
 *   钩子在该线程首次运行时自动 arm MONSTEP。
 *   原始停止线程保持 DEBUG_FROZEN，等待后续 continue 时 thaw_all 统一解冻。
 *
 * Returned Value:
 *   OK on success; a negated errno value on failure.
 *   -EINVAL  参数不合法，或目标线程就是当前停止线程（应走普通 step 路径），
 *            或 STEPPOINT 回调尚未注册。
 *   -ENOENT  当前没有处于停止状态的线程。
 *   -ESRCH   new_pid 对应的 TCB 不存在。
 *
 ****************************************************************************/

int arm_dbgmonitor_transfer_stop(pid_t new_pid)
{
  FAR struct tcb_s *new_tcb;
  irqstate_t flags;

  if (new_pid < 0)
    {
      return -EINVAL;
    }

  if (!arm_has_steppoint())
    {
      return -EINVAL;
    }

  flags = enter_critical_section();

  if (g_arm_dbgmonitor_stopped_tcb == NULL)
    {
      leave_critical_section(flags);
      return -ENOENT;
    }

  if (g_arm_dbgmonitor_stopped_tcb->pid == new_pid)
    {
      /* 目标就是当前停止线程，应走普通 single_step 路径，不需要迁移。 */
      leave_critical_section(flags);
      return -EINVAL;
    }

  new_tcb = nxsched_get_tcb(new_pid);
  if (new_tcb == NULL)
    {
      leave_critical_section(flags);
      return -ESRCH;
    }

  if (new_tcb->task_state != TSTATE_TASK_DEBUG_FROZEN)
    {
      /* 线程仍阻塞在等待对象上（nxsched_freeze_thread 仅设了 DEBUG_HOLD 标志，
       * 未迁移到 TSTATE_TASK_DEBUG_FROZEN），无法单步。 */
      leave_critical_section(flags);
      return -ENOTSUP;
    }

  /* 迁移停止目标：
   *   - 旧线程保持 FROZEN（continue 时 thaw_all 会统一解冻）。
   *   - 新线程解冻，等待被调度；on_context_switch 钩子负责 arm MONSTEP。
   */

  g_arm_dbgmonitor_stopped_tcb = new_tcb;
  g_arm_step_state.explicit_step_requested = true;
  g_arm_step_state.explicit_step_armed = false;

  nxsched_thaw_thread(new_tcb);

  leave_critical_section(flags);
  return OK;
}

/****************************************************************************
 * Name: arm_dbgmonitor_resume
 ****************************************************************************/

int arm_dbgmonitor_resume_request(pid_t pid, bool single_step)
{
  FAR struct tcb_s *ctcb;
  FAR struct tcb_s *rtcb;
  irqstate_t flags;
  bool switch_needed;
  int ret;

  // 这个函数是“恢复停止线程”的总入口，只记录 continue/step 请求并恢复目标线程。
  flags = enter_critical_section();
  ctcb = this_task();
  rtcb = g_arm_dbgmonitor_stopped_tcb;
  if (ctcb == NULL || rtcb == NULL)
    {
      ret = rtcb == NULL ? -ENOENT : -EINVAL;
      goto out;
    }

  if (pid != INVALID_PROCESS_ID && rtcb->pid != pid)
    {
      ret = -EINVAL;
      goto out;
    }

  if (rtcb->task_state != TSTATE_TASK_DEBUG_FROZEN)
    {
      ret = -EINVAL;
      goto out;
    }

  if (single_step)
    {
      if (!arm_has_steppoint())
        {
          ret = -EINVAL; // step 结果最终还要靠 STEPPOINT callback 上报。
          goto out;
        }

      g_arm_step_state.explicit_step_requested = true; // 这里只记请求，不在这里直接 arm MONSTEP。
      g_arm_step_state.explicit_step_armed = false;
    }
  else
    {
      arm_dbgmonitor_step_disarm(); // continue 说明旧的 pending/armed step 状态都该清掉了。
    }

  switch_needed = nxsched_thaw_thread(rtcb);

  if (!single_step)
    {
      struct arm_dbgmonitor_global_op_s op;

      op.excluded_tcb = rtcb;
      op.switch_needed = false;
      nxsched_foreach(arm_dbgmonitor_thaw_all_handler, &op);
      switch_needed |= op.switch_needed;
      g_arm_dbgmonitor_stopped_tcb = NULL;
    }

  rtcb = NULL;

  if (switch_needed)
    {
      up_switch_context(this_task(), ctcb);
    }

  ret = OK;
out:
  leave_critical_section(flags);
  return ret;
}


void arm_dbgmonitor_on_context_switch(FAR struct tcb_s *tcb)
{
  if (tcb == NULL)
    {
      return;
    }

  /* 只在有活跃步进状态时打印，避免单纯 stopped 等待时刷屏 */

  if (g_arm_step_state.explicit_step_requested ||
      g_arm_step_state.explicit_step_armed)
    {
      DBG_MON_LOG("[dbg] ctx_sw: tid=%d esr=%d esa=%d ewf=%d ba=%d btcb=%p stopped=%p\n",
                  tcb->pid,
                  g_arm_step_state.explicit_step_requested,
                  g_arm_step_state.explicit_step_armed,
                  g_arm_step_state.explicit_step_window_frozen,
                  g_arm_step_state.breakpoint_active,
                  g_arm_step_state.breakpoint_tcb,
                  g_arm_dbgmonitor_stopped_tcb);
    }

  if (!g_arm_step_state.explicit_step_window_frozen &&
      g_arm_step_state.explicit_step_requested &&
      g_arm_dbgmonitor_stopped_tcb != NULL &&
      g_arm_dbgmonitor_stopped_tcb == tcb)
    {
      arm_dbgmonitor_step_window_freeze_debug_group();
    }

  arm_breakpoint_prepare_resume(tcb); // 先让 breakpoint step-over 逻辑判断是否要接管。

  // 只有被调试的目标线程才能开启 MONSTEP，防止 Debug Group 等非目标线程
  // 被调度时提前消费单步事件，导致目标线程步进丢失。
  //
  // transfer_stop 场景：stopped_tcb 已被切到 tcb（新目标），但 breakpoint_active
  // 仍为 true（原停止线程的断点 step-over 会话尚未清理）。此时 tcb != breakpoint_tcb，
  // breakpoint_prepare_resume 对 tcb 不做任何处理，必须在这里直接 arm MONSTEP。
  if (g_arm_step_state.explicit_step_requested &&
      g_arm_dbgmonitor_stopped_tcb == tcb &&
      (!g_arm_step_state.breakpoint_active ||
       g_arm_step_state.breakpoint_tcb != tcb))
    {
      DBG_MON_LOG("[dbg] on_ctx_sw: arm step for tid=%d ba=%d btcb=%p\n",
                  tcb->pid,
                  g_arm_step_state.breakpoint_active,
                  g_arm_step_state.breakpoint_tcb);
      (void)arm_dbgmonitor_step_arm();
    }
  else if (!g_arm_step_state.breakpoint_active &&
           g_arm_step_state.explicit_step_requested &&
           g_arm_dbgmonitor_stopped_tcb == NULL)
    {
      (void)arm_dbgmonitor_step_arm();
    }

  /* I-11 增强：interrupt 重投递钩子。
   *
   * 调度即将切到一个合法用户线程时，重新 pend 一次 DemMon，确保 Branch D
   * 在该线程的第一条指令前命中 GDB 异步 interrupt（Ctrl-C）。
   *
   * 解决的问题：arm_dbgmonitor_request_interrupt() 第一次 set MONPEND 时，
   * CPU 可能恰好在 IRQ / Kernel / DebugGroup 上下文，硬件 take 后 Branch D
   * 守卫不命中，flag 保留但 MONPEND 已被硬件清零；如果用户线程一直纯 CPU
   * 不撞断点，就再也无法触发新一次 DemMon。这里在每次调度尾部主动补发，
   * 把"什么时候投递"从随机变成确定（≤ 一个 SysTick）。
   *
   * 守卫与 Branch D 同：incoming tcb 必须是非 idle / 非 KernelGroup /
   * 非 DebugGroup 的合法用户线程；并且当前不在 step-over / passthrough /
   * stopped 状态（避免与状态机叠加）。
   *
   * 不会饿死调度器：此函数运行在 IRQ 上下文（arm_doirq 末尾），DemMon
   * 优先级 16 < 当前 IRQ，pend 后要等异常返回到 thread mode 才投递，
   * 不会抢占 PendSV/SysTick。
   */

  if (g_arm_dbgmonitor_interrupt_pending &&
      g_arm_dbgmonitor_stopped_tcb == NULL &&
      !g_arm_step_state.passthrough_active &&
      !g_arm_step_state.breakpoint_active &&
      !g_arm_step_state.explicit_step_armed &&
      !g_arm_step_state.explicit_step_requested &&
      !is_idle_task(tcb) && tcb->group != NULL &&
      tcb->group->tg_pid != KERNEL_GROUP_ID &&
      (g_arm_dbgmonitor_debug_group == NULL ||
       tcb->group != g_arm_dbgmonitor_debug_group))
    {
      putreg32(getreg32(NVIC_DEMCR) | NVIC_DEMCR_MONPEND, NVIC_DEMCR);
    }
}

/****************************************************************************
 * Name: arm_dbgmonitor_get_context
 ****************************************************************************/

FAR void *arm_dbgmonitor_get_context(void)
{
  return g_arm_dbgmonitor_context[this_cpu()];
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: up_debugpoint_add
 *
 * Description:
 *   Add a debugpoint.
 *
 * Input Parameters:
 *   type     - The debugpoint type. optional value:
 *              DEBUGPOINT_WATCHPOINT_RO - Read only watchpoint.
 *              DEBUGPOINT_WATCHPOINT_WO - Write only watchpoint.
 *              DEBUGPOINT_WATCHPOINT_RW - Read and write watchpoint.
 *              DEBUGPOINT_BREAKPOINT    - Hardware breakpoint.
 *              DEBUGPOINT_STEPPOINT     - Single step.
 *              DEBUGPOINT_SWBREAKPOINT  - Software breakpoint.
 *   addr     - The address to be debugged.
 *   size     - The watchpoint size. only for watchpoint.
 *   callback - The callback function when debugpoint triggered.
 *              if NULL, the debugpoint will be removed.
 *   arg      - The argument of callback function.
 *
 * Returned Value:
 *  Zero on success; a negated errno value on failure
 *
 ****************************************************************************/

int up_debugpoint_add(int type, void *addr, size_t size,
                      debug_callback_t callback, void *arg)
{
  uint16_t original_insn = 0;
  bool patched = false;
  uint32_t i;
  uint32_t slot;
  int ret = -EINVAL;
  int en_ret;

  en_ret = arm_dbgmonitor_ensure_enabled();
  if (en_ret < 0)
    {
      return en_ret;
    }


  // 这里管理的是“用户可见”的 debugpoint 注册表。
  // 当前实现不会额外预留内部专用硬件断点槽位，硬件断点 step-over 直接复用用户自己的 comparator。
  if (type == DEBUGPOINT_SWBREAKPOINT && size == 0)
    {
      size = sizeof(uint16_t);
    }

  if (type == DEBUGPOINT_BREAKPOINT || type == DEBUGPOINT_SWBREAKPOINT)
    {
      addr = (void *)((uintptr_t)addr & ~0x1);
    }

  /* 硬件断点 size 统一归一化为 sizeof(uint16_t)，与软件断点保持一致。
   * GDB 传来的 Thumb kind（2 或 4）对 FPB 没有实际意义，统一为 2
   * 可确保 arm_find_breakpoint（搜索时也用 sizeof(uint16_t)）能正确匹配。 */
  if (type == DEBUGPOINT_BREAKPOINT)
    {
      size = sizeof(uint16_t);
    }

  /* 拒绝同地址混用软/硬件断点。
   *
   * 原因：软件断点是把内存改成 BKPT；硬件断点是 FPB comparator。
   * 如果同址同时存在两者，step-over 路径只会撤掉其中一种（按命中
   * 时分类走 SWBP 或 HWBP 分支），另一种仍然会触发 BKPT 异常并被
   * arm_swbreakpoint_resume_match 反复"识别为目标本会话"，导致
   * 单步永远跨不过去（死循环）。
   */
  if (type == DEBUGPOINT_BREAKPOINT || type == DEBUGPOINT_SWBREAKPOINT)
    {
      int conflict_type = (type == DEBUGPOINT_BREAKPOINT) ?
                          DEBUGPOINT_SWBREAKPOINT : DEBUGPOINT_BREAKPOINT;

      for (i = 0; i < ARM_DEBUG_MAX; i++)
        {
          if (g_arm_debug[i].type == conflict_type &&
              g_arm_debug[i].addr == addr)
            {
              return -EBUSY;
            }
        }
    }

  for (i = 0; i < ARM_DEBUG_MAX; i++)
    {
      if (g_arm_debug[i].type == type &&
          g_arm_debug[i].size == size &&
          g_arm_debug[i].addr == addr)
        {
          if (type == DEBUGPOINT_SWBREAKPOINT && !g_arm_debug[i].patched)
            {
              ret = arm_swbreakpoint_add((uintptr_t)addr,
                                         &g_arm_debug[i].original_insn);
              if (ret < 0)
                {
                  return ret;
                }

              g_arm_debug[i].patched = true;
            }

          return 0;
        }
    }

  if (type == DEBUGPOINT_SWBREAKPOINT && size != sizeof(uint16_t))
    {
      return -ENOTSUP;
    }

  if (type == DEBUGPOINT_SWBREAKPOINT)
    {
      uint32_t sw_count = 0;

      for (i = 0; i < ARM_DEBUG_MAX; i++)
        {
          if (g_arm_debug[i].type == DEBUGPOINT_SWBREAKPOINT)
            {
              sw_count++;
            }
        }

      if (sw_count >= ARM_SWBREAK_MAX)
        {
          return -ENOSPC;
        }
    }

  for (slot = 0; slot < ARM_DEBUG_MAX; slot++)
    {
      if (g_arm_debug[slot].type == DEBUGPOINT_NONE)
        {
          break;
        }
    }

  if (slot >= ARM_DEBUG_MAX)
    {
      return -ENOSPC;
    }

  if (type == DEBUGPOINT_BREAKPOINT)
    {
      ret = arm_breakpoint_add((uintptr_t)addr); // 这里直接消耗一个真实的 FPB comparator，失败必须原样返回。
    }
  else if (type == DEBUGPOINT_SWBREAKPOINT)
    {
      ret = arm_swbreakpoint_add((uintptr_t)addr, &original_insn);
      patched = ret >= 0;
    }
  else if (type == DEBUGPOINT_WATCHPOINT_RO ||
           type == DEBUGPOINT_WATCHPOINT_WO ||
           type == DEBUGPOINT_WATCHPOINT_RW)
    {
      ret = arm_watchpoint_add(type, (uintptr_t)addr, size);
    }
  else if (type == DEBUGPOINT_STEPPOINT)
    {
      ret = 0;
    }

  if (ret < 0)
    {
      return ret;
    }

  g_arm_debug[slot].type = type;
  g_arm_debug[slot].addr = addr;
  g_arm_debug[slot].size = size;
  g_arm_debug[slot].callback = callback;
  g_arm_debug[slot].arg = arg;
  g_arm_debug[slot].original_insn = original_insn;
  g_arm_debug[slot].patched = patched;
  return ret;
}

/****************************************************************************
 * Name: up_debugpoint_remove
 *
 * Description:
 *   Remove a debugpoint.
 *
 * Input Parameters:
 *   type     - The debugpoint type. optional value:
 *              DEBUGPOINT_WATCHPOINT_RO - Read only watchpoint.
 *              DEBUGPOINT_WATCHPOINT_WO - Write only watchpoint.
 *              DEBUGPOINT_WATCHPOINT_RW - Read and write watchpoint.
 *              DEBUGPOINT_BREAKPOINT    - Hardware breakpoint.
 *              DEBUGPOINT_STEPPOINT     - Single step.
 *              DEBUGPOINT_SWBREAKPOINT  - Software breakpoint.
 *   addr     - The address to be debugged.
 *   size     - The watchpoint size. only for watchpoint.
 *
 * Returned Value:
 *  Zero on success; a negated errno value on failure
 *
 ****************************************************************************/

int up_debugpoint_remove(int type, void *addr, size_t size)
{
  struct arm_debug_s *debug = NULL;
  int ret = -EINVAL;

  uint32_t i;

  // remove 也是先在软件登记表里找到对应项，再去做底层 FPB / DWT / BKPT 的实际撤销动作。
  if (type == DEBUGPOINT_SWBREAKPOINT && size == 0)
    {
      size = sizeof(uint16_t);
    }

  if (type == DEBUGPOINT_BREAKPOINT || type == DEBUGPOINT_SWBREAKPOINT)
    {
      addr = (void *)((uintptr_t)addr & ~0x1);
    }

  if (type == DEBUGPOINT_BREAKPOINT)
    {
      size = sizeof(uint16_t);
    }

  for (i = 0; i < ARM_DEBUG_MAX; i++)
    {
      if (g_arm_debug[i].type == type &&
          g_arm_debug[i].size == size &&
          g_arm_debug[i].addr == addr)
        {
          debug = &g_arm_debug[i];
          break;
        }
    }

  if (debug == NULL)
    {
      return -EINVAL;
    }

  if (type == DEBUGPOINT_BREAKPOINT)
    {
      /* 顺序很关键：先清 step-over 状态机，再撤 comparator。
       *
       * 原因：如果此 hwbp 当前正处于 step-over 会话中，
       * arm_breakpoint_prepare_resume 已经把 comparator 临时撤掉了；
       * 后续 HALTED 走 arm_breakpoint_step_complete 会无条件 add 回去。
       * 必须**先**抹掉会话状态，否则 step_complete 会把用户已删的
       * 硬件断点偷偷复活；并且此时 arm_breakpoint_remove 也会因
       * comparator 不在位而返回 -EINVAL，但这不是错误。 */
      arm_breakpoint_step_remove_state(type, (uintptr_t)addr);
      ret = arm_breakpoint_remove((uintptr_t)addr);
      if (ret == -EINVAL)
        {
          /* comparator 已不在位（被 step-over 临时撤掉，或本就没装上）：
           * step state 已清，登记表 slot 也即将 memset，视为成功。 */
          ret = 0;
        }
    }
  else if (type == DEBUGPOINT_SWBREAKPOINT)
    {
      ret = 0;
      if (debug->patched)
        {
          ret = arm_swbreakpoint_remove((uintptr_t)addr,
                                        debug->original_insn);
        }

      if (ret >= 0)
        {
          arm_breakpoint_step_remove_state(type, (uintptr_t)addr); // 既然用户已经删除，就不允许旧会话后面再重打 BKPT。
        }
    }
  else if (type == DEBUGPOINT_WATCHPOINT_RO ||
           type == DEBUGPOINT_WATCHPOINT_WO ||
           type == DEBUGPOINT_WATCHPOINT_RW)
    {
      ret = arm_watchpoint_remove(type, (uintptr_t)addr, size);
    }
  else if (type == DEBUGPOINT_STEPPOINT)
    {
      arm_dbgmonitor_step_disarm();
      ret = 0;
    }

  if (ret < 0)
    {
      return ret;
    }

  memset(debug, 0, sizeof(*debug));
  return ret;
}

/****************************************************************************
 * Name: arm_enable_dbgmonitor
 *
 * Description:
 *   This function enables the debug monitor exception.
 *
 ****************************************************************************/

int arm_enable_dbgmonitor(void)
{
  int ret = arm_dbgmonitor_ensure_enabled();

  return (ret == -EBUSY) ? OK : ret;
}

/****************************************************************************
 * Name: arm_dbgmonitor
 *
 * Description:
 *   This is Debug Monitor exception handler.  This function is entered when
 *   the processor enters debug mode.  The debug monitor handler will handle
 *   debug events, and resume execution.
 *
 ****************************************************************************/

int arm_dbgmonitor(int irq, void *context, void *arg)
{
  uint32_t dfsr = getreg32(NVIC_DFAULTS);
  uint32_t *regs = (uint32_t *)context;
  bool in_irq = arm_dbgmonitor_in_irq_context(regs);

  putreg32(dfsr, NVIC_DFAULTS);

  g_arm_dbgmonitor_context[this_cpu()] = context;

  DBG_MON_LOG(
      "[dbg] dbgmon: dfsr=0x%08lx pc=%p in_irq=%d cur=%p stopped=%p ba=%d bsa=%d pa=%d\n",
      (unsigned long)dfsr,
      regs != NULL ? (void *)(uintptr_t)regs[REG_PC] : NULL,
      in_irq,
      this_task(),
      g_arm_dbgmonitor_stopped_tcb,
      g_arm_step_state.breakpoint_active,
      g_arm_step_state.breakpoint_step_armed,
      g_arm_step_state.passthrough_active);

  // DebugMonitor 整体分三段：HALTED 收尾、BKPT 断点命中、DWTTRAP 观察点命中。
  if ((dfsr & NVIC_DFAULTS_HALTED) != 0)
    {
      FAR struct tcb_s *current = this_task();

      DBG_MON_LOG("[dbg] HALTED: cur=%p pid=%d pa=%d ba=%d bsa=%d esr=%d esa=%d ewf=%d stopped=%p\n",
                  current, current ? current->pid : -1,
                  g_arm_step_state.passthrough_active,
                  g_arm_step_state.breakpoint_active,
                  g_arm_step_state.breakpoint_step_armed,
                  g_arm_step_state.explicit_step_requested,
                  g_arm_step_state.explicit_step_armed,
                  g_arm_step_state.explicit_step_window_frozen,
                  g_arm_dbgmonitor_stopped_tcb);

      if (g_arm_step_state.passthrough_active)
        {
          /* passthrough 收尾的不变式：无论这次 HALTED 是不是 passthrough
           * 所有者本身触发的（也可能是 IRQ 偷跑了一条原始指令），
           * 都必须把 BKPT/comparator 重新 patch 回去 —— 因为只要地址
           * 没有断点，所有者下次根本无法重新进入 passthrough。
           * 所有者真正跨越成功的检查不需要：所有者的 PC 仍然停在断点
           * 地址，下次被调度时会再次撞 BKPT，自然重做 passthrough。 */
          if (g_arm_step_state.passthrough_is_hwbp)
            {
              /* 硬件断点：重新 add comparator */
              FAR struct arm_debug_s *ptdebug_hw =
                arm_find_breakpoint(g_arm_step_state.passthrough_addr);
              if (ptdebug_hw != NULL)
                {
                  (void)arm_breakpoint_add((uintptr_t)ptdebug_hw->addr);
                }
            }
          else
            {
              /* 软件断点：重新 patch BKPT。注意：original_insn 在 add 阶段
               * 已经写入登记表，passthrough 路径**绝不**回写登记表，
               * 否则会污染目标线程的断点。
               */
              FAR struct arm_debug_s *ptdebug =
                arm_find_swbreakpoint(g_arm_step_state.passthrough_addr);
              if (ptdebug != NULL && !ptdebug->patched)
                {
                  *arm_swbreakpoint_ptr((uintptr_t)ptdebug->addr) =
                    ARM_THUMB_BREAKPOINT_INSN;
                  arm_swbreakpoint_sync_cache((uintptr_t)ptdebug->addr);
                  ptdebug->patched = true;
                }
            }

          /* 只有在没有并发的 breakpoint step-over 仍在等待 MON_STEP 时
           * 才能关 MON_STEP；否则会偷走 T1 的单步导致 T1 跨越失败。
           */
          if (!(g_arm_step_state.breakpoint_active &&
                g_arm_step_state.breakpoint_step_armed))
            {
              arm_monstep_enable(false);
            }

          g_arm_step_state.passthrough_active = false;
        }
      else if (g_arm_step_state.breakpoint_active &&
               g_arm_step_state.breakpoint_step_armed &&
               (in_irq ||
                (g_arm_step_state.breakpoint_tcb != NULL &&
                 g_arm_step_state.breakpoint_tcb != current)))
        {
          /* 虚假 step 完成：MON_STEP 触发时当前不是会话的目标线程，
           * 或者 CPU 还在 IRQ 上下文。这意味着 T1 的"下一条指令"被
           * 别人偷跑了。处理方式：把 BKPT/comparator 重新 patch 回去，
           * 关 MON_STEP，但保留 step-over 会话本身（breakpoint_active /
           * explicit_step_armed 不动）。等 owner 真正被调度回来时，
           * arm_breakpoint_prepare_resume() 会重新 arm MONSTEP：
           * - hwbp: comparator 仍保持移除状态，owner 单步完成后再统一 add 回去。
           * - swbp: 保持原始指令不重打 BKPT，owner 直接单步执行原始指令，
           *         完成后再由 arm_breakpoint_step_complete() 统一 patch 回去。
           */
          if (g_arm_step_state.breakpoint_type == DEBUGPOINT_SWBREAKPOINT)
            {
              /* 软件断点的 spurious-step 不要立刻重打 BKPT。
               * 否则 Debug Group / 非 owner 线程会继续反复撞同址 BKPT，
               * 干扰 owner 的 in-flight step-over。 */
            }
          else if (g_arm_step_state.breakpoint_type == DEBUGPOINT_BREAKPOINT)
            {
              /* 硬件断点的 spurious-step 不要立刻 add 回 comparator。
               * 这里的 HALTED 说明 owner 的单步被非 owner 线程（典型是
               * Debug Group 线程）偷跑消费了；如果此时把 FPB 立刻加回，
               * 非 owner 线程会继续反复命中同一个 hwbp，持续扰乱 owner
               * 的 step-over。保留 comparator 为“已移除”状态，等 owner
               * 下一次真正被调度时由 arm_breakpoint_prepare_resume() 重新
               * arm MONSTEP；等 owner 的 HALTED 正常收尾时，再由
               * arm_breakpoint_step_complete() 统一 add 回去。 */
            }

          arm_monstep_enable(false);
          g_arm_step_state.breakpoint_step_armed = false;
        }
      else
        {
          /* 真 step-over 完成路径。step_complete 内部已经完成 repatch /
           * comparator add-back / 关 MS / memset；这里只根据语义分流上报。
           * 注意：不能再读 g_arm_step_state.explicit_step_armed —— 已被 memset 清零，
           * 改由返回的枚举传达"这是不是用户显式 step"（参见 D-12 / I-5）。
           */
          switch (arm_breakpoint_step_complete())
            {
              case STEP_COMPLETE_EXPLICIT:
                arm_dbgmonitor_step_disarm(); // 用户显式请求的 step，要向上层报告 step stop。
                arm_steppoint_match();
                break;

              case STEP_COMPLETE_HIDDEN:
                if (arm_has_steppoint())
                  {
                    arm_steppoint_match(); // 上层注册了 STEPPOINT slot：兼容地把 step 事件透出去。
                  }
                break;

              case STEP_COMPLETE_NONE:
              default:
                break;
            }
        }
    }

  if ((dfsr & NVIC_DFAULTS_BKPT) != 0)
    {
      if (!arm_breakpoint_hit(regs[REG_PC], &regs[REG_PC], in_irq))
        {
          arm_breakpoint_match(regs[REG_PC]); // 如果不是我们这套 step-over 路径，就退回普通 breakpoint match。
        }
    }

  if ((dfsr & NVIC_DFAULTS_DWTTRAP) != 0)
    {
      arm_watchpoint_match();
    }

  /* Branch D: GDB 异步 interrupt（Ctrl-C）。
   *
   * 必须放在所有真实 debug 事件之后：如果同一次 DemMon 同时携带 HALTED/
   * BKPT/DWTTRAP，先把真实事件报告完，本次保留 flag 不消费，避免双 stop
   * 与状态机冲突。命中条件（不变式 I-11）：
   *   - !in_irq                  当前不在异常上下文（thread mode）
   *   - 没有线程正停在 stop sem  避免与已 stopped 的会话叠加
   *   - 没有 step-over 会话      避免破坏 hidden/explicit step 收尾
   *   - 当前线程不是 idle / KernelGroup / DebugGroup
   *
   * Branch D 内**不**重 pend MONPEND（DemMon 优先级 16 > PendSV/SysTick
   * 的 0xFF，在 IRQ 路径紧密重 pend 会饿死调度器）。补发动作由
   * arm_dbgmonitor_on_context_switch() 在调度尾部完成：那里 pend 之后会
   * 通过异常返回到 thread mode 才投递，不会抢占 PendSV/SysTick。
   */

  if (g_arm_dbgmonitor_interrupt_pending && !in_irq &&
      g_arm_dbgmonitor_stopped_tcb == NULL &&
      !g_arm_step_state.passthrough_active &&
      !g_arm_step_state.breakpoint_active &&
      !g_arm_step_state.explicit_step_armed &&
      !g_arm_step_state.explicit_step_requested)
    {
      FAR struct tcb_s *current = this_task();

      if (current != NULL && !is_idle_task(current) &&
          current->xcp.regs != NULL && current->group != NULL &&
          current->group->tg_pid != KERNEL_GROUP_ID &&
          (g_arm_dbgmonitor_debug_group == NULL ||
           current->group != g_arm_dbgmonitor_debug_group))
        {
          arm_interrupt_callback_t cb = g_arm_dbgmonitor_interrupt_cb;
          FAR void *cb_arg = g_arm_dbgmonitor_interrupt_arg;

          g_arm_dbgmonitor_interrupt_pending = false;
          if (cb != NULL)
            {
              cb(cb_arg);
            }
        }
    }

  return OK;
}
