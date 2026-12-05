# 强类型 ADC 双正交外设族（`OS_FAMILY_ADC` & `OS_FAMILY_ADC_STREAM`）设计规范

> **文档状态**：定稿设计规范（资深架构师评审团裁定，可直接实施）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（ADR-005 全可缓存内存 + 内核全托管 DMA）  
> **核心标识**：
> - **`OS_FAMILY_ADC = 13u`**（`<nuttx/typed/adc.h>`，同步按需逻辑通道族）：控制器 `Stm32H7Adc` 属 `OS_FAMILY_NONE`（Stage 30），平面逻辑通道子节点 `Stm32H7AdcChannel` 属 `OS_FAMILY_ADC`（Stage 40）；
> - **`OS_FAMILY_ADC_STREAM = 14u`**（`<nuttx/typed/adc_stream.h>`，定时触发循环 DMA 流独立族）：`Stm32H7AdcStream`（Stage 30，独占物理 ADC 控制器，内联扫描序列）；
> - 错误域共同复用已有 `OS_DOMAIN_ADC = 9u`。

---

## 1. 核心架构：两个 1:1 正交外设族 + 共享 `Stm32H7Tim` 触发宿主

为严格对齐 CSConfig 与运行时“**一个 `OS_FAMILY_*` 对应唯一 `FamilyRef` / `PublicHeader` / `StorageHeader` / `os_<fam>_alias` / `OptionalAliases` 静态池**”的 1:1 正交模型，ADC 彻底拆分为两个独立外设族，绝不在单族内塞入双句柄、绝不使用框架不支持的斜杠路径别名（彻底废除 `"adc3/vrefint"` 写法）：

| 外设族 | `os_family_kind` / 头文件 | 设备拓扑与启动阶段 | 典型场景 | 并发与传输语义 |
| --- | --- | --- | --- | --- |
| **按需采集族** | `OS_FAMILY_ADC = 13u`<br>`<nuttx/typed/adc.h>` | `Stm32H7Adc`（`OS_FAMILY_NONE`, Stage 30，容量按 `DriverRef` 管控）→ 平面独立子节点 `Stm32H7AdcChannel`（Stage 40，如 `"ain_vrefint"`） | 电源电压、NTC 温度、电位器、片内 `VREFINT`/`VSENSE`/`VBAT` | **多逻辑通道会话并发打开**（如 `OS_ALIAS_BATTERY` 与 `OS_ALIAS_NTC` 同挂 `ADC1`），父控制器按事务互斥分时采样；支持 `Poll` / `Irq` / `Dma`（多通道规则组） |
| **连续流族** | `OS_FAMILY_ADC_STREAM = 14u`<br>`<nuttx/typed/adc_stream.h>` | 独立节点 `Stm32H7AdcStream`（Stage 30，内联扫描序列，独占物理 `ADCx`）+ `CRefNode` 引用 `Stm32H7Tim`（Stage 20） | 交流波形、电流环、振动频谱录波 | **独占物理 ADC 控制器**；对齐 UART 极简 `open -> read -> close` + **ADR-005 单内核 32B 对齐全可缓存循环环**；`Stm32H7Tim` `TRGO` 触发 Circular DMA，锁外按行 Invalidate 后按整帧拷入用户任意缓冲，配侵入式 `os_adc_stream_listener` |

- **静态隔离硬约束**：`Stm32H7Adc` 与 `Stm32H7AdcStream` 共同登记 `ResourceKey("adc", adc.Name)`，Host 构建期强制规定同一颗物理 ADC 控制器只能二选一（防止慢速分时切通道破坏高速定时流采样节拍）；不同物理 ADC（如 `ADC1` 跑 20 kHz 流 + `ADC3` 跑按需内部基准/温度）完全并行。
- **与 PWM 100% 共享 `Stm32H7Tim` 基础设施**：`Stm32H7AdcStream` 的触发源通过 `AdcTrigger.TimTrgo(timNode)`（底层编码为 **`CRefNode`**）直接引用 Stage 20 的 `Stm32H7Tim` 宿主节点，彻底消除两套定时器代码，并天然打通二期 **`TIM1 PWM + TIM1_TRGO -> ADC1` 电机电流环同步采样闭环**。

