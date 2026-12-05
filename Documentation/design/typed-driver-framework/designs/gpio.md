# 强类型 GPIO 外设族（`OS_FAMILY_GPIO`）设计规范

> **文档状态**：定稿设计规范（资深架构师评审团裁定，可直接实施）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-1..17）  
> **核心标识**：`OS_FAMILY_GPIO = 11u`，错误域复用已有 `OS_DOMAIN_GPIO = 6u`，启动阶段 `OS_INIT_LEVEL_SOC_INFRA (20)`。

---

## 1. 定位与边界

### 1.1 目标场景
1. **板级人机与工业 DI/DO**：LED 指示灯、按键、继电器/光耦输出、限位/拨码开关输入。
2. **片外器件控制脚解耦（Gate 3）**：在 CSConfig 侧暴露芯片无关接口 **`IGpioNode : IDeviceNode`**，供 I2C 传感器、以太网 PHY（如 V1.3 `YT8512H` 复位脚 `PF10`）等片外器件包通过 `CRefNode` 引用 `RESET_N` / `INT` / `DRDY` / `EN` 控制脚，零芯片类型耦合。
3. **单固件多硬件（R1/R3）**：物理引脚与有效极性（`activeLow`）收敛在 `board.cs`/DTB，应用层只面对别名与逻辑有效态。

### 1.2 与底层 `Pin Provider`（`stm32h7_gpio`）分工
- **`stm32h7_gpio` Provider**：全芯片唯一的 GPIO/EXTI 寄存器操作者（端口时钟、复用、引脚互斥位图、模拟开关 `*_C`、EXTI0..15 向量分发与优先级收敛）。
- **`OS_FAMILY_GPIO` 族层 + 薄芯片驱动**：面向应用的强类型会话、逻辑极性反转（`activeLow`）、静态能力位检查（`caps`）、`wdog` 零后台线程去抖、`wait_edge` 同步等待与轻量侵入式 `os_gpio_listener`；芯片驱动直接复用 Provider 原子原语，**绝不出现两套 GPIO 寄存器代码**。

### 1.3 一期明确不做（Delete-First）
- **砍掉运行期动态改方向（`os_gpio_configure()` / `OS_GPIO_CAP_RECONFIG` / `allowReconfig`）**：开漏输出（`OS_GPIO_DRIVE_OPEN_DRAIN`）在输出释放态（物理高阻/上拉）时本身即可直接调用 `os_gpio_read` 回读外部电平，天然支持双向读写，彻底消除运行期误切方向（如把对地按键切为推挽高电平）烧毁 IO 的硬件风险与防烧护栏复杂度。
- **不做多引脚 Port/Bus 并行原子读写**：工业 DI/DO 往往跨 Port，硬件本身不存在跨 Port 单指令 BSRR 原子操作；并口总线交由专用外设（FMC/LTDC）。
- **不做软件 PWM / 矩阵键盘 / 后台分发线程 / poll-select**（遵守 DEC-2、DEC-17）。

---

## 2. 公开 C API 规范（`<nuttx/typed/gpio.h>`）

- **全平台统一宏观契约**：
  - 零 `void*`、带 16 位代际号的值句柄 `os_gpio`（强制 `_Static_assert(sizeof(os_gpio) == 4u)` 与 `OS_GPIO_INVALID`）、单引脚单会话独占；
  - 强制标配 `os_gpio_open_path(const char *path, os_gpio *out)`，支撑未来 C# NativeAOT 通过 CSConfig 生成的 `Devices.g.cs` UTF-8 路径零胶水直调；
  - **`get_info`（静态能力/配置快照）与 `get_state`（动态运行态统计）严格分家**，严禁混装，无无用 `bool open` 字段；
  - `os_gpio_set_listener` 与 `os_gpio_wait_edge` 的 `edge_mask` 参数统一使用 **`uint32_t`**（保证 C++ 兼容）；
  - 含阻塞 `wait_edge` 与 `abort`，故 `os_gpio_close(os_gpio gpio, os_deadline deadline)` 必带 `os_deadline`；
  - 统一参数顺序：`handle`, 输入参数..., 输出缓冲/指针..., `os_deadline`。
