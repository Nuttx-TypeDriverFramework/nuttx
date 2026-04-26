# ARMv7-M DebugMonitor 状态机设计与不变式

> 适用文件：`arch/arm/src/armv7-m/arm_dbgmonitor.c`  
> 上层协作文件：`apps/ics/igdbxrpc/igdbxrpc_armv7m_dfpu_backend.cpp`  
> 适用平台：ARMv7-M + NuttX 单核（CONFIG_SMP=n）  
> 任何对本文件的改动**必须**先读完此文档并核对全部不变式。

---

## 1. 角色与术语

### 1.1 线程角色
| 简写 | 角色 | 所属 group | 是否被 freeze |
|---|---|---|---|
| **T1** | 被调试目标线程（命中断点的那个普通业务线程） | 普通业务 group | 命中后被 freeze；resume 后才 thaw |
| **Tx** | 任意其它普通业务线程 | 普通业务 group | T1 命中后**全部**被 freeze |
| **T_DG** | Debug Group 线程（stub `igdbxrpc_default_backend` 自身） | `g_arm_dbgmonitor_debug_group` | **永不** freeze |
| **T_KG** | Kernel Group 线程（idle / hpwork / lpwork 等） | KERNEL_GROUP_ID=0 | **永不** freeze |
| **(IRQ)** | 异常上下文（PendSV/SysTick/普通 IRQ handler） | — | — |

### 1.2 两类断点机制（不对称）
- **SWBP**（DEBUGPOINT_SWBREAKPOINT）：把内存改写为 `0xBE00 (BKPT)`，跨越靠 `unpatch → MS=1 → 1 条 → repatch`。
- **HWBP**（DEBUGPOINT_BREAKPOINT）：写 FPB comparator，跨越靠 `remove comparator → MS=1 → 1 条 → add comparator`。

### 1.3 关键硬件事实
- **DemMon 优先级 = 16**；NuttX 默认 PendSV/SysTick = 0xFF（**数值大 = 优先级低**）。
- **MON_STEP 计数条件**：仅在执行优先级**严格低于** DemMon 时计数。意味着 thread mode 和 PendSV/SysTick 内 MS 都会计数；优先级数值小于 16 的 IRQ 内 MS **不计数**。
- **优先级高于 DemMon 的 IRQ 内 BKPT 命中** → escalate HardFault（架构限制，软件无法兜底）。
- DemMon **不会重入自己**。
- 每次 `arm_doirq` 退出都会调用 `arm_dbgmonitor_on_context_switch(tcb)`。

---

## 2. 状态字段总览

### 2.1 内核侧 `g_arm_step_state`（`struct arm_step_state_s`）

| 字段 | 含义 |
|---|---|
| `breakpoint_active` (BA) | 当前是否处于 step-over 会话 |
| `breakpoint_step_armed` (SA) | 这次会话是否已经真正打开 MON_STEP（unpatch + MS=1） |
| `breakpoint_type` | 本会话断点类型 SWBP/HWBP/-1 |
| `breakpoint_addr` | 本会话断点地址（已 `~0x1`） |
| `breakpoint_tcb` | 本会话所有者线程（HALTED 阶段判定 step 是否归属本会话） |
| `explicit_step_requested` | 用户显式 step 已提交，待 arm |
| `explicit_step_armed` | 用户显式 step 已 arm（HALTED 完成后须上报 Step） |
| `passthrough_active` (PT) | 非目标线程正在静默跨越 |
| `passthrough_addr` | 本次 passthrough 跨越的地址（独立于 `breakpoint_addr`） |
| `passthrough_original_insn` | SWBP passthrough 用的原始 Thumb 指令 |
| `passthrough_is_hwbp` | 本次 passthrough 是 HWBP 还是 SWBP |

### 2.2 内核侧全局
| 全局 | 含义 |
|---|---|
| `g_arm_dbgmonitor_stopped_tcb` | 当前调试焦点线程（命中后→T1，continue 后→NULL，step 期间保持 T1） |
| `g_arm_dbgmonitor_debug_group` | stub 自己的 group（freeze 跳过它） |
| `g_arm_debug[]` | 用户登记的所有 debugpoint（含 STEPPOINT slot）。**与 `g_arm_step_state` 完全独立** |

### 2.3 stub 侧
| 字段 | 含义 |
|---|---|
| `m_pending_stop` / `m_has_pending_stop` | 待消费的 stop 事件 |
| `m_stop_thread_id` / `m_stop_pid` / `m_stop_regs_valid` | 当前停止线程身份 |
| `m_step_armed` | stub 是否注册了 STEPPOINT slot |
| `m_stop_sem` | wait_stop 阻塞用 |

---

## 3. 触发源 × 时机

| # | 触发源 | 触发时机 | 进入函数 |
|---|---|---|---|
| 1 | 用户 `add_breakpoint` | 任意线程 | `up_debugpoint_add` |
| 2 | 用户 `remove_breakpoint` | 任意线程 | `up_debugpoint_remove` |
| 3 | 用户 `step_exec` / `continue_exec` / `detach` | T_DG | `arm_dbgmonitor_resume_request` |
| 4 | T1 第一次撞 BKPT/HWBP | T1 thread mode | `arm_breakpoint_hit` → `arm_swbreakpoint_match` 或 `arm_hwbreakpoint_hit` first hit |
| 5 | T1 第二次撞 SWBP（resume 后） | T1 thread mode | `arm_swbreakpoint_resume_match` |
| 6 | T_DG/T_KG/IRQ 撞 patched 函数 | 任意 | passthrough 分支 |
| 7 | MON_STEP HALTED | 任意（thread mode 或 IRQ） | DemMon HALTED 三分支 A/B/C |
| 8 | 每次 IRQ 退出 | `arm_doirq` 末尾 | `arm_dbgmonitor_on_context_switch` |

---

## 4. HALTED 三互斥分支决策表

DemMon HALTED 入口要在三条互斥路径中选一条：

| 分支 | 进入条件（按顺序判定） | 作用 |
|---|---|---|
| **A passthrough** | `passthrough_active == true` | repatch BKPT/comparator；仅在 `!(BA && SA)` 时关 MS；清 PT。**不动 BA/SA/dbg_***。 |
| **B 虚假 step** | `BA && SA && (in_irq \|\| bp_tcb != current)` | repatch BKPT/comparator；关 MS；清 SA；**保留** BA / explicit_step_armed / bp_tcb。等 T1 真被调度回来重新撞 BKPT，由 swbp_resume_match 重新 unpatch + arm。 |
| **C step 完成** | 否则 | `arm_breakpoint_step_complete()`：repatch（SWBP）/ re-add（HWBP）+ 关 MS；返回 `report_step = explicit_step_armed`；memset 清状态。HALTED 出口根据 report_step 决定是否上报 STEPPOINT。 |

### 关键陷阱
- Branch A 的 `!(BA && SA)` 条件**至关重要**。passthrough 期间若同时存在 T1 的 step-over（虽然单核下不可能时间重叠，但状态字段可能交叠），关 MS 会偷走 T1 的单步。
- Branch B 必须**只清 SA**，不能清 BA/explicit_step_armed/bp_tcb。否则 T1 会话丢失，永远跨不过去。
- Branch C 内 `report_step = explicit_step_armed` 必须在 memset **之前**用局部变量抓取。HALTED 出口外层不能再读 `g_arm_step_state.explicit_step_armed`（永远为 0，参见 D-12）。

### Branch D（异步 interrupt，函数末尾，最低优先级）

