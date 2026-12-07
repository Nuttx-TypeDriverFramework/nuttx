# 强类型高级硬件定时器外设族（`OS_FAMILY_TIMER`）与 STM32H7 TIM 后端设计规范

> **文档状态**：**Gate A Design Specification v2（已闭环 Round 1 双独立架构师全部 23 项评审意见：5 P0 / 7 P1 / 7 P2 / 4 P3，待 Gate A Round 2 终审）**  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-1..17）、[nuttx/AGENTS.md](../../../AGENTS.md)、[designs/pwm.md](pwm.md)（共享 `Tim` 宿主与 PWM 边界）、[designs/rtc.md](rtc.md)（等待者零 UAF / 零丢唤醒协议）、[designs/rng.md](rng.md)（硅片与 ST HAL 陷阱审计规范）  
> **锁定框架标识**：**`OS_FAMILY_TIMER = 26u`**（`nuttx/include/nuttx/typed/types.h`，当前已落仓 `OS_FAMILY_CRC = 23u` 与 `OS_FAMILY_RNG = 24u`，预留 `25u = DAC`，紧接为 `26u = TIMER`）、错误域复用已预留的 **`OS_DOMAIN_TIMER = 7u`**（`types.h:51`）、启动层级 **`OS_INIT_LEVEL_BUS = 30u`**、卸载秩 **`TeardownOrder = 49`**（逆序卸载早于 `pwm = 15 / adc_stream = 25 / gpio = 10`，紧邻 `crc = 50`）、**`IsSessionParked = true`**（零活跃会话时彻底门控关闭外设时钟与 NVIC 中断，零待机功耗）。  
> **核心原则**：**统一 `OS_FAMILY_TIMER` 静态声明式三模（Counter 周期/单次 · Quadrature Encoder 正交编码器 · Input Capture 输入捕获/PWM Input）· 与既有 `Tim`（Stage 20）+ `OS_FAMILY_PWM` + `ADC_STREAM` 通过共享 `ResourceKey("tim", ...)` 正交共存零改动 · 100% ST 官方 `HAL_TIM_*` 控制面 + `LL_TIM_*` 数据面/ISR（零裸寄存器写）· 3 检查点（`UIF @ 0` / `CC3 @ 1/3` / `CC4 @ 2/3`）有符号模增量 64 位正交编码器（免疫 `0 ↔ 0xFFFF` 抖动）· 零竞态 64 位输入捕获时间戳（`CCR` 先读 + `UIF` 后读 + 统一 ISR 先排 `CCxIF` 后处理 `UIF` 消除拆分 IRQ 优先级倒挂）· 单一叶自旋锁 `session.lock` + 侵入式零 `void*` `os_timer_listener`（双计护栏 + Detach → Drain → Install）· 零 `boot.c` / `dtb_decode.c` / `NuttXFamilyRegistry.cs` / 上游 NuttX 核心改动**。

### Revision History（v1 → v2 评审闭环总表）

| 评审项 | 级别 | 修订摘要 | 落位章节 |
|---|---|---|---|
| `R1-P0-1` | P0 | 折叠双自旋锁为单一叶锁 `priv->session.lock`；锁定 `ctrl_lock < session.lock < backend->lock`；ISR 监听器采用 `session + listener_slot` 双计护栏与局部函数指针拷贝；`os_timer_close()` 按 `core.c:591-596` 先摘监听器/唤醒等待者再 `wait_quiesce`，超时完整回滚监听器与会话状态 | §2.4 |
| `R1-P0-2` | P0 | `os_timer_wait()` / `os_timer_capture_wait()` 入口在 `acquire_op` 捕获 `start_abort_seq`，入睡前二次复核并在唤醒后判别 `abort_seq` 彻底消除丢中止死锁；`start*()` 在调 `hw->ops->start()` **之前**预置 `running = true`、`run_gen++` 并清空待消费状态（失败回滚、成功不覆盖已到期 One-Shot `running` 状态） | §2.4 |
| `R1-P1-1` | P1 | `os_timer_state` 增加 `desired_period_ns` 与显式 `uint8_t reserved[2]`（56 B 零隐式填充）；全部公开/后端结构体与枚举补齐 `_Alignas(8)` 及 `sizeof`/`_Alignof`/`sizeof(enum)==4` `_Static_assert`；`os_timer_dev` 补齐 `listener`/`listener_mask`/`run_gen`/`desired_period_ns`/`capture_seq`/`resetting`；`OS_TIMER_SYNC_STORAGE_WORDS` 定义为 `(sizeof(uintptr_t) == 4u ? 32u : 40u)` | §2.2, §2.3 |
| `R1-P1-2` | P1 | 统一采用 `new ResourceKey("irq", $"IRQ:{irqn}")` 对齐 `Wwdg.cs`/`Rtc.cs`/`Uart.cs`/`Dac.cs`；WP1 增补 `nuttx/drivers/typed/Kconfig`，WP2 增补 `nuttx/tools/CSConfig/Tests/BlockFamilyChecks.cs` | §1.2, §3.1, §5.3, §7.1 |
| `R1-P1-3` | P1 | `start`/`start_periodic`/`start_oneshot` 全部强制 `running == true -> OS_BUSY`；`!period_mutable` 拦截 `set_period_ns`/`start_periodic`/`start_oneshot`（`OS_PERMISSION_DENIED` + `OS_TIMER_ERR_IMMUTABLE`）；追踪并上报 `desired_period_ns`；确立 `timer.c` 为 `capture_seq`/`overflow_count`/`overcapture_count`/`overflow_irqs` 唯一所有者（后端通过 `os_timer_hw_notify_*` 上报原始事件）；板级强制 `Alias.Optional` | §2.2, §2.3, §2.4, §4.3, §6 |
| `R1-P2-1` | P2 | 补全封闭判别联合 `TimerMode`（`CounterMode`/`EncoderMode`/`CaptureMode`）、`TimerNodeBase` 与 `Timer` 强制覆盖 `GetHashCode() => RuntimeHelpers.GetHashCode(this)` 匹配 `DeviceNode.Equals()`、纯净无冗余字段 `ConfigSchema` 及 `MergeCapacity` 的 `ulong` 防溢出算术 | §5.1, §5.2 |
| `R1-P2-2` | P2 | 补全全部 API 边界条件矩阵（空指针、`OS_DEADLINE_IMMEDIATE`、零周期、跨模式返回 `OS_UNSUPPORTED` + `OS_TIMER_ERR_MODE_MISMATCH`、`stop()` 幂等）；所有饱和计数统一使用 `os_typed_sat_add_u32()` | §1.1, §2.2, §2.4 |
| `R1-P2-3` | P2 | 修正 `types.h` 基线说明（`OS_FAMILY_RNG = 24u` 已落仓）；明确 `family.cmake` 与 `timer.c` 对旧上层驱动 `CONFIG_TIMER`/`CONFIG_ONESHOT`/`CONFIG_CAPTURE`/`CONFIG_SENSORS_QENCODER` 的编译期互斥拦截 | §1.3, §2.1 |
| `R1-P2-4` | P2 | 定义 `OS_TIMER_CAP_ALL_MASK` 并在 `os_timer_register_device()` 校验；明确 `os_timer_family_reset()` 确定性 7 步拆卸顺序 | §2.2, §2.4 |
| `R1-P3-1` | P3 | 清除公开头 `nuttx/include/nuttx/typed/timer.h` 中全部 STM32 专有硬件/寄存器术语（100% 芯片无关）；修正 H723 `TIM4` 占用说明为 `PD13`（CH2，`pwm2`）而非 `PB6/PB7` | §2.2, §6 |
| `R2-P0-1` | P0 | 正交编码器 64 位扩展全面替换为 3 检查点（`UIF @ 0`、`CC3 @ 1/3`、`CC4 @ 2/3`）有符号模增量累加器，初始 `CNT = 0x8000 / 0x80000000`；`TIM1`/`TIM8` 在 Encoder 模式同步置 `has_split_cc_irq = true` 并挂接 `TIM1_CC_IRQn`/`TIM8_CC_IRQn`（索引 1） | §3.1, §4.1, §4.2(T4/T10), §4.3, §5.3, §7.1 |
| `R2-P0-2` | P0 | 反转 T8 读取顺序为**先读 `CCR`（自动清 `CCxIF`）、后读 `UIF`**；统一 `stm32h7_timer_capture_isr()` 在 `st->lock` 下**始终先排空 `CCxIF && CCxIE` 再处理 `UIF && UIE`**，根除 `TIM1`/`TIM8` 拆分 IRQ 优先级倒挂 | §4.2(T8), §4.3 |
| `R2-P0-3` | P0 | `stm32h7_timer_hw` 的 Encoder/Capture 专属字段收敛入 `union mode`；`stm32h7_timer_priv_storage.opaque` 扩容至 `384 B` 并按 `-fno-short-enums` 下 `TIM_HandleTypeDef = 112 B` 重算精确体积账本 | §4.1 |
| `R2-P1-1` | P1 | 新增 **Trap T11**（ST HAL `ChannelState[] != READY` 重启锁死与 `__HAL_TIM_DISABLE` 静默空操作）；补全三模完整 `stop()` 流程；锁定全 `start*()` 在 `running == true` 返 `OS_BUSY`、运行期调频走 `set_period_ns()` | §2.2, §4.2(T11), §4.3 |
| `R2-P1-2` | P1 | Capture `start()` 在 `CEN = 0` 下经 `URS=1`/`UDIS=0`/`CNT=0`/`UG` 清零预分频相位，并在 `st->lock` 下先 `HAL_TIM_IC_Start(aux_ch)` + 立即 `LL_TIM_DisableCounter` 再 `HAL_TIM_IC_Start_IT(main_ch)` 原子使能；`PWM_INPUT` 溢出置 `synced = false` 杜绝混叠；`period_raw == 0u` 直接丢弃防除零 | §4.3 |
| `R2-P1-3` | P1 | `PULSE_WIDTH` ISR 翻沿严格包裹 `LL_TIM_CC_DisableChannel -> SetPolarity -> ClearFlag_CCx -> EnableChannel`；`start()` 无条件复位极性为 DTB 配置的 `capture_edge` | §4.3 |
| `R2-P1-4` | P1 | `X1` 向下取整除 2 改为零 UB 的 `(raw >= 0) ? (raw / 2) : (((raw + 1) / 2) - 1)`；`encoder_reset()` 在 `X1` 校验 `initial_position ∈ [INT64_MIN/2, INT64_MAX/2]` 并以 `uint64_t` 模运算计算 `zero_offset` | §4.2(T3), §4.3 |
| `R2-P2-1` | P2 | 所有 `LL_TIM_SetTriggerOutput()` 强制由 `if (st->cfg->has_trgo)` 守卫；Counter `start()` 显式恢复 `LL_TIM_EnableUpdateEvent(inst)`（`UDIS = 0`）；Counter/Capture `open()` 在 `is_32bit \|\| has_encoder` 时显式调用 `LL_TIM_SetCounterMode(UP)` 规避 ST CMSIS `TIM23`/`TIM24` 宏漏检 | §4.2(T2/T9), §4.3 |
| `R2-P2-2` | P2 | 显式定义三模（Counter、Encoder、Capture `EDGE`/`PULSE_WIDTH` 及 `PWM_INPUT`）的 `stm32h7_timer_get_counter()` 精确实现（`EDGE`/`PULSE_WIDTH` 遵循先 `CNT` 后 `UIF` 顺序） | §4.3 |
| `R2-P2-3` | P2 | `Timer.cs` 定义独立 `Timer.TrySolveCounterTiming()`（`arrMax = 0xFFFF / 0xFFFFFFFF`、`minSteps = 2`），不再复用 PWM 专用 `Tim.TrySolveTiming()` | §5.3 |
| `R2-P3-1` | P3 | §3.1 与 §5.3 共享 IRQ 冲突说明精确收窄为 `TIM6 + DAC`（`IRQ:54`）与 `TIM8 + TIM13`（`IRQ:44`） | §3.1, §5.3 |
| `R2-P3-2` | P3 | 修正 `types.h` 基线（`OS_FAMILY_RNG = 24u` 已落仓）及 `Stm32H7AlsoSupportClockRegistry` 准确路径为 `modules/ST/soc/stm32/h7/host/IStm32H7ClockConsumer.cs` | §2.1, §5.3, §7.1 |
| `R2-P3-3` | P3 | Capture ISR 栈帧账本显式计入 `64 B` 局部 `os_timer_capture_sample`（`memset` 清零、零聚合值临时对象），总栈帧 `~104-112 B < 128 B` | §4.1 |

---

## 1. 架构定位、统一外设族论证与 `Tim`/`PWM` 正交共存

### 1.1 为什么采用单一统一 `OS_FAMILY_TIMER = 26u` 而非拆分为 3 个微型外设族？

工业控制、伺服运动、电源与测量场景对硬件定时器的核心诉求分为三类：**高精度周期/单次定时计数器（Counter）**、**正交编码器接口（Quadrature Encoder）**、**输入捕获/PWM 频率占空比测量（Input Capture / PWM Input）**。从第一性原理出发，三者在硬件与驱动框架层面高度同构，必须收敛为一个统一的 `OS_FAMILY_TIMER = 26u` 外设族，而非拆分为三个互抢外设的微型族：

| 架构维度 | 单一统一 `OS_FAMILY_TIMER = 26u`（本设计） | 拆分为 3 个微型族（Counter / Encoder / Capture） |
|---|---|---|
| **共享硬件底座** | 1 套 `os_typed_registry` + `os_typed_session`（独占单会话）+ `os_typed_listener_slot`（零 `void*` ISR 监听器）+ 同步 `wait`/`abort`/排空 `close` + `IsSessionParked` 时钟/IRQ 停泊 | 3 套高度重复的 C 运行时、3 份 `IFamilyPackage`、3 份 `*_storage.h`、3 套静态池与 CMake/CSConfig 样板 |
| **编译期模式安全** | `board.cs` 通过 DSL v3 静态声明 `TimerMode.Counter(...)` / `TimerMode.OneShot(...)` / `TimerMode.Encoder(...)` / `TimerMode.Capture(...)`，Host 构建期按芯片真实能力矩阵校验 `HasEncoder` / `HasSlaveMode` / 通道范围 / 引脚 AF / 共享 IRQ，**物理杜绝非法模式组合** | 仍需依赖同一 `ResourceKey("tim", ...)` 互斥，反而把同源能力拆碎 |
| **运行期 Fail-Closed 门控** | `timer.c` 族层按 `dev->config.mode` 与 `info.caps` 强制门控：跨模式调用（如对 Encoder 句柄调 `set_period_ns` 或对 Counter 句柄调 `capture_read`）统一在调用后端前确定性返回 **`OS_UNSUPPORTED` + `OS_TIMER_ERR_MODE_MISMATCH`** | 每个族仍需各自实现能力门控（如 Basic Timer vs PWM Input） |
| **多板单固件复用（Gate 1）** | `AlsoSupport = [Timer.Support(maxDevices: 2)]` 一行即可为衍生板预留全部 3 种定时模式驱动（同一 `stm32h7_timer_driver`），无需按模式分别预留 3 个驱动与 3 组池 | 衍生板将 `TIM4` 从 Counter 改为 Encoder 时，主板必须预留两套独立驱动与两份静态池 |

### 1.2 与既有 `Tim`（Stage 20）+ `OS_FAMILY_PWM` + `ADC_STREAM` 的正交共存方案（关键决策）

仓库现已存在 `modules/ST/soc/stm32/h7/host/Tim.cs`（`stm32h7_tim_driver`，`OS_FAMILY_NONE`，Stage 20）及其消费者 `Pwm`（`OS_FAMILY_PWM`，Stage 30）与 `AdcStream`（`Tim.Trigger` → `TRGO`）。经逐行审阅 `Tim.cs`、`stm32h7_tim.c`、`Pwm.cs` 与 `stm32h7_pwm.c`，我们对比了“挂接为 `Tim` 子节点”与“平级独立物理 `TIMx` 所有者”两种拓扑：