---

## 2. 公开 C API 规范

### 2.1 全平台统一宏观契约与 C# NativeAOT 边界
- **零 `void*`、带代际号 4 字节值句柄**：`os_adc` 与 `os_adc_stream` 均强制带 `_Static_assert(sizeof(...) == 4u)` 与 `OS_ADC_INVALID` / `OS_ADC_STREAM_INVALID`；
- **标配 `open_path`**：`os_adc_open_path` 与 `os_adc_stream_open_path` 直接支撑未来 C# NativeAOT 通过 CSConfig 生成的 `Devices.g.cs` UTF-8 路径零胶水调用；
- **`get_info`（静态配置/几何）与 `get_state`（动态校准/计数）严格分家**，无无用 `bool open` 字段；
- **API 极简收口**：砍掉冗余换算接口 `os_adc_read_mv` 与 `os_adc_sample_group_uv`（工程量统一以微伏 `uv` / 毫摄氏度 `mc` 表达，避免重复样板与精度截断）；按需原始码统一用 `int32_t`（兼顾 16-bit 无符号单端、16-bit 有符号差分及硬件过采样累加），流式缓冲用紧凑 `uint16_t *`（原生匹配 16/12-bit DR 与减半 DMA 带宽）；
- **统一参数顺序**：`handle`, 输入参数..., 输出缓冲/指针..., `os_deadline`, 可选 `out_info`；
- **`close()` 二元铁律**：两个族均含阻塞 I/O 与 `abort`，故 `os_adc_close` 与 `os_adc_stream_close` 均必带 `os_deadline`；
- **C# NativeAOT 边界**：`os_adc_stream_listener` 侵入式 ISR 监听器**仅限 C 侧零阻塞唤醒信号量使用**；C# NativeAOT 托管侧统一走 `open_path` + 同步阻塞 `os_adc_read_*` / `os_adc_stream_read` + `CancellationToken -> abort()`。

### 2.2 同步按需族（`<nuttx/typed/adc.h>`，`OS_FAMILY_ADC = 13u`）

```c
#ifndef __INCLUDE_NUTTX_TYPED_ADC_H
#define __INCLUDE_NUTTX_TYPED_ADC_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_adc
{
  uint32_t v;
} os_adc;

_Static_assert(sizeof(os_adc) == 4u, "os_adc handle must be 4 bytes");
#define OS_ADC_INVALID ((os_adc){ 0u })

typedef struct os_adc_alias
{
  const char *name;
  bool        optional;
} os_adc_alias;

typedef enum os_adc_input_mode
{
  OS_ADC_INPUT_SINGLE_ENDED = 0u,
  OS_ADC_INPUT_DIFFERENTIAL = 1u
} os_adc_input_mode;

typedef enum os_adc_internal_kind
{
  OS_ADC_INTERNAL_NONE        = 0u,
  OS_ADC_INTERNAL_VREFINT     = 1u,
  OS_ADC_INTERNAL_TEMP_SENSOR = 2u,
  OS_ADC_INTERNAL_VBAT_DIV4   = 3u
} os_adc_internal_kind;

/* 静态通道能力与配置快照 */
typedef struct os_adc_info
{
  uint8_t              resolution_bits;
  uint8_t              group_channel_count; /* 单通道为 1；规则组节点为组内通道数 */
  os_adc_input_mode    input_mode;
  os_adc_internal_kind internal_kind;
  uint32_t             full_scale_code;
  uint32_t             vref_uv;
} os_adc_info;

/* 动态运行态与统计计数 */
typedef struct os_adc_state
{
  uint32_t sample_count;
  uint32_t error_count;
  bool     calibrated;
} os_adc_state;

/* 生命周期与控制 */
os_result os_adc_open(const os_adc_alias *alias, os_adc *out);
os_result os_adc_open_path(const char *path, os_adc *out);
os_result os_adc_close(os_adc adc, os_deadline deadline);
os_result os_adc_get_info(os_adc adc, os_adc_info *out);
os_result os_adc_get_state(os_adc adc, os_adc_state *out);
os_result os_adc_abort(os_adc adc);

/* 同步按需采样（统一参数序：handle, inputs..., outputs..., deadline） */
os_result os_adc_read_raw(os_adc adc, int32_t *out_raw, os_deadline deadline);
os_result os_adc_read_uv(os_adc adc, int32_t *out_uv, os_deadline deadline);
os_result os_adc_sample_group_raw(os_adc adc,
                                  int32_t *out_raw,
                                  uint32_t count,
                                  os_deadline deadline);

/* 片内基准、结温出厂校准换算与自校准 */
os_result os_adc_read_vref_uv(os_adc vrefint_adc,
                              uint32_t *out_vref_uv,
                              os_deadline deadline);
os_result os_adc_read_temp_mc(os_adc temp_adc,
                              uint32_t vref_uv,
                              int32_t *out_mc,
                              os_deadline deadline);
os_result os_adc_calibrate(os_adc adc, os_deadline deadline);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_ADC_H */
```