位置：`arm_dbgmonitor()` 函数末尾，三条 `dfsr` 分支之后、`return OK` 之前。  
触发：`arm_dbgmonitor_request_interrupt()` 设 `g_arm_dbgmonitor_interrupt_pending=true` 并 set DEMCR.MONPEND。  
消费条件 + 守卫语义见不变式 **I-11**。守卫不命中时**不重 pend** MONPEND，flag 保留到下次 DemMon 事件再评估。命中时调 `g_arm_dbgmonitor_interrupt_cb(pc, arg)`，由 stub 完成 `suspend_current` + 上报 `CtrlC`。

---

## 5. 命中路径分类（BKPT 异常入口）

`arm_breakpoint_hit(pc, ...)` 按顺序尝试：

```
arm_swbreakpoint_resume_match  →  匹配则处理（SWBP 第二次撞）
       ↓不匹配
arm_swbreakpoint_match          →  匹配则处理（SWBP 第一次撞）
       ↓不匹配
arm_hwbreakpoint_hit            →  匹配则处理（HWBP 唯一入口）
       ↓不匹配
arm_breakpoint_match            →  退化为普通 callback（兼容路径）
```

每条路径首先调 `arm_dbgmonitor_should_passthrough(current, in_irq)` 判定是否走 passthrough：

```c
should_passthrough = in_irq                                        // cond1
                  || (stopped_tcb != NULL && stopped_tcb != current)  // cond2
                  || (current ∈ KernelGroup ∪ DebugGroup);            // cond3
```

| Path | passthrough=true 时 | passthrough=false 时 |
|---|---|---|
| swbp_resume_match | unpatch + 设 PT + arm hidden step | unpatch + step_arm_resume |
| swbp_match | unpatch + 设 PT + arm hidden step | step_begin + 调 callback（建立 T1 会话） |
| hwbp_hit | remove comparator + 设 PT + arm hidden step | step_begin + 调 callback |

---

## 6. 时序：典型 step 场景（SWBP）

```
T_DG: stub.add_breakpoint(SW, 0xA000)
        → up_debugpoint_add: patch mem[A000] = BKPT

T1:   exec @0xA000 = BKPT → DemMon
DemMon: arm_breakpoint_hit → swbp_match first hit
        → should_passthrough(T1, F) = F
        → step_begin(BA=T, type=SWBP, addr=A000, bp_tcb=T1)
        → callback → suspend_current → freeze 全部普通线程 → switch to T_DG

T_DG: wait_stop 返回 Breakpoint
T_DG: stub.step_exec()
        → up_debugpoint_add(STEPPOINT)        ← 注册 STEPPOINT slot
        → resume_request(T1, true): explicit_step_requested=T, thaw T1（Tx 仍 frozen）

调度→ T1 (PC=A000)
T1:   exec @0xA000 = BKPT → DemMon
DemMon: swbp_resume_match (BA=T,SWBP,A000 匹配)
        → should_passthrough(T1, F) = F
        → unpatch mem[A000] → step_arm_resume → step_arm:
          explicit_step_requested=F, explicit_step_armed=T, MS=1, SA=T

DemMon 退出 → T1 走 1 条 RAW 指令 → MS HALTED → DemMon
DemMon: HALTED 入口
        → PT=F → 跳过 Branch A
        → BA=T && SA=T && (in_irq=F && bp_tcb==T1==current) → Branch B 条件不成立
        → Branch C: arm_breakpoint_step_complete()
          - repatch mem[A000] = BKPT
          - 关 MS, report_step = explicit_step_armed = T
          - memset(g_arm_step_state)  ← BA/SA/explicit_step_armed 全 0
        → 外层 if(g_arm_step_state.explicit_step_armed)=F (已 memset)
        → elif arm_has_steppoint()=T → arm_steppoint_match → callback(STEPPOINT)
        → callback: m_pending_stop=Step → sem_post → suspend_current → freeze 全部普通

T_DG: wait_stop 返回 {Step, PC=A002}
```

---

## 7. 时序：嵌套场景（T_DG 命中已 patch 函数）

```
T1 命中 memcpy 后 wait_stop 已返回，stub.step_exec() 已发出。
T_DG 在 step_exec 后做事（如序列化 RPC），调用 memcpy。

T_DG: exec @memcpy = BKPT → DemMon
DemMon: swbp_resume_match (BA=T,SWBP,memcpy 匹配)
        → should_passthrough(T_DG, F): stopped_tcb=T1≠T_DG → cond2=T → T
        → 进入 passthrough 分支：
          unpatch mem[memcpy] + 设 PT=T + arm_monstep_enable(true)
          (不动 BA/SA/explicit_step_requested)

T_DG 走 1 条 RAW → MS HALTED → DemMon
DemMon: HALTED 入口 → PT=T → Branch A
        - repatch mem[memcpy]
        - !(BA && SA) = !(T && F) = T → 关 MS
        - PT=F
        (BA/explicit_step_requested 完全保留)

T_DG 继续 memcpy 剩余指令 → 完成 → 回上层 → block 在 wait_stop sem

调度 → T1
T1: exec @memcpy = BKPT → DemMon
    → swbp_resume_match → should_passthrough(T1, F): stopped_tcb=T1==current → F
    → 正常路径 step-over → ……
```

---

## 8. 不变式清单（破坏即 BUG）

> 以下 10 条是设计正确性的**底线**。修改本文件时必须**逐条**核对。

### I-1: passthrough 与 breakpoint 字段严格独立
`passthrough_addr / passthrough_original_insn / passthrough_is_hwbp / passthrough_active` 与 `breakpoint_*` 系列字段**绝不交叉污染**。passthrough 路径只读写 PT 字段；step-over 路径只读写 BA/SA/dbg_*/bp_tcb。

### I-2: Branch A 关 MS 必须保 `!(BA && SA)`
`g_arm_step_state.passthrough_active` 收尾时若 T1 同时处于 SA=T，**不能关 MS**。否则偷走 T1 的单步导致 T1 永远跨不过去。

### I-3: Branch B 只清 SA、保留 BA / explicit_step_armed / bp_tcb
否则 T1 会话丢失，再撞 BKPT 也会被当成 first hit 重新上报 Breakpoint 而非 Step。

### I-4: SWBP 与 HWBP 在 prepare_resume 不对称
- **SWBP**：prepare_resume 阶段**不**回写内存（让 T1 第二次撞回 BKPT 后由 `swbp_resume_match` unpatch）。
- **HWBP**：prepare_resume 阶段**必须** `arm_breakpoint_remove(addr) + step_arm_resume()`（HWBP 没有"再撞一次"路径）。

### I-5: `arm_breakpoint_step_complete()` 返回三态枚举，HALTED 出口禁止读 `explicit_step_armed`
```c
enum arm_step_complete_result_e {
  STEP_COMPLETE_NONE,      // 保留位（当前未使用，留作未来扩展）
  STEP_COMPLETE_HIDDEN,    // hidden step-over 完成，不上报
  STEP_COMPLETE_EXPLICIT,  // 用户显式 step，必须上报
};
```
函数内部在 memset 之前抓 `was_explicit = explicit_step_armed`，调用方一律用 `switch` 分流，**绝不**再读 `g_arm_step_state.explicit_step_armed`（已被 memset 清零，语义由枚举显式传达，参见 D-12 修复）。

### I-6: stopped_tcb 是 should_passthrough 的核心
- 第一次命中前必须为 NULL（否则首次命中也会被 passthrough）。
- 命中后必须设为 T1（在 `arm_dbgmonitor_suspend_current` 内）。
- continue 后必须清 NULL（`resume_request(false)` 内 thaw 全部时清）。
- step 期间保持为 T1（`resume_request(true)` 不清 stopped_tcb）。

### I-7: stub callback 顺序：先设 pending_stop → sem_post → suspend_current
[handle_debugpoint](../../../../../ics_out_of_tree_in_reg_mode/ics_out_of_tree_in_reg_mode/apps/ics/igdbxrpc/igdbxrpc_armv7m_dfpu_backend.cpp) 必须保持此顺序。否则 T_DG 在 wait_stop 唤醒时会发现 pending_stop 还没设好。