| 方案对比 | 方案 A：令 `Timer` 作为 `Tim`（Stage 20）子节点 | **方案 B（采用）：`Timer`（Stage 30）与 `Tim`（Stage 20）平级正交共存** |
|---|---|---|
| **物理共享语义** | `Tim` 存在的核心理由是**多个 `Pwm` 通道共享同一 `TIMx` 时基与 RCC 门控**（例如 `TIM3` 同时驱动 `pwm0`/`pwm1`）。而 Counter（可变 `PSC`/`ARR`/`OPM`）、Encoder（`SMCR.SMS = ENCODER`，时钟源被 `TI1/TI2` 接管且双向计数，并占用 CH3/CH4 内部比较检查点）和 Capture PWM Input（`SMCR.SMS = RESET`，每个外部上升沿强清 `CNT = 0`）均**物理独占整颗 `TIMx`**，绝不可与 `Pwm` 共享。 | **1:1 真实反映物理独占所有权**：多通道 `Pwm` 与纯零中断 `ADC_STREAM` 触发源继续走轻量 `Tim`（Stage 20）；高级硬件定时/编码器/输入捕获直接由 `Timer`（`OS_FAMILY_TIMER`，Stage 30）独占目标 `TIMx`。 |
| **代码体积与零侵入** | 须强行向零中断、纯 LL 的 `stm32h7_tim.c` 塞入 `TIM_HandleTypeDef`、双 IRQ 挂接、Encoder/IC 配置；且 `board.cs` 每配一个编码器都被迫写两层节点（`new Tim(...)` + `new Timer(...)`），还要给编码器编造无意义的 `PeriodNs`。 | **`Tim.cs`、`Pwm.cs`、`stm32h7_tim.c`、`stm32h7_pwm.c`、`stm32h7_adc_stream.c` 保持 0 行改动**！仅用 PWM 的固件完全不编译 `stm32h7xx_hal_tim.c`；`board.cs` 声明 `Timer` 仅需 **1 行**。 |
| **冲突防护（100% 确定性）** | 同 `ResourceKey("tim", ...)` | `Timer.Validate()` 与 `Tim.Validate()` **共同声明同一 `ResourceKey("tim", Instance.Name)` 与同一 `ResourceKey("clock-gate", ...)`**，外加与其他驱动完全同构的 **`new ResourceKey("irq", $"IRQ:{irqn}")`**（自动拦截 `TIM6 + DAC` `IRQ:54` 与 `TIM8 + TIM13` `IRQ:44` 跨族共享中断争用）与 `ResourceKey("pin", pin.GpioName)`；任何资源重用 100% 在 Host 构建期报 `OSCFG_RESOURCE_CONFLICT`！ |
| **`TRGO` 联动演进** | 仅 `Tim.Trigger` 支持 | `TimerMode.Counter(..., trgo: TimerTrgo.Update)` 通过 `HAL_TIMEx_MasterConfigSynchronization` 配置 `CR2.MMS`（遵守 `if (has_trgo)` 守卫及与 `stm32h7_tim.c` 同等的 `MMS=RESET` 跨 `EGR.UG` 防伪触发铁律），未来 `DAC` / `ADC` 可经轻量标记接口按需组合 `Tim.Trigger`（零 IRQ 纯触发）或 `Timer`（带软件周期中断 + `TRGO`）。 |

**结论**：采用**方案 B（平级正交共存）**。同时将 STM32H7 芯片元数据 `TimRoute`（`Stm32H7BaseRoutes.cs` / `H723HalRoutes.cs`）与 `TIMPeripheral`（`Resources.cs` / `STM32H7.cs`）扩充为全系列唯一的单一真相源（补充 `UpdateIrq`、`UpdateIrqMacro`、`CcIrq`、`CcIrqMacro`、`HasEncoder`、`HasSlaveMode`），供 `Tim` 与 `Timer` 共同消费，**杜绝任何重复硬编码**。

### 1.3 职责边界与总体分层

| 关注点 | 归属决策 | 架构理由 |
|---|---|---|
| **周期/单次硬件定时（µs/ns 级）、64 位溢出扩展正交编码器（x1/x2/x4）、硬件输入捕获（单边沿/脉宽/双通道 PWM Input）、可选主模式 `TRGO` 输出** | **属于 `OS_FAMILY_TIMER = 26u`** | 所有工业 MCU 通用/高级硬件定时器的正交语义核；应用代码仅认别名 `OS_ALIAS_TIMER` / `OS_ALIAS_ENC0` / `OS_ALIAS_CAP0`，完全屏蔽定时器编号与芯片差异。 |
| **多通道 PWM 波形输出（占空比/死区/刹车）** | **不属于**（归属既有 `OS_FAMILY_PWM = 12u` + `Tim`） | 保持职责正交，绝不与 `OS_FAMILY_PWM` 形成双轨重叠。 |
| **操作系统 SysTick 节拍器 / POSIX `timer_create` / 旧上层 `/dev/timer*` `ioctl` 驱动** | **不属于**（严格遵循总纲 §5.10 与 §6） | 上游 NuttX `CONFIG_ARMV7M_SYSTICK` 继续驱动 OS tick，POSIX `timer_create()` 基于内核 `wdog` 软定时器运行且**不依赖**旧字符驱动 `CONFIG_TIMER`；在 `nuttx/drivers/typed/timer/family.cmake` 与 `timer.c` 中构建期/编译期严格拦截 `CONFIG_OS_TIMER` 与旧上层驱动 **`CONFIG_TIMER`、`CONFIG_ONESHOT`、`CONFIG_CAPTURE`、`CONFIG_SENSORS_QENCODER`** 的并存冲突，彻底贯彻单一驱动框架铁律。 |
| **高速 DMA 波形捕获缓冲（MHz 级边沿流） / 霍尔传感器换相接口** | **不属于 Phase 1** | 遵循总纲 §2.5 不为假想需求预留机制；Phase 1 覆盖 99% 工业控制定时/编码器/脉宽测频刚需。 |

```mermaid
flowchart TB
  subgraph App["应用与测试层（100% 芯片无关，零 void*）"]
    USER["业务任务 / 运动控制 / 测频测速 / timer_test\n(OS_ALIAS_TIMER / OS_ALIAS_ENC0 / OS_ALIAS_CAP0)"]
  end

  subgraph Core["OS_FAMILY_TIMER = 26u 族运行时 (<nuttx/typed/timer.h>, drivers/typed/timer/timer.c)"]
    LIFE["独占单会话 os_typed_session · 单一叶锁 session.lock\n严格单调锁序 ctrl_lock < session.lock < backend->lock\n模式 Fail-Closed 门控 (OS_UNSUPPORTED + MODE_MISMATCH)\n侵入式零 void* os_timer_listener (session+slot 双计护栏)\n防丢中止/防快启竞态 os_timer_wait / os_timer_capture_wait"]
  end

  subgraph Peer["STM32H7 芯片层平级正交共存（共享 ResourceKey 防冲突）"]
    H7TIMER["stm32h7_timer.c (OS_FAMILY_TIMER, Stage 30, IsSessionParked=true)\n控制面: HAL_TIM_Base / HAL_TIM_Encoder / HAL_TIM_IC / Slave / Master\n数据面 & ISR: LL_TIM_* (3 检查点 64 位编码器 · 先 CCR 后 UIF 捕获)"]
    H7TIM["既有 stm32h7_tim.c (OS_FAMILY_NONE, Stage 20) — 0 行改动\n继续服务 stm32h7_pwm.c (PWM) 与 stm32h7_adc_stream.c (TRGO)"]
  end

  subgraph Other["跨芯片可移植后端"]
    OTHER["NXP i.MX RT GPT/QTMR · ESP32 GPTimer/PCNT · Host Mock"]
  end

  USER --> Core
  Core --> H7TIMER
  Core -.-> OTHER
  H7TIMER -. "共享 ResourceKey('tim', TIMx) / ('irq', 'IRQ:N') / ('pin', P)" .- H7TIM
```

### 1.4 跨 SoC 能力映射矩阵

| 抽象能力 (`os_timer_caps`) | STM32H7 Basic (`TIM6/7`) | STM32H7 1-ch (`TIM13/14/16/17`) | STM32H7 2-ch (`TIM12/15`) | STM32H7 GP/Adv (`TIM1/3/4/8`) | STM32H7 32-bit (`TIM2/5/23/24`) | NXP / ESP32 / Host Mock |
|---|---|---|---|---|---|---|
| `OS_TIMER_CAP_PERIODIC` | 是 | 是 | 是 | 是 | 是 | 是 |
| `OS_TIMER_CAP_ONESHOT` | 是 | 是 | 是 | 是 | 是 | 是 |
| `OS_TIMER_CAP_ENCODER` | 否 | 否 | 否 | **是** (16-bit + 3-pt SW 64-bit) | **是** (32-bit + 3-pt SW 64-bit) | 视硬件 / Mock |
| `OS_TIMER_CAP_CAPTURE` | 否 | **是** (CH1) | **是** (CH1..2) | **是** (CH1..4) | **是** (CH1..4) | 视硬件 / Mock |
| `OS_TIMER_CAP_CAPTURE_PWM_IN` | 否 | 否 | **是** (CH1..2) | **是** (CH1..2) | **是** (CH1..2) | 视硬件 / Mock |
| `OS_TIMER_CAP_WIDTH_32BIT` | 否 (16-bit) | 否 (16-bit) | 否 (16-bit) | 否 (16-bit) | **是** (32-bit) | 视硬件 / Mock |
| `OS_TIMER_CAP_TRGO` | 是 | 否 (`TIM13/14/16/17` 无 MMS) | 是 | 是 | 是 | 视硬件 / Mock |

---

## 2. 公开 C API、后端契约与并发不变量

### 2.1 框架枚举扩充与 Kconfig/CSConfig 互斥守卫

1. **`nuttx/include/nuttx/typed/types.h`**：
   实仓核实 `OS_DOMAIN_TIMER = 7u` 已预留于 `nuttx/include/nuttx/typed/types.h:51`（无需新增错误域）；`os_family_kind` 当前已落仓至 `OS_FAMILY_CRC = 23u`（`types.h:105`）与 `OS_FAMILY_RNG = 24u`（`types.h:106`），为并行演进的 `DAC (25u)` 显式保留槽位并锁定本族枚举值：
   ```c
   /* os_family_kind (nuttx/include/nuttx/typed/types.h) */
     OS_FAMILY_CRC        = 23u,
     OS_FAMILY_RNG        = 24u,
     /* 25u reserved for OS_FAMILY_DAC */
     OS_FAMILY_TIMER      = 26u
   ```
2. **Kconfig / CSConfig / CMake 互斥守卫**：
   - `nuttx/drivers/typed/timer/Kconfig` 声明无提示布尔符号 `config OS_TIMER`（`default n`），并由 `nuttx/drivers/typed/Kconfig` 通过 `source "drivers/typed/timer/Kconfig"` 引入。
   - `nuttx/drivers/typed/timer/CSConfig.cs` 声明 `TimerMenu`（无提示 `OsTimer = this.Config<bool>("OS_TIMER").Default(false);`），由 `nuttx/drivers/typed/CSConfig.cs` 的 `TypedMenu` 通过 `this.Include<...TimerMenu>()` 引入。
   - `nuttx/drivers/typed/timer/family.cmake` 与 `nuttx/drivers/typed/timer/timer.c` 均执行严格的旧框架并存互斥守卫（对齐 `rtc/family.cmake` 与 `rng/family.cmake`）：
     ```cmake
     if(CONFIG_OS_TIMER)
       if(CONFIG_TIMER AND NOT CONFIG_TIMER_ARCH)
         message(FATAL_ERROR
           "OS_FAMILY_TIMER (CONFIG_OS_TIMER) cannot coexist with legacy upper-half driver CONFIG_TIMER (without CONFIG_TIMER_ARCH)")
       endif()
       foreach(_legacy_timer_owner CONFIG_ONESHOT CONFIG_CAPTURE CONFIG_SENSORS_QENCODER)
         if(${_legacy_timer_owner})
           message(FATAL_ERROR
             "OS_FAMILY_TIMER (CONFIG_OS_TIMER) cannot coexist with legacy upper-half driver ${_legacy_timer_owner}")
         endif()
       endforeach()
     endif()

     if(CONFIG_OS_TIMER OR TYPED_HOST_ALL_FAMILIES)
       list(APPEND TYPED_FAMILY_SRCS "${CMAKE_CURRENT_LIST_DIR}/timer.c")
     endif()
     ```
     并在 `timer.c` 顶部同步加 `#if defined(CONFIG_OS_TIMER) && ((defined(CONFIG_TIMER) && !defined(CONFIG_TIMER_ARCH)) || defined(CONFIG_ONESHOT) || defined(CONFIG_CAPTURE) || defined(CONFIG_SENSORS_QENCODER)) #error ... #endif`。

### 2.2 公开应用头文件（`nuttx/include/nuttx/typed/timer.h`）

全接口严格满足：**100% 芯片无关（注释与标识符零厂商/寄存器名）**、**零 `void*`**、**零内核浮点**、**全枚举强类型**、**零隐式结构体填充**、**32/64 位结构体尺寸/对齐及 4 字节枚举宽度的严格 `_Static_assert` 锁定**。

