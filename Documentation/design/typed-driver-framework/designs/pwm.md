# 强类型 PWM 外设族（`OS_FAMILY_PWM`）设计规范

> **文档状态**：定稿设计规范（资深架构师评审团裁定，可直接实施）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（R1/R3 / DEC-1..17）  
> **核心标识**：`OS_FAMILY_PWM = 12u`、错误域复用已有 `OS_DOMAIN_PWM = 8u`（`OS_DOMAIN_TIMER = 7u`），采用“**TIM 宿主（`OS_FAMILY_NONE`, Stage 20）+ 单通道通用 PWM（`OS_FAMILY_PWM`, Stage 30）**”双层父子模型。

---

## 1. 核心架构：共享 TIM 宿主 + 极致瘦身一期 PWM

### 1.1 为什么按“单通道”作为 `OS_FAMILY_PWM` 设备？
- **完全满足 R1/R3 单固件多硬件**：A 板背光接 `TIM3_CH1 (PC6)`，B 板接 `TIM4_CH2 (PD13)`；应用代码一律写 `os_pwm_open(OS_ALIAS_BACKLIGHT, &pwm)`，零修改换 DTB 即适配，不把定时器号和通道号泄漏到业务层。
- **与既有框架范式完全一致**：与 USB 复合设备（`usb0` + `Usb*Function`）及 FMC SDRAM（`OS_FAMILY_NONE`）同构，`boot.c` 原生支持父先子后拓扑 `probe`。
- **沉淀全芯片共享 `Stm32H7Tim` 基础设施**：
  - 父节点 `Stm32H7Tim`（`OS_FAMILY_NONE`, Stage 20）独占物理 `TIMx`（RCC 时钟、时基 `PSC`/`ARR`、共享自旋锁、通道引用计数与可选 `TRGO` 触发输出），统一用 `ResourceKey("tim", tim.Name)` 防冲突；
  - `Stm32H7Tim` 通过 **`Firmware.Capacity` 按 `DriverRef` 管控静态池容量上限**（Step 0 平台底座治理落地）；
  - 与 `OS_FAMILY_ADC_STREAM`（Stage 30）100% 共享 `Stm32H7Tim` 宿主：ADC 连续流通过 `CRefNode` 引用 `Stm32H7Tim` 触发源（如 `TIM6_TRGO`），天然打通二期 `TIM1 PWM + TIM1_TRGO -> ADC1` 电机电流环同步闭环。

### 1.2 一期极致瘦身与二期电力电子扩展边界
- **一期定稿范围（极度清爽、零中断、零监听器）**：
  - `Stm32H7Tim`（`OS_FAMILY_NONE`, Stage 20）+ 单通道通用 PWM（`OS_FAMILY_PWM`, Stage 30）；
  - `duty_ppm`（百万分比）与 `pulse_ns`（纳秒脉宽）双整型入口、`polarity`、`idle_level`；
  - 16-bit 定时器 `ARR_MAX = 65534`（`0xFFFE`）零毛刺 100% 满占空比；
  - `UDIS = 1` 原子调频+占空比更新（仅限 `period_mutable = true` 的独占 TIM）；
  - 通用/高级 TIM 停波强钳位安全空闲电平；
  - **纯非阻塞寄存器控制，零中断、零 `os_pwm_listener`、零 `abort`，`os_pwm_close(os_pwm pwm, os_deadline deadline)` 遵守全族统一截止期签名以安全排空并对称收口**。
- **二期电力电子与电机联动扩展（明确迁出，一期零冗余字段）**：
  - 互补输出 `CHxN`、硬件死区 `DTG`、中心对齐（`Center-Aligned`）、硬件刹车 `BKIN/BKIN2`（`BDTR.AOE = 0` 锁存 + `os_pwm_listener` + `os_pwm_clear_fault`）；
  - 同 TIM 多通道批量原子更新组 `os_pwm_group` + `TIM1_TRGO -> ADC1` 三相电机电流环联动；
  - DMA 脉冲序列（WS2812/步进曲线）与单脉冲模式（OPM）。

---

## 2. 公开 C API 规范（`<nuttx/typed/pwm.h>`）