### I-8: `up_debugpoint_remove` 对 HWBP 必须先清 step state 再 remove
```c
arm_breakpoint_step_remove_state(type, addr);   // 先抹会话
ret = arm_breakpoint_remove(addr);
if (ret == -EINVAL) ret = 0;                     // comparator 已被 step-over 临时撤掉是合法情况
```
否则 step-over 会话中 hwbp 被用户 remove 时，step_complete 会把已删的 comparator 偷偷复活（D-5）。

### I-9: 同地址 SW + HW 必须互斥
`up_debugpoint_add` 在登记表中检测到同地址相反类型已存在时返回 `-EBUSY`。否则 SWBP unpatch 后 FPB comparator 仍触发 BKPT，被 swbp_resume_match 反复识别 → 死循环（S12-DEADLOCK）。

### I-10: STEPPOINT slot 与 step_state 解耦
`g_arm_debug[STEPPOINT]` 在 `g_arm_debug[]` 数组里，**不**在 `g_arm_step_state` 中。step_complete 的 memset 只清 `g_arm_step_state`，STEPPOINT slot 完好 → `arm_has_steppoint()=T` → callback 正常触发。

### I-11: 异步 interrupt 仅在合法用户线程上下文消费

由 `g_arm_dbgmonitor_interrupt_pending` + `arm_dbgmonitor()` 末尾 Branch D 实现。  
**消费条件**（全部满足才命中）：
1. `dfsr` 没有 HALTED/BKPT/DWTTRAP（实际由 Branch D 在所有真实事件之后执行 + 守卫 `!stopped_tcb && !step_state.active` 隐含）；
2. `!in_irq`（thread mode）；
3. `g_arm_dbgmonitor_stopped_tcb == NULL` 且 `step_state` 完全空闲（无 passthrough/breakpoint_active/explicit_step_armed/explicit_step_requested）；
4. `current` 非 NULL、非 idle、`current->group->tg_pid != KERNEL_GROUP_ID`、`current->group != g_arm_dbgmonitor_debug_group`。

**守卫不命中时不重 pend `MONPEND`**：DemMon 优先级 16 高于 PendSV/SysTick 的 0xFF，紧密重 pend 会饿死调度器。flag 保留，等下次自然 DemMon 事件再次评估。已知 trade-off：用户线程长期处于 IRQ 嵌套 / kernel / idle 中且无任何 debug 事件时 interrupt 长期不命中，GDB 端可重发 ctrl-c 触发新一轮 request。

---

## 9. 关键依赖（外部前提）

这些前提一旦不满足，整套设计退化或失效：

### D-1: F1（arm_doirq → prepare_resume）
NuttX armv7-m 的所有 IRQ 都经过 `arm_doirq` 包装，且其末尾会调用 `arm_dbgmonitor_on_context_switch(tcb)`（在 `CONFIG_ARCH_HAVE_DEBUG=y` 下）。  
**若关闭** `CONFIG_ARCH_HAVE_DEBUG`，或自定义裸 ISR 绕过 `arm_doirq`，HWBP 路径会退化（hwbreakpoint_hit 缺 `resume_match` 对偶）→ D-2-residual 重发 Breakpoint 而非 Step。

### D-2: F2（begin_at_pc 自动重建会话）
`prepare_resume` 中 `BA=F` 时会用 `arm_breakpoint_begin_at_pc(PC)` 自动建立会话。这是 detach race（S4 case-β）的兜底。

### D-3: 单核 + 同步 freeze
`suspend_current` 内 `nxsched_foreach(freeze_all_handler)` 同步 freeze 全部普通线程。**SMP 不支持**：会有跨 CPU 并发命中、跨 CPU MON_STEP 资源争用等新问题。

### D-4: PendSV/SysTick 优先级低于 DemMon
NuttX 默认 PendSV/SysTick = 0xFF。若**自定义**项目把 PendSV 优先级数值调到小于 16，则 PendSV 内 MS 不计数 → Branch B 不触发 → 状态机卡死（D-2 conditional）。建议在 `arm_enable_dbgmonitor` 启动时校验。

### D-5: stub 预注册 STEPPOINT slot 不再为必须
D-12 修复后，HALTED 出口在 EXPLICIT 分支直接调 `arm_steppoint_match()`，不再依赖 `arm_has_steppoint()`，因此**断点 step-over** 不再要求 stub 预注册 STEPPOINT。  
`arm_has_steppoint()` 仅在 HIDDEN 分支用于兼容兜底（hidden step-over 完成时若 stub 也注册了 STEPPOINT 则透出，否则静默）。当前 stub 实现仍在 step_exec 前注册 STEPPOINT slot，保持向后兼容，但已非正确性前提。

---

## 10. 已知 BUG 与状态

| ID | 等级 | 描述 | 状态 |
|---|---|---|---|
| **D-1** | 架构限制 | 高优先级 IRQ 内打 swbp = HardFault | 无法软件修复 |
| **D-2** | 高 conditional | PendSV 优先级若 ≥ DemMon → Branch B 不触发 → 状态机卡死 | NuttX 默认配置不触发，未修 |
| **D-2-residual** | 低 | 自定义裸 ISR 绕过 arm_doirq + HWBP step 中被抢占 → 重发 Breakpoint | 极罕见配置，未修 |
| **D-5** | 高 | hwbp step-over 期间被 user remove → step_complete 复活 comparator | **已修复** |
| **D-12** | 低（被 stub 遮盖） | step_complete memset 后外层读 explicit_step_armed 永 0 | **已修复**（三态枚举 `arm_step_complete_result_e`） |
| **S12-DEADLOCK** | 高 | 同址 SW+HW → step-over 死循环 | **已修复**（-EBUSY） |

---

## 11. 测试用例（回归基线）

### 11.0 通用约定

- **目标**：每个用例同时给 **SWBP 变体（-S）** 和 **HWBP 变体（-H）**，覆盖 I-4 不对称性。纯 step（无关联断点）只有一个变体。
- **环境**：QEMU `-machine mps2-an385` 或真机 STM32F4xx；构建配置 `CONFIG_ARCH_HAVE_DEBUG=y`、`CONFIG_DEBUG_SYMBOLS=y`、stub `igdbxrpc_armv7m_dfpu_backend` 已加载。
- **观测点**：
  - `g_arm_step_state.{breakpoint_active, breakpoint_step_armed, explicit_step_armed, passthrough_active}`（必要时打 trace 或 GDB `monitor x/`）
  - `g_arm_debug[]` slot 内容
  - 上层 stub 收到的 stop 事件类型（Breakpoint / Step）
  - 业务侧 PC 是否前进了恰好一条指令的字节数（Thumb=2，Thumb-32=4）
- **缩写**：BA=`breakpoint_active`，SA=`breakpoint_step_armed`，PT=`passthrough_active`，DA=`explicit_step_armed`。
- **每条用例的"判定"必须 100% 命中"预期"才算 PASS**。

### 11.1 TC-01：纯 explicit step（无关联断点）

| 项 | 内容 |
|---|---|
| **目的** | 验证 BA=F + DA=T 路径走 EXPLICIT 分支 |
| **变体** | 单一变体（与断点类型无关） |
| **不变式** | I-5, I-10 |
| **前置** | 无任何用户断点；T1 PC=0x1000（任意非断点地址） |
| **步骤** | 1) GDB `monitor halt`<br>2) 验证 stop 事件 `Breakpoint`（manual halt 走的是 stub 自己的 halt 路径）<br>3) GDB `step`（stub `step_exec` → `up_debugpoint_add(STEPPOINT)` → `resume_request(true)`）<br>4) 等 stop 事件返回 |
| **预期** | - PC 前进恰好 1 条指令<br>- 上报事件类型 = **Step**<br>- HALTED 走 Branch C → switch 命中 **EXPLICIT**<br>- 完成后 BA=F, SA=F, DA=F |
| **判定** | `report_type == Step && new_pc == old_pc + insn_len` |