### 2.3 定时触发循环流族（`<nuttx/typed/adc_stream.h>`，`OS_FAMILY_ADC_STREAM = 14u`）

```c
#ifndef __INCLUDE_NUTTX_TYPED_ADC_STREAM_H
#define __INCLUDE_NUTTX_TYPED_ADC_STREAM_H

#include <nuttx/typed/adc.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_adc_stream
{
  uint32_t v;
} os_adc_stream;

_Static_assert(sizeof(os_adc_stream) == 4u, "os_adc_stream handle must be 4 bytes");
#define OS_ADC_STREAM_INVALID ((os_adc_stream){ 0u })

typedef struct os_adc_stream_alias
{
  const char *name;
  bool        optional;
} os_adc_stream_alias;

typedef enum os_adc_stream_flags
{
  OS_ADC_STREAM_OVERRUN  = 1u << 0,
  OS_ADC_STREAM_HW_ERROR = 1u << 1,
  OS_ADC_STREAM_ALIGNED  = 1u << 2
} os_adc_stream_flags;

/* 单次 read 返回的辅助帧信息 */
typedef struct os_adc_stream_rx_info
{
  uint32_t frames_read;    /* 完整扫描帧数（samples_read / channel_count） */
  uint32_t samples_read;   /* 实际拷入用户的 uint16_t 样本总数 */
  uint32_t dropped_frames;
  uint32_t flags;          /* os_adc_stream_flags 组合 */
} os_adc_stream_rx_info;

typedef enum os_adc_stream_event_mask
{
  OS_ADC_STREAM_EV_DATA_READY = 1u << 0,
  OS_ADC_STREAM_EV_OVERRUN    = 1u << 1,
  OS_ADC_STREAM_EV_ERROR      = 1u << 2
} os_adc_stream_event_mask;

typedef struct os_adc_stream_listener
{
  void (*on_event)(struct os_adc_stream_listener *self, uint32_t events);
} os_adc_stream_listener;

/* 静态流几何与配置快照 */
typedef struct os_adc_stream_info
{
  uint8_t           resolution_bits;
  uint8_t           channel_count;
  os_adc_input_mode input_mode;
  uint32_t          full_scale_code;
  uint32_t          vref_uv;
  uint32_t          actual_sample_hz;
  uint32_t          ring_frames;
} os_adc_stream_info;

/* 动态运行态统计 */
typedef struct os_adc_stream_state
{
  uint64_t total_frames;
  uint32_t overrun_count;
  uint32_t error_count;
  bool     calibrated;
} os_adc_stream_state;

/* 生命周期、监听与读取 */
os_result os_adc_stream_open(const os_adc_stream_alias *alias, os_adc_stream *out);
os_result os_adc_stream_open_path(const char *path, os_adc_stream *out);
os_result os_adc_stream_close(os_adc_stream stream, os_deadline deadline);
os_result os_adc_stream_get_info(os_adc_stream stream, os_adc_stream_info *out);
os_result os_adc_stream_get_state(os_adc_stream stream, os_adc_stream_state *out);
os_result os_adc_stream_set_listener(os_adc_stream stream,
                                     os_adc_stream_listener *listener,
                                     uint32_t event_mask);
os_result os_adc_stream_read(os_adc_stream stream,
                             uint16_t *samples,
                             uint32_t sample_cap,
                             os_deadline deadline,
                             os_adc_stream_rx_info *out_info);
os_result os_adc_stream_abort(os_adc_stream stream);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_ADC_STREAM_H */
```