```c
#ifndef __INCLUDE_NUTTX_TYPED_TIMER_H
#define __INCLUDE_NUTTX_TYPED_TIMER_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

#define OS_TIMER_DUTY_PPM_MAX UINT32_C(1000000)
#define OS_TIMER_FREQ_HZ(hz)  (UINT64_C(1000000000) / (uint64_t)(hz))

typedef struct os_timer
{
  uint32_t v; /* (generation << 16) | slot_index */
} os_timer;

_Static_assert(sizeof(os_timer) == 4u, "os_timer handle must be 4 bytes");
#define OS_TIMER_INVALID ((os_timer){ 0u })

typedef struct os_timer_alias
{
  const char *name;
  bool        optional;
} os_timer_alias;

typedef enum os_timer_caps
{
  OS_TIMER_CAP_NONE           = 0u,
  OS_TIMER_CAP_PERIODIC       = 1u << 0, /* Repeating periodic counter timer */
  OS_TIMER_CAP_ONESHOT        = 1u << 1, /* Hardware one-shot delay timer */
  OS_TIMER_CAP_ENCODER        = 1u << 2, /* Hardware quadrature encoder decoder */
  OS_TIMER_CAP_CAPTURE        = 1u << 3, /* Hardware input capture (edge / pulse) */
  OS_TIMER_CAP_CAPTURE_PWM_IN = 1u << 4, /* Dual-channel hardware PWM input mode */
  OS_TIMER_CAP_WIDTH_32BIT    = 1u << 5, /* Native 32-bit hardware counter */
  OS_TIMER_CAP_TRGO           = 1u << 6  /* Master trigger output */
} os_timer_caps;

#define OS_TIMER_CAP_ALL_MASK \
  ((uint32_t)OS_TIMER_CAP_PERIODIC | \
   (uint32_t)OS_TIMER_CAP_ONESHOT | \
   (uint32_t)OS_TIMER_CAP_ENCODER | \
   (uint32_t)OS_TIMER_CAP_CAPTURE | \
   (uint32_t)OS_TIMER_CAP_CAPTURE_PWM_IN | \
   (uint32_t)OS_TIMER_CAP_WIDTH_32BIT | \
   (uint32_t)OS_TIMER_CAP_TRGO)

typedef enum os_timer_mode
{
  OS_TIMER_MODE_PERIODIC = 1u, /* Counter: repeating period expire events */
  OS_TIMER_MODE_ONESHOT  = 2u, /* Counter: single-shot delay, auto-stops */
  OS_TIMER_MODE_ENCODER  = 3u, /* Quadrature encoder (64-bit wrap-extended) */
  OS_TIMER_MODE_CAPTURE  = 4u  /* Input capture (edge / pulse-width / PWM-in) */
} os_timer_mode;

typedef enum os_timer_trgo
{
  OS_TIMER_TRGO_NONE   = 0u, /* No master trigger output */
  OS_TIMER_TRGO_UPDATE = 1u, /* Trigger pulse on counter update event */
  OS_TIMER_TRGO_ENABLE = 2u  /* Trigger output follows counter enable state */
} os_timer_trgo;

typedef enum os_timer_encoder_scale
{
  OS_TIMER_ENCODER_NONE = 0u, /* Non-encoder timer */
  OS_TIMER_ENCODER_X1   = 1u, /* 1 logical count per quadrature cycle */
  OS_TIMER_ENCODER_X2   = 2u, /* 2 counts per quadrature cycle (channel A both edges) */
  OS_TIMER_ENCODER_X4   = 4u  /* 4 counts per quadrature cycle (channel A and B edges) */
} os_timer_encoder_scale;

typedef enum os_timer_dir
{
  OS_TIMER_DIR_UP   = 0u, /* Counting forward / upward */
  OS_TIMER_DIR_DOWN = 1u  /* Counting reverse / downward */
} os_timer_dir;

typedef enum os_timer_capture_mode
{
  OS_TIMER_CAPTURE_NONE        = 0u, /* Non-capture timer */
  OS_TIMER_CAPTURE_EDGE        = 1u, /* Single-channel edge timestamp capture */
  OS_TIMER_CAPTURE_PULSE_WIDTH = 2u, /* Single-channel pulse-width measurement */
  OS_TIMER_CAPTURE_PWM_INPUT   = 3u  /* Dual-channel hardware PWM input (period + duty) */
} os_timer_capture_mode;

typedef enum os_timer_capture_edge
{
  OS_TIMER_EDGE_NONE    = 0u, /* Non-capture timer */
  OS_TIMER_EDGE_RISING  = 1u, /* Rising edge active */
  OS_TIMER_EDGE_FALLING = 2u, /* Falling edge active */
  OS_TIMER_EDGE_BOTH    = 3u  /* Both edges (valid only for CAPTURE_EDGE) */
} os_timer_capture_edge;

typedef enum os_timer_event_mask
{
  OS_TIMER_EV_NONE        = 0u,
  OS_TIMER_EV_EXPIRE      = 1u << 0, /* Counter periodic/one-shot period elapsed */
  OS_TIMER_EV_CAPTURE     = 1u << 1, /* New input capture measurement latched */
  OS_TIMER_EV_OVERFLOW    = 1u << 2, /* Encoder wrap or capture counter overflow */
  OS_TIMER_EV_OVERCAPTURE = 1u << 3  /* Hardware input overcapture condition */
} os_timer_event_mask;

#define OS_TIMER_EV_ALL \
  ((uint32_t)OS_TIMER_EV_EXPIRE | \
   (uint32_t)OS_TIMER_EV_CAPTURE | \
   (uint32_t)OS_TIMER_EV_OVERFLOW | \
   (uint32_t)OS_TIMER_EV_OVERCAPTURE)

typedef enum os_timer_error_detail
{
  OS_TIMER_ERR_NONE          = 0u,
  OS_TIMER_ERR_MODE_MISMATCH = 1u, /* API or event bit incompatible with static timer mode */
  OS_TIMER_ERR_PERIOD_RANGE  = 2u, /* Requested period/delay out of hardware timer range */
  OS_TIMER_ERR_IMMUTABLE     = 3u, /* Period change rejected because period_mutable is false */
  OS_TIMER_ERR_NO_CAPTURE    = 4u, /* capture_read called before any valid sample */
  OS_TIMER_ERR_HW_FAULT      = 5u  /* Clock unavailable or hardware init/config failure */
} os_timer_error_detail;

_Static_assert(sizeof(os_timer_caps) == 4u, "os_timer_caps must be 4 bytes");
_Static_assert(sizeof(os_timer_mode) == 4u, "os_timer_mode must be 4 bytes");
_Static_assert(sizeof(os_timer_trgo) == 4u, "os_timer_trgo must be 4 bytes");
_Static_assert(sizeof(os_timer_encoder_scale) == 4u, "os_timer_encoder_scale must be 4 bytes");
_Static_assert(sizeof(os_timer_dir) == 4u, "os_timer_dir must be 4 bytes");
_Static_assert(sizeof(os_timer_capture_mode) == 4u, "os_timer_capture_mode must be 4 bytes");
_Static_assert(sizeof(os_timer_capture_edge) == 4u, "os_timer_capture_edge must be 4 bytes");
_Static_assert(sizeof(os_timer_event_mask) == 4u, "os_timer_event_mask must be 4 bytes");
_Static_assert(sizeof(os_timer_error_detail) == 4u, "os_timer_error_detail must be 4 bytes");

static inline os_timer_error_detail os_timer_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_TIMER
           ? (os_timer_error_detail)res.detail
           : OS_TIMER_ERR_NONE;
}

typedef struct os_timer_event
{
  _Alignas(8) uint64_t monotonic_ns; /* os_typed_now_ns() at ISR dispatch */
  uint64_t             value;        /* Counter: expire_count; Encoder: raw_cnt; Capture: period_ns or timestamp_ns */
  uint32_t             events;       /* Bitmask of os_timer_event_mask */
  uint32_t             seq;          /* Per-device monotonic event sequence */
} os_timer_event;

_Static_assert(sizeof(os_timer_event) == 24u, "os_timer_event must be 24 bytes");
_Static_assert(_Alignof(os_timer_event) == 8u, "os_timer_event must be 8-byte aligned");

/* Intrusive zero-blocking ISR callback listener (zero void*, zero heap).
 * Recover caller context via OS_CONTAINER_OF(self, my_ctx, listener).
 * Callback runs in ISR/atomic context: MUST NOT block or call open/close/
 * set_listener/wait/start/stop/set_period_ns/encoder_reset.
 */
typedef struct os_timer_listener
{
  void (*on_event)(struct os_timer_listener *self,
                   const os_timer_event *event);
} os_timer_listener;

typedef struct os_timer_encoder_sample
{
  _Alignas(8) int64_t position;      /* 64-bit wrap-extended signed logical position */
  uint32_t            raw_counter;   /* Instantaneous hardware counter value */
  os_timer_dir        direction;     /* Instantaneous counting direction */
  int32_t             wraps;         /* Net signed wrap count (clamped to INT32 range) */
  uint32_t            overflow_irqs; /* Cumulative wrap overflow interrupts processed */
} os_timer_encoder_sample;

_Static_assert(sizeof(os_timer_encoder_sample) == 24u,
               "os_timer_encoder_sample must be 24 bytes");
_Static_assert(_Alignof(os_timer_encoder_sample) == 8u,
               "os_timer_encoder_sample must be 8-byte aligned");

typedef struct os_timer_capture_sample
{
  _Alignas(8) uint64_t timestamp_ticks;   /* 64-bit monotonic capture timestamp in ticks */
  uint64_t             timestamp_ns;      /* Monotonic capture timestamp in nanoseconds */
  uint64_t             period_ticks;      /* Measured signal period in ticks (0 if unavailable) */
  uint64_t             period_ns;         /* Measured signal period in ns (0 if unavailable) */
  uint64_t             pulse_ticks;       /* Active pulse width in ticks (PULSE_WIDTH/PWM_INPUT) */
  uint64_t             pulse_ns;          /* Active pulse width in ns (PULSE_WIDTH/PWM_INPUT) */
  uint32_t             duty_ppm;          /* Duty cycle in [0..1000000] ppm (0 if period == 0) */
  uint32_t             seq;               /* Monotonic capture sequence (0 = no sample yet) */
  uint32_t             overflow_count;    /* Cumulative counter overflows since start */
  uint32_t             overcapture_count; /* Cumulative hardware overcapture events */
} os_timer_capture_sample;

_Static_assert(sizeof(os_timer_capture_sample) == 64u,
               "os_timer_capture_sample must be 64 bytes");
_Static_assert(_Alignof(os_timer_capture_sample) == 8u,
               "os_timer_capture_sample must be 8-byte aligned");

/* Static device capability and DTB configuration snapshot */
typedef struct os_timer_info
{
  uint32_t               caps;            /* Bitmask of os_timer_caps */
  os_timer_mode          default_mode;    /* Static DTB mode */
  uint32_t               timer_clk_hz;    /* Hardware timer kernel clock (Hz) */
  uint32_t               tick_hz;         /* Effective tick rate (Capture/Counter) */
  uint32_t               counter_bits;    /* 16 or 32 */
  os_timer_trgo          trgo;            /* Configured master trigger output */
  os_timer_encoder_scale encoder_scale;   /* X1 / X2 / X4 (NONE if non-encoder) */
  os_timer_capture_mode  capture_mode;    /* EDGE / PULSE_WIDTH / PWM_INPUT */
  os_timer_capture_edge  capture_edge;    /* RISING / FALLING / BOTH */
  uint8_t                capture_channel; /* 1..4 (0 if non-capture) */
  uint8_t                input_filter;    /* 0..15 hardware digital filter */
  uint8_t                input_prescaler; /* 1/2/4/8 (0 if non-capture) */
  bool                   period_mutable;  /* True if period reconfiguration is permitted */
} os_timer_info;

_Static_assert(sizeof(os_timer_info) == 40u, "os_timer_info must be 40 bytes");
_Static_assert(_Alignof(os_timer_info) == 4u, "os_timer_info must be 4-byte aligned");

/* Dynamic runtime state snapshot */
typedef struct os_timer_state
{
  _Alignas(8) uint64_t desired_period_ns; /* Requested Counter period/delay (ns), else 0 */
  uint64_t             actual_period_ns;  /* Achieved Counter period/delay (ns), else 0 */
  uint64_t             event_count;       /* Cumulative primary events (expire/capture/wrap) */
  uint32_t             overflow_count;    /* Cumulative counter overflows (saturating) */
  uint32_t             overcapture_count; /* Cumulative overcaptures (saturating) */
  uint32_t             error_count;       /* Cumulative backend errors (saturating) */
  uint32_t             event_seq;         /* Latest monotonic event sequence */
  os_timer_mode        active_mode;       /* Current active mode */
  uint32_t             cancel_count;      /* Cumulative OS_CANCELLED waits */
  uint32_t             timeout_count;     /* Cumulative OS_TIMEOUT waits */
  bool                 running;           /* True while hardware counter is running */
  bool                 listener_bound;    /* True while os_timer_listener is installed */
  uint8_t              reserved[2];       /* Explicit zero-initialized ABI padding */
} os_timer_state;

_Static_assert(sizeof(os_timer_state) == 56u, "os_timer_state must be 56 bytes");
_Static_assert(_Alignof(os_timer_state) == 8u, "os_timer_state must be 8-byte aligned");

/* ===== Lifecycle (exclusive single session; close drains waiters & listener) ===== */
os_result os_timer_open(const os_timer_alias *alias, os_timer *out);
os_result os_timer_open_path(const char *path, os_timer *out);
os_result os_timer_open_device(const struct os_device_desc *dev, os_timer *out);
os_result os_timer_close(os_timer timer, os_deadline deadline);
os_result os_timer_abort(os_timer timer);

/* ===== Static Info, Dynamic State & Intrusive ISR Listener ===== */
os_result os_timer_get_info(os_timer timer, os_timer_info *out);
os_result os_timer_get_state(os_timer timer, os_timer_state *out);
os_result os_timer_set_listener(os_timer timer,
                                os_timer_listener *listener,
                                uint32_t event_mask);

/* ===== Common Start / Stop & Live Counter Query ===== */
os_result os_timer_start(os_timer timer);
os_result os_timer_stop(os_timer timer);
os_result os_timer_get_counter(os_timer timer,
                               uint64_t *out_ticks,
                               uint64_t *out_ns);

/* ===== Mode 1: Counter (Periodic / One-Shot) ===== */
os_result os_timer_start_periodic(os_timer timer, uint64_t period_ns);
os_result os_timer_start_oneshot(os_timer timer, uint64_t delay_ns);
os_result os_timer_set_period_ns(os_timer timer, uint64_t period_ns);
os_result os_timer_wait(os_timer timer,
                        os_timer_event *out_event,
                        os_deadline deadline);

/* ===== Mode 2: Quadrature Encoder ===== */
os_result os_timer_encoder_read(os_timer timer, os_timer_encoder_sample *out);
os_result os_timer_encoder_reset(os_timer timer, int64_t initial_position);

/* ===== Mode 3: Input Capture (Edge / Pulse Width / PWM Input) ===== */
os_result os_timer_capture_read(os_timer timer, os_timer_capture_sample *out);
os_result os_timer_capture_wait(os_timer timer,
                                os_timer_capture_sample *out,
                                os_deadline deadline);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_TIMER_H */
```

#### 公开 API 关键语义与全量边界条件矩阵（零歧义）

1. **入口出参清零铁律**：
   - `os_timer_open*` 入口若 `out != NULL` 立即置 `*out = OS_TIMER_INVALID`；
   - `os_timer_get_info` / `get_state` / `encoder_read` / `capture_read` / `capture_wait` / `wait` 入口若输出指针非空，立即 `memset(out, 0, sizeof(*out))`；`os_timer_get_counter()` 允许 `out_ticks` 或 `out_ns` **任一为空**（二者皆空才返 `OS_INVALID_ARGUMENT`），非空出参入口立即清零。
2. **模式门控（Fail-Closed，`OS_UNSUPPORTED` + `OS_TIMER_ERR_MODE_MISMATCH`）**：
   - **Counter 节点**（`default_mode == OS_TIMER_MODE_PERIODIC || OS_TIMER_MODE_ONESHOT`）：允许 `start`、`start_periodic`、`start_oneshot`、`stop`、`set_period_ns`、`get_counter`、`wait`、`set_listener(EXPIRE)`；调用 `encoder_*` 或 `capture_*` 返回 **`OS_UNSUPPORTED` + `OS_TIMER_ERR_MODE_MISMATCH`**。
   - **Encoder 节点**（`default_mode == OS_TIMER_MODE_ENCODER`）：允许 `start`、`stop`、`get_counter`（返回硬件计数值与 `0 ns`）、`encoder_read`、`encoder_reset`、`set_listener(OVERFLOW)`；调用 `start_periodic` / `start_oneshot` / `set_period_ns` / `wait` / `capture_*` 返回 **`OS_UNSUPPORTED` + `OS_TIMER_ERR_MODE_MISMATCH`**。
   - **Capture 节点**（`default_mode == OS_TIMER_MODE_CAPTURE`）：允许 `start`、`stop`、`get_counter`、`capture_read`、`capture_wait`、`set_listener(CAPTURE | OVERFLOW | OVERCAPTURE)`；调用 `start_periodic` / `start_oneshot` / `set_period_ns` / `wait` / `encoder_*` 返回 **`OS_UNSUPPORTED` + `OS_TIMER_ERR_MODE_MISMATCH`**。
3. **运行态启停、`period_mutable` 与 `desired_period_ns` 统一契约（零重叠歧义）**：
   - **所有启动接口一致拒绝重入**：无论调用 `os_timer_start()`、`os_timer_start_periodic()` 还是 `os_timer_start_oneshot()`，只要 `d->running == true`，一律确定性返回 **`OS_BUSY`**（调用方须先 `os_timer_stop()`，或对运行中的 Counter 使用 `os_timer_set_period_ns()` 无毛刺在线调频）。
   - **不可变周期强门控**：当 `d->info.period_mutable == false` 时，`os_timer_set_period_ns()`、`os_timer_start_periodic()` 与 `os_timer_start_oneshot()` 一律拒绝并返回 **`OS_PERMISSION_DENIED` + `OS_TIMER_ERR_IMMUTABLE`**（不可变 Counter 只能经 `os_timer_start()` 按静态 DTB `default_mode` 与 `initial_period_ns` 启动）。
   - **`desired_period_ns` 精确追踪**：Counter 节点 `open()` 时初始化 `d->desired_period_ns = d->config.initial_period_ns`（Encoder/Capture 恒为 `0`）；`start_periodic(p)` / `start_oneshot(d)` / `set_period_ns(p)` 成功后更新 `d->desired_period_ns` 与 `d->actual_period_ns`；`os_timer_start()` 使用当前 `d->desired_period_ns`；`os_timer_get_state()` 同时回报 `desired_period_ns` 与 `actual_period_ns`；`close()` 时重置回 `d->config.initial_period_ns`。
   - **`os_timer_stop()` 幂等语义**：若 `d->running == false`（含 One-Shot 已自然到期自动停机），直接返回 `OS_OK`（不触发硬件停机、不递增 `error_count`），避免 One-Shot 到期边界产生竞态报错；若正在运行，停硬件后唤醒所有阻塞等待者返 `OS_CANCELLED`。
4. **全量边界条件表**：

| 边界输入 / 场景 | 确定性返回码（均带 `OS_DOMAIN_TIMER`） | 行为与计数影响 |
|---|---|---|
| 空指针参数（`alias`/`alias->name`/`path`/`dev`/`out`/`out_event` 为 `NULL`；`get_counter` 双出参皆 `NULL`；`listener != NULL && listener->on_event == NULL`） | `OS_INVALID_ARGUMENT` | 入口即拒绝，已提供的非空出参保持清零 |
| 句柄非法 / 过期代际号 / 已关闭 | `OS_NOT_FOUND` | 拒绝访问，不触碰硬件 |
| 重复 `os_timer_open*`（已有活跃会话） | `OS_BUSY` | 独占单会话语义 |
| `start*()` 时 `d->running == true` | `OS_BUSY` | 不扰动当前运行硬件 |
| `period_ns == 0` / `delay_ns == 0` 或超出硬件解算范围 | `OS_INVALID_ARGUMENT` + `OS_TIMER_ERR_PERIOD_RANGE` | 不修改 `desired_period_ns` 或硬件寄存器 |
| `!period_mutable` 下调 `set_period_ns` / `start_periodic` / `start_oneshot` | `OS_PERMISSION_DENIED` + `OS_TIMER_ERR_IMMUTABLE` | 保护固定时基节点（如同步 `TRGO`） |
| 跨模式调用或 `set_listener` 传入非本模式有效事件位 | `OS_UNSUPPORTED` + `OS_TIMER_ERR_MODE_MISMATCH` | 未知位（`event_mask & ~OS_TIMER_EV_ALL`）或 `event_mask == 0`（非空 `listener`）返 `OS_INVALID_ARGUMENT` |
| `wait` / `capture_wait` 传入 `OS_DEADLINE_IMMEDIATE`（`monotonic_ns == 0`） | 有待消费事件立即返 `OS_OK`；否则返 `OS_TIMEOUT` | **绝不阻塞且不初始化 `sem_t`**；无事件时饱和递增 `timeout_count` |
| `close(timer, OS_DEADLINE_IMMEDIATE)` 锁争用或仍有活跃操作 | 锁争用返 `OS_BUSY`；仍有 `active_ops > 0` 返 `OS_TIMEOUT` 并完整回滚 | 会话与监听器完好保留，调用方可重试 |
| `capture_read()` 在启动后尚无有效样本（`last_capture.seq == 0`） | `OS_UNAVAILABLE` + `OS_TIMER_ERR_NO_CAPTURE` | 出参已清零；一旦有样本即原子拷贝返 `OS_OK` |
| `encoder_reset()` 在 `X1` 模式传入超出 `[INT64_MIN/2, INT64_MAX/2]` | `OS_INVALID_ARGUMENT` | 零 UB 保护，不修改当前零点偏移 |
| 在 ISR 或关中断态调用线程专用 API | `OS_INVALID_CONTEXT` | 见下方上下文安全表 |

5. **调用上下文安全表**：

| 上下文类别 | 允许调用的 API | 禁止调用（返回 `OS_INVALID_CONTEXT`） |
|---|---|---|
| **线程态（Task，开中断）** | 全部 API | 无 |
| **ISR / `on_event` 回调** | `os_timer_abort`、`os_timer_get_info`、`os_timer_get_state`、`os_timer_get_counter`、`os_timer_encoder_read`、`os_timer_capture_read` | `os_timer_open*`、`os_timer_close`、`os_timer_set_listener`、`os_timer_start*`、`os_timer_stop`、`os_timer_set_period_ns`、`os_timer_encoder_reset`、`os_timer_wait`、`os_timer_capture_wait` |

### 2.3 后端侵入式契约与存储头（`backend/timer.h` & `backend/timer_storage.h`）