- **全平台统一宏观契约**：
  - 零 `void*`、零内核浮点、带代际号值句柄 `os_pwm`（强制 `_Static_assert(sizeof(os_pwm) == 4u)` 与 `OS_PWM_INVALID`）、单通道单会话独占；
  - 强制标配 `os_pwm_open_path(const char *path, os_pwm *out)`，供未来 C# NativeAOT 通过 CSConfig 生成的 `Devices.g.cs` UTF-8 路径零胶水直调；
  - **`os_pwm_info`（静态 `timer_clk_hz` / `polarity` / `idle_level` / `period_mutable`）与 `os_pwm_state`（动态 `actual_period_ns` / `actual_pulse_ns` / `actual_duty_ppm` / `resolution_steps` / `running`）严格分家**，彻底删掉无用 `bool open` 字段；
  - **遵守 `close()` 统一截止期铁律**：`os_pwm_close(os_pwm pwm, os_deadline deadline)` 统一携带 `os_deadline` 参数，以与全平台外设族保持签名对称并安全排空在途操作；
  - 统一参数顺序：`handle`, 输入参数..., 输出缓冲/指针...。
- **硬件无毛刺与安全铁律**：
  - 周期统一用 **`uint64_t period_ns`**（兼容 200 kHz+ 开关电源到 32-bit TIM 超长 15 s 周期）；
  - **100% 满占空比零毛刺**：16-bit 定时器约束有效 `ARR_MAX = 65534`（`0xFFFE`），从而 0%（`CCR = 0`）与 100%（`CCR = ARR + 1 <= 65535`）纯靠硬件影子寄存器在 UEV 边界无毛刺切换；
  - **原子调频防毛刺**：`set_period_*` 仅允许用于 `PeriodPolicy.Mutable` 的独占 TIM（共享固定频 TIM 返回 `OS_PERMISSION_DENIED`），在 `UDIS = 1` 关更新事件窗口内原子写入 `PSC`、`ARR`、`CCR`，杜绝“新 ARR 配旧 CCR”的尖峰撕裂；
  - **安全停波防浮空**：`stop` / `close` 时对无 `BDTR` 的通用定时器用 `LL_TIM_OCMODE_FORCED_INACTIVE/ACTIVE` 确定性钳位空闲电平，对高级定时器置 `OISx` + `OSSI = 1` 并关 `MOE`，绝不让外接功率管栅极悬空。
- **C# NativeAOT 边界**：一期 PWM 全接口均为纯同步非阻塞寄存器操作，无 ISR 监听器；C# NativeAOT 通过 `os_pwm_open_path` 直接零胶水调用全部控制接口（二期若引入 `BKIN` 刹车监听器，同样严格遵守 C 侧唤醒信号量 / C# 侧同步等待或轮询边界）。

```c
#ifndef __INCLUDE_NUTTX_TYPED_PWM_H
#define __INCLUDE_NUTTX_TYPED_PWM_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_PWM_DUTY_PPM_MAX  UINT32_C(1000000)
#define OS_PWM_FREQ_HZ(hz)   (UINT64_C(1000000000) / (uint64_t)(hz))

typedef struct os_pwm
{
  uint32_t v;
} os_pwm;

_Static_assert(sizeof(os_pwm) == 4u, "os_pwm handle must be 4 bytes");
#define OS_PWM_INVALID ((os_pwm){ 0u })

typedef struct os_pwm_alias
{
  const char *name;
  bool        optional;
} os_pwm_alias;

typedef enum os_pwm_polarity
{
  OS_PWM_POLARITY_ACTIVE_HIGH = 0u,
  OS_PWM_POLARITY_ACTIVE_LOW  = 1u
} os_pwm_polarity;

typedef enum os_pwm_idle_level
{
  OS_PWM_IDLE_LOW  = 0u,
  OS_PWM_IDLE_HIGH = 1u
} os_pwm_idle_level;

/* 静态通道能力与配置快照 */
typedef struct os_pwm_info
{
  uint32_t          timer_clk_hz;
  os_pwm_polarity   polarity;
  os_pwm_idle_level idle_level;
  bool              period_mutable;
} os_pwm_info;

/* 动态运行态快照 */
typedef struct os_pwm_state
{
  uint64_t actual_period_ns;
  uint64_t actual_pulse_ns;
  uint32_t actual_duty_ppm;
  uint32_t resolution_steps;
  bool     running;
} os_pwm_state;

/* 生命周期（单通道独占；close 统一携带 os_deadline 以安全排空在途操作） */
os_result os_pwm_open(const os_pwm_alias *alias, os_pwm *out);
os_result os_pwm_open_path(const char *path, os_pwm *out);
os_result os_pwm_close(os_pwm pwm, os_deadline deadline);

/* 启停与占空比 */
os_result os_pwm_start(os_pwm pwm);
os_result os_pwm_stop(os_pwm pwm);
os_result os_pwm_set_duty_ppm(os_pwm pwm, uint32_t duty_ppm);
os_result os_pwm_set_pulse_ns(os_pwm pwm, uint64_t pulse_ns);

/* 原子调频+占空比（仅 period_mutable=true 的独占 TIM 允许） */
os_result os_pwm_set_period_duty(os_pwm pwm, uint64_t period_ns, uint32_t duty_ppm);
os_result os_pwm_set_period_pulse(os_pwm pwm, uint64_t period_ns, uint64_t pulse_ns);

/* 静态信息与动态运行态查询 */
os_result os_pwm_get_info(os_pwm pwm, os_pwm_info *out);
os_result os_pwm_get_state(os_pwm pwm, os_pwm_state *out);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_PWM_H */
```