- **逻辑有效态与逻辑边沿为一等公民**：应用只操作 `OS_GPIO_INACTIVE (0)` / `OS_GPIO_ACTIVE (1)` 及 `OS_GPIO_EDGE_ACTIVATE / DEACTIVATE / BOTH`，由 DTB `active_low` 自动屏蔽硬件反相。
- **C# NativeAOT 边界**：侵入式 ISR 监听器 `os_gpio_listener` **仅限 C 侧零阻塞唤醒信号量使用**；C# NativeAOT 托管侧统一通过 `os_gpio_open_path` + 同步阻塞 `os_gpio_wait_edge` + `CancellationToken -> os_gpio_abort()` 完成事件等待，禁止跨托管/非托管边界在 ISR 上下文回调 C# 委托。

```c
#ifndef __INCLUDE_NUTTX_TYPED_GPIO_H
#define __INCLUDE_NUTTX_TYPED_GPIO_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_gpio
{
  uint32_t v; /* (generation << 16) | slot_index */
} os_gpio;

_Static_assert(sizeof(os_gpio) == 4u, "os_gpio handle must be 4 bytes");
#define OS_GPIO_INVALID ((os_gpio){ 0u })

typedef struct os_gpio_alias
{
  const char *name;
  bool        optional;
} os_gpio_alias;

typedef enum os_gpio_level
{
  OS_GPIO_INACTIVE = 0u,
  OS_GPIO_ACTIVE   = 1u
} os_gpio_level;

typedef enum os_gpio_direction
{
  OS_GPIO_DIR_INPUT  = 0u,
  OS_GPIO_DIR_OUTPUT = 1u
} os_gpio_direction;

typedef enum os_gpio_drive
{
  OS_GPIO_DRIVE_PUSH_PULL  = 0u,
  OS_GPIO_DRIVE_OPEN_DRAIN = 1u
} os_gpio_drive;

typedef enum os_gpio_pull
{
  OS_GPIO_PULL_NONE = 0u,
  OS_GPIO_PULL_UP   = 1u,
  OS_GPIO_PULL_DOWN = 2u
} os_gpio_pull;

/* 逻辑边沿掩码（驱动按 active_low 自动映射到物理上升/下降沿） */
typedef enum os_gpio_edge
{
  OS_GPIO_EDGE_NONE       = 0u,
  OS_GPIO_EDGE_ACTIVATE   = 1u << 0, /* INACTIVE -> ACTIVE */
  OS_GPIO_EDGE_DEACTIVATE = 1u << 1, /* ACTIVE -> INACTIVE */
  OS_GPIO_EDGE_BOTH       = (1u << 0) | (1u << 1)
} os_gpio_edge;

typedef enum os_gpio_caps
{
  OS_GPIO_CAP_NONE   = 0u,
  OS_GPIO_CAP_INPUT  = 1u << 0,
  OS_GPIO_CAP_OUTPUT = 1u << 1,
  OS_GPIO_CAP_IRQ    = 1u << 2
} os_gpio_caps;

typedef struct os_gpio_event
{
  uint64_t      timestamp_ns;
  os_gpio_edge  edge;
  os_gpio_level level;
  uint32_t      seq;
} os_gpio_event;

typedef struct os_gpio_listener
{
  void (*on_edge)(struct os_gpio_listener *self, const os_gpio_event *event);
} os_gpio_listener;

/* 静态能力与配置快照（不可变） */
typedef struct os_gpio_info
{
  os_gpio_direction direction;
  os_gpio_drive     drive;
  os_gpio_pull      pull;
  uint32_t          caps;
  uint32_t          debounce_ms;
  bool              active_low;
} os_gpio_info;

/* 动态运行态统计 */
typedef struct os_gpio_state
{
  uint32_t edge_count;
} os_gpio_state;

/* 生命周期 */
os_result os_gpio_open(const os_gpio_alias *alias, os_gpio *out);
os_result os_gpio_open_path(const char *path, os_gpio *out);
os_result os_gpio_open_device(const struct os_device_desc *dev, os_gpio *out);
os_result os_gpio_close(os_gpio gpio, os_deadline deadline);

/* 核心读写、静态信息与动态状态 */
os_result os_gpio_read(os_gpio gpio, os_gpio_level *out_level);
os_result os_gpio_write(os_gpio gpio, os_gpio_level level);
os_result os_gpio_toggle(os_gpio gpio);
os_result os_gpio_get_info(os_gpio gpio, os_gpio_info *out);
os_result os_gpio_get_state(os_gpio gpio, os_gpio_state *out);

/* 边沿监听与同步阻塞等待（零后台线程） */
os_result os_gpio_set_listener(os_gpio gpio,
                               os_gpio_listener *listener,
                               uint32_t edge_mask);
os_result os_gpio_wait_edge(os_gpio gpio,
                            uint32_t edge_mask,
                            os_gpio_event *out_event,
                            os_deadline deadline);
os_result os_gpio_abort(os_gpio gpio);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_GPIO_H */
```