```c
/* nuttx/include/nuttx/typed/backend/timer.h */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_H

#include <nuttx/typed/platform.h>
#include <nuttx/typed/timer.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_timer_dev     os_timer_dev;
typedef struct os_timer_backend os_timer_backend;

/* Cross-SoC DTB family configuration (emitted by TimerFamily.cs; exact 12 fields) */
typedef struct os_timer_family_config_t
{
  _Alignas(8) uint64_t   initial_period_ns; /* Counter mode initial period/delay (0 for Enc/Cap) */
  uint32_t               capture_tick_hz;   /* Capture mode tick rate in Hz (0 for Counter/Enc) */
  os_timer_mode          mode;              /* PERIODIC / ONESHOT / ENCODER / CAPTURE */
  os_timer_trgo          trgo;              /* Master TRGO output (Counter mode only) */
  os_timer_encoder_scale encoder_scale;     /* X1 / X2 / X4 (Encoder mode only) */
  os_timer_capture_mode  capture_mode;      /* EDGE / PULSE_WIDTH / PWM_INPUT */
  os_timer_capture_edge  capture_edge;      /* RISING / FALLING / BOTH */
  uint8_t                input_filter;      /* 0..15 digital input filter (Encoder/Capture) */
  uint8_t                input_prescaler;   /* 1 / 2 / 4 / 8 (Capture EDGE only; else 1 or 0) */
  bool                   period_mutable;    /* Counter mode: allow period reconfiguration */
  bool                   ch_a_inverted;     /* Encoder channel A polarity inversion */
  bool                   ch_b_inverted;     /* Encoder channel B polarity inversion */
} os_timer_family_config_t;

_Static_assert(sizeof(os_timer_family_config_t) == 40u,
               "os_timer_family_config_t must be 40 bytes");
_Static_assert(_Alignof(os_timer_family_config_t) == 8u,
               "os_timer_family_config_t must be 8-byte aligned");

typedef struct os_timer_backend_ops
{
  /* Required lifecycle: open enables clock + HAL init + NVIC attach/enable;
   * close stops hardware + disables/detaches NVIC + HAL DeInit + disables clock.
   * Called in THREAD context under ctrl_lock, NO spinlock held.
   */
  os_result (*open)(os_timer_backend *hw);
  os_result (*close)(os_timer_backend *hw);

  /* Required common control (THREAD context under ctrl_lock, NO spinlock held): */
  os_result (*start)(os_timer_backend *hw,
                     os_timer_mode active_mode,
                     uint64_t period_ns,
                     uint64_t *out_actual_period_ns);
  os_result (*stop)(os_timer_backend *hw);

  /* ISR-safe live counter read (atomic under backend spinlock) */
  os_result (*get_counter)(os_timer_backend *hw,
                           uint64_t *out_ticks,
                           uint64_t *out_ns);

  /* Optional: required iff Counter mode & period_mutable == true */
  os_result (*set_period_ns)(os_timer_backend *hw,
                             uint64_t period_ns,
                             uint64_t *out_actual_period_ns);

  /* Optional: required iff OS_TIMER_CAP_ENCODER is set.
   * encoder_read MUST be ISR-safe (atomic under backend spinlock).
   * Note: backend populates position/raw_counter/direction/wraps; timer.c stamps overflow_irqs.
   */
  os_result (*encoder_read)(os_timer_backend *hw,
                            os_timer_encoder_sample *out);
  os_result (*encoder_reset)(os_timer_backend *hw,
                             int64_t initial_position);
} os_timer_backend_ops;

struct os_timer_backend
{
  const os_timer_backend_ops *ops;
  os_timer_info               info;  /* Populated by backend before register */
  os_timer_dev               *owner; /* Bound by os_timer_register_device() */
};

os_result os_timer_register_device(const os_device_desc *dev,
                                   os_timer_backend *hw);
void      os_timer_family_reset(void);

/* ===== ISR-safe backend -> core raw event notifications =====
 * Backend MUST release its own spinlock BEFORE calling these functions!
 * timer.c is the SINGLE OWNER of capture_seq, overflow_count, overcapture_count,
 * and overflow_irqs: backend passes raw measurements (leaving seq/overflow_count/
 * overcapture_count as 0 in sample), and timer.c stamps them under session.lock.
 */
void os_timer_hw_notify_expire(os_timer_backend *hw, bool oneshot_stopped);
void os_timer_hw_notify_overflow(os_timer_backend *hw, uint64_t raw_cnt);
void os_timer_hw_notify_capture(os_timer_backend *hw,
                                const os_timer_capture_sample *sample,
                                bool overcaptured);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_H */
```

存储头（`nuttx/include/nuttx/typed/backend/timer_storage.h`，对齐 `wdt_storage.h` 32/64 位双平台字长自适应规范）：

```c
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/timer_storage.h> may only be included by generated firmware code or the kernel timer family runtime."
#endif

#include <nuttx/typed/backend/timer.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 256 B on 32-bit MCU, 320 B on 64-bit Host ASan (matches wdt_storage.h) */
#define OS_TIMER_SYNC_STORAGE_WORDS (sizeof(uintptr_t) == 4u ? 32u : 40u)

struct os_timer_dev
{
  const os_device_desc     *dev;
  os_timer_backend         *hw;
  os_timer_listener        *listener;
  os_timer_family_config_t  config;
  os_timer_info             info;
  os_timer_capture_sample   last_capture;
  os_timer_event            last_expire;
  uint64_t                  desired_period_ns;
  uint64_t                  actual_period_ns;
  uint64_t                  event_count;
  uint32_t                  listener_mask;
  uint32_t                  run_gen;
  uint32_t                  overflow_count;
  uint32_t                  overcapture_count;
  uint32_t                  error_count;
  uint32_t                  event_seq;
  uint32_t                  capture_seq;
  uint32_t                  cancel_count;
  uint32_t                  timeout_count;
  uint32_t                  consumed_capture_seq;
  uint32_t                  pending_expire_count;
  os_timer_mode             active_mode;
  bool                      initialized;
  bool                      registered;
  bool                      running;
  bool                      resetting;
  _Alignas(uint64_t) uint64_t sync_storage[OS_TIMER_SYNC_STORAGE_WORDS];
};

_Static_assert((offsetof(struct os_timer_dev, sync_storage) %
                _Alignof(uint64_t)) == 0u,
               "os_timer_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_STORAGE_H */
```

### 2.4 族运行时并发模型、单一叶自旋锁、零丢中止等待者与安全关闭

1. **单一叶自旋锁与严格单调锁层级**（彻底消除 `priv->lock` / `session.lock` 双自旋锁嵌套，严格对齐 `wdt.c`）：
   ```c
   typedef struct timer_sync_state
   {
     os_typed_reg_node      reg_node;
     os_typed_session       session;       /* session.lock is the SOLE core-layer spinlock */
     os_typed_pi_lock       ctrl_lock;     /* Thread-only serialization of open/close/start/stop/set_period/reset/set_listener */
     os_typed_listener_slot listener_slot; /* Detach -> Drain -> Install */
     timer_waiter          *waiters_head;
   } timer_sync_state;
   ```
   ```text
   g_timer_reg.lock (仅存在于 os_typed_reg_find/add/reset 内部，绝不跨 ctrl_lock 或 session.lock 持有)

   ctrl_lock (os_typed_pi_lock，仅线程态，严禁在持有任何自旋锁时获取)
     < session.lock (spinlock_t，族运行时唯一核心自旋锁，保护会话/running/run_gen/计数/listener/waiters)
       < backend->lock (spinlock_t，后端叶锁；调用 os_timer_hw_notify_* 前必须先释放!)
   ```
   - 全部控制面操作（`open` / `close` / `start*` / `stop` / `set_period_ns` / `encoder_reset` / `set_listener`）均在线程态获取 `ctrl_lock` 串行化，且调用后端 `ops->open/close/start/stop/set_period_ns/encoder_reset` 时**不持有任何自旋锁**。
   - 全部 ISR-safe 读路径（`get_counter`、`encoder_read`、`capture_read`、`get_info`、`get_state`、`abort`）**绝不获取 `ctrl_lock`**，直接经 `os_typed_session_acquire_op(..., allow_isr = true, ...)` + 极短 `session.lock` / `backend->lock` 亚微秒完成。
   - **饱和计数与域规范化**：所有 32 位累加器（`pending_expire_count`、`overflow_count`、`overcapture_count`、`error_count`、`cancel_count`、`timeout_count`）一律使用 `x = os_typed_sat_add_u32(x, 1u)` 防回绕；后端返回值一律经 `os_typed_norm_res(res, OS_DOMAIN_TIMER)` 规范化错误域，且后端失败时饱和递增 `d->error_count`。
   - **`timer.c` 唯一计数所有权**：`os_timer_hw_notify_overflow` 递增 `d->overflow_count`；`os_timer_hw_notify_capture` 递增 `d->capture_seq`（并在 `overcaptured == true` 时递增 `d->overcapture_count`）后直接覆写 `sample.seq = d->capture_seq`、`sample.overflow_count = d->overflow_count`、`sample.overcapture_count = d->overcapture_count` 写入 `d->last_capture`；`os_timer_encoder_read()` 在后端填充 `position/raw_counter/direction/wraps` 后，由 `timer.c` 在 `session.lock` 下填入 `out->overflow_irqs = d->overflow_count`。

2. **快启 ISR 竞态封堵（`start*()` Pre-Arm + Rollback 协议）**：
   - 在 `start_common()`（已持 `ctrl_lock`）中，先取 `session.lock` 校验句柄、模式、`!d->running`（否则返 `OS_BUSY`）与 `period_mutable`，保存回滚快照（`prev_mode` / `prev_desired` / `prev_actual`），**在调用 `hw->ops->start()` 之前先预置运行态**：
     ```c
     if (++d->run_gen == 0u)
       {
         d->run_gen = 1u;
       }
     d->running = true;
     d->active_mode = target_mode;
     d->desired_period_ns = req_period_ns;
     d->actual_period_ns = 0u;
     d->pending_expire_count = 0u;
     memset(&d->last_expire, 0, sizeof(d->last_expire));
     memset(&d->last_capture, 0, sizeof(d->last_capture));
     d->capture_seq = 0u;
     d->consumed_capture_seq = 0u;
     ```
     随后释放 `session.lock` 并调用 `res = d->hw->ops->start(d->hw, target_mode, req_period_ns, &actual_ns)`。
   - 若 `res.code != OS_OK`：重取 `session.lock` 完整回滚 `d->running = false`、`d->active_mode = prev_mode`、`d->desired_period_ns = prev_desired`、`d->actual_period_ns = prev_actual`，饱和递增 `d->error_count` 后返回错误。
   - 若 `res.code == OS_OK`：重取 `session.lock` 写入 `d->actual_period_ns = actual_ns`，**绝不无条件重写 `d->running = true`**——因为极短 One-Shot（如 1 µs）可能在 `hw->ops->start()` 返回前即已触发 ISR 并将 `d->running` 合法清为 `false`，预置机制保证了该 ISR 必见 `d->running == true` 与有效 `run_gen`，且返回后自动保留其已停机状态！

3. **零丢中止 / 零 UAF 栈上等待者协议（`os_timer_wait` & `os_timer_capture_wait`）**：
   - 入口先 `uint32_t start_abort_seq = 0u; OS_TRY(os_typed_session_acquire_op(&priv->session, timer.v, OS_DOMAIN_TIMER, false, &start_abort_seq));`。
   - 第一阶段（持 `session.lock` 快检）：
     - 若 `d->resetting || os_typed_session_is_aborted_locked(&priv->session, start_abort_seq)` → 饱和递增 `d->cancel_count`，解锁 + `release_op`，返 `OS_CANCELLED`。
     - 若存在待消费事件（Counter: `d->pending_expire_count > 0u` → 递减并拷出 `d->last_expire`；Capture: `d->last_capture.seq != 0u && d->last_capture.seq != d->consumed_capture_seq` → 更新 `d->consumed_capture_seq = d->last_capture.seq` 并拷出 `d->last_capture`）→ 解锁 + `release_op`，立即返 `OS_OK`。
     - 若 `deadline.monotonic_ns == 0u`（`OS_DEADLINE_IMMEDIATE`）→ 饱和递增 `d->timeout_count`，解锁 + `release_op`，立即返 `OS_TIMEOUT`（零 `sem_t` 开销）。
   - 第二阶段（锁外初始化栈上 `timer_waiter w` 含 `nxsem_init(&w.sem, 0, 0)`，随后重取 `session.lock` **二次复核**）：
     - 再次检查 `d->resetting || os_typed_session_is_aborted_locked(&priv->session, start_abort_seq)` 与待消费事件（封堵 `acquire_op` 至挂链窗口内的并发 `abort()`/`stop()`/`close()` 或刚到达的 ISR 事件！）；若命中则解锁 + `nxsem_destroy(&w.sem)` + `release_op` 并返回对应结果。
     - 否则挂链 `w` 至 `priv->waiters_head`（`w.linked = true`），解锁调用 `wait_res = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_TIMER)`。
   - 第三阶段（唤醒方与等待方收尾）：
     - 唤醒方（`os_timer_hw_notify_*` / `os_timer_abort` / `os_timer_stop` / `os_timer_close`）在 `session.lock` 下摘除匹配节点（`w->linked = false`）、拷贝数据并链入局部 `wake_head`；**释放 `session.lock` 后**严格先保存 `next = w->wake_next` 再 `nxsem_post(&w->sem)`（100% 杜绝栈帧 UAF）。
     - 等待方返回后重取 `session.lock`：
       - 若 `w.linked`：摘链并置 `w.linked = false`；若 `d->resetting || os_typed_session_is_aborted_locked(&priv->session, start_abort_seq)` 则饱和递增 `cancel_count` 返 `OS_CANCELLED`，否则饱和递增 `timeout_count` 返 `OS_TIMEOUT`，解锁后 `nxsem_destroy(&w.sem)` + `release_op`。
       - 若 `!w.linked`：解锁；若 `wait_res.code != OS_OK` 须先 `nxsem_wait_uninterruptible(&w.sem)` 排空在途 `post` 再 `nxsem_destroy(&w.sem)`；若 `w.has_event` 交付事件返 `OS_OK`（消灭超时/到达临界丢事件），否则在 `session.lock` 下饱和递增 `cancel_count` 并返 `OS_CANCELLED`。

4. **双计护栏 UAF-Proof ISR 监听器（严格对齐 `wdt.c:282-324`）**：
   - **`os_timer_set_listener(timer, listener, event_mask)`**：线程态获取 `ctrl_lock` → 校验非空 `listener` 时 `on_event != NULL`、`event_mask != 0`、`event_mask` 仅含本模式合法位 → 调 `os_typed_listener_slot_begin_update(&priv->listener_slot, &priv->session.lock, &priv->session.closing, &d->resetting, &flags)` → 校验句柄匹配 → **Detach**（`d->listener = NULL; d->listener_mask = 0u;`）→ **Drain**（`os_typed_listener_slot_drain_locked(&priv->listener_slot, &priv->session.lock, &flags)` 等待全部在途 ISR 回调退出）→ **Install**（装入新 `listener` 与 `event_mask`）→ `os_typed_listener_slot_end_update(...)` → 释放 `ctrl_lock`。
   - **ISR 派发**：在 `session.lock` 下检查 `d->initialized && !d->resetting && d->running`（或 One-Shot 到期前 `d->running`），完成计数更新与 `wake_head` 摘除后，若 `d->listener != NULL && d->listener->on_event != NULL && (d->listener_mask & ev_mask) != 0u && priv->session.open && !priv->session.closing`：
     1. 双重进入：`os_typed_session_try_enter_op_locked(&priv->session)` 且 `os_typed_listener_slot_enter_locked(&priv->listener_slot)`（后者失败时退回 `session` 计数并通知 quiesce）；
     2. 拷贝局部 `cb = d->listener`、`fn = cb->on_event` 与局部 `os_timer_event ev`；
     3. 释放 `session.lock` → 先 `post_detached_waiters(wake_head)`，再无锁调用 `fn(cb, &ev)`；
     4. 重取 `session.lock` 依次 `wake_l = os_typed_listener_slot_leave_locked(...)` 与 `wake_s = os_typed_session_leave_op_locked(...)` → 释放 `session.lock` → 分别 `notify_quiesce`。
     该双计协议保证只要仍有 ISR 回调在执行，`active_ops > 0` 且 `active_callbacks > 0`，`os_timer_close()` 与 `os_timer_set_listener(NULL)` 均绝对无法释放监听器或关闭底层时钟。

5. **Detach-Before-Drain 与完整回滚的 `os_timer_close(timer, deadline)`（对齐 `core.c:591-596`）**：
   1. 拒绝 ISR/关中断态，解析句柄获取 `(slot, gen, d)`，按 `deadline` 获取 `ctrl_lock`。
   2. 持 `session.lock` 校验 `slot/gen/open/!closing/!resetting`（不匹配则解锁 + 释 `ctrl_lock` 返 `OS_NOT_FOUND`）；随后置 `priv->session.closing = true; priv->session.abort_seq++;`，**立即暂存并摘除监听器**（`saved_listener = d->listener; saved_mask = d->listener_mask; d->listener = NULL; d->listener_mask = 0u;` 阻断任何新 ISR 回调进入），摘除全部阻塞等待者入 `wake_head` 并置 `aborted = true`，解锁 `session.lock`。
   3. 锁外执行 `post_detached_waiters(wake_head)` 与 `os_typed_sem_drain(&priv->session.quiesce_sem)`。
   4. 调用 `res = os_typed_session_wait_quiesce(&priv->session, deadline, OS_DOMAIN_TIMER)`：
      - 若 `res.code != OS_OK`（例如超时）：因 `core.c:591-596` 内部已自动调用 `os_typed_session_cancel_close_locked(&priv->session)` 将 `closing` 恢复为 `false`，此时 `close()` 仍持有 `ctrl_lock`（无并发 `set_listener` 竞态），直接在 `session.lock` 下恢复 `d->listener = saved_listener; d->listener_mask = saved_mask;`，解锁并释放 `ctrl_lock` 后返回 `res`（会话完好回滚至可用态，调用方可重试关闭或继续使用）。
   5. 一旦 `wait_quiesce` 返回 `OS_OK`（`active_ops == 0`，且由双计护栏保证 `active_callbacks == 0`）：
      - 若 `d->running`：调 `d->hw->ops->stop(d->hw)` 并在 `session.lock` 下清 `d->running = false`；
      - 调 `d->hw->ops->close(d->hw)`（释放 IRQ/HAL/时钟）；
      - 在 `session.lock` 下清零会话期瞬态字段（`last_capture`/`last_expire`/`pending_expire_count`/`capture_seq`/`consumed_capture_seq`/`actual_period_ns`）并将 `desired_period_ns` 复位为 `d->config.initial_period_ns`、`active_mode` 复位为 `d->config.mode`；
      - 调用 `os_typed_session_finish_close(&priv->session)`（`open = false`、`closing = false`、`generation++`），释放 `ctrl_lock`，返回 `OS_RESULT_OK`。