---

## 3. STM32H723 定时器硬件矩阵与时钟规则

- **APB 定时器倍频（`RCC_CFGR.TIMPRE = 0` 默认）**：V1.3 当前 `HCLK = 275 MHz`、`Apb1Div = Apb2Div = 2`（`PCLK1 = PCLK2 = 137.5 MHz`），因此 **APB1 与 APB2 定时器核时钟均为 `2 × 137.5 MHz = 275 MHz`**；在 Step 0 `H723ClockPlan` + `IStm32H7ClockConsumer` 扩展中统一补齐 `TimPrescaler` 与 `TimKernelHz(TIMPeripheral)`。
- **核心硬件分档与坑点**：
  - **高级（16-bit，一期作普通 PWM/TRGO，二期启用互补/死区/BKIN/中心对齐）**：`TIM1`、`TIM8`；
  - **带 BDTR 通用（16-bit）**：`TIM15`（CH1..2）、`TIM16/17`（CH1，无中心对齐）；
  - **32-bit 通用**：`TIM2/5`（APB1_GRP1）、**`TIM23/24`（位于 `APB1_GRP2` `RCC_APB1HENR`）**；
  - **16-bit 通用**：`TIM3/4`、`TIM12/13/14`；
  - **基本定时器**：`TIM6/7` 无 CC 通道，Host 编译期**禁止用于 PWM**，专供 `Stm32H7Tim.CreateTrigger(...)` 输出 `TRGO` 触发 `OS_FAMILY_ADC_STREAM`。
- **二期预留硬件说明**：二期电力电子扩展将在 `Stm32H7Tim` 宿主上按需叠加 `BDTR.DTG[7:0]` 4 段非线性死区求解、`CHxN` 互补输出、中心对齐与 `BKIN/BKIN2` 硬件刹车（`TIM8_BRK/UP/TRG` 与 `TIM12/13/14` 共享向量届时纳入 IRQ 冲突校验），一期不背任何无用复杂度。

---

## 4. `board.cs` 示例与 Host 构建期校验

```csharp
// 1. 独占可变频 TIM15（V1.3 板载 LED4 呼吸灯）
var tim15 = Stm32H7Tim.Create(
    "tim15", H723, ClockPlan, H723.TIM15,
    periodNs: PwmFamily.FreqHz(1_000),
    periodPolicy: PwmPeriodPolicy.Mutable);

var pwmLed = Stm32H7Pwm.Create(
    "pwm_led", parent: tim15, channel: TimChannel.Ch1, pin: H723.PE5,
    polarity: PwmPolarity.ActiveHigh, idleLevel: PwmIdleLevel.Low);

// 2. 多通道共享固定频 TIM3（20 kHz）
var tim3 = Stm32H7Tim.Create(
    "tim3", H723, ClockPlan, H723.TIM3,
    periodNs: PwmFamily.FreqHz(20_000),
    periodPolicy: PwmPeriodPolicy.Fixed);

var pwmCh1 = Stm32H7Pwm.Create("pwm_ch1", parent: tim3, channel: TimChannel.Ch1, pin: H723.PC6);
var pwmCh2 = Stm32H7Pwm.Create("pwm_ch2", parent: tim3, channel: TimChannel.Ch2, pin: H723.PC7);

// 3. 同一套 Stm32H7Tim 宿主亦可供 ADC 连续流作为 TRGO 触发源（由 ADC 通过 CRefNode 引用）
var tim6 = Stm32H7Tim.CreateTrigger("tim6", H723, ClockPlan, H723.TIM6, triggerHz: 20_000);
```