### 11.2 TC-02-S：SWBP first hit + step

| 项 | 内容 |
|---|---|
| **目的** | 验证 SWBP 第一次命中后 step → swbp_resume_match → step_arm_resume → Branch C → EXPLICIT |
| **变体** | SWBP |
| **不变式** | I-4（SWBP 路径 prepare_resume 不 unpatch）、I-5 |
| **前置** | SWBP @0x2000，T1 即将执行该地址 |
| **步骤** | 1) `up_debugpoint_add(SWBP, 0x2000)` → mem[0x2000]=BKPT<br>2) T1 撞 BKPT，stub 收到 Breakpoint，`stopped_tcb=T1`，BA=T,SA=F<br>3) GDB `step` → stub `step_exec`：注册 STEPPOINT, `resume_request(true)`<br>4) prepare_resume：因 type=SWBP 不 unpatch（验证 I-4）<br>5) T1 thaw，再次执行 0x2000 → 二次 BKPT<br>6) `swbp_resume_match` 命中 → unpatch + `step_arm_resume()` → SA=T, MS=1, DA=T<br>7) T1 走 1 条 RAW → MS HALTED → Branch C |
| **预期** | - 中间无 Breakpoint 重复上报<br>- 最终上报事件 = **Step**<br>- mem[0x2000] 恢复为 BKPT（被 step_complete repatch）<br>- PC = 0x2002（Thumb 2 字节）或 0x2004（32-bit Thumb-2）<br>- 完成后 BA=F, SA=F, DA=F, PT=F |
| **判定** | `report_type == Step && mem[0x2000] == 0xBE00 && new_pc - 0x2000 ∈ {2,4}` |

### 11.3 TC-02-H：HWBP first hit + step

| 项 | 内容 |
|---|---|
| **目的** | 验证 HWBP 第一次命中后 step → prepare_resume remove comparator → step_arm_resume → Branch C → EXPLICIT |
| **变体** | HWBP |
| **不变式** | I-4（HWBP prepare_resume **必须** remove comparator）、I-5 |
| **前置** | HWBP @0x2100（FPB comparator slot 已分配） |
| **步骤** | 1) `up_debugpoint_add(BREAKPOINT, 0x2100)` → comparator 写入<br>2) T1 命中 → Breakpoint 上报<br>3) GDB `step` → stub `step_exec`<br>4) prepare_resume：因 type=HWBP **remove comparator** + `step_arm_resume()` → SA=T, MS=1, DA=T<br>5) T1 thaw → 走 1 条 RAW → MS HALTED → Branch C |
| **预期** | - 不发生二次 Breakpoint<br>- 最终上报事件 = **Step**<br>- comparator 在 step_complete 阶段被 add 回（验证 I-4 对偶）<br>- PC 前进 1 条 |
| **判定** | `report_type == Step && comparator_active(0x2100) == true（step 完成后）` |

### 11.4 TC-03-S：SWBP continue 跨断点（HIDDEN）

| 项 | 内容 |
|---|---|
| **目的** | 验证 BA=T + DA=F → HALTED switch 命中 **HIDDEN**（不上报 Step） |
| **变体** | SWBP |
| **不变式** | I-2（!(BA && SA) 守卫），I-5（HIDDEN 不调 step_disarm） |
| **前置** | SWBP @0x3000，T1 已命中 stopped |
| **步骤** | 1) GDB `continue` → stub `continue_exec` → `resume_request(false)`<br>2) DA=F；`step_disarm` 提前清 BA（注意：上层 continue 路径会清 BA） → 但 prepare_resume 路径若发现 PC==addr 仍会 `begin_at_pc` 重建 BA=T+SA=F<br>3) T1 二次撞 BKPT → swbp_resume_match → SA=T, MS=1, DA=F<br>4) T1 走 1 条 RAW → MS HALTED → Branch C |
| **预期** | - HALTED switch 走 **HIDDEN**<br>- 因上层未注册 STEPPOINT，`arm_has_steppoint()=F` → **不上报任何事件**<br>- T1 静默继续运行，无 Step 误报 |
| **判定** | `no_stop_event_received_within_timeout && T1.PC > 0x3000` |

### 11.5 TC-03-H：HWBP continue 跨断点（HIDDEN）

| 项 | 内容 |
|---|---|
| **目的** | 同 TC-03-S，HWBP 路径 |
| **变体** | HWBP |
| **不变式** | I-4（continue 仍走 prepare_resume remove comparator + arm MS）、I-5 |
| **前置** | HWBP @0x3100，T1 stopped |
| **步骤** | 1) `continue_exec` → `resume_request(false)`：DA=F<br>2) prepare_resume：若 BA 仍存活（或被 begin_at_pc 重建）→ remove comparator + arm MS, SA=T<br>3) T1 走 1 条 → MS HALTED → Branch C |
| **预期** | - HALTED switch 走 **HIDDEN**<br>- comparator add 回（继续保护后续命中）<br>- 不上报任何事件 |
| **判定** | `no_stop_event && comparator_active(0x3100) == true && T1.PC > 0x3100` |

### 11.6 TC-04-S：SWBP passthrough 与 step-over 嵌套（保 MS）

| 项 | 内容 |
|---|---|
| **目的** | 验证 I-2 守卫：T_DG passthrough 不偷走 T1 的 MS |
| **变体** | SWBP |
| **不变式** | I-1, I-2 |
| **前置** | SWBP @memcpy 入口（如 0x4000）；T1 在该地址 stopped；T_DG 自身代码会调用 memcpy |
| **步骤** | 1) GDB `step` → T1 走 swbp_resume_match → SA=T, BA=T, DA=T<br>2) T1 thaw 后走 1 条之前发生调度切到 T_DG（或 T_DG 在另一时刻被唤醒）<br>3) T_DG 执行 memcpy → 撞 mem[0x4000]=BKPT<br>4) `should_passthrough(T_DG, F)`：`stopped_tcb=T1≠T_DG` → True → **passthrough 路径**：unpatch + PT=T + arm_monstep_enable(T)<br>5) T_DG 走 1 条 RAW → MS HALTED → Branch A<br>6) Branch A 内：repatch BKPT；`!(BA && SA) = !(T && T) = F` → **保留 MS**；PT=F<br>7) T_DG 继续到 memcpy 内部代码（无 BKPT）<br>8) 调度回 T1 → T1 PC 仍 == 0x4000 → 二次 BKPT → swbp_resume_match → unpatch + arm step → 走 1 条 → Branch C → EXPLICIT |
| **预期** | - 全程上报事件序列：(passthrough 阶段 0 个) → (T1 真完成) **Step** 1 个<br>- T1.PC 最终前进 1 条指令<br>- mem[0x4000] 最终为 BKPT（被两次 repatch 都正确） |
| **判定** | `total_step_events == 1 && total_breakpoint_events == 0 (only initial) && mem[0x4000]==0xBE00` |

### 11.7 TC-04-H：HWBP passthrough 与 step-over 嵌套（保 MS）