6. **`os_timer_register_device()` Fail-Closed 校验与 `os_timer_family_reset()` 7 步确定性拆卸**：
   - 注册校验：`dev->family == OS_FAMILY_TIMER`、`ops->open/close/start/stop/get_counter` 非空、**`(hw->info.caps & ~OS_TIMER_CAP_ALL_MASK) == 0u`**、能力位与静态模式 1:1 匹配（Encoder 须 `CAP_ENCODER` + `encoder_read/reset`；Capture 须 `CAP_CAPTURE`；`PWM_INPUT` 须 `CAP_CAPTURE_PWM_IN`；`period_mutable` 须 `set_period_ns != NULL`）、`counter_bits ∈ {16, 32}`、`timer_clk_hz > 0`、`input_filter <= 15`；重复注册或已有打开会话返 `OS_BUSY`。
   - **`os_timer_family_reset()` 确定性 7 步顺序**（对齐 `wdt.c:327-410`）：
     1. `cur = os_typed_reg_reset(&g_timer_reg)` 摘除全部已注册设备，阻断一切后续句柄查找；
     2. 对每个已初始化设备取 `session.lock`，置 `d->resetting = true`、`priv->session.closing = true`、`priv->session.abort_seq++`、`d->listener = NULL`、`d->listener_mask = 0u`，摘除全部等待者入 `wake_head` 并记录 `was_open`/`was_running`，解锁；
     3. 锁外 `post_detached_waiters(wake_head)`；
     4. 重取 `session.lock` 执行 `os_typed_listener_slot_drain_locked(&priv->listener_slot, &priv->session.lock, &flags)` 排空全部在途 ISR 回调并解锁；
     5. 若 `was_running` 调用 `(void)d->hw->ops->stop(d->hw)`；若 `was_open` 调用 `(void)d->hw->ops->close(d->hw)`；
     6. 按初始化逆序销毁原语：`os_typed_listener_slot_destroy` → `os_typed_pi_lock_destroy` → `os_typed_session_destroy`；
     7. 置 `d->hw->owner = NULL` 并清零全部设备状态标志与计数。

---

## 3. STM32H743 vs STM32H723 硅片能力矩阵与时钟规则

### 3.1 实仓核实的 STM32H7 全量 TIM 硬件能力与中断矩阵

以下寄存器基址、APB 门控、能力宏（`IS_TIM_*_INSTANCE`）及 NVIC 中断号均已逐一对照实仓 `stm32h743xx.h`、`stm32h723xx.h`、`Stm32H7BaseRoutes.cs` 与 `H723HalRoutes.cs` 核实：

| 实例 | 基址 | 总线门控（`LL_*`） | 位宽 | 通道数 | Encoder (`SMS 1..3`) | Slave / PWM Input (`SMS=RESET`) | TRGO (`MMS`) | Update / Global IRQ | CC 独立 IRQ（**Capture & Encoder 双挂**） | 跨实例共享 IRQ 风险（`ResourceKey("irq", "IRQ:N")` 自动拦截） | H743 | H723 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| **TIM1** | `0x40010000` | `APB2_GRP1` bit0 | 16-bit | 4 | **是** | **是** (CH1/2) | 是 | `TIM1_UP_IRQn (25)` | `TIM1_CC_IRQn (27)` | 独立（**Capture 与 Encoder 均需双 IRQ 拆分**） | ✓ | ✓ |
| **TIM2** | `0x40000000` | `APB1_GRP1` bit0 | **32-bit** | 4 | **是** | **是** (CH1/2) | 是 | `TIM2_IRQn (28)` | — | 独立 | ✓ | ✓ |
| **TIM3** | `0x40000400` | `APB1_GRP1` bit1 | 16-bit | 4 | **是** | **是** (CH1/2) | 是 | `TIM3_IRQn (29)` | — | 独立（双板已被 `bl0`/`pwm0..1` 占用） | ✓ | ✓ |
| **TIM4** | `0x40000800` | `APB1_GRP1` bit2 | 16-bit | 4 | **是** | **是** (CH1/2) | 是 | `TIM4_IRQn (30)` | — | 独立（H723 已被 `pwm2` 占用；**H743 空闲**） | ✓ | ✓ |
| **TIM5** | `0x40000C00` | `APB1_GRP1` bit3 | **32-bit** | 4 | **是** | **是** (CH1/2) | 是 | `TIM5_IRQn (50)` | — | 独立（**双板均空闲，32-bit Counter 首选！**） | ✓ | ✓ |
| **TIM6** | `0x40001000` | `APB1_GRP1` bit4 | 16-bit | **0** | 否 | 否 | 是 | `TIM6_DAC_IRQn (54)` | — | **与 DAC1/2 欠载中断共享 `IRQ:54`**（H723 已被 `adc1_wave` 占用） | ✓ | ✓ |
| **TIM7** | `0x40001400` | `APB1_GRP1` bit5 | 16-bit | **0** | 否 | 否 | 是 | `TIM7_IRQn (55)` | — | 独立（基本定时 Counter 专用） | ✓ | ✓ |
| **TIM8** | `0x40010400` | `APB2_GRP1` bit1 | 16-bit | 4 | **是** | **是** (CH1/2) | 是 | `TIM8_UP_TIM13_IRQn (44)` | `TIM8_CC_IRQn (46)` | **与 TIM13 共享 `IRQ:44`**（**Capture 与 Encoder 均需双 IRQ 拆分**） | ✓ | ✓ |
| **TIM12** | `0x40001800` | `APB1_GRP1` bit6 | 16-bit | 2 | 否 | **是** (CH1/2) | 是 | `TIM8_BRK_TIM12_IRQn (43)` | — | 独立于 `Timer` 的 `TIM8`（`Timer` 不使用 `TIM8_BRK`） | ✓ | ✓ |
| **TIM13** | `0x40001C00` | `APB1_GRP1` bit7 | 16-bit | 1 | 否 | 否 | **否** | `TIM8_UP_TIM13_IRQn (44)` | — | **与 TIM8 UP 共享 `IRQ:44`** | ✓ | ✓ |
| **TIM14** | `0x40002000` | `APB1_GRP1` bit8 | 16-bit | 1 | 否 | 否 | **否** | `TIM8_TRG_COM_TIM14_IRQn (45)` | — | 独立于 `Timer` 的 `TIM8`（`Timer` 不使用 `TIM8_TRG_COM`） | ✓ | ✓ |
| **TIM15** | `0x40014000` | `APB2_GRP1` bit16 | 16-bit | 2 | 否 | **是** (CH1/2) | 是 | `TIM15_IRQn (116)` | — | 独立（**双板均空闲，PWM Input 首选！**） | ✓ | ✓ |
| **TIM16** | `0x40014400` | `APB2_GRP1` bit17 | 16-bit | 1 | 否 | 否 | **否** | `TIM16_IRQn (117)` | — | 独立 | ✓ | ✓ |
| **TIM17** | `0x40014800` | `APB2_GRP1` bit18 | 16-bit | 1 | 否 | 否 | **否** | `TIM17_IRQn (118)` | — | 独立 | ✓ | ✓ |
| **TIM23** | `0x4000E000` | `APB1_GRP2` bit24 | **32-bit** | 4 | **是** | **是** (CH1/2) | 是 | `TIM23_IRQn (161)` | — | 独立 | ✗ | ✓ |
| **TIM24** | `0x4000E400` | `APB1_GRP2` bit25 | **32-bit** | 4 | **是** | **是** (CH1/2) | 是 | `TIM24_IRQn (162)` | — | 独立 | ✗ | ✓ |

### 3.2 APB1/APB2 定时器核时钟倍频与范围计算

复用既有 `stm32h7_start.c:1267-1312` 的 **`stm32h7_tim_clock_hz(uint8_t apb_bus)`** 与 Host 侧 **`Stm32H7ClockPlan.TimKernelHz(TIMPeripheral)`**（完全单一真相源，零重复逻辑）：
- 默认 `RCC_CFGR.TIMPRE = 0`：`TIMxCLK = (APB_Div == 1) ? PCLKx : (2 * PCLKx)`；当 `TIMPRE = 1` 且 `APB_Div ∈ {1,2,4}` 时 `TIMxCLK = HCLK`，否则 `4 * PCLKx`。
- 双板实算：
  - **`ics-stm32h743xi`**：`HCLK = 240 MHz`、`APB1/2 Div = 2`（`PCLK1/2 = 120 MHz`）→ **`TIMxCLK = 240 MHz`**（单 tick 分辨率 **4.17 ns**；32-bit `TIM5` 在 `PSC=0` 下单周期达 **17.89 s**，带 `PSC=65535` 最大周期 > **13.5 天**；16-bit `TIM7/TIM15` 带 `PSC=65535` 最大周期 **17.89 s**）。
  - **`ics-stm32h723zg`**：`HCLK = 275 MHz`、`APB1/2 Div = 2`（`PCLK1/2 = 137.5 MHz`）→ **`TIMxCLK = 275 MHz`**（单 tick 分辨率 **3.64 ns**；32-bit `TIM5` 在 `PSC=0` 下单周期达 **15.62 s**，带 `PSC=65535` 最大周期 > **11.8 天**；16-bit `TIM7/TIM15` 带 `PSC=65535` 最大周期 **15.62 s**）。
- **周期求解精度（64/128 位纯整数无溢出，Host 与 MCU 完全同构）**：
  - 给定 `period_ns`（满足 `total_ticks >= 2`）：`arr_max = is_32bit ? 0xFFFFFFFFu : 0xFFFFu`（满量程，不截短为 PWM 占空比上界），以 `min_div = ceil(total_ticks / (arr_max + 1))` 计算最小预分频 `psc = min_div - 1`（最大化计数分辨率），再四舍五入 `arr = round(total_ticks / min_div) - 1`（夹紧至 `[1, arr_max]`）；若 `min_div > 65536` 或 `total_ticks < 2` 返回 **`OS_INVALID_ARGUMENT` + `OS_TIMER_ERR_PERIOD_RANGE`**。

---

## 4. STM32H7 后端实现规范（`stm32h7_timer.c` — 控制面 HAL + 数据面/ISR LL）

### 4.1 驱动头与私有状态（`modules/ST/soc/stm32/h7/native/include/stm32h7_timer.h`）

```c
#ifndef __MODULES_ST_STM32H7_INCLUDE_STM32H7_TIMER_H
#define __MODULES_ST_STM32H7_INCLUDE_STM32H7_TIMER_H

#include <arch/chip/stm32h7_variant.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef USE_HAL_DRIVER

struct stm32h7_timer_driver_config
{
  TIM_TypeDef *instance;
  uint32_t     instance_number; /* 1..8, 12..17, 23..24 */
  uint32_t     initial_psc;     /* Host-solved initial PSC (Counter/Capture) */
  uint32_t     initial_arr;     /* Host-solved initial ARR (Counter; full-scale for Enc/Cap) */
  uint8_t      apb_bus;         /* 1 = APB1, 2 = APB2 */
  uint8_t      capture_channel; /* 1..4 for Capture mode, 0 otherwise */
  bool         is_32bit;
  bool         has_encoder;
  bool         has_slave_mode;
  bool         has_trgo;
  bool         has_split_cc_irq; /* true for TIM1/TIM8 in Capture OR Encoder mode (CC_IRQn at index 1) */
};

typedef struct stm32h7_timer_priv_storage
{
  _Alignas(8) uint8_t opaque[384];
} stm32h7_timer_priv_storage;

_Static_assert(sizeof(stm32h7_timer_priv_storage) == 384u,
               "stm32h7_timer_priv_storage must be 384 bytes");
_Static_assert(_Alignof(stm32h7_timer_priv_storage) == 8u,
               "stm32h7_timer_priv_storage must be 8-byte aligned");

OS_DRIVER_DECLARE(stm32h7_timer_driver, struct stm32h7_timer_driver_config);

#endif /* USE_HAL_DRIVER */

#ifdef __cplusplus
}
#endif

#endif /* __MODULES_ST_STM32H7_INCLUDE_STM32H7_TIMER_H */
```

- **私有状态 `stm32h7_timer_hw` 联合体收敛与 `-fno-short-enums` 精确尺寸账本（32-bit ARM EABI）**：
  将互斥的 Encoder 与 Capture 运行态收敛进 `union mode`（零重复 `cap_seq`/`cap_overcapture_count` 字段，由 `timer.c` 独占）：
  ```c
  typedef struct stm32h7_timer_hw
  {
    os_timer_backend                          base;             /* 48 B */
    TIM_HandleTypeDef                         htim;             /* 112 B (-fno-short-enums, REGISTER_CALLBACKS=0) */
    const os_device_desc                     *dev;              /* 4 B */
    const struct stm32h7_timer_driver_config *cfg;              /* 4 B */
    const os_timer_family_config_t           *fcfg;             /* 4 B */
    os_irq_listener                           up_irq;           /* 8 B */
    os_irq_listener                           cc_irq;           /* 8 B */
    spinlock_t                                lock;             /* 4 B */
    uint32_t                                  timer_clk_hz;     /* 4 B */
    uint32_t                                  tick_hz;          /* 4 B */
    uint32_t                                  active_psc;       /* 4 B */
    uint32_t                                  active_arr;       /* 4 B */
    os_timer_mode                             active_mode;      /* 4 B */
    bool                                      opened;           /* 1 B */
    bool                                      up_irq_attached;  /* 1 B */
    bool                                      cc_irq_attached;  /* 1 B */
    union
    {
      struct
      {
        int64_t  raw_pos;         /* Signed 64-bit accumulated modular position */
        int64_t  zero_offset;     /* Signed 64-bit raw zero reference */
        uint32_t last_cnt;        /* Last sampled hardware CNT */
      } enc;                      /* 24 B */
      struct
      {
        uint64_t overflow_epochs;   /* Internal HW upper bits for 64-bit EDGE/PULSE timestamp */
        uint64_t prev_ticks;        /* Previous edge 64-bit timestamp */
        uint64_t pulse_start_ticks; /* Active pulse rising/falling start 64-bit timestamp */
        uint32_t main_hal_ch;       /* HAL TIM_CHANNEL_1..4 */
        uint32_t aux_hal_ch;        /* HAL TIM_CHANNEL_2/1 (PWM_INPUT) */
        uint32_t main_ll_ch;        /* LL_TIM_CHANNEL_CH1..CH4 */
        uint32_t aux_ll_ch;         /* LL_TIM_CHANNEL_CH2/CH1 (PWM_INPUT) */
        bool     synced;            /* PWM_INPUT first-edge discard / post-overflow resync */
        bool     pulse_active;      /* PULSE_WIDTH waiting for trailing edge */
      } cap;                        /* 48 B */
    } mode;                         /* 48 B (8-byte aligned) */
  } stm32h7_timer_hw;
  ```
  - **精确总大小**：`48 + 112 + 12 + 16 + 24 + 3 + (1..5 B pad) + 48 ≈ 268–272 B <= 384 B`（保留 **> 110 B** 安全裕量），编译期强制 `_Static_assert(sizeof(stm32h7_timer_hw) <= sizeof(stm32h7_timer_priv_storage))` 与 `_Static_assert(_Alignof(stm32h7_timer_hw) <= 8u)`。
- **栈帧账本（严守 `cpp-no-large-stack-temporaries` 铁律）**：
  - 控制面 helper：`TIM_Encoder_InitTypeDef`（36 B）、`TIM_IC_InitTypeDef`（16 B）、`TIM_SlaveConfigTypeDef`（20 B）、`TIM_MasterConfigTypeDef`（12 B）各自封装于独立小 helper 函数并用 `memset` 清零（零聚合值初始化临时对象），单函数栈帧 **< 96 B**。
  - **Capture ISR 栈帧**：`stm32h7_timer_capture_isr()` 包含 1 个 **`64 B` 局部 `os_timer_capture_sample sample`**（通过 `memset(&sample, 0, sizeof(sample))` 清零，严禁 `sample = (os_timer_capture_sample){0}` 聚合临时对象！）外加标量局部变量与寄存器保存区（`~40–48 B`），总栈帧 **`~104–112 B < 128 B`**。