---

## 3. 后端契约与 STM32H723 适配要点

### 3.1 后端契约（`<nuttx/typed/backend/gpio.h>`）
- 芯片后端只处理**物理电平（`bool high`）与物理边沿（`OS_GPIO_PHYS_EDGE_RISING / FALLING / BOTH`）**；
- 逻辑极性转换、软件去抖、代际号、会话互斥、`wait_edge` 信号量等待与 `abort`、监听器安全排空全部收口在芯片无关的 `nuttx/drivers/typed/gpio/gpio.c`；
- 核心回调槽：`read_phys`、`write_phys`、`toggle_phys`、`set_irq_edge`、`shutdown`，ISR 上报接口 `os_gpio_backend_irq_event(line, current_phys_high)`；
- 单实例静态内存 ~128–160 B（全板 16 个引脚仅 ~2 KB RAM）。

### 3.2 与 Step 0 平台底座治理的协同（`stm32h7_gpio_provider.c`）
1. **消除上电初始电平毛刺 + 引脚条目瘦身**：Step 0 在精简 `stm32h7_pin_hw_entry`（立省 40–50% DTB 体积）的同时显式增加 `initial_high`，先写 BSRR 再执行 `HAL_GPIO_Init()`，彻底消除无上拉低有效复位脚（如 `PF10` `RMII1_RST_ETH`）在 `probe()` 时的误复位脉冲。
2. **补充受控原子原语**：新增 `stm32h7_gpio_toggle_claimed_pin()`；`stm32h7_gpio_reconfigure_claimed_pin()` 仅作为底层 Provider 内部原语供 I2C 9-clock 总线恢复使用，不向 `OS_FAMILY_GPIO` 应用 API 暴露。
3. **扫除 `stm32h7_gpio_exti_attach` 遗留 `void *arg`**：改为侵入式 `stm32h7_exti_listener`，同步更新唯一调用方 `stm32h7_sdmmc.c`（全芯片彻底零 `void*`）。

### 3.3 零后台线程软件去抖方案
- 在 `os_gpio_line` 内嵌 NuttX 原生 `struct wdog_s`（运行在 tick/timer 中断上下文，**零后台线程、不依赖 `LPWORK`**）：
  - `debounce_ms == 0`：ISR 零延迟直通；
  - `debounce_ms > 0`：ISR 启动/重置 `wd_start(..., MSEC2TICK(debounce_ms))`，到期回读 `read_phys()` 确认电平稳定后再分发事件，同时滤除机械弹跳与电磁短尖峰。

---

## 4. `board.cs` 声明风格与 Host 构建期校验

```csharp
// 板载 LED（高有效）与按键（低有效、内部上拉、EXTI2 + 20ms 去抖）
Stm32H7Gpio.Led("led0", H723, H723.PE3, activeLow: false, initialOn: false),
Stm32H7Gpio.Led("led1", H723, H723.PE4, activeLow: false, initialOn: false),
Stm32H7Gpio.Led("led2", H723, H723.PE5, activeLow: false, initialOn: false),
Stm32H7Gpio.Button("key0", H723, H723.PE2,
    activeLow: true, pull: GpioPull.Up, enableIrq: true, debounceMs: 20, irqPriority: 10),

// 片外器件复位脚（实现芯片无关 IGpioNode，低有效、初始保持释放态=物理 HIGH，零毛刺）
var phyRst = Stm32H7Gpio.ResetPin("phy_rst", H723, H723.PF10, activeLow: true, assertedInitially: false);

// 开漏双向脚（输出释放态即可通过 os_gpio_read 回读总线电平，无需运行期切方向）
Stm32H7Gpio.OpenDrain("onewire0", H723, H723.PB7,
    pull: GpioPull.Up, activeLow: false, initialActive: false),
```