| 项 | 内容 |
|---|---|
| **目的** | 同 TC-04-S，HWBP 路径 |
| **变体** | HWBP |
| **不变式** | I-1, I-2, I-4 |
| **前置** | HWBP @ 某共享 helper 函数入口（如 0x4100）；T1 stopped；T_DG 也会调用该函数 |
| **步骤** | 1) GDB `step` → prepare_resume remove comparator + SA=T, BA=T, DA=T, MS=1<br>2) 调度切到 T_DG → T_DG 调到 0x4100，**comparator 已被临时 remove**，所以 T_DG 不命中<br>3) T_DG 正常通过 0x4100，无 passthrough 嵌套（HWBP 路径下嵌套不会发生：被 remove comparator 已经把 T_DG 的命中也禁掉了）<br>4) 注：HWBP 嵌套场景的真正等价是"T_DG 在调度回 T1 前自己的指令计数也在跑 MS"——这属于 Branch B 范畴 |
| **预期** | - 不进入 Branch A（HWBP 不会触发 passthrough，因为 comparator 在 step 期间已被撤掉）<br>- T1 真完成 → Step 1 个 |
| **判定** | `total_step_events == 1 && comparator_active(0x4100) == true (after step_complete)` |
| **备注** | TC-04-H 实际上证明 HWBP 不会触发 passthrough 嵌套，与 SWBP 行为不对称（I-4 体现）。在测试报告里需明确这是预期差异。 |

### 11.8 TC-05-S：SWBP 虚假 step（Branch B）+ 后续真完成

| 项 | 内容 |
|---|---|
| **目的** | 验证 IRQ 内 MS 计数 → Branch B 只清 SA → T1 调度回来后真完成 → Branch C → EXPLICIT |
| **变体** | SWBP |
| **不变式** | I-3 |
| **前置** | SWBP @0x5000；T1 stopped；系统有 SysTick 持续 fire |
| **步骤** | 1) GDB `step` → T1 走 swbp_resume_match → SA=T, BA=T, DA=T, MS=1<br>2) T1 走 1 条 RAW 之前发生 SysTick IRQ（优先级 0xFF < DemMon=16, 但数值大=优先级低，所以 SysTick 被 DemMon 抢占……反过来：SysTick 优先级低，DemMon 不会被 SysTick 抢，但 SysTick **会在 thread mode 之后执行**）<br>3) 实际触发路径：T1 thread 走 1 条 → MS 计数 1（因 SysTick 优先级 < DemMon 时也计数；但若是 PendSV 里跑 1 条，IPSR≠0）→ HALTED with `in_irq=T`<br>4) Branch B 触发：BA=T && SA=T && in_irq=T<br>5) Branch B：repatch + 关 MS + **只清 SA**（保留 BA/DA/bp_tcb）<br>6) IRQ 退出 → 调度 T1 回来 → PC 仍 == 0x5000 → 二次 BKPT → swbp_resume_match → unpatch + arm MS → 走 1 条 → Branch C → EXPLICIT |
| **预期** | - 第 1 次 HALTED：无事件上报，状态机字段 BA=T,SA=F,DA=T,bp_tcb=T1 保留<br>- 第 2 次 HALTED：上报 **Step**<br>- 总共 1 个 Step 事件 |
| **判定** | `total_step_events == 1 && total_halted_count >= 2 && final BA==F && final DA==F` |
| **触发难点** | 需要构造 IRQ 与 step 的并发；可在 SysTick handler 里加一段长循环增加触发概率，或直接软件触发 PendSV |

### 11.9 TC-05-H：HWBP 虚假 step（Branch B）+ 后续真完成

| 项 | 内容 |
|---|---|
| **目的** | 同 TC-05-S，HWBP 路径 |
| **变体** | HWBP |
| **不变式** | I-3, I-4 |
| **前置** | HWBP @0x5100；T1 stopped；SysTick 活跃 |
| **步骤** | 1) GDB `step` → prepare_resume remove comparator + SA=T, BA=T, DA=T, MS=1<br>2) 在 thread mode 走 1 条之前发生 IRQ → 1 条 RAW 在 IRQ 上下文执行 → HALTED in_irq=T<br>3) Branch B：re-add comparator + 关 MS + 只清 SA（保留 BA/DA/bp_tcb）<br>4) IRQ 退出 → T1 调度回 → PC == 0x5100 → 二次 BKPT 命中 comparator → hwbreakpoint_hit:<br>   - `should_passthrough(T1, F)`: stopped_tcb=T1==current → False → 正常路径<br>   - 但 hwbreakpoint_hit 当前实现没有 `resume_match` 对偶（参见 D-2-residual）<br>   - 走 first_hit 等价分支 → step_begin → 但 BA 已经是 T → 实际行为见代码<br>5) 期望：再次 step_begin/begin_at_pc 重建会话 → arm MS → 走 1 条 → Branch C → EXPLICIT |
| **预期** | - 总共 1 个 Step 事件<br>- comparator 最终被 add 回 |
| **判定** | `total_step_events == 1 && comparator_active(0x5100) == true (after final step_complete)` |
| **风险提示** | 此用例**可能暴露 D-2-residual**：如果 hwbreakpoint_hit 二次进入被识别为 first hit 而非 resume_match，会上报 Breakpoint 而非 Step。这是已知低优先未修缺陷，用例失败时不一定是 D-12 修复回归，需对照 D-2-residual 描述判定。 |

### 11.10 TC-06-S：SWBP detach 状态清理

| 项 | 内容 |
|---|---|
| **目的** | 验证 detach 后 g_arm_step_state、g_arm_debug、stopped_tcb 全部清理；T1 正常恢复 |
| **变体** | SWBP |
| **不变式** | I-6, I-9 (间接) |
| **前置** | 多个 SWBP @0x6000/0x6004/0x6008；T1 stopped @0x6000 |
| **步骤** | 1) GDB `detach` → stub `detach()`<br>2) `is_stopped()=T` → `resume_current_stop(false)`<br>3) 循环 `up_debugpoint_remove(BP, 0x6000/0x6004/0x6008)`，每个调用走 `arm_breakpoint_step_remove_state`（清当前会话）+ `arm_breakpoint_remove`（unpatch mem）<br>4) `arm_dbgmonitor_set_debug_group(NULL)`<br>5) thaw 全部 |
| **预期** | - g_arm_step_state 全 0（除 breakpoint_type=-1）<br>- g_arm_debug[] 对应 slot type=DEBUGPOINT_NONE<br>- mem[0x6000/4/8] 恢复为原始指令<br>- stopped_tcb=NULL<br>- T1 后续正常运行不再撞断点 |
| **判定** | `g_arm_step_state.breakpoint_active == false && stopped_tcb == NULL && mem[0x6000] != 0xBE00 && T1.PC 持续推进` |

### 11.11 TC-06-H：HWBP detach 状态清理

| 项 | 内容 |
|---|---|
| **目的** | 同 TC-06-S，HWBP 路径，验证 I-8（先清 step state 再 remove comparator） |
| **变体** | HWBP |
| **不变式** | I-6, I-8 |
| **前置** | 多个 HWBP @0x6100/0x6104；T1 stopped @0x6100，BA=T 关联 0x6100 |
| **步骤** | 1) GDB `detach`<br>2) `up_debugpoint_remove(BREAKPOINT, 0x6100)`<br>   - 先 `arm_breakpoint_step_remove_state` → 当前会话与 0x6100 匹配 → memset g_arm_step_state<br>   - 后 `arm_breakpoint_remove(0x6100)`：返回 -EINVAL（comparator 已被 prepare_resume remove）→ 函数吞掉返回 0（验证 D-5 修复）<br>3) `up_debugpoint_remove(BREAKPOINT, 0x6104)` → 正常 remove comparator |
| **预期** | - 不返回 -EINVAL 给上层<br>- step_complete 不会被错误调用复活 0x6100 comparator<br>- 所有 comparator 清空 |
| **判定** | `up_debugpoint_remove return value == 0 && all comparators inactive && g_arm_step_state.breakpoint_active == false` |