- **构建接入（`stm32h7xx_hal_conf.h` 与 `native/chip/CMakeLists.txt`）**：
  - `stm32h7xx_hal_conf.h`：在 `#ifdef CONFIG_STM32H7_TIMER` 下开启 `#define HAL_TIM_MODULE_ENABLED`、`#define USE_HAL_TIM_REGISTER_CALLBACKS 0U` 与 `#include <stm32h7xx_hal_tim.h>`（仅在启用 `Timer` 时编译，不影响仅用 `PWM` 的精简固件）；
  - `native/chip/CMakeLists.txt`：在 `if(CONFIG_TYPED_DRIVER_FRAMEWORK AND CONFIG_STM32H7_TIMER)` 下编入 `typed/stm32h7_timer.c`、`stm32h7xx_hal_tim.c`、`stm32h7xx_hal_tim_ex.c`。

### 4.2 实仓核实的 ST `HAL_TIM` / STM32H7 硅片 11 项陷阱审计与封堵表（T1..T11）

以下每一条均对照仓库真实 `stm32h7xx_hal_tim.c`、`stm32h7xx_hal_tim.h` 与 RM0433/RM0468 逐行核实并制定确定性封堵：

| 编号 | 实仓源码/硅片根因 | 失效后果 | 本设计确定性封堵 |
|---|---|---|---|
| **T1** | `HAL_TIM_Encoder_Start_IT()`（`stm32h7xx_hal_tim.c:3454-3458`）使能的是 **`TIM_IT_CC1 \| TIM_IT_CC2`** 而非 `TIM_IT_UPDATE` | 高速编码器（如 1000 PPR @ 3000 RPM）将引发 **200 kHz 中断风暴**直接拖垮 CPU | 编码器模式严禁调 `HAL_TIM_Encoder_Start_IT()`！一律调 **`HAL_TIM_Encoder_Start(&st->htim, TIM_CHANNEL_ALL)`** + 清标志 + 使能 **`UIE \| CC3IE \| CC4IE`**（仅在 `0`、`1/3`、`2/3` 满量程 3 个检查点触发极低频 IRQ）。 |
| **T2** | `TIM_Base_SetConfig()`（`stm32h7xx_hal_tim.c:6938,6978`）读改写 `CR1` 但**不清除残留 `CR1.OPM` / `UDIS` / `URS` 与既已置位的 `SR.UIF`**；且 `IS_TIM_COUNTER_MODE_SELECT_INSTANCE` 漏检 `TIM23`/`TIM24` 导致跳过 `CR1.DIR/CMS` 写入 | 从 One-Shot 切回 Periodic 卡死；残留 `UDIS=1` 导致永远不重载；刚 `Start` 在 `t=0` 误发伪 `EXPIRE`；`TIM23`/`TIM24` 计数方向未重置 | Counter/Capture `open()` 在 `is_32bit \|\| has_encoder` 时显式调用 `LL_TIM_SetCounterMode(inst, LL_TIM_COUNTERMODE_UP)`；每次 `start` 前显式调用 `LL_TIM_SetOnePulseMode(...)`、**`LL_TIM_EnableUpdateEvent(inst)`（恢复 `UDIS=0`）**、`LL_TIM_SetUpdateSource(inst, COUNTER)`、`LL_TIM_GenerateEvent_UPDATE(inst)`、`LL_TIM_ClearFlag_UPDATE(inst)` 后再开 `DIER.UIE` 与 `CEN`。 |
| **T3** | `STM32H7` 硬件 `SMCR.SMS` 仅支持 x2（`TIM_ENCODERMODE_TI1`/`TI2`）与 x4（`TIM_ENCODERMODE_TI12`），**无原生硬件 x1 模式**（`stm32h7xx_hal_tim.h:702-704`）；直接对 `INT64_MIN` 取负构成有符号溢出 UB | 误将 `TI1` 当 x1 位置偏大 2 倍；边界值 `-((-raw + 1) / 2)` 或 `initial_position * 2` 触发 UB | `OS_TIMER_ENCODER_X1` 配 `TIM_ENCODERMODE_TI1`（x2），读数采用零 UB 向下取整除 2：**`(raw >= 0) ? (raw / 2) : (((raw + 1) / 2) - 1)`**；`encoder_reset()` 在 `X1` 校验 `initial_position ∈ [INT64_MIN/2, INT64_MAX/2]`（越界返 `OS_INVALID_ARGUMENT`）并用 `uint64_t` 模运算计算 `zero_offset`。 |
| **T4** | 32 位定时器若开 `CR1.UIFREMAP` 会吃掉 `CNT[31]`；单靠 `UIF` + 半量程规则在电机静止于 `0 ↔ 0xFFFF` 反复抖动时会**永久损坏 64 位位置**（±65536 / ±2³² 漂移） | 伺服位置环零点附近抖动瞬间飞车 | 保持 `UIFREMAP = 0`；采用 **3 检查点（`UIF @ 0`、`CC3 @ 1/3`、`CC4 @ 2/3`，`OCMODE_TIMING`、`CC3E=CC4E=0` 零引脚影响）有符号模增量累加器**，启动置 `CNT = 0x8000 / 0x80000000` 避开边界，每次采样按 `(int16_t)(cnt - last_cnt)` / `(int32_t)(cnt - last_cnt)` 累加至 `int64_t raw_pos`；任何 `< 1/2` 满量程的往复抖动净误差恒为 0！ |
| **T5** | `HAL_TIM_SlaveConfigSynchro()`（`stm32h7xx_hal_tim.c:7460,7474`）内部调用 `TIM_TI1/TI2_ConfigInputStage()`，**覆盖 `CC1P/CC1NP/IC1F`** | 若先配 `HAL_TIM_IC_ConfigChannel()` 再配 `SlaveConfig`，CH1/CH2 的极性与滤波器会被冲毁 | PWM Input 初始化严格顺序：① `HAL_TIM_IC_Init()` → ② **`HAL_TIM_SlaveConfigSynchro()`**（配 `SLAVEMODE_RESET` + `TI1FP1`/`TI2FP2` + 同步极性/滤波）→ ③ `HAL_TIM_IC_ConfigChannel()` 配主通道（`DIRECTTI`，周期）与副通道（`INDIRECTTI`，脉宽）→ ④ 原子启动两通道。 |
| **T6** | PWM Input 模式（`SMCR.SMS = RESET`）下，若 `CR1.URS = 0`，**每一个外部上升沿触发清零都会置位 `SR.UIF = 1`** | 每个 PWM 周期都被误报为计数器溢出，淹没 `overflow_count` 与 `OVERFLOW` 事件 | 强制 **`LL_TIM_SetUpdateSource(inst, LL_TIM_UPDATESOURCE_COUNTER)`**（`CR1.URS = 1`），仅真实计数器溢出（信号丢失或超低频）才置 `UIF`，硬件 Slave Reset 零伪 `UIF`。 |
| **T7** | `HAL_TIM_IRQHandler()`（`stm32h7xx_hal_tim.c:3834-3961`）**完全不检查也不清除过捕获标志 `CC1OF..CC4OF`**，且在 `USE_HAL_TIM_REGISTER_CALLBACKS == 0` 下弱回调无私有上下文指针 | 过捕获静默丢失且 `CCxOF` 永久锁死；强开回调表会令每个 `TIM_HandleTypeDef` 膨胀 112 B | 严格贯彻 ADR-005（**控制面 HAL + 数据面/ISR LL**）：ISR 内直接使用 `LL_TIM_IsActiveFlag_UPDATE/CCx/CCxOVR` + `LL_TIM_ClearFlag_*` + `LL_TIM_IC_GetCaptureCHx`，精确捕获与清零 `CCxOF`、零回调表膨胀，并在 ISR 退出前执行 Cortex-M7 **`__DSB()`** 防 APB 写缓冲尾随假中断。 |
| **T8** | `EDGE` / `PULSE_WIDTH` 64 位扩展捕获中，边沿恰好落在计数器溢出附近时 **`CCxIF` 与 `UIF` 同时置位**；若先读 `UIF` 后读 `CCR`，期间发生溢出将产生 `-1` 周期撕裂；且 `TIM1`/`TIM8` 的 `UP_IRQ` 与 `CC_IRQ` 拆分后存在**优先级倒挂**风险 | 捕获时间戳瞬间跳变 ±1 个满量程周期 | ① **严格反序读**：**先读 `ccr = LL_TIM_IC_GetCaptureCHx(inst)`（硬件自动清 `CCxIF`），后读 `uif = LL_TIM_IsActiveFlag_UPDATE(inst)`**；若 `uif && ccr < half_period` 取 `overflow_epochs + 1`，若 `uif && ccr >= half_period` 取 `overflow_epochs`；② **统一 ISR 排空序**：`up_irq` 与 `cc_irq` 共用同一 `stm32h7_timer_capture_isr()`，在 `st->lock` 下**始终先排空挂起的 `CCxIF && CCxIE`，最后再处理 `UIF && UIE` 递增 `overflow_epochs`**，彻底根除拆分 IRQ 优先级倒挂！ |
| **T9** | `TRGO` 启停/重载期间调用 `EGR.UG` 时若 `CR2.MMS == UPDATE` 会发射伪触发脉冲；且 `TIM13/14/16/17` 硬件**没有 `CR2.MMS` 位域** | 提前误触发下游 ADC/DAC 采样，或对无 `CR2.MMS` 的定时器非法写寄存器 | **每一处** `LL_TIM_SetTriggerOutput()` 调用均严格由 **`if (st->cfg->has_trgo)`** 守卫；调用 `LL_TIM_GenerateEvent_UPDATE()` 前必先置 `MMS = RESET`，清 `UIF` 后再按配置恢复 `MMS = UPDATE / ENABLE`，最后置 `CEN = 1`。 |
| **T10** | `IsSessionParked = true` 下 `boot.c:1098` 在 `probe()` 后自动关时钟；且 `TIM1`/`TIM8` 在 **Capture 模式与 Encoder 模式**（需服务 `CC3IF`/`CC4IF` 检查点）均使用**双中断向量**（`UP_IRQn` 索引 0 + `CC_IRQn` 索引 1） | `probe()` 误关时钟破坏 RCC 引用计数；`TIM1`/`TIM8` Encoder/Capture 漏挂索引 1 导致 `CCxIF` 永不响应 | `probe()` 仅校验 Gate 6 DTB 参数、复位定时器至静默停机态并注册设备，交由 `boot.c` 统一停泊；`open()` 调 `os_device_clock_enable()` + 挂接索引 0（及 `has_split_cc_irq` 时的索引 1）并使能 NVIC；`close()` 逆序停定时器 → 禁 NVIC → 摘除全部已挂 IRQ → `HAL_TIM_*_DeInit()` → `os_device_clock_disable()`。 |
| **T11** | `HAL_TIM_Encoder_Start()` 与 `HAL_TIM_IC_Start(_IT)()` 会检查 `htim->ChannelState[ch] != HAL_TIM_CHANNEL_STATE_READY` 并在非 `READY` 时直接返 `HAL_BUSY`；且 **`__HAL_TIM_DISABLE(htim)` 在任意 `CCxE`/`CCxNE != 0` 时静默成为空操作** | 仅用 `LL_TIM_DisableCounter()` 停机后再次 `start()` 永久返回 `HAL_BUSY` 锁死；或 `__HAL_TIM_DISABLE` 未停掉计数器 | 所有模式的 `stop()` 必须调用配对的 ST HAL 停机函数（`HAL_TIM_Encoder_Stop` / `HAL_TIM_IC_Stop_IT` / `HAL_TIM_IC_Stop`，自动将 `ChannelState[]` 复位为 `READY` 并清 `CCxE`）随后追加 `LL_TIM_DisableCounter(inst)` 与清标志，确保任意次数 `start -> stop -> start` 100% 可重入。 |

### 4.3 三种模式的精确硬件操作流程（含 `stop()` 与 `get_counter()`）

#### 模式 1：Counter（`PERIODIC` / `ONESHOT`）
- **`open()`**：`os_device_clock_enable(dev)` → 配 `htim.Init`（`Prescaler = initial_psc`, `Period = initial_arr`, `CounterMode = TIM_COUNTERMODE_UP`, `ClockDivision = DIV1`, `RepetitionCounter = 0`, `AutoReloadPreload = ENABLE`）→ `HAL_TIM_Base_Init(&st->htim)` → 若 `st->cfg->is_32bit || st->cfg->has_encoder` 显式调用 `LL_TIM_SetCounterMode(inst, LL_TIM_COUNTERMODE_UP)`（规避 T2 `TIM23`/`TIM24` 宏漏检）→ 若 `st->cfg->has_trgo && trgo != NONE` 调 `HAL_TIMEx_MasterConfigSynchronization()`（先保 `RESET`，待 `start` 激活）→ 挂接 IRQ index 0 → `os_device_irq_enable(dev)`（此时 `DIER.UIE = 0`、`CEN = 0`，零早到中断）。
- **`start(active_mode, period_ns)`**：解算 `(psc, arr)` 与 `actual_period_ns` → `if (st->cfg->has_trgo) LL_TIM_SetTriggerOutput(inst, LL_TIM_TRGO_RESET)` → `LL_TIM_DisableCounter(inst)` → `LL_TIM_SetOnePulseMode(inst, active_mode == ONESHOT ? SINGLE : REPETITIVE)` → **`LL_TIM_EnableUpdateEvent(inst)`（显式恢复 `UDIS = 0`）** → `LL_TIM_SetUpdateSource(inst, LL_TIM_UPDATESOURCE_COUNTER)` → `LL_TIM_EnableARRPreload(inst)` → 写 `PSC`/`ARR`/`CNT = 0` → `LL_TIM_GenerateEvent_UPDATE(inst)` → `LL_TIM_ClearFlag_UPDATE(inst)` → `__DSB()` → `if (st->cfg->has_trgo)` 按 `trgo` 恢复 `MMS` → 更新 `active_psc`/`active_arr`/`active_mode` → `LL_TIM_EnableIT_UPDATE(inst)` → `LL_TIM_EnableCounter(inst)`。
- **`stop()`**：`LL_TIM_DisableIT_UPDATE(inst)` → `LL_TIM_DisableCounter(inst)` → `if (st->cfg->has_trgo) LL_TIM_SetTriggerOutput(inst, LL_TIM_TRGO_RESET)` → `LL_TIM_ClearFlag_UPDATE(inst)` → `__DSB()`。
- **`set_period_ns(period_ns)`**（仅 `period_mutable == true`）：锁外 64 位整数解算 `(psc, arr)`；持 `st->lock` 在 `LL_TIM_DisableUpdateEvent`（`UDIS = 1`）窗口内原子写 `PSC` + `ARR` 后 `LL_TIM_EnableUpdateEvent`（`UDIS = 0`）；若当前未运行，则额外执行 `if (has_trgo) MMS=RESET` + `URS=1` + `UG` + `ClearFlag_UPDATE` 使新周期立即加载。
- **`UP_ISR`**：持 `st->lock` 检 `LL_TIM_IsActiveFlag_UPDATE && LL_TIM_IsEnabledIT_UPDATE` → `LL_TIM_ClearFlag_UPDATE` → `__DSB()` → 读取 `bool oneshot = (st->active_mode == OS_TIMER_MODE_ONESHOT)`（若为 One-Shot，同步 `LL_TIM_DisableIT_UPDATE` + `if (has_trgo) MMS=RESET` 防残留）→ 释放 `st->lock` 后调 `os_timer_hw_notify_expire(&st->base, oneshot)`。

#### 模式 2：Quadrature Encoder（`OS_TIMER_MODE_ENCODER`，3 检查点 64 位模增量累加）
- **`open()`**：`os_device_clock_enable(dev)` → `htim.Init.Period = is_32bit ? 0xFFFFFFFFu : 0xFFFFu`, `Prescaler = 0u`, `CounterMode = TIM_COUNTERMODE_UP`, `AutoReloadPreload = DISABLE` → 配 `TIM_Encoder_InitTypeDef`（`EncoderMode = (scale == X4) ? TIM_ENCODERMODE_TI12 : TIM_ENCODERMODE_TI1`；`IC1/2Selection = DIRECTTI`；`IC1/2Prescaler = DIV1`；`IC1/2Filter = input_filter`；`IC1/2Polarity = inverted ? FALLING : RISING`）→ `HAL_TIM_Encoder_Init(&st->htim, &enc_cfg)` → 配置 CH3/CH4 为纯内部比较检查点（`LL_TIM_OC_SetMode(CH3/CH4, LL_TIM_OCMODE_FROZEN)`、`LL_TIM_CC_DisableChannel(CH3 | CH4)`，零引脚输出影响；`CCR3 = is_32bit ? 0x55555555u : 0x5555u`、`CCR4 = is_32bit ? 0xAAAAAAAAu : 0xAAAAu`）→ 挂接 IRQ index 0，**若 `st->cfg->has_split_cc_irq`（`TIM1`/`TIM8`）同时挂接 IRQ index 1 (`CC_IRQn`)** → `os_device_irq_enable(dev)`。
- **`start()`**：持 `st->lock` 设 `init_cnt = is_32bit ? 0x80000000u : 0x8000u`，置 `LL_TIM_SetCounter(inst, init_cnt)`、`st->mode.enc.last_cnt = init_cnt`、`st->mode.enc.raw_pos = 0`、`st->mode.enc.zero_offset = 0` → `LL_TIM_SetUpdateSource(inst, LL_TIM_UPDATESOURCE_COUNTER)` → `LL_TIM_EnableUpdateEvent(inst)` → 清 `UIF | CC3IF | CC4IF` → 解锁后调 `HAL_TIM_Encoder_Start(&st->htim, TIM_CHANNEL_ALL)`（绝不调 `Start_IT`！）→ 使能 `LL_TIM_EnableIT_UPDATE(inst)`、`LL_TIM_EnableIT_CC3(inst)`、`LL_TIM_EnableIT_CC4(inst)`。
- **`stop()`**：持 `st->lock` 先调 `tim_encoder_sample_locked(st)` 锁定最终位置 + 禁 `UIE | CC3IE | CC4IE` → 解锁后调 **`HAL_TIM_Encoder_Stop(&st->htim, TIM_CHANNEL_ALL)`**（恢复 `ChannelState[] = READY` 并清 `CC1E/CC2E`，封堵 T11）→ `LL_TIM_DisableCounter(inst)` → 清 `UIF | CC3IF | CC4IF` → `__DSB()`。
- **核心采样器 `tim_encoder_sample_locked(st)`**（在 `st->lock` 下由 `encoder_read`、`encoder_reset`、`stop` 与 ISR 共享）：
  ```c
  static uint32_t tim_encoder_sample_locked(stm32h7_timer_hw *st)
  {
    TIM_TypeDef *inst = st->cfg->instance;
    uint32_t cnt = LL_TIM_GetCounter(inst);
    int64_t delta = st->cfg->is_32bit
      ? (int64_t)(int32_t)(cnt - st->mode.enc.last_cnt)
      : (int64_t)(int16_t)((uint16_t)cnt - (uint16_t)st->mode.enc.last_cnt);
    st->mode.enc.raw_pos += delta;
    st->mode.enc.last_cnt = cnt;
    return cnt;
  }
  ```