**Host 构建期物理校验清单**：
- `TIMx` 宿主唯一占坑（`ResourceKey("tim", tim.Name)`，与 `OS_FAMILY_ADC_STREAM` 共享防冲突）；
- `Stm32H7Tim` 容量通过 `Firmware.Capacity` 按 `DriverRef` 校验（衍生板新增 TIM 不越固件静态池上限）；
- `PeriodPolicy.Mutable` 强制校验子节点数 `<= 1`，多通道挂可变频 TIM 直接编译期报错；
- 硬件能力矩阵强拦截：`TIM6/7` 禁用于 `Stm32H7Pwm`（仅允许作 `CreateTrigger`）、通道号越界编译期直接报错；
- 引脚 AF 复用与全芯片独占校验；
- 16-bit（`ARR_MAX = 65534`）vs 32-bit 周期范围、最大周期误差（默认 `<= 1%`）、最小占空比分辨率步数（默认 `>= 100`）。

---

## 5. V1.3 原理图实板验收点

- **零仪器肉眼直测（一期必测）**：`PE5 (LED4, H1.4) = TIM15_CH1` 呼吸灯与 0% / 100% 满占空比无毛刺切换；`PE6 (H1.5) = TIM15_CH2`。
- **4 通道全齐示波器验证**：`PC6/PC7/PC8/PC9`（`H4.1..4`）100% 空闲，直连 `TIM3_CH1..4`，验证共享固定频多通道独立占空比、安全强钳位停波与 `UDIS` 原子调频（切单通道可变频）。
- **跨 TIM 衍生板切换验证**：`PD13 (H5.6, TIM4_CH2)` 100% 空闲，验证同一 ELF 换 DTB 跨定时器切换。
- **二期电力电子预留空闲脚**：`PE4 (TIM15_CH1N)`、`PE3 (TIM15_BKIN)`、`PE11 (TIM1_CH2)` + `PB0 (TIM1_CH2N)` + `PA6 (TIM1_BKIN)` 均 100% 空闲，留待二期互补+死区+刹车实测。
- **避坑提醒**：`PF6..9 / PB2 / PG6` 归属板载 `U13 W25Q512JV (OCTOSPI1)`，`PF10` 归属 `RMII1_RST_ETH`，不可挪作 PWM。

---

## 6. 已拍板架构决策（Locked Decisions）

1. **一期极致瘦身**：锁定一期仅落地 `Stm32H7Tim`（`OS_FAMILY_NONE`, Stage 20）+ 单通道通用 PWM（`OS_FAMILY_PWM`, Stage 30：`duty_ppm` + `pulse_ns`、`polarity`、`idle_level`、`ARR_MAX = 65534` 零毛刺 100%、`UDIS` 原子调频、安全强钳位停波）；零中断、零 `listener`、`os_pwm_close(os_pwm pwm, os_deadline deadline)` 遵守全族统一截止期签名。
2. **电力电子与电机联动划入二期**：互补 `CHxN`、死区 `DTG`、中心对齐、`BKIN/BKIN2` 刹车（`AOE = 0` 锁存）、`os_pwm_listener`、`clear_fault` 整体迁入二期，与 `os_pwm_group` + `TIM1_TRGO -> ADC1` 电流环同步闭环。
3. **周期位宽与 100% 零毛刺**：锁定 `uint64_t period_ns`；16-bit TIM 约束 `ARR_MAX = 65534`，统一以 `CCR = ARR + 1` 实现 UEV 边界无毛刺 100% 输出。
4. **全芯片共享 `Stm32H7Tim` 与容量治理**：显式 `Stm32H7Tim` + `Stm32H7Pwm` 双层拓扑；`Stm32H7Tim` 通过 `Firmware.Capacity` 按 `DriverRef` 管控静态池上限，并作为全芯片共享定时器宿主供 `OS_FAMILY_ADC_STREAM` 通过 `CRefNode` 复用。