---

## 3. STM32H723 硅级硬件差异与四大必避坑点

### 3.1 `ADC1 / ADC2`（D2 域 16-bit） vs `ADC3`（D3 域 12-bit `ADC_VER_V5_V90`）

| 维度 | `ADC1 / ADC2` | `ADC3`（H723 专用 12-bit IP） |
| --- | --- | --- |
| 总线与中断 | D2 AHB1；**ADC1 与 ADC2 共享 `ADC_IRQn = 18`** | D3 AHB4；独立 `ADC3_IRQn = 127` |
| 分辨率 | `16 / 14 / 12 / 10 / 8-bit` | **`12 / 10 / 8 / 6-bit`**（无 16/14-bit） |
| DMA 与内存域 | **DMA1/DMA2 + DMAMUX1**（AXI / D2 SRAM / SDRAM） | **仅 BDMA + DMAMUX2 → 仅可达 `D3_SRAM4` (`0x38000000`, 16 KB)** |
| 片内诊断通道 | 无标准内部通道 | **`VREFINT`、`TEMPSENSOR (VSENSE)`、`VBAT/4` 全在 ADC3** |
| 寄存器差异 | 必配 `PCSEL`、`BOOST`、`DMNGT[1:0]`、线性度+偏移校准 `ADC_CALIB_OFFSET_LINEARITY` | 无 `PCSEL`/`BOOST`、用 `DMAEN/DMACFG`、仅 7-bit 偏移校准 `ADC_CALIB_OFFSET` |

### 3.2 四大高频致命坑点
1. **模拟开关焊盘 `PA0_C/PA1_C/PC2_C/PC3_C` 反向极性**：FMC/GPIO 数字外设需要 `SYSCFG_SWITCH_*_CLOSE`（`closeAnalogSwitch = true`），而 **ADC 模拟输入必须保持 `OPEN`（`closeAnalogSwitch = false`）+ `GPIO_MODE_ANALOG`**，防止数字 IO 寄生电容与钳位漏电污染模拟量。
2. **出厂校准值 16-bit vs ADC3 12-bit 标度陷阱**：`VREFINT_CAL` (`0x1FF1E860`)、`TS_CAL1` (`0x1FF1E820`, 30℃)、`TS_CAL2` (`0x1FF1E840`, **130℃**，非 110℃) 均为 **16-bit 标度**，而 H723 上由 12-bit `ADC3` 采样，驱动必须使用 `__LL_ADC_CALC_VREFANALOG_VOLTAGE(..., LL_ADC_RESOLUTION_12B)` 与 `__LL_ADC_CALC_TEMPERATURE(..., LL_ADC_RESOLUTION_12B)`（内部自动左移 4 位对齐），且满足最小采样时间（`VREFINT >= 4.3 µs`、`Temp >= 9 µs`）。
3. **`VREFBUF` 硬件短路红线**：V1.3 原理图 `VREF+ (Pin 32)` **硬连 `+3.3V`**，严禁开启 `VREFBUF` 推挽输出，默认必须 `AdcVref.External(3300)`（保持 `VREFBUF` 高阻关断）。
4. **必须使用异步核时钟模式**：H723 `AHB = 275 MHz`，同步 `/4` 仍高达 `68.75 MHz > 50 MHz` 超标；必须走 `RCC_D3CCIPR.ADCSEL`（推荐复用已启用的 `PLL2` 增加 `Pll2P = 8` → `50 MHz`，经 ADC 内部 `/2` 得 `25 MHz` 模拟核时钟，零占 PLL3）。