- **`encoder_read(out)`**（ISR 安全）：持 `st->lock` 调 `cnt = tim_encoder_sample_locked(st)` → `dir = (LL_TIM_GetDirection(inst) == LL_TIM_COUNTERDIRECTION_DOWN) ? OS_TIMER_DIR_DOWN : OS_TIMER_DIR_UP` → 无 UB 计算 `int64_t raw = (int64_t)((uint64_t)st->mode.enc.raw_pos - (uint64_t)st->mode.enc.zero_offset)` → 若 `X1` 应用 **`(raw >= 0) ? (raw / 2) : (((raw + 1) / 2) - 1)`**，否则 `position = raw`；`wraps` 取 `raw_pos >> (is_32bit ? 32 : 16)` 夹紧至 `[INT32_MIN, INT32_MAX]`；`out->overflow_irqs = 0u`（由 `timer.c` 覆写为唯一真值 `d->overflow_count`）。
- **`encoder_reset(initial_position)`**（无损热归零，旋转中不丢边沿）：若 `scale == OS_TIMER_ENCODER_X1` 且 `initial_position < (INT64_MIN / 2) || initial_position > (INT64_MAX / 2)` 立即返 `OS_INVALID_ARGUMENT`；持 `st->lock` 先采样 `tim_encoder_sample_locked(st)`（若未运行可重置 `CNT = init_cnt`, `last_cnt = init_cnt`, `raw_pos = 0`），以无符号模运算计算 `uint64_t scaled = (scale == X1) ? ((uint64_t)initial_position << 1) : (uint64_t)initial_position; st->mode.enc.zero_offset = (int64_t)((uint64_t)st->mode.enc.raw_pos - scaled);`。
- **Encoder 统一 ISR（覆盖合并 IRQ 与 `TIM1`/`TIM8` 拆分 `UP_IRQ` + `CC_IRQ`）**：持 `st->lock`：
  - 若 `CC3IF && CC3IE`：调 `tim_encoder_sample_locked(st)` + `LL_TIM_ClearFlag_CC3(inst)`（静默更新 `raw_pos`，不发 `OVERFLOW`）；
  - 若 `CC4IF && CC4IE`：调 `tim_encoder_sample_locked(st)` + `LL_TIM_ClearFlag_CC4(inst)`（静默更新 `raw_pos`，不发 `OVERFLOW`）；
  - 若 `UIF && UIE`：调 `cnt = tim_encoder_sample_locked(st)` + `LL_TIM_ClearFlag_UPDATE(inst)` + `had_overflow = true`；
  - `__DSB()` → 释放 `st->lock` → 若 `had_overflow` 调用 `os_timer_hw_notify_overflow(&st->base, cnt)`。

#### 模式 3：Input Capture（`EDGE` / `PULSE_WIDTH` / `PWM_INPUT`）
- **`open()`**：`os_device_clock_enable(dev)` → `htim.Init.Prescaler = initial_psc`, `Period = is_32bit ? 0xFFFFFFFFu : 0xFFFFu`, `CounterMode = UP`, `AutoReloadPreload = DISABLE` → `HAL_TIM_IC_Init(&st->htim)` → 若 `st->cfg->is_32bit || st->cfg->has_encoder` 显式调用 `LL_TIM_SetCounterMode(inst, LL_TIM_COUNTERMODE_UP)`（规避 T2 `TIM23`/`TIM24` 宏漏检）→
  - **`PWM_INPUT`**（CH1 或 CH2）：先调 **`HAL_TIM_SlaveConfigSynchro()`**（`SLAVEMODE_RESET` + `TI1FP1`/`TI2FP2` + 主极性 + `input_filter`），再调 `HAL_TIM_IC_ConfigChannel()` 配主通道（`DIRECTTI`, 主极性, `DIV1`, `input_filter`）和副通道（`INDIRECTTI`, 反极性, `DIV1`, `input_filter`）；
  - **`EDGE`**：调 `HAL_TIM_IC_ConfigChannel()` 配目标通道（`DIRECTTI`, `RISING/FALLING/BOTH`, `input_prescaler`, `input_filter`）；
  - **`PULSE_WIDTH`**：调 `HAL_TIM_IC_ConfigChannel()` 配目标通道（`DIRECTTI`, 起始沿为 `capture_edge`, `DIV1`, `input_filter`）。
  - 挂接 IRQ index 0（及 `has_split_cc_irq` 时的 index 1 = `CC_IRQn`）→ `os_device_irq_enable(dev)`。
- **`start()`**（消除 `PWM_INPUT` 启动窗口竞态与 `PULSE_WIDTH` 极性残留）：
  1. 保证 `LL_TIM_DisableCounter(inst)`（`CEN = 0`），清零 `st->mode.cap` 动态字段（`overflow_epochs = 0`, `prev_ticks = 0`, `pulse_start_ticks = 0`, `synced = false`, `pulse_active = false`）；
  2. 设 `LL_TIM_SetUpdateSource(inst, LL_TIM_UPDATESOURCE_COUNTER)`（`CR1.URS = 1`，见 T6）、`LL_TIM_EnableUpdateEvent(inst)`（`UDIS = 0`）、`LL_TIM_SetCounter(inst, 0u)`、脉冲 `LL_TIM_GenerateEvent_UPDATE(inst)` 同步清零预分频器相位、清全部 `UIF / CCxIF / CCxOF`、`__DSB()`；
  3. 若 `PULSE_WIDTH`：无条件调用 `LL_TIM_IC_SetPolarity(inst, main_ll_ch, configured_start_polarity)` 复位通道极性（防上次 `stop()` 停在半脉宽时极性倒置）；
  4. 使能 `LL_TIM_EnableIT_UPDATE(inst)`；
  5. **持 `st->lock` 原子启动捕获通道**：
     - `PWM_INPUT`：调 `HAL_TIM_IC_Start(&st->htim, aux_hal_ch)`（HAL 会顺带置 `CEN=1`）→ **紧接 `LL_TIM_DisableCounter(inst)` + `LL_TIM_SetCounter(inst, 0u)` + 清标志** → 再调 `HAL_TIM_IC_Start_IT(&st->htim, main_hal_ch)`，使 `CEN = 1` 与主通道中断在副通道就绪后原子激活；
     - `EDGE` / `PULSE_WIDTH`：调 `HAL_TIM_IC_Start_IT(&st->htim, main_hal_ch)`；
  6. 释放 `st->lock`。
- **`stop()`**：`LL_TIM_DisableIT_UPDATE(inst)` → `HAL_TIM_IC_Stop_IT(&st->htim, st->mode.cap.main_hal_ch)` → 若 `PWM_INPUT` 调 `HAL_TIM_IC_Stop(&st->htim, st->mode.cap.aux_hal_ch)`（复位 `ChannelState[] = READY`，封堵 T11）→ `LL_TIM_DisableCounter(inst)` → 清全部 `UIF / CCxIF / CCxOF` → `__DSB()`。
- **Capture 统一 ISR `stm32h7_timer_capture_isr(st)`（`up_irq` 与 `cc_irq` 共用，严格先排 `CCxIF` 后处理 `UIF`）**：
  在栈上声明 `os_timer_capture_sample sample; memset(&sample, 0, sizeof(sample));`（零聚合值临时对象），持 `st->lock`：
  1. **第一步（始终优先排空 `CCxIF && CCxIE`）**：
     - **`PWM_INPUT`**：读 `period_raw = CCR_main`、`pulse_raw = CCR_aux`、`ovr = CC_main_OVR || CC_aux_OVR`（清 `CCxIF` & `CCxOF`）；若 `!st->mode.cap.synced` 则丢弃首边沿仅置 `synced = true`；若 **`period_raw == 0u`** 直接丢弃毛刺样本（防除零！）；否则填充 `sample.period_ticks = period_raw`、`sample.pulse_ticks = (pulse_raw <= period_raw) ? pulse_raw : period_raw`、64 位无溢出换算 `period_ns` / `pulse_ns` / `duty_ppm = (pulse_ticks * 1000000 + period_ticks / 2) / period_ticks`、`have_capture = true`。
     - **`EDGE`**：**先读 `ccr = LL_TIM_IC_GetCaptureCHx(inst)`，后读 `uif = LL_TIM_IsActiveFlag_UPDATE(inst)`**（T8 反序读！），算 `epoch = (uif && ccr < half_period) ? (overflow_epochs + 1u) : overflow_epochs`、`ts_ticks = (epoch << width_bits) | ccr`，读清 `CCxOF`；若 `synced` 则算 `period_ticks = ts_ticks - prev_ticks`，更新 `prev_ticks = ts_ticks`、`synced = true`，填充 `sample`、`have_capture = true`。
     - **`PULSE_WIDTH`**：同样按 T8 反序读拼 64 位 `ts_ticks` 并读清 `CCxOF`；
       - 无论起始沿或结束沿，**翻转通道极性均严格执行 RM0433/RM0468 关通道窗口**：
         `LL_TIM_CC_DisableChannel(inst, main_ll_ch)` → `LL_TIM_IC_SetPolarity(inst, main_ll_ch, next_pol)` → 清可能产生的毛刺 `CCxIF` → `LL_TIM_CC_EnableChannel(inst, main_ll_ch)`；
       - 若 `!pulse_active`：记 `pulse_start_ticks = ts_ticks`，切至结束沿，置 `pulse_active = true`；若 `pulse_active`：算 `pulse_ticks = ts_ticks - pulse_start_ticks`、周期（与上次起始沿差值），切回起始沿，置 `pulse_active = false`，填 `sample`、`have_capture = true`。（诚实边界：单通道软件翻沿最小可测脉宽受限于 ISR 延迟约 ~1–2 µs；亚微秒高精度脉宽请使用硬件 `PWM_INPUT`。）
  2. **第二步（随后处理 `UIF && UIE`）**：
     - 递增 `st->mode.cap.overflow_epochs++`、清 `UIF`；若为 `PWM_INPUT` 同步置 **`st->mode.cap.synced = false`**（溢出/信号停振后丢弃下一次混叠周期！）；记录 `had_overflow = true` 与 `ovf_cnt = LL_TIM_GetCounter(inst)`。
  3. 执行 `__DSB()` 并释放 `st->lock`；
  4. 锁外依次调用 `if (have_capture) os_timer_hw_notify_capture(&st->base, &sample, ovr);` 与 `if (had_overflow) os_timer_hw_notify_overflow(&st->base, ovf_cnt);`。

#### 公共只读路径：`stm32h7_timer_get_counter(hw, out_ticks, out_ns)`（全三模 ISR-Safe）
在 `st->lock` 下按静态模式执行：
- **Counter（`PERIODIC` / `ONESHOT`）**：`cnt = LL_TIM_GetCounter(inst)` → `*out_ticks = (uint64_t)cnt`；`*out_ns` 按 `cnt * (active_psc + 1) * 1e9 / timer_clk_hz`（拆分商余零 64 位溢出）换算。
- **Encoder**：`cnt = tim_encoder_sample_locked(st)` → `*out_ticks = (uint64_t)cnt`、`*out_ns = 0u`（外部正交脉冲无固定时基）。
- **Capture `EDGE` / `PULSE_WIDTH`**：严格按 T8 反序**先读 `cnt = LL_TIM_GetCounter(inst)`，后读 `uif = LL_TIM_IsActiveFlag_UPDATE(inst)`**；`epochs = (uif && cnt < half_period) ? (st->mode.cap.overflow_epochs + 1u) : st->mode.cap.overflow_epochs`；`*out_ticks = (epochs << width_bits) | (uint64_t)cnt`；`*out_ns` 按 `st->tick_hz` 拆分商余零溢出换算。
- **Capture `PWM_INPUT`**：因硬件 Slave Reset 每周期清零 `CNT`，直接读 `cnt = LL_TIM_GetCounter(inst)` → `*out_ticks = (uint64_t)cnt`、`*out_ns` 按 `st->tick_hz` 换算（表示距上一个有效输入沿已流逝的瞬时时间）。

---

## 5. Host 工具链：CSConfig `TimerFamily.cs` 与 STM32H7 DSL v3 (`Timer.cs`)

### 5.1 族包契约（`nuttx/tools/CSConfig/Hosts/NuttX/Families/TimerFamily.cs`）

完全复用 `NuttXFamilyRegistry` 反射自动发现机制（**`NuttXFamilyRegistry.cs` 0 行改动**）：

| 属性 / 契约 | 锁定实现 | 说明 |
|---|---|---|
| `Family.Name` | `"timer"` | 对应 DTB `family = "timer"` |
| `Family.ConfigSymbol` | `"OS_TIMER"` | 无提示布尔符号，位于 `nuttx/drivers/typed/timer/{CSConfig.cs,Kconfig}` |
| `CFamilyEnumMacro` | `"OS_FAMILY_TIMER"` | 映射到 `types.h` `OS_FAMILY_TIMER = 26u` |
| `IsSessionParked` | `true` | `boot.c` 在 probe 后自动门控关闭 TIM 时钟与 IRQ |
| `ResetFunction` | `"os_timer_family_reset"` | 供 `boot.c` 卸载与 Host 单元测试复位 |
| `TeardownOrder` | `49` | 逆序卸载早于 `pwm(15)/adc_stream(25)/gpio(10)`，紧邻 `crc(50)` |
| 静态设备池 | `g_os_timer_devs[EXACT_N]` | `ElementType = os_timer_dev`（`<nuttx/typed/backend/timer_storage.h>`），零额外大块数据池 |
| `ConfigSchema`（纯净无冗余） | 精确 12 字段匹配 `os_timer_family_config_t` | `initial_period_ns`, `capture_tick_hz`, `mode`, `trgo`, `encoder_scale`, `capture_mode`, `capture_edge`, `input_filter`, `input_prescaler`, `period_mutable`, `ch_a_inverted`, `ch_b_inverted`（零冗余键） |
| `MergeCapacity()` 防溢出 | `ulong` 累加 + `> uint.MaxValue` 报 `OSCFG_VALUE_RANGE` | 严格对齐 `WdtFamily.cs:123-168`，校验 `AlsoSupport`/`Capacity` 预算键仅允许 `"devices"` |
| `TimerNodeBase` 引用恒等 | `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);` | 匹配 `DeviceNode.Equals()`（`ReferenceEquals`），`Timer` 派生 record 同样覆盖 `GetHashCode()` |
| `DescribeDevice()` | 人类可读摘要 | 如 `"counter 1000 us, mutable"` / `"encoder x4, filter=4"` / `"capture pwm-in ch1, 1 MHz"` |

### 5.2 DSL v3 封闭判别联合 `TimerMode` 与板级人体工程学（`modules/ST/soc/stm32/h7/host/Timer.cs`）

遵循 `devicetree-dsl-v3.md` 极致极简与强类型原则——**IDE 自动补全即数据手册，非法组合在 C# 类型层面或 Host 校验精确指错**：

```csharp
// 封闭判别联合（internal 构造，禁止外部派生非法模式）
public abstract record TimerMode
{
    internal TimerMode() { }

    public sealed record CounterMode(
        ulong PeriodNs,
        bool OneShot = false,
        bool PeriodMutable = true,
        TimerTrgo Trgo = TimerTrgo.None) : TimerMode;

    public sealed record EncoderMode(
        PinSignal ChA,
        PinSignal ChB,
        TimerEncoderScale Scale = TimerEncoderScale.X4,
        byte Filter = 4,
        PinPull Pull = PinPull.None,
        bool ChAInverted = false,
        bool ChBInverted = false) : TimerMode;

    public sealed record CaptureMode(
        TimChannel Channel,
        PinSignal Pin,
        TimerCaptureMode Mode,
        uint TickHz = 1_000_000,
        TimerCaptureEdge Edge = TimerCaptureEdge.Rising,
        byte Filter = 0,
        byte Prescaler = 1,
        PinPull Pull = PinPull.None) : TimerMode;

    public static CounterMode Counter(ulong periodNs = 1_000_000, bool periodMutable = true, TimerTrgo trgo = TimerTrgo.None) => ...;
    public static CounterMode OneShot(ulong delayNs = 1_000_000, bool periodMutable = true, TimerTrgo trgo = TimerTrgo.None) => ...;
    public static EncoderMode Encoder(PinSignal chA, PinSignal chB, TimerEncoderScale scale = TimerEncoderScale.X4, byte filter = 4, PinPull pull = PinPull.None, bool chAInverted = false, bool chBInverted = false) => ...;
    public static CaptureMode Capture(TimChannel channel, PinSignal pin, TimerCaptureMode mode, uint tickHz = 1_000_000, TimerCaptureEdge edge = TimerCaptureEdge.Rising, byte filter = 0, byte prescaler = 1, PinPull pull = PinPull.None) => ...;
}
```