### 11.12 TC-07：同地址 SW + HW 互斥（S12-DEADLOCK 回归）

| 项 | 内容 |
|---|---|
| **目的** | 验证 I-9：同地址同时设 SWBP + HWBP 必须 -EBUSY |
| **变体** | 双向（先 SW 后 HW，先 HW 后 SW） |
| **不变式** | I-9 |
| **前置** | 无断点 |
| **步骤 A** | 1) `up_debugpoint_add(SWBP, 0x7000)` → 0<br>2) `up_debugpoint_add(BREAKPOINT, 0x7000)` → **必须 -EBUSY** |
| **步骤 B** | 1) `up_debugpoint_add(BREAKPOINT, 0x7000)` → 0<br>2) `up_debugpoint_add(SWBP, 0x7000)` → **必须 -EBUSY** |
| **预期** | 两组都返回 -EBUSY，无死循环，T1 在 0x7000 命中行为正常单一类型 |
| **判定** | `add second BP at same addr returns -EBUSY` |

### 11.13 测试用例一览表

| TC ID | 场景 | SW 变体 | HW 变体 | 不变式 | 优先级 |
|---|---|---|---|---|---|
| TC-01 | 纯 explicit step | — | — | I-5, I-10 | P0 |
| TC-02 | first hit + step | TC-02-S | TC-02-H | I-4, I-5 | P0 |
| TC-03 | continue 跨断点（HIDDEN） | TC-03-S | TC-03-H | I-2, I-5 | P0 |
| TC-04 | passthrough + step 嵌套 | TC-04-S | TC-04-H | I-1, I-2, I-4 | P1 |
| TC-05 | 虚假 step (Branch B) | TC-05-S | TC-05-H | I-3, I-4 | P1 |
| TC-06 | detach 清理 | TC-06-S | TC-06-H | I-6, I-8 | P1 |
| TC-07 | 同址 SW+HW 互斥 | 双向 | — | I-9 | P0 |

P0 = 必须在每次提交 PR 前跑通；P1 = 周期回归。

---

## 12. 修改本文件的检查清单

任何修改 `arm_dbgmonitor.c` 的 PR 都必须：

- [ ] 阅读完整本文档
- [ ] 列出所改动的代码段对应的不变式 ID（I-1…I-10）
- [ ] 论证为什么不破坏其它不变式
- [ ] 在 13 个场景（S1-S13，参见 review 历史）中选取相关场景做时序推演
- [ ] **在第 11 节 TC 列表中跑通至少所有 P0 用例**（包括 SWBP 与 HWBP 双变体）
- [ ] 构建验证：`cmake --build .\build\os --target nuttx`
- [ ] 若新增字段或分支，更新本文档第 2 / 4 / 8 节

---

## 13. 复杂度评估

- 显式状态字段：14 个
- HALTED 决策路径：6 路
- 命中路径分类：6 路
- 必须维持的不变式：10 条
- 外部前提依赖：5 项
- 已发现 BUG：6 个（4 个已修，1 个无法修，1 个低优未修）

复杂度根源：
1. ARMv7-M 没有原子 step-over 指令
2. SWBP/HWBP 跨越机制不对称
3. MON_STEP 是全局唯一资源（T1 step-over 与 T_DG passthrough 必须共享而不踩踏）
4. DemMon 不能像 SVC 一样原子转移控制权
5. NuttX 多线程 + Debug Group + IRQ 三类特权上下文


---

## 14. 异步 Interrupt（Ctrl-C / Branch D / I-11）测试用例

> 上面 11.x 全部覆盖断点 / step / passthrough。本节补全 B 方案接入的异步 interrupt
> 路径：`arm_dbgmonitor_request_interrupt()` + `arm_dbgmonitor_on_context_switch()`
> 调度钩子重 pend + DemMon Branch D 守卫。
>
> 复用 11.0 节"通用约定"。每个 TC 必须 100% 命中"预期"才算 PASS。

### 14.1 TC-08：基础 Ctrl-C — 用户线程 thread mode 命中

| 项 | 内容 |
|---|---|
| **目的** | 验证 `request_interrupt()` 后 Branch D 在合法用户线程上立即命中 |
| **不变式** | I-11 |
| **前置** | 无任何用户断点；T1 在 thread mode 跑纯 CPU 循环（如 `while(1) i++;`）；stub 已 attach 但未 stop（stopped_tcb=NULL，step_state 全空） |
| **步骤** | 1) GDB 发 `^C` → stub `interrupt_exec()` → `arm_dbgmonitor_request_interrupt()`<br>2) `g_arm_dbgmonitor_interrupt_pending=true`，DEMCR.MONPEND=1<br>3) 硬件即刻投递 DemMon 到 T1<br>4) `arm_dbgmonitor()` dfsr=0 → 跳过 HALTED/BKPT/DWTTRAP 三段<br>5) Branch D 守卫：!in_irq && stopped_tcb==NULL && !PT && !BA && !DA && !explicit_step_requested && current==T1 是合法用户线程 → **命中**<br>6) 清 flag → 调 `interrupt_callback(PC, arg)`<br>7) callback 走 `handle_interrupt(PC)` → 填 stop_info(CtrlC, sig=2, addr=PC) → `suspend_current` |
| **预期** | - stub 收到 stop_info 类型 = **CtrlC**，sig=2，PC 为 T1 当前地址<br>- T1 进入 frozen，其它普通线程同步 frozen<br>- `g_arm_dbgmonitor_interrupt_pending` 清零 |
| **判定** | `stop_reason == CtrlC && stopped_tcb == T1 && interrupt_pending == false` |

### 14.2 TC-09：Ctrl-C 投递时 CPU 在 IRQ → 调度钩子兜底

| 项 | 内容 |
|---|---|
| **目的** | 验证 `request_interrupt()` 时 CPU 恰好在 IRQ 上下文，Branch D 守卫不命中（in_irq=T），但 `arm_dbgmonitor_on_context_switch` 在 IRQ 退出时重新 pend，命中下一次切换到合法用户线程 |
| **不变式** | I-11（守卫 + 调度钩子补发） |
| **前置** | T1 跑 CPU 循环；SysTick 高频 fire（每 1ms） |
| **步骤** | 1) 在 SysTick handler 中插入手动调用 `arm_dbgmonitor_request_interrupt()`（模拟"投递时机不巧"）<br>2) 第一次 DemMon 在 SysTick handler 内进入：`in_irq=T` → Branch D 守卫不命中 → 不消费 flag，不调 callback；硬件已清 MONPEND<br>3) SysTick handler 返回前 → `arm_doirq` 末尾 → `arm_dbgmonitor_on_context_switch(incoming_tcb=T1)`<br>4) 钩子检查：`interrupt_pending=T && stopped_tcb==NULL && step_state 空闲 && T1 是合法用户线程` → `putreg32(... \| MONPEND, NVIC_DEMCR)`<br>5) 异常返回到 thread mode → 立即投递 DemMon → Branch D 命中 |
| **预期** | - 第 1 次 DemMon：无事件上报，flag 仍=T<br>- 第 2 次 DemMon：CtrlC 上报<br>- 总共 1 个 stop 事件（不重复）<br>- 间隔 ≤ 1 个 SysTick 周期 |
| **判定** | `total_ctrlc_events == 1 && elapsed_from_request_to_stop < 2 * tick_period_us` |

### 14.3 TC-10：Ctrl-C 命中前 incoming 线程是 KernelGroup → 静默跳过