### 3.3 落地前需补齐的 STM32H7 底层增量
1. `stm32h7_dma_provider.c` 支持 HalfWord（16-bit）传输宽度（当前硬编码 Byte）；
2. `stm32h7_gpio_provider.c` 在 Step 0 同步补齐 `Analog` 模拟模式与显式 `closeAnalogSwitch` 参数；
3. 触发定时器直接通过 `CRefNode` 引用 `Stm32H7Tim` 宿主节点（复用 `ResourceKey("tim", ...)`）；
4. **分两步解耦 BDMA**：阶段 A 即可让 `ADC1/2` 跑全三态（含 16-bit DMA 连续流）且让 `ADC3` 走 `Poll/Irq` 跑通全部片内诊断 + 外部按需采样；阶段 B 再统一补齐 `stm32h7_bdma` Provider + `TypedFirmwareEmitter` 非默认 `MemoryDomain` section 发射 + `flash.ld` `sram4` 段，解锁 `ADC3` / `I2C4` / `SPI6` 的 BDMA。

---

## 4. `board.cs` 示例与 Host 构建期校验

```csharp
// 时钟方案复用已有 PLL2 (VCO=400 MHz): Pll2P = 8 -> 50 MHz，经异步 /2 得 25 MHz f_ADC
// (A) OS_FAMILY_ADC（按需采集）：控制器 Stm32H7Adc (OS_FAMILY_NONE, Stage 30) + 平面逻辑通道子节点 (Stage 40)
var adc3 = Stm32H7Adc.Create(
    "adc3", H723, ClockPlan, H723.ADC3,
    resolution: AdcResolution.Bits12,
    vref: AdcVref.External(millivolts: 3300),
    transport: TransportMode.Poll);

var ainVrefint  = Stm32H7AdcChannel.Internal("ain_vrefint",   parent: adc3, AdcInternalInput.VrefInt,    minSampleNs: 5_000);
var ainChipTemp = Stm32H7AdcChannel.Internal("ain_chip_temp", parent: adc3, AdcInternalInput.TempSensor, minSampleNs: 10_000);
var ainVbatDiv4 = Stm32H7AdcChannel.Internal("ain_vbat_div4", parent: adc3, AdcInternalInput.VbatDiv4,   minSampleNs: 10_000);

// (B) OS_FAMILY_ADC_STREAM（独立流族）：引用共享 Stm32H7Tim (Stage 20) 作为 TRGO 触发源
var tim6 = Stm32H7Tim.CreateTrigger(
    "tim6", H723, ClockPlan, H723.TIM6,
    triggerHz: 20_000);

var adc1Wave = Stm32H7AdcStream.Create(
    "adc1_wave", H723, ClockPlan, H723.ADC1,
    resolution: AdcResolution.Bits16,
    vref: AdcVref.External(millivolts: 3300),
    trigger: AdcTrigger.TimTrgo(tim6), // 底层编码为 CRefNode，与 PWM 100% 共享 Stm32H7Tim
    dma: H723.DMA1.Stream4,
    ringFrames: 256,                   // 256 × 2 × 2B = 1024B（32B Cache Line 整数倍）
    channels:
    [
        AdcStreamChannel.SingleEnded(H723.PA6, minSampleNs: 300),
        AdcStreamChannel.SingleEnded(H723.PB1, minSampleNs: 300),
    ]);

// 别名全部直指平面节点名（无斜杠路径别名），1:1 对齐 OS_FAMILY_ADC / OS_FAMILY_ADC_STREAM
public override Aliases Aliases => new()
{
    ["vrefint"]   = "ain_vrefint",
    ["chip_temp"] = "ain_chip_temp",
    ["vbat_div4"] = "ain_vbat_div4",
    ["wave_in"]   = "adc1_wave",
};
```