**Host 构建期物理校验清单**：
- **封装引脚与全芯片独占**：`ResourceKey("pin", pin.GpioName)` 与 UART/SPI/SDMMC/FMC/USB 统一互斥；
- **EXTI0..15 跨 Port 共享冲突**：仅在 `enableIrq == true` 时登记与 `Stm32H7SdmmcNode` 共享的 `ResourceKey("exti-line", $"EXTI{Pin.Line}")`（例如 `sd0` CD 已占 `PD12 -> EXTI12`，若 `PE12` 开中断编译期即报错，不开中断放行）；
- **NVIC 优先级范围**：`irqPriority ∈ [8, 15]`；
- **模式组合合法性**：推挽 `Output` 禁开 `enableIrq`；`enableIrq == false` 禁填 `debounceMs > 0`；推挽输出开上下拉给 Warning；
- **芯片无关控制脚绑定**：片外器件节点接受 `IGpioNode` 参数并编码为 `CRefNode`，确保片外器件包零芯片类型依赖；
- **单固件多板联动**：主板若将 `PE2/PE4/PE5` 作按键/LED，衍生板 `board_b.cs` 复用作 SPI4+W25Qxx 时，通过 `OptionalAliases` 无缝共享同一 ELF。

---

## 5. V1.3 原理图实板验收点

| 类型 | 原理图网名 / 引脚 | 位置 | 电气特性与验收项 |
| --- | --- | --- | --- |
| 板载 LED | `LED_1` (`PE3`), `LED_2` (`PE4`), `LED_3` (`PE5`) | `LED2/3/4` & `H1.2..4` | 串 10 kΩ 接地，高有效；免飞线验证输出/翻转/无毛刺上电 |
| 板载按键 | `KEY_1` (`PE2`, `EXTI2`) | `SW2` & `H1.1` | 接地且无外部上拉（含 1uF+10k RC）；必开 `Pull.Up` + `activeLow: true`，验证 `wait_edge`、`listener` 与去抖 |
| 器件复位 | `RMII1_RST_ETH` (`PF10`) | `U7.21` & `H4.10` | 外接 10 kΩ 上拉，低有效；验证低有效初始释放态零毛刺 |
| 排针自环 | `PE6 ↔ PE11` (`H1.5/6`)、`PG7 ↔ PG9` (`H2.3/4`, 同属 `EXTI9_5`)、`PD11/PD13` (`H5.5/6`, 与 `sd0` `PD12` 同属 `EXTI15_10`) | 排针 `H1/H2/H5` | 一脚驱动一脚 EXTI 自动化回归；`PE12` vs `PD12` 验证构建期 EXTI 冲突拦截 |

---

## 6. 已拍板架构决策（Locked Decisions）

1. **逻辑边沿命名**：锁定 `OS_GPIO_EDGE_ACTIVATE / DEACTIVATE / BOTH`（与 `OS_GPIO_ACTIVE / INACTIVE` 语义完全自洽，由后端按 `active_low` 自动映射物理上下沿）。
2. **零后台线程软件去抖**：锁定在 `os_gpio_line` 内嵌 NuttX `struct wdog_s` 稳定期确认（零后台线程、不依赖 `LPWORK`，同时滤除机械弹跳与电磁短尖峰）。
3. **会话模型**：锁定单引脚单会话独占（重复 `open` 返回 `OS_BUSY`，极简低内存）。
4. **砍掉一期运行期切方向**：彻底移除 `os_gpio_configure()`、`OS_GPIO_CAP_RECONFIG` 与 `allowReconfig`；双向读写场景统一采用开漏输出（释放态直接 `read` 回读），消除运行期切方向烧 IO 风险。
5. **跨芯片器件控制脚解耦**：在 CSConfig 侧暴露芯片无关接口 `IGpioNode : IDeviceNode`，供片外器件通过 `CRefNode` 引用复位/中断/使能脚。
6. **平台底座前置清理（Step 0）**：随 Step 0 一并完成 `stm32h7_pin_hw_entry` 瘦身 + `initial_high` 补齐，并将 `stm32h7_gpio_exti_attach` 迁为侵入式 `stm32h7_exti_listener`（全芯片彻底零 `void*`）。