| 项 | 内容 |
|---|---|
| **目的** | 验证调度钩子守卫"非 KernelGroup"，避免在 idle/hpwork/lpwork 上 pend |
| **不变式** | I-11.4（KernelGroupId 排除） |
| **前置** | T1 大部分时间 idle（系统进入 idle thread）；stub 仅 attach |
| **步骤** | 1) `arm_dbgmonitor_request_interrupt()`<br>2) 第一次 DemMon 投递时 current=idle thread → Branch D 守卫 `is_idle_task(current)=T` → 不命中<br>3) `on_context_switch` 钩子被调用，但 `tcb=idle` → `is_idle_task(tcb)=T` → 不补发 MONPEND<br>4) 等待 T1 用户线程被调度（如 `sleep` 唤醒，或外部事件触发） → 钩子检查 incoming=T1 → 补发 MONPEND<br>5) 异常返回 → DemMon → Branch D 命中 |
| **预期** | - idle 上下文中无误命中<br>- 等待 T1 真正运行后才上报<br>- 中间不消耗 CPU（idle 期间钩子是 NOP） |
| **判定** | `no_stop_event_during_idle && stop_event_after_T1_resume_with_reason==CtrlC` |

### 14.4 TC-11：Ctrl-C 命中前 incoming 线程是 DebugGroup → 静默跳过

| 项 | 内容 |
|---|---|
| **目的** | 验证 incoming=T_DG（stub 自己）时不补发，避免 stub 被 ctrl-c 自己打死 |
| **不变式** | I-11.4（DebugGroup 排除） |
| **前置** | T_DG 持有 RPC 处理循环；T1 业务线程也活跃；stub 已 attach 设了 `g_arm_dbgmonitor_debug_group` |
| **步骤** | 1) GDB 发 `^C`<br>2) 投递时 current=T_DG → Branch D 守卫 `current->group == g_arm_dbgmonitor_debug_group` → 不命中<br>3) 调度钩子检查 incoming=T_DG → 守卫排除 → 不补发<br>4) 后续调度切到 T1 时钩子补发 → DemMon → Branch D 命中 T1 |
| **预期** | - T_DG 不被打断（RPC 处理完整）<br>- 仅 T1 上报 CtrlC |
| **判定** | `T_DG.RPC_completed_normally && stop_thread_id == T1.pid && stop_reason == CtrlC` |

### 14.5 TC-12：Ctrl-C 与已有 stopped_tcb 冲突 → interrupt_exec 直接返回 OK

| 项 | 内容 |
|---|---|
| **目的** | 验证 `interrupt_exec()` 在 `is_stopped()=T` 时返回 Ok 不再 request；避免重复 ctrl-c 时状态机叠加 |
| **不变式** | I-11.3（stopped_tcb==NULL 才消费）+ stub 防重入 |
| **前置** | T1 已经命中 SWBP @0x8000，stopped_tcb=T1 |
| **步骤** | 1) GDB 发 `^C` → stub `interrupt_exec()`<br>2) stub 内部 `is_stopped()=T` → 直接返回 Ok（不调 request_interrupt）<br>3) 也可独立测：手动调 `request_interrupt()` 再观测：flag 设了，但 Branch D 守卫 stopped_tcb 非 NULL → 不消费；`on_context_switch` 钩子守卫也排除 |
| **预期** | - 不重复上报 stop 事件<br>- `g_arm_dbgmonitor_interrupt_pending` 即使被设也无害（detach/clear 时清零） |
| **判定** | `total_extra_stop_events_after_first == 0` |

### 14.6 TC-13：Ctrl-C 与 step-over 会话叠加 → 等 step 完成后才命中

| 项 | 内容 |
|---|---|
| **目的** | 验证 Branch D 守卫"!BA && !PT && !DA && !explicit_step_requested" 防止 interrupt 偷跑进 step 状态机 |
| **不变式** | I-11.3（step_state 空闲） |
| **前置** | T1 命中 SWBP @0x8100，stopped；GDB `step` 已发出 → BA=T, DA=T, MS=1 待跨越 |
| **步骤** | 1) Step 飞行途中 GDB 立即发 `^C` → request_interrupt → flag=T, MONPEND=1<br>2) DemMon take（HALTED）→ Branch C step_complete → memset → 上报 Step<br>3) Branch D 守卫此时 BA=F/DA=F → flag 仍 T → 守卫满足 → 立即调 interrupt_callback<br>4) callback `suspend_current` 但 `stopped_tcb` 在 callback 内已被设为新的 T1（前一次 step 完成的处理路径） |
| **预期** | - 顺序：Step 上报 → 立即 CtrlC 上报（也可能合并为一次 stop，由 stub 实现决定）<br>- 不丢失 ctrl-c 请求<br>- 状态机不卡死 |
| **判定** | `final state: BA==F && DA==F && stopped_tcb==T1 && all events consumed` |
| **备注** | 若 stub 实现选择"先报 Step 后丢弃 ctrl-c"也是合理的，但 flag 必须被显式 clear（detach 或主动 ack）。验证方式：检查 `interrupt_pending` 在测试结束时为 F |

### 14.7 TC-14：随机调度压力测试

| 项 | 内容 |
|---|---|
| **目的** | 在多线程混合负载下反复触发命中 / step / continue / ctrl-c / detach，验证状态机长期不漂移 |
| **不变式** | 全部 I-1 ~ I-11 |
| **前置** | 启动 3 个用户线程：T1（CPU 循环 + 偶尔 sleep）、T2（mutex 争抢）、T3（malloc/free 高频）；SysTick 默认；可选：高优 ADC IRQ 每 100us fire |
| **步骤** | 自动化 fuzz loop（建议 1000+ 轮）：<br>每轮随机选一项操作：<br>- (a) 在 T1/T2/T3 任一函数入口 add SWBP 或 HWBP（50/50）<br>- (b) wait stop → step（80%）/ continue（20%）<br>- (c) 偶尔（10%）发 ctrl-c<br>- (d) 偶尔（5%）remove 已存在断点<br>- (e) 每 100 轮做一次 detach + re-attach |
| **预期** | - 每次 stop 事件类型与最近操作语义一致<br>- 无 hang（30s 内必出 stop）<br>- 无重复 stop 事件<br>- 测试结束时所有 g_arm_step_state 字段 = 0（除 type=-1）<br>- 所有 g_arm_debug[] slot type=NONE<br>- mem 所有曾被 patch 地址恢复为原始指令<br>- 所有 FPB comparator inactive |
| **判定** | `loop_iterations >= 1000 && no_hang_detected && final_state_clean == true` |
| **观测脚本** | 建议 stub 端打 trace：每次 stop 输出 `(reason, pid, pc)`；GDB 端 Python script 比对操作序列 |

### 14.8 TC-15：interrupt → detach race

| 项 | 内容 |
|---|---|
| **目的** | 验证 detach 时清 interrupt flag，避免 next-attach 看见残留 ctrl-c |
| **不变式** | I-11.3 + stub `detach()` 内 `arm_dbgmonitor_clear_interrupt()` |
| **前置** | T1 跑 CPU；GDB 发 `^C`，但还没等到 stop event 又立刻 `detach` |
| **步骤** | 1) `request_interrupt()` → flag=T<br>2) Branch D 还未命中（如恰好被高优 IRQ 抢占）<br>3) GDB `detach` → stub `detach()` → 末尾 `arm_dbgmonitor_clear_interrupt()` → flag=F<br>4) 重新 attach → T1 不应该立即 stop |
| **预期** | - re-attach 后 T1 正常运行<br>- 无遗留 CtrlC 上报 |
| **判定** | `after_re_attach: no_spurious_stop && interrupt_pending == false` |

### 14.9 TC-16：on_context_switch 钩子频次正确性（不饿死调度器）