**Host 构建期校验**：引脚/差分对合法性（`INPk`/`INNk` 同编号）、引脚/`ResourceKey("adc", ...)`/DMA/TIM 冲突、模拟开关 `OPEN` 强校验、ADC1/2 vs ADC3 分辨率与内部通道归属校验、`Stm32H7Tim` 触发源有效性与 `TIMx -> ADCx` 硬件 `EXTSEL` 映射合法性、DMA 域与内存域匹配、`f_ADC <= 50 MHz` 与流式总转换时间 `sampleHz * Σ(T_s + T_conv) <= f_ADC`（防必发 OVR）、内部通道最小采样时间、循环环 32B 与帧整数倍对齐。

---

## 5. V1.3 原理图实板验收点（经跨专家交叉核验）

1. **免飞线 100% 必通片内三通道（`ADC3` 12-bit）**：
   - `ain_vrefint` → 换算 `VREF+` 应在 `3250 ~ 3350 mV`；
   - `ain_chip_temp` → 实时芯片结温（室温 25–50℃，触碰升温可见）；
   - `ain_vbat_div4` → 读数 ~825 mV（×4 ≈ 3300 mV）。
2. **100% 空闲排针外部模拟脚（无任何板载外设复用冲突）**：
   - **`PA6`（`H1.8`）**：`ADC1_INP3 / ADC2_INP3`（16-bit 单端或 DMA 连续流）；
   - **`PB1`（`H5.8`）+ `PB0`（`H5.7`）**：`ADC1_INP5 / ADC1_INP9 (INN5)`（可同时验证 **16-bit 差分通道 `INP5/INN5`**！）；
   - 就近接 `H6` 的 `GND` / `+3.3V` 即可实测 0 V / 3.3 V 满度精度与 20 kHz 连续流。
3. **复用警示（经交叉核对原理图修正）**：
   - `PF6 / PF7 / PF8 / PF9` 焊有板载 64 MB **W25Q512JV（`U13` OCTOSPI1）**，`PF10` 接 **`RMII1_RST_ETH`（`U7`）**——仅在未启用 OCTOSPI1 / ETH 时可用，不作为默认空闲测试脚。

---

## 6. 已拍板架构决策（Locked Decisions）

1. **彻底拆分为两个 1:1 正交外设族**：
   - **`OS_FAMILY_ADC = 13u`**：物理控制器 `Stm32H7Adc` 属 `OS_FAMILY_NONE`（Stage 30，容量按 `DriverRef` 管控），逻辑通道为平面独立子节点 `Stm32H7AdcChannel`（Stage 40，如 `"ain_vrefint"`），彻底废除框架不支持的 `"adc3/vrefint"` 路径别名，换板跨 ADC 控制器时应用代码零改动；
   - **`OS_FAMILY_ADC_STREAM = 14u`**：独立流节点 `Stm32H7AdcStream` 独占物理 ADC 控制器、内联扫描序列，1:1 对齐 `os_adc_stream_alias` 与 `OptionalAliases`。
2. **触发定时器通过 `CRefNode` 共享 `Stm32H7Tim` 宿主**：`Stm32H7AdcStream` 采用 `AdcTrigger.TimTrgo(tim6)` 直接引用 Stage 20 的 `Stm32H7Tim` 节点，与 `OS_FAMILY_PWM` 100% 共享定时器底座，天然打通二期 `TIM1 PWM + TIM1_TRGO -> ADC1` 电机电流环。
3. **API 精简与参数序拉齐**：砍掉 `os_adc_read_mv` 与 `os_adc_sample_group_uv`，保留 `read_raw` / `read_uv` / `sample_group_raw` / `read_vref_uv` / `read_temp_mc`；所有接口严格对齐 `handle, inputs..., outputs..., deadline, [out_info]` 参数序，并严格分离 `get_info` 与 `get_state`。
4. **`BDMA + D3_SRAM4` 两步实施节奏**：阶段 A 先闭环 `ADC1/2` 全三态（含 16-bit DMA 流）+ `ADC3` 按需（`Poll/Irq` 覆盖片内三通道），阶段 B 再统一补齐 `stm32h7_bdma` 与 `D3_SRAM4` 段（同步解锁 `ADC3` / `I2C4` / `SPI6`）。