板级使用示例：
```csharp
// 1. 最简 1 行：32-bit 周期/单次硬件定时器（0 GPIO，默认 1 ms 周期、可运行期调频）
new Timer("timer0", H743.TIM5)

// 2. 自定义初始周期、单次模式或 TRGO 主触发输出
new Timer("timer1", H743.TIM7, TimerMode.Counter(periodNs: TimerFamily.FreqHz(10_000), trgo: TimerTrgo.Update))

// 3. 正交编码器（CH1/CH2 引脚 + x4 默认解码 + 硬件数字滤波 + 内部上拉）
new Timer("enc0", H743.TIM4, TimerMode.Encoder(chA: H743.PB6, chB: H743.PB7, scale: TimerEncoderScale.X4, filter: 4, pull: PinPull.Up))

// 4. 硬件双通道 PWM Input 输入捕获（单引脚即可硬件测周期+占空比，默认 1 MHz = 1 us 分辨率）
new Timer("cap0", H743.TIM15, TimerMode.Capture(TimChannel.Ch1, H743.PE5, TimerCaptureMode.PwmInput, tickHz: 1_000_000))

// 5. 单边沿时间戳或脉宽捕获（支持 1-ch 定时器如 TIM16/17 及任意 CH1..CH4）
new Timer("cap1", H743.TIM16, TimerMode.Capture(TimChannel.Ch1, H743.PB8, TimerCaptureMode.Edge, edge: TimerCaptureEdge.Rising, prescaler: 1))

// 6. 主板预留给衍生板（Gate 1）
AlsoSupport = [ Timer.Support(maxDevices: 2) ]
Capacity    = [ TimerFamily.Max(devices: 4) ]
```

- `Timer` 驱动 `ConfigSchema` 精确包含且仅包含 `struct stm32h7_timer_driver_config` 的 11 个字段（零冗余键），并且 `Timer` 覆写 `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);` 保持引用身份一致。

### 5.3 Host 构建期物理校验清单（100% 静态拦截）

所有错误遵循统一格式 `<文件>:<成员> OSCFG_<类别>: <描述>`：

1. **外设归属、统一 `ResourceKey` 与互斥冲突**：
   - `Instance.Part == Part`（否则 `OSCFG_TOPOLOGY`）；
   - `ctx.Claim(new ResourceKey("tim", Instance.Name), ...)` — **与既有 `Tim`（PWM / ADC_STREAM）共享同一命名空间**，重复占坑立报 `OSCFG_RESOURCE_CONFLICT`；
   - `ResourceUse(Stm32H7Providers.Rcc, ...)` 声明 `clock-gate` 资源；
   - `ResourceUse(Stm32H7Providers.Irq, ...)` 声明 `UpdateIrq`（`NvicPriority ∈ [8..15]`，默认 `10`），并在 `TIM1`/`TIM8` 处于 **`Capture` 或 `Encoder` 模式** 时额外声明第 2 项 `CcIrq`（设置 `has_split_cc_irq = true`）；统一采用 **`new ResourceKey("irq", $"IRQ:{irqn}")`**（完全对齐 `Wwdg.cs:99`、`Rtc.cs`、`Uart.cs`、`Dac.cs`）——**自动拦截 `TIM6` + `DAC`（`IRQ:54`）与 `TIM8` + `TIM13`（`IRQ:44`）跨实例/跨族共享中断冲突**！
2. **模式与芯片物理能力矩阵校验**：
   - **Encoder 模式**：必须 `Instance.HasEncoder == true`（拦截 `TIM6/7/12/13/14/15/16/17`）；`chA != chB`；`chA` 支持 `"{TIMx}_CH1"` AF、`chB` 支持 `"{TIMx}_CH2"` AF；`filter <= 15`；`Enum.IsDefined(scale)` 且 `scale != None`。
   - **Capture 模式**：必须 `Instance.MaxChannels >= (byte)channel`（拦截基本定时器 `TIM6/7` 与通道越界）；若 `captureMode == PwmInput`，**强制 `Instance.HasSlaveMode && Instance.MaxChannels >= 2 && channel is (Ch1 or Ch2)` 且 `edge != Both && prescaler == 1`**；若 `captureMode == PulseWidth`，强制 `edge != Both && prescaler == 1`；若 `captureMode == Edge`，校验 `prescaler ∈ {1, 2, 4, 8}`；校验 `pin` 支持 `"{TIMx}_CH{n}"` AF；校验 `tickHz > 0 && tickHz <= timClkHz`，求解 `psc = round(timClkHz / tickHz) - 1 <= 65535` 且频率误差 `<= 1%`。
   - **Counter 模式**：若 `trgo != None` 强制 `Instance.HasTrgo == true`（拦截 `TIM13/14/16/17`）；使用专属 **`Timer.TrySolveCounterTiming(clkHz, periodNs, Instance.Is32Bit, ...)`**（`arrMax = 0xFFFF / 0xFFFFFFFF`、`minSteps = 2`、误差 `<= 1%`，不复用带 PWM 100 步限制的 `Tim.TrySolveTiming()`）求解并验证 `(initial_psc, initial_arr)`。
3. **跨板时钟一致性（`IStm32H7ClockConsumer`）与 `AlsoSupport`**：
   - `Timer` 实现 `IStm32H7ClockConsumer`：校验衍生板所选 `TIMx` 的 `TimKernelHz` 与主板编译期 APB1/APB2 定时器核时钟完全一致；在 **`modules/ST/soc/stm32/h7/host/IStm32H7ClockConsumer.cs`** 中的 `Stm32H7AlsoSupportClockRegistry` 注册 `Timer.DriverRef.ConfigSymbol` 的时钟验证回调（确保 APB1/APB2 定时器核时钟非零）。

---

## 6. 实仓双板引脚核查与板级接入规划

逐一扫描 `modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs`、`modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs`、`derived/board_b.cs` 与 `Stm32H7BasePinAfData.cs` / `H723PinAfData.cs` / `H743PinAfData.cs`，**实仓验证零冲突接线方案**如下（所有定时器别名一律使用 **`Alias.Optional`** / `Alias.OptionalSelf`，确保衍生板如 `ics-stm32h723zg/devicetree/derived/board_b.cs` 无需被迫声明可选定时器设备）：

| 目标板 | 已占用 TIM | 推荐新增 `Timer` 实例 | 物理外设 & 引脚（100% 空闲核实） | 别名声明（强制 `Alias.Optional`） | 说明 |
|---|---|---|---|---|---|
| **`ics-stm32h743xi`**<br>(240 MHz TIM clk) | `TIM3` (`bl0`) | `timer0` (Counter)<br>`enc0` (Encoder x4)<br>`cap0` (Capture PWM-In) | `TIM5` (32-bit, **0 GPIO**, `IRQ:50`)<br>`TIM4` (`PB6` AF2 CH1 + `PB7` AF2 CH2, `IRQ:30`)<br>`TIM15` (`PE5` AF4 CH1, `IRQ:116`) | `Alias.Optional("timer", "timer0")`<br>`Alias.OptionalSelf("enc0", "cap0")` | 全部引脚 100% 空闲，**不碰 JTAG/SWD 引脚**；覆盖全部 3 种模式！ |
| **`ics-stm32h723zg`**<br>(275 MHz TIM clk) | `TIM3` (`pwm0/1`)<br>`TIM4` (`pwm2` on `PD13` CH2)<br>`TIM6` (`adc1_wave`) | `timer0` (Counter)<br>`cap0` (Capture PWM-In) | `TIM5` (32-bit, **0 GPIO**, `IRQ:50`)<br>`TIM15` (`PC12` AF2 CH1, `IRQ:116`) | `Alias.Optional("timer", "timer0")`<br>`Alias.OptionalSelf("cap0")` | `TIM4` 已被 `pwm2`（`PD13` CH2）独占、且 `PA15/PB3` 为 JTAG/SWO 引脚故主板上不占用；可用排针将既有 `pwm0` (`PC6`) 飞线至 `cap0` (`PC12`) 实测硬件 PWM Input 周期与占空比精度！Encoder 通过 `TimerFamilyChecks.cs` + 衍生板/H743 全覆盖。 |

> **回归基线同步提示（WP3 必更项）**：在 `ics-stm32h723zg/devicetree/board.cs` 启用 `timer0` + `cap0` 后，设备节点总数将由当前基线 **`38 -> 40`**（`BootArtifactsChecks.cs` 及 `OspiFlashChecks.cs` 对应断言、精确 `board.dtb` 字节数、`g_os_resource_pool` / `g_os_config_arena` 上界、`g_os_timer_devs[2u]` 与 `g_os_drv_priv_stm32h7_timer_driver[2u]` 池断言须同步更新；因采用 `Alias.Optional`，`derived/board_b.cs` 无需任何修改即可通过衍生板校验！）。

---

## 7. 三阶段实施工作包与 3 层验证计划（`TIM-WP1..3`）

### 7.1 工作包与文件清单

| 工作包 | 核心交付物（精确路径） | 验收标准 |
|---|---|---|
| **TIM-WP1**<br>内核族运行时 & Host ASan 单测 | • `nuttx/include/nuttx/typed/types.h`（追加 `OS_FAMILY_TIMER = 26u`）<br>• `nuttx/include/nuttx/typed/timer.h`<br>• `nuttx/include/nuttx/typed/backend/timer.h`<br>• `nuttx/include/nuttx/typed/backend/timer_storage.h`<br>• `nuttx/drivers/typed/timer/{timer.c, family.cmake, CSConfig.cs, Kconfig}`<br>• `nuttx/drivers/typed/Kconfig`（`source "drivers/typed/timer/Kconfig"`）<br>• `nuttx/drivers/typed/CSConfig.cs`（`Include<TimerMenu>`）<br>• `nuttx/drivers/typed/tests/test_timer_family.c` + `tests/CMakeLists.txt` | Host Clang `-fsanitize=address,undefined -Wall -Wextra -Werror` 全量通过：`open/close/abort` 独占与代际拒绝、close 超时回滚（含监听器恢复）、`start*()` 运行态 `OS_BUSY` 与快启 One-Shot 竞态、`!period_mutable` 拦截、`wait`/`capture_wait` `start_abort_seq` 防丢中止与 `OS_DEADLINE_IMMEDIATE`、ISR `os_timer_listener` 双计护栏（含并发 `set_listener` Detach-Drain-Install 压力）、Encoder 64 位正负翻转读写与热归零（含 `X1` `INT64_MIN/2` 边界）、Capture Edge/Pulse/PWM-In 锁存/等待/无样本 `OS_TIMER_ERR_NO_CAPTURE`/过捕获计数、跨模式 `OS_UNSUPPORTED + OS_TIMER_ERR_MODE_MISMATCH` 拦截、ISR 上下文门控、`os_timer_family_reset()` 7 步拆卸泄漏归零。 |
| **TIM-WP2**<br>CSConfig Host 族包 + STM32H7 后端 + C# 单测 | • `nuttx/tools/CSConfig/Hosts/NuttX/Families/TimerFamily.cs`<br>• `modules/ST/soc/stm32/h7/devicetree/STM32H7/Resources.cs` & `STM32H7.cs`（扩充 `TIMPeripheral` IRQ/`HasEncoder`/`HasSlaveMode`）<br>• `modules/ST/soc/stm32/h7/host/Stm32H7BaseRoutes.cs` & `STM32H723/H723HalRoutes.cs`（补全 16 颗 TIM IRQ & 能力表）<br>• `modules/ST/soc/stm32/h7/host/Timer.cs`<br>• `modules/ST/soc/stm32/h7/host/IStm32H7ClockConsumer.cs`（在 `Stm32H7AlsoSupportClockRegistry` 注册 `Timer.DriverRef.ConfigSymbol`）<br>• `modules/ST/soc/stm32/h7/CSConfig.cs`（无提示 `STM32H7_TIMER`）<br>• `modules/ST/soc/stm32/h7/native/include/stm32h7_timer.h`<br>• `modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_timer.c`<br>• `modules/ST/soc/stm32/h7/native/chip/{stm32h7xx_hal_conf.h, CMakeLists.txt}`<br>• `nuttx/tools/CSConfig/Tests/TimerFamilyChecks.cs`<br>• `nuttx/tools/CSConfig/Tests/BlockFamilyChecks.cs`（同步 `expectedPackages` 与 `MapCFamilyEnumMacro` 中的 `"timer"` → `"OS_FAMILY_TIMER"`） | C# 校验套件全量通过：Counter/Encoder/Capture DTB 编解码往返、`Tim`（PWM）与 `Timer` 争用同一 `TIM3` 报 `OSCFG_RESOURCE_CONFLICT`、`TIM6`+`DAC`（`IRQ:54`）与 `TIM8`+`TIM13`（`IRQ:44`）跨族共享 IRQ 冲突检测、`TIM1`/`TIM8` 在 Capture 与 Encoder 模式下双 IRQ（index 0 + index 1）校验、基本定时器 `TIM6/7` 禁用于 Encoder/Capture、`TIM13/16` 与 `CH3/CH4` 禁用于 PWM Input、引脚 AF 错误拦截、`Timer.TrySolveCounterTiming()` 满量程 16/32 位解算、`AlsoSupport` + 衍生板 Gate 1 指纹恒等验证、容量超限拦截。 |
| **TIM-WP3**<br>双板接入 + NSH `timer_test` + 全量回归 | • `modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs`（`timer0`+`enc0`+`cap0`，全部 `Alias.Optional`）<br>• `modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs`（`timer0`+`cap0`，全部 `Alias.Optional`）<br>• `apps/testing/typed_timer_test/{timer_test_main.c, CMakeLists.txt, CSConfig.cs, Kconfig, Make.defs, Makefile}`<br>• 双板 `configs/nsh.csconfig` 启用 `TESTING_TYPED_TIMER_TEST`<br>• 同步更新 `BootArtifactsChecks.cs` / `OspiFlashChecks.cs` 基线断言<br>• 重新生成 `API-INDEX.md` 并跑通 `check_typed_doc_symbols.py` | 1. 双板（`ics-stm32h743xi` + `ics-stm32h723zg`）ARM 交叉编译 0 警告 0 错误，同步验证 `boot.c`/`dtb_decode.c`/`NuttXFamilyRegistry.cs` 零改动与 `stm32h7_tim.c`/`stm32h7_pwm.c` 零改动、`derived/board_b.cs` 零改动通过衍生板校验；<br>2. NSH 命令 `timer_test <info\|periodic\|oneshot\|encoder\|capture\|all> [alias]`：实板验证 `periodic`（10 ms × 10 次周期精度误差 < 1% + 活态 `set_period_ns` 切 5 ms + ISR `listener` 计数）、`oneshot`（20 ms 单次到期自动停机 `running==false` + `start` 二次重触发）、`encoder`（读取 64 位位置/方向 + `reset(1000)` + `reset(-500)` 无损归零验证）、`capture`（有外部 PWM 飞线时验证频率/占空比 ppm 与 `capture_wait`，无输入时正确超时退出不挂死）。 |

### 7.2 验收试金石自检（Gate 1–8）

- **Gate 1（单固件多板）**：衍生板可将 `timer` 别名从 `TIM5` 切至 `TIM2`/`TIM7`，或将 `enc0` 从 `TIM4` 切至 `TIM2`，或完全省略可选 `timer`/`cap0`/`enc0` 别名，仅烧录新 `.dtb` 零改固件。
- **Gate 3（零侵入扩展）**：新增 `OS_FAMILY_TIMER = 26u` 不修改 `CSConfig.Config`/`Hardware`/`Codegen`、`NuttXFamilyRegistry.cs`、`boot.c`、`dtb_decode.c` 及任何既有 `Tim`/`Pwm` 文件。
- **Gate 4 & 5（编译期类型安全 & 头文件隔离）**：`stm32h7_timer_driver_config` 与 `os_timer_family_config_t` 均由 Codegen 以 `offsetof`/`sizeof` 生成解码表；公开头 `timer.h` 100% 芯片无关；芯片包仅包含公开头。
- **Gate 6（不可信 DTB 防御）**：`stm32h7_timer_probe()` 入口逐字段校验 `instance == tim_instance_for_number(instance_number)`、真实 CMSIS 宏一致性（`IS_TIM_32B_COUNTER_INSTANCE` / `IS_TIM_ENCODER_INTERFACE_INSTANCE` / `IS_TIM_SLAVE_INSTANCE` / `IS_TIM_MASTER_INSTANCE`）、`apb_bus ∈ {1,2}`、`capture_channel` 合法范围、`has_split_cc_irq` 与 `TIM1`/`TIM8` + Capture/Encoder 一致性、`initial_psc <= 65535` 与 `initial_arr` 边界，违者立即拒载。
- **Gate 8（原厂库纪律 & 零后台线程）**：100% ST 官方 `HAL_TIM_*` + `LL_TIM_*`（零裸寄存器写），零后台框架线程，零热路径堆分配，单函数栈帧（含 Capture ISR 64 B `os_timer_capture_sample`）< 128 B。