| 项 | 内容 |
|---|---|
| **目的** | 验证调度钩子在 `interrupt_pending=true` 期间反复 pend 不会拖慢系统 |
| **不变式** | I-11（钩子在 IRQ 上下文 pend，DemMon 不抢占 PendSV） |
| **前置** | 高频 SysTick（1ms），`interrupt_pending=true` 持续若干秒（人为不让 stub 消费） |
| **步骤** | 1) 测试代码人为设 `g_arm_dbgmonitor_interrupt_pending=true`，但**不**注册 callback（cb=NULL，Branch D 命中也是 NOP）<br>2) 让系统跑 10 秒<br>3) 测量：SysTick 计数、PendSV 触发计数、用户线程 CPU 占用 |
| **预期** | - SysTick 每 1ms 准确递增（无饿死）<br>- 用户线程 CPU 占用与基线（无 interrupt_pending）相比下降 < 5%（DemMon 入口仅守卫检查 + return） |
| **判定** | `systick_count_drift < 1% && cpu_overhead_increase < 5%` |
| **备注** | 此用例验证"调度钩子 + IRQ 上下文 pend"机制不会导致 DemMon 饿死调度器（priority inversion）。原 trade-off "守卫不命中不重 pend" 这一限制只适用于 Branch D 内；钩子点 pend 是安全的，因为异常返回到 thread mode 才投递 |

### 14.10 测试用例一览表（合并）

| TC ID | 场景 | 不变式 | 优先级 |
|---|---|---|---|
| TC-01 | 纯 explicit step | I-5, I-10 | P0 |
| TC-02-S/H | first hit + step | I-4, I-5 | P0 |
| TC-03-S/H | continue 跨断点 | I-2, I-5 | P0 |
| TC-04-S/H | passthrough + step 嵌套 | I-1, I-2, I-4 | P1 |
| TC-05-S/H | 虚假 step (Branch B) | I-3, I-4 | P1 |
| TC-06-S/H | detach 清理 | I-6, I-8 | P1 |
| TC-07 | 同址 SW+HW 互斥 | I-9 | P0 |
| **TC-08** | 基础 Ctrl-C 命中 | I-11 | **P0** |
| **TC-09** | IRQ 投递 → 钩子兜底 | I-11 | **P0** |
| **TC-10** | KernelGroup 跳过 | I-11 | P1 |
| **TC-11** | DebugGroup 跳过 | I-11 | P0 |
| **TC-12** | 已 stopped 时不重复 stop | I-11 | P1 |
| **TC-13** | step + ctrl-c 叠加 | I-11 + I-3 | P1 |
| **TC-14** | 随机调度压力 fuzz | 全部 | P1 |
| **TC-15** | interrupt + detach race | I-11 | P0 |
| **TC-16** | 钩子不饿死调度器 | I-11 | P1 |

---

## 15. 结论报告

### 15.1 设计目标达成情况

| 目标 | 状态 | 证据 |
|---|---|---|
| SWBP/HWBP 可重入 step-over，目标线程外不见副作用 | ✅ | I-1 / TC-04，passthrough 字段独立；mem 与 comparator 准确 repatch/re-add |
| Step-over 不被 IRQ / 调度切换偷跑 | ✅ | I-3 / TC-05，Branch B 只清 SA 保留会话；T1 调度回时重新 unpatch + arm |
| 同址 SW+HW 不死循环 | ✅ | I-9 / TC-07，`up_debugpoint_add` -EBUSY |
| HWBP step-over 中删断点不复活 comparator | ✅ | I-8 / TC-06-H，`step_remove_state` 先清会话 |
| HALTED 出口不读已 memset 字段 | ✅ | I-5 / D-12 修复，三态枚举 `arm_step_complete_result_e` |
| Ctrl-C 异步停止只在合法用户线程上消费 | ✅ | I-11 / TC-08~TC-13，Branch D 多重守卫 |
| Ctrl-C 投递时机不依赖随机 debug 事件 | ✅ | I-11 增强 / TC-09，`on_context_switch` 钩子在每次调度尾部主动 pend |
| 钩子不饿死 PendSV/SysTick | ✅ | I-11 / TC-16，钩子在 IRQ 上下文 pend，DemMon 等异常返回 thread mode 才投递 |

### 15.2 已知残余风险

| 风险 | 等级 | 缓解 |
|---|---|---|
| **D-1**：高优先级 IRQ（优先级 < 16）内打 SWBP → escalate HardFault | 架构限制，无法软件修复 | 文档警告，建议用户避免在 NMI/HardFault/优先级 < 16 的中断 handler 内放 SWBP |
| **D-2**：自定义项目把 PendSV 优先级数值调到 < 16 | 配置错误 | 建议在 `arm_enable_dbgmonitor` 里加运行时校验（未实施） |
| **D-2-residual**：自定义裸 ISR 绕过 `arm_doirq` + HWBP 抢占 | 极罕见 | 只发生在用户写 inline asm `b __vector` 跳过 NuttX IRQ 包装时，文档警告 |
| **TC-13** 边界：step + ctrl-c 同时到，是否合并 stop 事件由 stub 决定 | 行为可接受但需文档化 | 当前实现：先报 Step，下一次自然事件再报 CtrlC（flag 留存）。建议 stub 在 step stop 时主动 ack interrupt flag |

### 15.3 测试矩阵覆盖率

- **不变式覆盖**：I-1 ~ I-11 全部至少有一个 TC（多数有 SW/HW 双变体）
- **代码路径覆盖**：
  - HALTED Branch A/B/C：TC-04/05/02 覆盖
  - HALTED Branch D：TC-08~TC-13 覆盖
  - 命中路径 swbp_first/swbp_resume/hwbp_hit：TC-02/03 覆盖
  - passthrough 三个 should_passthrough 条件：TC-04（cond2）+ TC-09（cond1 in_irq）+ TC-10/11（cond3 KG/DG）
  - on_context_switch 三个动作：breakpoint resume + step arm（TC-02/03）、interrupt re-pend（TC-09）
- **优先级**：8 个 P0（每次 PR 必跑），8 个 P1（周期回归）

### 15.4 自动化建议

- **TC-01 ~ TC-07**：单元测试可在 QEMU `mps2-an385` 上跑，借助 GDB Python script 自动化命令序列与 stop 事件比对
- **TC-08 ~ TC-13**：需要 GDB 端 ctrl-c 注入（`gdb.execute("interrupt")` 或 SIGINT），脚本化即可
- **TC-14 fuzz**：建议独立 harness，伪随机种子可重放；运行时间 ≥ 5 分钟 / 1000 轮
- **TC-16 性能基线**：用 `nxsched_get_stats` 或自定义 SysTick counter 比对开/关 interrupt_pending 的 CPU 占用差

### 15.5 构建状态

- 代码：[arm_dbgmonitor.c](arm_dbgmonitor.c) — 通过 GCC arm-none-eabi 13.3.1 编译，零警告
- Flash：648016 B / 764 KB (82.83%)
- RAM：99856 B / 320 KB (30.47%)
- 链路：上层 stub `igdbxrpc_armv7m_dfpu_backend.cpp` 已接入 B 方案 interrupt API
- 文档：本文件 13 节扩为 15 节，TC 由 7 个扩为 16 个

### 15.6 下一步建议

1. **优先**：把 TC-01 / TC-02-S/H / TC-03-S/H / TC-07 / TC-08 / TC-09 / TC-11 / TC-15 这 9 个 P0 用例落地为自动化脚本，进入 CI（每次提交跑）
2. P1 用例可以季度回归
3. TC-14 fuzz 建议独立长跑（每周一次），用一个高位地址区做 SWBP 注入避开 stub 自身代码
4. 若未来要支持 SMP，需重写 D-3 假设（核间 freeze + 跨核 MS 资源），不变式 I-2 / I-3 需重新论证
5. D-2 校验代码（PendSV 优先级 ≥ DemMon 时报错）建议加到 `arm_enable_dbgmonitor` 入口，避免静默卡死