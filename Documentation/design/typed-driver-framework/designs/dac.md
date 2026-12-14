# 强类型数模转换器外设族（`OS_FAMILY_DAC`）与 STM32H7 12-bit `DAC1` 设计规范

> **文档状态**：**Gate A Design Specification v2**（已 100% 闭环 Round 1 双独立评审团全部 29 项意见：7 P0 / 11 P1 / 7 P2 / 4 P3）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-1..17）、[nuttx/AGENTS.md](../../../../AGENTS.md)、[designs/adc.md](adc.md)（ADC + `TIMx_TRGO` + 循环 DMA 流式架构前例）、[designs/rng.md](rng.md)（零兼容包袱 / HAL 陷阱封堵 / 三层验证标尺）  
> **锁定框架标识**：**`OS_FAMILY_DAC = 25u`**（`nuttx/include/nuttx/typed/types.h` 紧接已有 `OS_FAMILY_RNG = 24u`）、**`OS_DOMAIN_DAC = 10u`**（已在 `types.h:54` 预留，无需改动 `os_error_domain`）、启动层级 **`OS_INIT_LEVEL_BUS = 30u`**（严格晚于 Stage 20 `stm32h7_tim` 触发宿主）、卸载秩 **`TeardownOrder = 48`**（高于 `adc_stream = 25` / `pwm = 15` / `gpio = 10` / `input = 47`，低于 `crc = 50` / `rng = 51` / `wdt = 52`，`boot.c` 逆序卸载时确保 DAC 先于 TIM/DMA/GPIO 停止）、**`IsSessionParked = true`**（零活跃会话时关闭通道、撤销 DMA/IRQ 并门控关闭 APB1 `DAC12EN` 时钟，零待机功耗）。  
> **核心原则**：**单族统一覆盖单次软件直写（Single-Shot）+ 硬件原子双通道同步写（Dual-Sync）+ TIM 触发 DMA 循环/单发波形流（Circular / One-Shot DMA Streaming）· 独占单会话（`os_typed_session`，支持跨任务 ISR-safe `os_dac_abort`，I/O 热路径 0 堆分配）· 框架全托管 DMA 可达性核验（`os_dma_resolve_range`）与 D-Cache Clean（`os_dma_sync_range` + `os_dac_stream_commit_region` 零防呆标志）· 零后台框架线程（双计数防 UAF 侵入式 `os_dac_listener` ISR 通知）· 100% ST 官方 `HAL_DAC_*` / `HAL_DACEx_*` + `LL_DAC_*` 与共享 `stm32h7_dma` / `Stm32H7Providers.Irq` Provider（零裸寄存器写，全量封堵实仓 ST HAL DAC 7 项陷阱 H1..H7）· 零 `void*` 跨 ISA 中立 API · 零 `boot.c` / `dtb_decode.c` / `NuttXFamilyRegistry.cs` / 上游 NuttX 改动**。

### 修订日志（v1 → v2）

| 评审意见编号 | 严重度 | 修订摘要 | 落位章节 |
|---|---|---|---|
| `R1-P0-1` | P0 | 修复 6 项并发/UAF 漏洞：双计数 ISR 回调分发（`session_try_enter_op` + `listener_slot_enter`）、`stream_commit_region` 持 `ctrl_lock` 防停流释放 UAF、`stream_stop` 排空在途回调、`open_device` `closing=true` 守卫、`close` 无条件 `finish_close` + 释放 DMA、`family_reset` 完整排空停机序 | §2.4 |
| `R1-P0-2` | P0 | 新增 ISR-safe `os_dac_abort(os_dac)`（跨 `ctrl_lock` 与逐通道校准间核验 `abort_seq` 返 `OS_CANCELLED`）；补齐完整 ISR 安全矩阵并统一线程态 API 优先检 ISR（不触碰 `*out`） | §2.2、§2.4 |
| `R1-P0-3`、`R2-P1-1` | P0 / P1 | 修正实仓平台 DMA API：改用 `stm32h7_find_dma_config(dev, 0u)` 及单参 `os_device_dma_reserve(dev)` / `os_device_dma_token(dev, 0u, &tok)` / `os_device_dma_release(dev)`，厘清 `boot.c:1182-1203` `IsSessionParked` 启动停泊与会话申请交接 | §4.4 |
| `R1-P0-4` | P0 | 补全 `Dac.Bind(NodeBindContext)`（含 `IsRemapOnly` 与完整绑定下 `Trigger.Tim` 重映射）及 `DacNodeBase` 与叶节点 `Dac` 双层 `GetHashCode()` 覆写 | §6.1、§6.2 |
| `R2-P0-1` | P0 | 修复 DTB 数组 ABI：`stm32h7_dac_driver_config.channels` 改为 `const stm32h7_dac_hw_channel *channels; uint32_t channel_count;`（激活 `dtb_decode.c:2003-2015` 伴随计数校验）；`os_dac_family_config_t.output_modes[4]` 改为 `uint32_t output_modes_packed`（保持 28 B 零额外 arena 分配） | §2.3、§4.1、§5、§6.1、§6.2 |
| `R2-P0-2` | P0 | `TIM6_DAC_IRQn = 54` 统一接入 `Stm32H7Providers.Irq`（`os_device_irq_*`），仅 DMA 模式发 `Irq` 资源；移除 `stm32h7_dac_driver_config` 冗余 `irqn`/`irq_priority`；补齐 Cortex-M7 ARM AN321 `__DSB()` / `__ISB()` 屏障 | §4.1、§4.2、§4.4、§6.2 |
| `R2-P0-3`、`R2-P1-4` | P0 / P1 | 锁定 `stream_channel_mask = has_dma ? 0x01u : 0x00u` 并在 `probe()` 核验；双通道 `DHR12RD` 流明确仅使能 `DMAEN1`/`DMAUDRIE1`、严禁 `DMAEN2`/`DMAUDRIE2`；单通道板禁调 `HAL_DACEx_Dual*`；双通道板单路流不扰动 CH2 | §4.4、§6.2 |
| `R1-P1-1` | P1 | `bool stream_active` 替换为显式三态 `os_dac_stream_state`（`IDLE / RUNNING / HALTED`），精确规范 `OS_BUSY`、`OS_INVALID_CONTEXT` 与幂等 `stream_stop()` 语义 | §2.2、§2.3、§2.4 |
| `R1-P1-2`、`R2-P2-2` | P1 / P2 | `H6` 补齐 One-Shot `TC` 末样本 1-TRGO 流水线等待窗（`oneshot_tc_ns`）防过早停 TIM 丢末值；`STM32H7_DMA_EV_ERROR` 立即关 `DMAEN`/`DMAUDRIE` 阻断级联伪欠载；`dac_test all` 核验停流后 `DOR == samples[N-1]` | §4.2、§4.4、§7.1 |
| `R1-P1-3`、`R1-P3-2` | P1 / P3 | 清理公开头 `dac.h` 厂商宏注释（去除 `DAC_CHANNEL_1/2`、`DAC_FLAG_DMAUDR`、`LSI`），新增跨 SoC `os_dac_pack_dual_u16()` 与薄包装 `os_dac_pack_dual_12b()` | §2.2 |
| `R1-P1-4` | P1 | 收紧 `os_dac_backend_register()` Fail-Closed 校验（DMA 下 `resolution_bits <= 16`、`full_scale_code <= (1ULL<<bits)-1`、`max_stream_samples <= UINT32_MAX/4`、`stream_channel_mask` 与活跃通道对齐、`dma_master_id < 64`、未用通道模式字节为 0、禁止在活跃/关闭中会话重注册）及 `dma_align_bytes <= 255u` 钳位 | §2.3、§2.4 |
| `R1-P1-5` | P1 | 显式定义纯净 `DacFamily.FamilyConfigSchemaPrototype` 与 `Dac.DacDriverConfigSchema`（零 `CIdent` HAL 宏、`trigger_tim = new CRefNode(null!)`、2 元素 `CArray` 通道原型），确保通过 Gate 1 纯净度与衍生板兼容门禁 | §6.1、§6.2 |
| `R1-P1-6` | P1 | 对齐 `RngFamily.cs` / `UartFamily.cs`：`DacFamily.Max(uint devices, ...)`、`ulong` 饱和 `MergeCapacity` + `Budgets` 完整校验、`Support(..., withDma)` 显式传递 `TransportModes` | §6.1 |
| `R1-P1-7` | P1 | 补全 `Dac.cs` `MaxStreamSamples`（65535 / Circular 65534）、`Part` 归属核验、`closeAnalogSwitch: false` 及 `IStm32H7ClockConsumer.cs` `Stm32H7AlsoSupportClockRegistry` 注册 | §6.2、§7.2 |
| `R2-P1-2`、`R2-P1-3` | P1 | Gate 6 `probe()` 核验 `tim_trigger` 与 `stm32h7_tim_get_instance_number(tim)` 精确匹配、核验 `caps` 与 `channels[]`/`has_dma` 严格一致并拒绝无 `BUFFERED` 通道时的 `OS_DAC_CAP_SELF_CALIBRATE`；`dac_calibrate_channel()` 纵深防御保护 H723 `PA4`/`PA5` SDRAM | §2.3、§4.4 |
| `R1-P2-1`、`R1-P2-2`、`R1-P2-3` | P2 | 修正 `stream_alloc_*` Cache Line 隔离声明并补 64-bit 溢出检查；补齐 `stream_free_*` 完整契约；明确 `write_mv`/`write_dual_mv` 整数四舍五入公式、`stream_set_listener` 边界语义、`open*()` 遥测归零与 `calibrated_mask` 同步 | §2.4 |
| `R1-P2-4` | P2 | 细化 `stm32h7_dma_provider.c` TX 地址方向（`Src=mem, Dst=periph`）与 2B/4B 对齐校验；单函数栈预算收紧至 `< 128 B`；`H1` `__HAL_RCC_LSI_ENABLE()` 补 `up_irq_save/restore` 与 `OS_DEADLINE_MS(50)` 截止期 | §4.2、§4.3、§5 |
| `R2-P2-1`、`R2-P2-3` | P2 | `Dac` 独占 `ResourceKey("tim-trgo", Trigger.Tim.Name)`；补全 WP2/WP3 清单与门禁（`BlockFamilyChecks.cs`、`IStm32H7ClockConsumer.cs`、`API-INDEX.md` 重生与 `check_typed_doc_symbols.py`、H723/H743 +2 设备数基线更新、`IRQ:54` 与 `tim-trgo` 负例/共存单测） | §6.2、§7.1、§7.2 |
| `R1-P3-1`、`R2-P3-1`、`R2-P3-2` | P3 | 补齐 `os_dac_state` 40 B 零隐式填充 `_Static_assert` 与 `os_dac_dev` 零内填充字段排布；修正 `types.h` 现状说明（`OS_FAMILY_RNG = 24u` 已存在于 `types.h:106`）；补充 `(uintptr_t)&inst->DHR12RD` CMSIS 取址说明 | §2.1、§2.2、§2.3、§4.3、§5 |

---

## 1. 产品定位、正交边界与跨 SoC 可移植性

### 1.1 职责边界与铁律落位

`OS_FAMILY_DAC` 专注**片上与片外数模转换器（DAC）**的强类型输出控制与硬件定时波形生成，面向工业模拟量输出（0–10 V / 4–20 mA 前级基准）、伺服/电源设定点控制、双路正交/差分激励（I/Q 或 X/Y 扫描）、音频/告警提示音播放以及闭环测试信号发生等场景。

| 关注点 | 归属决策 | 架构理由 |
|---|---|---|
| **单通道与双通道硬件原子直写（`raw` / `mV`）、实时 `DOR` 读回、偏移自校准** | **属于 `OS_FAMILY_DAC = 25u`** | 覆盖所有 MCU 片上 DAC 与 SPI/I2C 片外 DAC（如 DAC856x / MCP4725）的最小正交核心。 |
| **硬件定时触发的 DMA 波形流（Circular 循环 / One-Shot 单发，单通道 `u16` 与双通道打包 `u32`）、半满/全满/欠载 ISR 事件通知与动态半区 D-Cache Clean 提交** | **属于 `OS_FAMILY_DAC = 25u`** | 同一 `DAC1` 硅片控制器共享时钟门控、校准偏移与 `TIM6_DAC_IRQn` 欠载中断，单会话内自由在单次直写与 DMA 波形流间切换（显式三态互斥状态机），避免拆分两族引发跨设备句柄争用与双通道同步撕裂。 |
| **输出缓冲与连接拓扑（`BUFFERED` / `UNBUFFERED` / `INTERNAL_ONLY` / `INTERNAL_SAMPLE_HOLD`）** | **属于设备树硬件静态事实（`board.cs` → DTB）** | 决定外部引脚占用、负载驱动阻抗、校准资格及与板级复用引脚（如 H723 `PA4`/`PA5` FMC SDRAM）的物理隔离，应用层只读查询，严禁运行期越权改动物理接线拓扑。 |
| **硬件内置伪随机噪声 / 三角波发生器（`HAL_DACEx_NoiseWaveGenerate` / `TriangleWaveGenerate`）** | **Phase 1 不纳入公共抽象** | 属 STM32 特有简单波形附件，通用波形均可通过 TIM + DMA LUT 精确覆盖，不污染跨 ISA 公共头（遵守总纲 §2.5 不为假想需求预留机制）。 |
| **音频编解码 / 混音器 / 重采样 DSP** | **不属于**（应用 / 音频服务层） | 上层任务在 `os_dac_listener` 唤醒下填充半区缓冲并调用 `os_dac_stream_commit_region()` 即可，内核族层保持零后台线程、零 DSP 算法。 |
| **POSIX `/dev/dac*` 字符设备与 `ioctl`** | **严禁引入**（总纲 §5.10 & §6） | 全系统仅使用强类型 `<nuttx/typed/dac.h>` C API，零上游 `fs/` / `drivers/analog/` 侵入；实仓 `product-scope.json:218` 已剔除旧 `apps/examples/dac`。 |

| 工程铁律 | 本设计落位 |
|---|---|
| **第一性原理 & 声明式真相** | `board.cs` 只需声明 `Channels`（`Buffered(PA4)` 自动推导 `CH1` 与模拟引脚；`InternalOnly(1)` 物理断开外部脚免冲突）及可选 `Trigger = DacTrigger.TimTrgo(tim)` + `Dma = DMA1.Stream4`；Host 自动推导 DMAMUX 请求号（67/68）、`TSEL` 硬件触发码、实际采样率、通道容量与 `Stm32H7Providers.Irq`（`IRQ:54`）归属。 |
| **类型系统消灭防呆标志 & 零 `void*`** | ① 单通道流与双通道流拆为强类型 `os_dac_stream_start_u16(dac, ch, const uint16_t *, ...)` 与 `os_dac_stream_start_dual(dac, const uint32_t *, ...)`，彻底消灭 `void *` 与互斥双空指针；② 提供类型安全分配器 `os_dac_stream_alloc_u16/dual` + `os_dac_stream_free_u16/dual`（隐藏内部 `master_id`）；③ 动态半区更新走 `os_dac_stream_commit_region()` 由框架执行 `os_dma_sync_range(OS_DMA_SYNC_CLEAN)`，消灭手工 Cache 操作与防呆标志。 |
| **绝对正交 & 平台零侵入** | 公开头与后端头零厂商/ISA 宏与 `#ifdef`；`boot.c`、`dtb_decode.c`、`NuttXFamilyRegistry.cs` 与上游 NuttX **0 行改动**；`DacFamily` 由 `NuttXFamilyRegistry` 反射自动发现。 |
| **优先官方 HAL/LL，零裸寄存器** | `stm32h7_dac.c` 控制面 100% 调用 ST 官方 `HAL_DAC_Init` / `HAL_DAC_DeInit` / `HAL_DAC_ConfigChannel` / `HAL_DAC_Start` / `HAL_DAC_Stop` / `HAL_DAC_SetValue` / `HAL_DAC_GetValue` / `HAL_DACEx_DualStart` / `HAL_DACEx_DualStop` / `HAL_DACEx_DualSetValue` / `HAL_DACEx_DualGetValue` / `HAL_DACEx_SelfCalibrate`，数据面 DMA 走芯片共享 `stm32h7_dma` Provider + 官方 `LL_DAC_EnableDMAReq` / `LL_DAC_DisableDMAReq` / `LL_DAC_DMA_GetRegAddr` + `__HAL_DAC_*` 宏，中断走平台 `os_device_irq_*` + `Stm32H7Providers.Irq`，**零裸寄存器位操作**，并全量封堵 7 项实仓 ST HAL 陷阱（§4.2）。 |
| **资源树 & CSConfig 优先** | ① 零 `static g_*[MAX_N]` 静态池（族层 `os_typed_registry` + CSConfig 精确生成 `g_os_dac_devs[EXACT_N]`，底层 `OS_DRIVER_WITH_PRIV` 精确生成 `g_os_drv_priv_stm32h7_dac_driver[EXACT_N]`）；② 零孤儿 `OS_CFG_*` 宏，无多余软件上限配置；③ 无 DMA 配置的纯单次直写板不注入 `OS_DMA`、不占 DMA stream、不占 TIM、不占 `IRQ:54`。 |

### 1.2 跨 SoC 映射矩阵

| 抽象能力 (`os_dac_caps`) | STM32H743 (`DAC1`, RM0433) | STM32H723 (`DAC1`, RM0468) | NXP i.MX RT / LPC (`DAC`) | 片外 SPI/I2C DAC (如 DAC8562) | Host Mock |
|---|---|---|---|---|---|
| 单次直写 (`os_dac_write_raw/mv`) | 12-bit `DHR12R1/2` (`DAC_TRIGGER_NONE`) | 同左 | 12-bit DAT0 | SPI/I2C 帧写 | 内存模拟 |
| `OS_DAC_CAP_DUAL_SYNC` | **是**（`DHR12RD` 单次 32-bit 写同步锁存 CH1+CH2） | **是** | 视型号 | 视 `LDAC` 引脚 | 可配置 |
| `OS_DAC_CAP_READBACK` | **是**（`HAL_DAC_GetValue` / `DOR1..2`） | **是** | 是 | 若不支持则清位 | 可配置 |
| `OS_DAC_CAP_SELF_CALIBRATE` | **是**（仅当至少 1 通道为 `BUFFERED`，调 `HAL_DACEx_SelfCalibrate`） | 同左（H723 `InternalOnly` 下自动清位） | 视型号 | 否 | 可配置 |
| `OS_DAC_CAP_DMA_STREAM` | **是**（配置 `Trigger + Dma` 时，DMA1/2 + TIM TRGO） | **是** | 是（eDMA + PIT） | 否（清位） | 可配置 |
| `OS_DAC_CAP_DUAL_STREAM` | **是**（双通道 + `Trigger + Dma` 时，单路 DMA1/2 写 32-bit `DHR12RD`） | **是** | 视型号 | 否 | 可配置 |
| `OS_DAC_CAP_UNDERRUN_DETECT` | **是**（`TIM6_DAC_IRQn = 54` + `DAC_FLAG_DMAUDR1/2`） | **是** | 视型号 | 否 | 可配置 |

---

## 2. 公开 C API、后端契约与并发不变量

### 2.1 框架枚举扩充（`nuttx/include/nuttx/typed/types.h`）

实仓核实 `nuttx/include/nuttx/typed/types.h`：
- `OS_DOMAIN_DAC = 10u` **已存在于 `types.h:54`**，保持原位不动；
- `os_family_kind` 末尾**当前已有 `OS_FAMILY_RNG = 24u`**（`types.h:106`），本族紧随其后锁定为 **`OS_FAMILY_DAC = 25u`**：

```c
/* os_family_kind (nuttx/include/nuttx/typed/types.h) */
  OS_FAMILY_CRC        = 23u,
  OS_FAMILY_RNG        = 24u,
  OS_FAMILY_DAC        = 25u
```

### 2.2 公开应用头文件（`nuttx/include/nuttx/typed/dac.h`）

`dac.h` 100% 跨 ISA / 跨厂商中立，不含任何芯片或 HAL 宏名。

```c
#ifndef __INCLUDE_NUTTX_TYPED_DAC_H
#define __INCLUDE_NUTTX_TYPED_DAC_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

/* Value-typed generational exclusive session handle (4 B) */
typedef struct os_dac
{
  uint32_t v; /* (generation << 16) | slot */
} os_dac;

_Static_assert(sizeof(os_dac) == 4u, "os_dac handle must be 4 bytes");
#define OS_DAC_INVALID ((os_dac){ 0u })

typedef struct os_dac_alias
{
  const char *name;
  bool        optional;
} os_dac_alias;

#define OS_DAC_MAX_CHANNELS 4u

typedef enum os_dac_output_mode
{
  OS_DAC_OUTPUT_BUFFERED             = 0u, /* External pin with unity-gain output buffer */
  OS_DAC_OUTPUT_UNBUFFERED           = 1u, /* External pin without buffer (rail-to-rail, high-Z) */
  OS_DAC_OUTPUT_INTERNAL_ONLY        = 2u, /* On-chip analog routing only (external pin disconnected) */
  OS_DAC_OUTPUT_INTERNAL_SAMPLE_HOLD = 3u  /* Low-power on-chip sample-and-hold mode */
} os_dac_output_mode;

typedef enum os_dac_stream_mode
{
  OS_DAC_STREAM_ONESHOT  = 0u, /* Transfer N samples/frames once and hold final output code */
  OS_DAC_STREAM_CIRCULAR = 1u  /* Loop N (even, >= 2) samples/frames continuously with HT/TC */
} os_dac_stream_mode;

typedef enum os_dac_stream_state
{
  OS_DAC_STREAM_IDLE    = 0u, /* Stream idle; single-shot writes, calibrate, and stream_start allowed */
  OS_DAC_STREAM_RUNNING = 1u, /* DMA stream running; stream_commit_region allowed */
  OS_DAC_STREAM_HALTED  = 2u  /* Stream ended/faulted in ISR; call os_dac_stream_stop() to return to IDLE */
} os_dac_stream_state;

typedef enum os_dac_caps
{
  OS_DAC_CAP_NONE            = 0u,
  OS_DAC_CAP_READBACK        = 1u << 0, /* Hardware live output register readback */
  OS_DAC_CAP_DUAL_SYNC       = 1u << 1, /* Simultaneous atomic dual-channel write */
  OS_DAC_CAP_SELF_CALIBRATE  = 1u << 2, /* Hardware output-buffer offset self-calibration */
  OS_DAC_CAP_DMA_STREAM      = 1u << 3, /* Hardware-triggered DMA waveform streaming */
  OS_DAC_CAP_DUAL_STREAM     = 1u << 4, /* Simultaneous dual-channel packed DMA streaming */
  OS_DAC_CAP_UNDERRUN_DETECT = 1u << 5  /* Hardware DMA underrun interrupt & telemetry */
} os_dac_caps;

typedef enum os_dac_event_mask
{
  OS_DAC_EV_HALF_COMPLETE = 1u << 0, /* First half [0 .. N/2) consumed; safe to refill */
  OS_DAC_EV_COMPLETE      = 1u << 1, /* Second half [N/2 .. N) consumed, or one-shot done */
  OS_DAC_EV_UNDERRUN      = 1u << 2, /* Hardware DMA underrun detected; stream transitioned to HALTED */
  OS_DAC_EV_DMA_ERROR     = 1u << 3  /* Bus/DMA transfer error detected; stream transitioned to HALTED */
} os_dac_event_mask;

#define OS_DAC_EV_ALL \
  (OS_DAC_EV_HALF_COMPLETE | OS_DAC_EV_COMPLETE | \
   OS_DAC_EV_UNDERRUN | OS_DAC_EV_DMA_ERROR)

typedef enum os_dac_error_detail
{
  OS_DAC_ERR_NONE            = 0u,
  OS_DAC_ERR_UNDERRUN        = 1u, /* Hardware DMA underrun flag asserted */
  OS_DAC_ERR_DMA_ERROR       = 2u, /* DMA bus or direct-mode transfer error */
  OS_DAC_ERR_CALIBRATE_FAIL  = 3u, /* Hardware self-calibration failed or timed out */
  OS_DAC_ERR_TRIGGER_FAULT   = 4u, /* Hardware trigger timer failed to start/stop */
  OS_DAC_ERR_SH_CLOCK_FAULT  = 5u, /* Sample-and-hold low-power clock unavailable or timed out */
  OS_DAC_ERR_HW_FAULT        = 6u  /* Peripheral configuration or state error */
} os_dac_error_detail;

static inline os_dac_error_detail os_dac_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_DAC
           ? (os_dac_error_detail)res.detail
           : OS_DAC_ERR_NONE;
}

/* Pack two right-aligned <= 16-bit logical channel codes into one 32-bit dual-stream frame:
 * bits [15:0]  = logical channel 0 code,
 * bits [31:16] = logical channel 1 code.
 */
static inline uint32_t os_dac_pack_dual_u16(uint16_t ch0_code,
                                            uint16_t ch1_code)
{
  return ((uint32_t)ch1_code << 16) | (uint32_t)ch0_code;
}

/* Convenience wrapper masking two 12-bit logical channel codes to [0..4095] */
static inline uint32_t os_dac_pack_dual_12b(uint16_t ch0_code,
                                            uint16_t ch1_code)
{
  return os_dac_pack_dual_u16((uint16_t)(ch0_code & UINT16_C(0x0FFF)),
                              (uint16_t)(ch1_code & UINT16_C(0x0FFF)));
}

/* Zero-thread intrusive ISR event listener (MUST NOT block inside on_event) */
typedef struct os_dac_listener
{
  void (*on_event)(struct os_dac_listener *self, uint32_t events);
} os_dac_listener;

/* Immutable static hardware capability & topology snapshot (exact 28 B, zero padding) */
typedef struct os_dac_info
{
  uint32_t caps;                             /* Bitmask of os_dac_caps */
  uint32_t full_scale_code;                  /* Max raw code (e.g. 4095 for 12-bit) */
  uint32_t vref_mv;                          /* Nominal VREF+ in millivolts (e.g. 3300) */
  uint32_t stream_sample_hz;                 /* Hardware trigger rate in Hz (0 if no DMA) */
  uint32_t max_stream_samples;               /* Max samples/frames per DMA cycle (0 if no DMA) */
  uint8_t  resolution_bits;                  /* Resolution in bits (e.g. 12) */
  uint8_t  channel_count;                    /* Configured logical channels (1..OS_DAC_MAX_CHANNELS) */
  uint8_t  stream_channel_mask;              /* Bitmask of logical channels supporting single-ch DMA */
  uint8_t  dma_align_bytes;                  /* Recommended cache-line alignment (0 if no DMA, <= 255) */
  uint8_t  output_modes[OS_DAC_MAX_CHANNELS];/* os_dac_output_mode per logical channel (0 for unused) */
} os_dac_info;

_Static_assert(sizeof(os_dac_info) == 28u, "os_dac_info must be 28 bytes");

/* Dynamic runtime state & telemetry snapshot (exact 40 B, zero implicit padding) */
typedef struct os_dac_state
{
  uint64_t single_write_count; /*  0.. 7: Cumulative successful single/dual writes in session */
  uint64_t stream_half_count;  /*  8..15: Cumulative DMA half-transfer events in session */
  uint64_t stream_full_count;  /* 16..23: Cumulative DMA transfer-complete events in session */
  uint32_t underrun_count;     /* 24..27: Cumulative hardware DMA underrun events in session */
  uint32_t dma_error_count;    /* 28..31: Cumulative DMA transfer/bus errors in session */
  uint32_t calibration_count;  /* 32..35: Cumulative successful self-calibrations in session */
  uint8_t  calibrated_mask;    /* 36:     Bitmask of calibrated logical channels (persisted on HW) */
  uint8_t  stream_state;       /* 37:     os_dac_stream_state (IDLE / RUNNING / HALTED) */
  bool     stream_circular;    /* 38:     True when stream_state != IDLE and stream is circular */
  bool     stream_dual;        /* 39:     True when stream_state != IDLE and stream is dual packed */
} os_dac_state;

_Static_assert(sizeof(bool) == 1u, "ABI requires 1-byte bool");
_Static_assert(sizeof(os_dac_state) == 40u, "os_dac_state must be 40 bytes");
_Static_assert(offsetof(os_dac_state, calibrated_mask) == 36u &&
               offsetof(os_dac_state, stream_state) == 37u &&
               offsetof(os_dac_state, stream_circular) == 38u &&
               offsetof(os_dac_state, stream_dual) == 39u,
               "os_dac_state must have zero implicit padding");

/* Exclusive session lifecycle:
 * - open* / close: thread-only (OS_INVALID_CONTEXT from ISR before touching *out).
 * - abort / get_info / get_state: ISR-safe (get_info/get_state zero *out on entry).
 */
os_result os_dac_open(const os_dac_alias *alias, os_dac *out);
os_result os_dac_open_path(const char *path, os_dac *out);
os_result os_dac_open_device(const struct os_device_desc *dev, os_dac *out);
os_result os_dac_close(os_dac dac, os_deadline deadline);
os_result os_dac_abort(os_dac dac);
os_result os_dac_get_info(os_dac dac, os_dac_info *out);
os_result os_dac_get_state(os_dac dac, os_dac_state *out);

/* Single-shot & simultaneous dual-channel writes (thread-only; OS_BUSY when stream_state != IDLE) */
os_result os_dac_write_raw(os_dac dac, uint8_t channel, uint32_t raw_code);
os_result os_dac_write_mv(os_dac dac, uint8_t channel, uint32_t millivolts);
os_result os_dac_write_dual_raw(os_dac dac, uint32_t raw0, uint32_t raw1);
os_result os_dac_write_dual_mv(os_dac dac, uint32_t mv0, uint32_t mv1);

/* Live hardware output register readback (thread-only; valid in IDLE, RUNNING, and HALTED) */
os_result os_dac_read_output_raw(os_dac dac, uint8_t channel, uint32_t *out_raw);

/* Hardware output-buffer offset self-calibration (thread-only; OS_BUSY when stream_state != IDLE,
 * OS_UNSUPPORTED when OS_DAC_CAP_SELF_CALIBRATE is not set, OS_CANCELLED if aborted via os_dac_abort).
 */
os_result os_dac_calibrate(os_dac dac, os_deadline deadline);

/* Hardware-triggered DMA waveform streaming (thread-only, zero background threads):
 * - Buffers MUST be DMA-reachable for this device's DMA master (e.g. from
 *   os_dac_stream_alloc_* or static AXI/D2 SRAM/Flash tables); unreachable buffers
 *   (e.g. DTCM/stack) deterministically fail with OS_DMA_UNREACHABLE.
 * - Framework validates reachability/alignment and cleans D-Cache before DMA starts.
 * - Caller MUST call os_dac_stream_stop() (or os_dac_close()) before freeing an active buffer.
 */
os_result os_dac_stream_set_listener(os_dac dac,
                                     os_dac_listener *listener,
                                     uint32_t event_mask);
os_result os_dac_stream_start_u16(os_dac dac,
                                  uint8_t channel,
                                  const uint16_t *samples,
                                  uint32_t sample_count,
                                  os_dac_stream_mode mode);
os_result os_dac_stream_start_dual(os_dac dac,
                                   const uint32_t *packed_samples,
                                   uint32_t frame_count,
                                   os_dac_stream_mode mode);
os_result os_dac_stream_commit_region(os_dac dac,
                                      uint32_t sample_offset,
                                      uint32_t sample_count);
os_result os_dac_stream_stop(os_dac dac, os_deadline deadline);

/* Typed DMA-reachable cache-line-aligned waveform buffer helpers (thread-only, zero void*) */
os_result os_dac_stream_alloc_u16(os_dac dac,
                                  uint32_t sample_count,
                                  uint16_t **out_buf);
os_result os_dac_stream_alloc_dual(os_dac dac,
                                   uint32_t frame_count,
                                   uint32_t **out_buf);
os_result os_dac_stream_free_u16(uint16_t *buf);
os_result os_dac_stream_free_dual(uint32_t *buf);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_DAC_H */
```

### 2.3 后端侵入式契约与存储头（`backend/dac.h` & `backend/dac_storage.h`）

> **DTB 解码 ABI 关键设计**：`os_dac_family_config_t` 将最多 4 路逻辑通道的 `output_mode`（每通道 1 字节）紧致打包为标量 **`uint32_t output_modes_packed`**（`OS_DTB_FIELD_U32`，通道 `i` 对应 `(output_modes_packed >> (i * 8u)) & 0xFFu`，未用通道字节恒为 `0`）。相较内联定长数组（`dtb_decode.c` 中 `OS_DTB_FIELD_ARRAY_U8` 仅支持 `uint8_t *` 指针解码，不支持内联 `uint8_t[4]`），打包 `uint32_t` 在 32-bit 与 64-bit 平台上均保持严格 **28 B、零填充、零额外 `config_arena` 分配、1..4 通道固定 Schema 形态**，且无需改动 `dtb_decode.c` 一行代码；`os_dac_get_info()` 负责解包写入 `os_dac_info.output_modes[0..3]`。

```c
/* nuttx/include/nuttx/typed/backend/dac.h */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_DAC_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_DAC_H

#include <nuttx/typed/dac.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_dac_dev     os_dac_dev;
typedef struct os_dac_backend os_dac_backend;

/* Decoded from board.dtb family-config (exact 28 B, zero padding on 32-bit & 64-bit) */
typedef struct os_dac_family_config_t
{
  uint32_t full_scale_code;     /*  0.. 3 */
  uint32_t vref_mv;             /*  4.. 7 */
  uint32_t stream_sample_hz;    /*  8..11 */
  uint32_t max_stream_samples;  /* 12..15 */
  uint32_t caps;                /* 16..19 */
  uint32_t output_modes_packed; /* 20..23: byte i = (output_modes_packed >> (i*8u)) & 0xFFu */
  uint8_t  resolution_bits;     /* 24 */
  uint8_t  channel_count;       /* 25 */
  uint8_t  stream_channel_mask; /* 26 */
  uint8_t  dma_master_id;       /* 27: 0 when DMA streaming is not configured */
} os_dac_family_config_t;

_Static_assert(sizeof(os_dac_family_config_t) == 28u,
               "os_dac_family_config_t must be 28 bytes");

static inline uint8_t os_dac_unpack_output_mode(uint32_t packed, uint8_t ch)
{
  return ch < OS_DAC_MAX_CHANNELS
           ? (uint8_t)((packed >> ((uint32_t)ch * 8u)) & 0xFFu)
           : 0u;
}

typedef struct os_dac_backend_ops
{
  /* Required: exclusive session hardware power-up / clock-park teardown.
   * open() reports hardware-persisted calibration bitmask in *out_calibrated_mask (may be 0).
   */
  os_result (*open)(os_dac_backend *hw, uint8_t *out_calibrated_mask);
  os_result (*close)(os_dac_backend *hw, os_deadline deadline);

  /* Required: single-shot immediate write (serialized under ctrl_lock, stream IDLE) */
  os_result (*write_raw)(os_dac_backend *hw, uint8_t channel, uint32_t raw_code);

  /* Optional: hardware-atomic simultaneous dual-channel write (required iff OS_DAC_CAP_DUAL_SYNC) */
  os_result (*write_dual_raw)(os_dac_backend *hw, uint32_t raw0, uint32_t raw1);

  /* Optional: live output register readback (required iff OS_DAC_CAP_READBACK) */
  os_result (*read_output_raw)(os_dac_backend *hw,
                               uint8_t channel,
                               uint32_t *out_raw);

  /* Optional: per-channel hardware output-buffer offset self-calibration
   * (required iff OS_DAC_CAP_SELF_CALIBRATE).
   * Core iterates only OS_DAC_OUTPUT_BUFFERED channels and checks abort_seq between channels.
   * Backend MUST re-verify output_mode == OS_DAC_OUTPUT_BUFFERED as defense-in-depth,
   * persist user trimming, re-enable the channel, and wait tWAKEUP before returning.
   */
  os_result (*calibrate_channel)(os_dac_backend *hw,
                                 uint8_t channel,
                                 os_deadline deadline);

  /* Optional: DMA waveform streaming (required iff OS_DAC_CAP_DMA_STREAM).
   * bus_addr has already been verified DMA-reachable and D-Cache cleaned by core.
   * dual == false: 16-bit elements to logical channel; dual == true: 32-bit packed frames.
   */
  os_result (*stream_start)(os_dac_backend *hw,
                            uint8_t channel,
                            bool dual,
                            uintptr_t bus_addr,
                            uint32_t count,
                            os_dac_stream_mode mode);
  os_result (*stream_stop)(os_dac_backend *hw, os_deadline deadline);

  /* Optional: platform reset / teardown hook */
  os_result (*shutdown)(os_dac_backend *hw);
} os_dac_backend_ops;

struct os_dac_backend
{
  const os_dac_backend_ops *ops;
};

os_dac_dev *os_dac_backend_register(const os_device_desc *dev,
                                    os_dac_backend *hw);
void os_dac_family_reset(void);

/* ISR-safe backend notification for HT / TC / UNDERRUN / DMA_ERROR events */
void os_dac_backend_notify_stream_event(os_dac_dev *dev, uint32_t events);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_DAC_H */
```

存储头（`nuttx/include/nuttx/typed/backend/dac_storage.h`），字段按对齐降序排布，32-bit（320 B）与 64-bit LP64（336 B）下均无内部填充浪费：

```c
/* nuttx/include/nuttx/typed/backend/dac_storage.h */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_DAC_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_DAC_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/dac_storage.h> may only be included by generated firmware code or the kernel DAC family runtime."
#endif

#include <nuttx/typed/backend/dac.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_dac_dev
{
  const os_device_desc   *dev;
  os_dac_backend         *hw;
  os_dac_listener        *listener;
  uintptr_t               active_buf_cpu;
  os_dac_family_config_t  config;
  uint32_t                listener_mask;

  /* Cumulative per-session telemetry (guarded by priv->session.lock, reset on open*) */
  uint64_t                single_write_count;
  uint64_t                stream_half_count;
  uint64_t                stream_full_count;
  uint32_t                active_count;
  uint32_t                underrun_count;
  uint32_t                dma_error_count;
  uint32_t                calibration_count;

  /* 8 x 1-byte state flags (exact 8 B, zero internal padding on 32-bit & 64-bit) */
  uint8_t                 active_elem_bytes;
  uint8_t                 calibrated_mask;
  uint8_t                 stream_state;    /* os_dac_stream_state */
  bool                    stream_circular;
  bool                    stream_dual;
  bool                    initialized;
  bool                    registered;
  bool                    resetting;

  _Alignas(uint64_t) uint64_t sync_storage[28];
};

_Static_assert(sizeof(((struct os_dac_dev *)0)->sync_storage) ==
                 28u * sizeof(uint64_t),
               "os_dac_dev.sync_storage must be 224 bytes");
_Static_assert((offsetof(struct os_dac_dev, sync_storage) %
                _Alignof(uint64_t)) == 0u,
               "os_dac_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_DAC_STORAGE_H */
```

- **`dac_sync_priv` 布局（位于 `dac.c`）**：包含 `os_typed_reg_node reg_node`、`os_typed_session session`、`os_typed_pi_lock ctrl_lock`、`os_typed_listener_slot listener_slot`；在 `dac.c` 内以 `_Static_assert(sizeof(dac_sync_priv) <= sizeof(((struct os_dac_dev *)0)->sync_storage))` 与 `_Alignof(dac_sync_priv) <= _Alignof(uint64_t)` 严格守卫（224 B 充裕容纳 32-bit 与 64-bit LP64 Host `pthread` 同步原语）。
- **`os_dac_backend_register()` 完整 Fail-Closed 校验**：
  1. 拒 `dev == NULL || dev->runtime == NULL || dev->family_config == NULL || dev->family != OS_FAMILY_DAC || hw == NULL || hw->ops == NULL`；
  2. 拒在活跃或关闭中会话上重注册：`st->initialized && (priv->session.open || priv->session.closing)`；
  3. 拒必需槽位为空：`ops->open == NULL || ops->close == NULL || ops->write_raw == NULL`；
  4. 拒未知能力位与能力-槽位不一致：
     - `(caps & ~DAC_KNOWN_CAPS_MASK) != 0u`；
     - `(caps & OS_DAC_CAP_DUAL_SYNC) != 0u` 且 `(channel_count < 2u || ops->write_dual_raw == NULL)`；
     - `(caps & OS_DAC_CAP_READBACK) != 0u` 且 `ops->read_output_raw == NULL`；
     - `(caps & OS_DAC_CAP_SELF_CALIBRATE) != 0u` 且 `(ops->calibrate_channel == NULL || !has_buffered_channel)`；
     - `(caps & OS_DAC_CAP_DMA_STREAM) != 0u` 且 `(ops->stream_start == NULL || ops->stream_stop == NULL || resolution_bits > 16u || stream_sample_hz == 0u || max_stream_samples == 0u || max_stream_samples > (UINT32_MAX / sizeof(uint32_t)) || dma_master_id == 0u || dma_master_id >= 64u || (stream_channel_mask == 0u && (caps & OS_DAC_CAP_DUAL_STREAM) == 0u))`；
     - `(caps & OS_DAC_CAP_DMA_STREAM) == 0u` 且 `(stream_channel_mask != 0u || (caps & OS_DAC_CAP_DUAL_STREAM) != 0u)`；
     - `(caps & OS_DAC_CAP_DUAL_STREAM) != 0u` 且 `channel_count < 2u`；
  5. 拒非法几何参数与打包通道模式：
     - `resolution_bits < 6u || resolution_bits > 24u || channel_count == 0u || channel_count > OS_DAC_MAX_CHANNELS`；
     - `full_scale_code == 0u || (uint64_t)full_scale_code > ((UINT64_C(1) << resolution_bits) - 1u) || vref_mv == 0u`；
     - `(stream_channel_mask & (uint8_t)~((1u << channel_count) - 1u)) != 0u`；
     - 对 `i = 0 .. channel_count - 1`：`os_dac_unpack_output_mode(output_modes_packed, i) > OS_DAC_OUTPUT_INTERNAL_SAMPLE_HOLD` 拒；对 `i = channel_count .. OS_DAC_MAX_CHANNELS - 1`：`os_dac_unpack_output_mode(output_modes_packed, i) != 0u` 拒。

### 2.4 并发状态机、ISR 安全矩阵、锁序与防 UAF 不变量

```mermaid
stateDiagram-v2
    [*] --> Parked : probe() 完成（IsSessionParked=true，时钟与 DMA 停泊）
    Parked --> Idle : os_dac_open*()（closing=true -> reserve DMA + HAL_DAC_Init + Start + tWAKEUP -> closing=false）
    Idle --> Idle : write_raw / write_mv / write_dual_* / read_output_raw / calibrate（可 os_dac_abort）
    Idle --> Running : os_dac_stream_start_u16 / start_dual（验证 DMA 可达 + Clean + IRQ + DMA + TIM TRGO）
    Running --> Running : stream_commit_region（持 ctrl_lock） / read_output_raw / HT & TC listener
    Running --> Halted : ISR 收到 UNDERRUN / DMA_ERROR 或 One-Shot COMPLETE（流转 HALTED）
    Running --> Idle : os_dac_stream_stop()（停 TIM -> 拆 IRQ + 屏障 -> 停 DMA -> 排空 listener -> 恢复直写）
    Halted --> Idle : os_dac_stream_stop()（清理硬件 + 排空 listener + 恢复直写）
    Idle --> Parked : os_dac_close()（begin_close -> wait_quiesce -> ctrl_lock -> close + release DMA -> finish_close）
    Running --> Parked : os_dac_close()（先 stream_stop + 排空 -> close + release DMA -> finish_close）
    Halted --> Parked : os_dac_close()
```

#### 1. ISR 安全矩阵与入口校验顺序（零矛盾契约）

| 类别 | API 列表 | 入口校验顺序与出参行为 |
|---|---|---|
| **ISR-Safe**（线程态与中断态均可调用） | `os_dac_abort`、`os_dac_get_info`、`os_dac_get_state` | `get_info` / `get_state` 入口若 `out != NULL` 立即 `memset(out, 0, sizeof(*out))`，再经 `os_typed_session_acquire_op(..., allow_isr=true, NULL)` 在 `priv->session.lock` 亚微秒快照（不拿 `ctrl_lock`）；`os_dac_abort` 直接调 `os_typed_session_abort(&priv->session, dac.v, OS_DOMAIN_DAC)`。 |
| **Thread-Only**（仅线程态允许） | `os_dac_open`、`os_dac_open_path`、`os_dac_open_device`、`os_dac_close`、`os_dac_write_raw`、`os_dac_write_mv`、`os_dac_write_dual_raw`、`os_dac_write_dual_mv`、`os_dac_read_output_raw`、`os_dac_calibrate`、`os_dac_stream_set_listener`、`os_dac_stream_start_u16`、`os_dac_stream_start_dual`、`os_dac_stream_commit_region`、`os_dac_stream_stop`、`os_dac_stream_alloc_u16`、`os_dac_stream_alloc_dual`、`os_dac_stream_free_u16`、`os_dac_stream_free_dual` | **第一步优先检查 `up_interrupt_context()`**（可能阻塞的 `open*`/`close`/`write_*`/`read_output_raw`/`calibrate`/`stream_*` 同时检查 `os_typed_irqs_disabled()`）→ 立即返回 **`OS_INVALID_CONTEXT` 且绝不触碰 `*out` 与硬件**；仅在确认合法线程态后，再立即初始化出参（`open*`: `*out = OS_DAC_INVALID`；`read_output_raw`: `*out_raw = 0u`；`stream_alloc_*`: `*out_buf = NULL`），随后执行句柄/参数校验。 |

#### 2. 严格单调锁层次与 6 项防 UAF / 竞态核心不变量

```text
priv->ctrl_lock (os_typed_pi_lock，仅线程态持有)
  < g_dac_registry.lock (spinlock_t)
    < priv->session.lock (spinlock_t)
```

1. **双计数 ISR 回调分发（`os_dac_backend_notify_stream_event`，精确对齐 `wdt.c:296-324`）**：
   - 在 `priv->session.lock` 下：更新遥测计数（`stream_half_count` / `stream_full_count` / `underrun_count` / `dma_error_count`）；若 `(events & (OS_DAC_EV_UNDERRUN | OS_DAC_EV_DMA_ERROR)) != 0u` 或 `(!st->stream_circular && (events & OS_DAC_EV_COMPLETE) != 0u)`，当 `st->stream_state == OS_DAC_STREAM_RUNNING` 时原子切换为 `st->stream_state = OS_DAC_STREAM_HALTED`。
   - 若 `st->listener != NULL && st->listener->on_event != NULL && (events & st->listener_mask) != 0u && priv->session.open && !priv->session.closing && !st->resetting`：
     1. 先调 `os_typed_session_try_enter_op_locked(&priv->session)`（失败则解锁返回）；
     2. 再调 `os_typed_listener_slot_enter_locked(&priv->listener_slot)`（若失败，立即回滚 `wake_s = os_typed_session_leave_op_locked(&priv->session)` → 解锁 → `os_typed_session_notify_quiesce(&priv->session, wake_s)` → 返回）；
     3. 锁内快照 `cb = st->listener` 与 `masked = events & st->listener_mask`，解锁 `session.lock`，调用 `cb->on_event(cb, masked)`；
     4. 重新加锁 `session.lock`，执行 `wake_l = os_typed_listener_slot_leave_locked(&priv->listener_slot)` 与 `wake_s = os_typed_session_leave_op_locked(&priv->session)`，解锁后分别调用 `os_typed_listener_slot_notify_quiesce` 与 `os_typed_session_notify_quiesce`。
2. **`os_dac_stream_commit_region()` 持 `ctrl_lock`（杜绝停流-释放 ASan UAF）**：
   - 获取 `session` 操作引用后获取 **`priv->ctrl_lock`**（与 `os_dac_stream_stop()` 及 `os_dac_close()` 严格串行，确保调用方不可能在 `os_dma_sync_range()` 执行中途完成 `stream_stop()` + `stream_free_*()`）。
   - 在 `priv->session.lock` 下校验 `st->stream_state == OS_DAC_STREAM_RUNNING`（否则解锁释放 `ctrl_lock` 返 `OS_INVALID_CONTEXT`）、`sample_count > 0u`、`sample_offset <= st->active_count`、`sample_count <= st->active_count - sample_offset`（否则返 `OS_INVALID_ARGUMENT`），快照 `base = st->active_buf_cpu + (uintptr_t)sample_offset * st->active_elem_bytes` 与 `bytes = (size_t)sample_count * st->active_elem_bytes`，解锁 `session.lock`；在仍持有 `ctrl_lock` 时调用 `os_dma_sync_range(base, bytes, OS_DMA_SYNC_CLEAN)`，随后释放 `ctrl_lock`。
3. **`os_dac_stream_stop()` 幂等语义与在途监听器排空**：
   - 在 `ctrl_lock` 下检查 `st->stream_state == OS_DAC_STREAM_IDLE` → **幂等返回 `OS_OK`**（不触碰硬件）。
   - 若 `st->stream_state != OS_DAC_STREAM_IDLE`（`RUNNING` 或 `HALTED`）：先调用 `st->hw->ops->stream_stop(st->hw, deadline)`（停止 TIM、禁/拆 IRQ + 内存屏障、关 `DMAEN`、同步停 DMA、恢复 `DAC_TRIGGER_NONE`——此后不会再有新中断到达）；随后锁 `priv->session.lock`，清空 `active_buf_cpu = 0`、`active_count = 0`、`active_elem_bytes = 0`、`stream_circular = false`、`stream_dual = false`，置 `st->stream_state = OS_DAC_STREAM_IDLE`，并执行 **`os_typed_listener_slot_drain_locked(&priv->listener_slot, &priv->session.lock, &flags)`** 等待所有已进入的在途 ISR 回调彻底退出后，再解锁 `session.lock` 与 `ctrl_lock`。返回后调用方可立即安全释放波形缓冲与监听器对象。
4. **`os_dac_open_device()` `closing` 守卫与遥测同步（对齐 `adc_stream.c:515`）**：
   - 先获取 `priv->ctrl_lock`（`OS_DEADLINE_INFINITE`），调用 `os_typed_session_try_open(&priv->session, &handle_u32, OS_DOMAIN_DAC)`；
   - 立即锁 `priv->session.lock`，**置 `priv->session.closing = true`**（阻止硬件未就绪前被并发操作或伪中断切入），重置 6 项会话遥测计数器（`single_write_count = 0`, `stream_half_count = 0`, `stream_full_count = 0`, `underrun_count = 0`, `dma_error_count = 0`, `calibration_count = 0`）、清空 `listener` / `listener_mask` / `active_*` 并置 `stream_state = OS_DAC_STREAM_IDLE`，解锁；
   - 调用 `st->hw->ops->open(st->hw, &cal_mask)`（后端在此开启时钟、申请会话级 DMA 预留、初始化 HAL DAC 并等待 `tWAKEUP`）；
   - 若 `ops->open()` 失败：调用 `os_typed_session_finish_close(&priv->session)`、释放 `ctrl_lock`、返回经 `os_typed_norm_res(..., OS_DOMAIN_DAC)` 规范化的错误；
   - 若成功：锁 `session.lock`，写入 `st->calibrated_mask = cal_mask`（同步硬件持久化的 `trim_valid[]` 校准态）、清 `priv->session.closing = false`，解锁，释放 `ctrl_lock`，写入 `out->v = handle_u32`，返回 `OS_RESULT_OK`。
5. **`os_dac_close(dac, deadline)` 回滚安全与无条件收尾**：
   - Stage 1：`os_typed_session_begin_close(&priv->session, dac.v, OS_DOMAIN_DAC)` 置 `closing = true` 阻断新操作与新回调进入；
   - Stage 2：`os_typed_session_wait_quiesce(&priv->session, deadline, OS_DOMAIN_DAC)` 排空所有在途线程操作与双计数 ISR 回调（若超时，自动 `os_typed_session_cancel_close(&priv->session)` 完整回滚会话并返回 `OS_TIMEOUT`）；
   - Stage 3：`wait_quiesce` 成功后 `active_ops == 0`，以 **`OS_DEADLINE_INFINITE`** 获取 `priv->ctrl_lock`；若 `st->stream_state != OS_DAC_STREAM_IDLE` 先调 `st->hw->ops->stream_stop(st->hw, deadline)`（记录首个非 `OS_OK` 错误但不提前退出）；锁 `session.lock` 清空 `active_*` / `listener` / `listener_mask`、置 `stream_state = OS_DAC_STREAM_IDLE` 并执行 `os_typed_listener_slot_drain_locked`，解锁；无条件调 `st->hw->ops->close(st->hw, deadline)`（后端无条件撤销 DMA 预留并关时钟）；释放 `ctrl_lock` 后**无条件执行 `os_typed_session_finish_close(&priv->session)`**，即使任一后端回调返回非 `OS_OK` 也绝不遗留僵尸会话！
6. **`os_dac_family_reset()` 精确清理序**：
   1. `cur = os_typed_reg_reset(&g_dac_reg);`
   2. 遍历各已初始化 `st`：锁 `priv->session.lock`，置 `priv->session.closing = true`、`st->resetting = true`、清空 `st->listener = NULL` / `st->listener_mask = 0u`、执行 `os_typed_listener_slot_drain_locked(&priv->listener_slot, &priv->session.lock, &flags)`、快照 `was_open = priv->session.open` 与 `was_streaming = (st->stream_state != OS_DAC_STREAM_IDLE)`、清 `stream_state = OS_DAC_STREAM_IDLE` 与 `active_*`，解锁；
   3. 若 `was_streaming && st->hw->ops->stream_stop != NULL` 调 `(void)st->hw->ops->stream_stop(st->hw, OS_DEADLINE_IMMEDIATE)`；
   4. 若 `was_open && st->hw->ops->close != NULL` 调 `(void)st->hw->ops->close(st->hw, OS_DEADLINE_IMMEDIATE)`（同步释放会话 DMA 预留与时钟）；
   5. 若 `st->hw->ops->shutdown != NULL` 调 `(void)st->hw->ops->shutdown(st->hw)`；
   6. 销毁 `listener_slot` / `ctrl_lock` / `session`，并将 `st` 运行时字段归零。

#### 3. 详细业务契约（三态流、`abort`、直写舍入、监听器边界、DMA 分配与释放）

- **三态流互斥语义**：
  - `os_dac_write_*`、`os_dac_calibrate`、`os_dac_stream_start_*` 在 `st->stream_state != OS_DAC_STREAM_IDLE` 时一律返回 **`OS_BUSY`**（即使处于 `HALTED` 也必须先显式 `os_dac_stream_stop()` 清理硬件与恢复单次直写态）；
  - `os_dac_stream_commit_region()` 仅在 `st->stream_state == OS_DAC_STREAM_RUNNING` 时允许，否则返 **`OS_INVALID_CONTEXT`**；
  - `os_dac_read_output_raw()` 在 `IDLE` / `RUNNING` / `HALTED` 三态下均允许读取实时输出寄存器。
- **`os_dac_abort()` 与 `os_dac_calibrate()` 取消语义**：
  - `os_dac_calibrate(dac, deadline)` 通过 `os_typed_session_acquire_op(..., false, &start_abort_seq)` 捕获起始序列号；
  - 获取 `ctrl_lock`（带 `deadline`）后立即加 `session.lock` 检查 `os_typed_session_is_aborted_locked(&priv->session, start_abort_seq)`，若为真返 `OS_CANCELLED`；
  - 遍历 `ch = 0 .. channel_count - 1` 仅对 `os_dac_unpack_output_mode(output_modes_packed, ch) == OS_DAC_OUTPUT_BUFFERED` 的通道调用 `hw->ops->calibrate_channel(st->hw, ch, deadline)`，并在**每个通道开始前及通道之间**核验 `abort_seq`（若被 `os_dac_abort()` 中止则立刻返 `OS_CANCELLED`，已完成通道的 `calibrated_mask` 保留）；全部缓冲通道成功后递增 `calibration_count`。
- **`os_dac_write_mv` / `os_dac_write_dual_mv` 精确整数舍入**：
  - 先原子校验 `millivolts <= vref_mv`（双路须同时满足 `mv0 <= vref_mv && mv1 <= vref_mv`，否则不触碰硬件直接返 `OS_INVALID_ARGUMENT`）；
  - 64-bit 无溢出四舍五入：
    ```c
    raw = (uint32_t)(((uint64_t)millivolts * (uint64_t)full_scale_code +
                      (uint64_t)(vref_mv / 2u)) / (uint64_t)vref_mv);
    ```
    （例如 `vref_mv = 3300, full_scale_code = 4095`：`0 mV → 0`、`1650 mV → 2048`、`3300 mV → 4095`）。
- **`os_dac_stream_set_listener(dac, listener, event_mask)` 边界语义**：
  - 拒 `(event_mask & ~OS_DAC_EV_ALL) != 0u` → `OS_INVALID_ARGUMENT`；
  - 拒 `listener != NULL && listener->on_event == NULL` → `OS_INVALID_ARGUMENT`；
  - 当 `listener == NULL || event_mask == 0u` 时统一执行 **Detach → Drain** 并安装 `(NULL, 0u)`；否则执行 **Detach → Drain → Install `(listener, event_mask)`**，全程由 `os_typed_listener_slot_begin_update / drain_locked / end_update` 保护。
- **框架全托管 DMA 可达性、D-Cache Clean 与分配/释放契约**：
  - `os_dac_get_info()` 中 `dma_align_bytes`：无 DMA 能力时为 `0u`；有 DMA 能力时取 `os_typed_dma_align_bytes()` 并钳位 `<= 255u`（Cortex-M7 为 `32u`）。
  - `os_dac_stream_start_u16` / `os_dac_stream_start_dual`：
    1. 校验能力位（`OS_DAC_CAP_DMA_STREAM`；双路另验 `OS_DAC_CAP_DUAL_STREAM`；单路另验 `channel < channel_count && (stream_channel_mask & (1u << channel)) != 0u`），不满足返 `OS_UNSUPPORTED`；
    2. 校验 `samples != NULL`、`count > 0u && count <= max_stream_samples`、`mode ∈ {ONESHOT, CIRCULAR}`；`CIRCULAR` 强制 `count >= 2u && (count % 2u) == 0u`；
    3. 校验元素自然对齐 `((uintptr_t)samples % elem_bytes) == 0u`（否则 `OS_ALIGNMENT_ERROR`）；
    4. 持 `ctrl_lock` 验 `st->stream_state == OS_DAC_STREAM_IDLE`（否则 `OS_BUSY`）；
    5. 在 `#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)` 下调用 `os_dma_resolve_range(dma_master_id, (uintptr_t)samples, total_bytes, OS_MEMORY_ACCESS_READ, &bus_addr)`（DTCM/ITCM/D3 SRAM4 确定性返 **`OS_DMA_UNREACHABLE`**）并执行 `os_dma_sync_range((uintptr_t)samples, total_bytes, OS_DMA_SYNC_CLEAN)`；
    6. 先在 `session.lock` 下发布 `active_buf_cpu / active_count / active_elem_bytes / stream_circular / stream_dual / stream_state = OS_DAC_STREAM_RUNNING`，再调 `hw->ops->stream_start(...)`；若后端失败，立即原子回滚 `stream_state = OS_DAC_STREAM_IDLE` 与 `active_*`。
  - **`os_dac_stream_alloc_u16` / `os_dac_stream_alloc_dual`**：
    - 校验 `OS_DAC_CAP_DMA_STREAM`（双路另验 `OS_DAC_CAP_DUAL_STREAM`）与 `count > 0u && count <= max_stream_samples`；
    - 64-bit 溢出保护：`bytes64 = (uint64_t)count * (uint64_t)elem_bytes`，`align = max(os_dma_cache_line_bytes(), elem_bytes)`，向上对齐 `aligned64 = ((bytes64 + align - 1u) / align) * align`，若 `aligned64 > SIZE_MAX` 返 `OS_INVALID_ARGUMENT`；
    - 调用 `os_dma_alloc(dma_master_id, OS_DMA_ALLOC_FAST, (size_t)aligned64, align, &cpu_ptr, &dma_addr)`；
    - **诚实的 Cache Line 隔离边界声明**：本分配器保证整个缓冲区的**起止地址均按 Cache Line 对齐**，从而彻底隔离相邻堆分配对象并使向外取整的 `OS_DMA_SYNC_CLEAN` 100% 安全；若应用在 Circular 乒乓重填模式下希望消除**半区交界处的缓冲区内伪共享**，建议令半区字节数 `(count / 2) * elem_bytes` 为 `info.dma_align_bytes` 的整数倍（Cortex-M7 32 B 行宽下：`u16` 取 32 的倍数，`dual u32` 取 16 的倍数）。
  - **`os_dac_stream_free_u16` / `os_dac_stream_free_dual`**：
    - Thread-only：优先检 `up_interrupt_context()` → `OS_INVALID_CONTEXT`；
    - `buf == NULL` → `OS_INVALID_ARGUMENT`；
    - `#if defined(__NuttX__) && !defined(CONFIG_OS_DMA)` → 返 `OS_UNSUPPORTED`；否则调用 `os_dma_free((uint8_t *)buf)` 并规范化域为 `OS_DOMAIN_DAC`；
    - **所有权约束**：调用方必须先调用 `os_dac_stream_stop()` 或 `os_dac_close()` 停止正在使用该缓冲区的 DMA 流，再释放缓冲。

---

## 3. STM32H743 与 STM32H723 `DAC1` 硅片真相、时钟与引脚映射

### 3.1 实仓核实的双型号硅片对照表

以下所有基址、总线门控、DMAMUX 请求号、中断向量与引脚复用均已从仓库真实 CMSIS / HAL / XML / 板级文件逐行核实：

| 物理属性 | STM32H743XI（RM0433 §27 / DS12110） | STM32H723ZG（RM0468 §26 / DS13313） | 实仓证据 |
|---|---|---|---|
| **实例与基址** | `DAC1` @ `DAC1_BASE = D2_APB1PERIPH_BASE + 0x7400UL` = **`0x40007400UL`**（无 `DAC2`） | 完全相同（`0x40007400UL`，无 `DAC2`） | `stm32h743xx.h:2207,2458`；`stm32h723xx.h:2209,2458` |
| **分辨率与通道** | 双通道 12-bit 电压模式 DAC（`DAC_CHANNEL_1` + `DAC_CHANNEL_2`），支持独立与同步双通道（`DHR12RD`） | 完全相同 | `stm32h7xx_hal_dac.h:243-256`；`stm32h7xx_hal_dac_ex.h:207-213` |
| **APB1 总线门控** | `STM32H7_LL_BUS_APB1_GRP1 (5u)` · `LL_APB1_GRP1_PERIPH_DAC12 = RCC_APB1LENR_DAC12EN`（**`0x20000000UL`**, bit 29） | 完全相同 | `stm32h743xx.h:15530-15532`；`stm32h723xx.h:15553-15555`；`stm32h7xx_ll_bus.h:289` |
| **DAC 时钟域** | 纯 APB1 总线时钟 `PCLK1`（**无独立内核时钟 MUX**，无需改动 `Stm32H7ClockPlan` 与 `stm32h7_clock_common.c`！）；Sample-and-Hold 模式额外使用 `LSI`（32 kHz） | 完全相同 | RM0433 §27.3 / RM0468 §26.3 |
| **欠载中断线** | `TIM6_DAC_IRQn = 54`（`DAC1` CH1/CH2 DMA underrun；通过 `Stm32H7Providers.Irq` 独占声明，仅 DMA 模式申请；实仓 `Tim.Trigger` 不申请 `IRQ:54`，零争用） | 完全相同（`TIM6_DAC_IRQn = 54`） | `stm32h743xx.h:114`；`stm32h723xx.h:114`；`stm32h7_tim.c` |
| **DMAMUX1 请求** | D2 域 `DMA1`/`DMA2`：`DMA_REQUEST_DAC1_CH1 = 67U`、`DMA_REQUEST_DAC1_CH2 = 68U`（不支持 BDMA） | 完全相同 | `stm32h7xx_hal_dma.h:298-299` |
| **模拟输出引脚** | `DAC1_OUT1 = PA4`、`DAC1_OUT2 = PA5`（`GPIO_MODE_ANALOG` + `GPIO_NOPULL` + `closeAnalogSwitch: false`） | 完全相同 | `STM32H723ZGTx.xml:481,502`；`H743PinAfData.cs`（WP2 补入模拟信号） |
| **支持触发源 (`TIMx_TRGO`)** | `TIM1`(0x06), `TIM2`(0x0A), `TIM4`(0x0E), `TIM5`(0x12), `TIM6`(0x16), `TIM7`(0x1A), `TIM8`(0x1E), `TIM15`(0x22) | 同左 **外加 `TIM23`(0x3A), `TIM24`(0x3E)** | `stm32h7xx_hal_dac.h:201-221`；`stm32h743xx.h:5734-5743`；`stm32h723xx.h:5912-5921` |
| **12-bit 采样率上限** | Buffered ≤ **1 MSPS**（DS12110 `tSETTLING` ~1–2 µs）；Unbuffered / InternalOnly ≤ **2 MSPS**；且 ≤ `PCLK1 / 4` | 同左（DS13313） | DS12110 / DS13313 电气特性表 |

### 3.2 `DAC_MCR.MODEx[2:0]` 物理模式映射与双板引脚核查

严格按 RM0433 §27.4.12 / RM0468 §26.4.12 与 `stm32h7xx_hal_dac.c:1171-1194` 核实 `DAC_MCR.MODEx[2:0]`：

| `os_dac_output_mode` | `DAC_SampleAndHold` | `DAC_OutputBuffer` | `DAC_ConnectOnChipPeripheral` | 硬件 `MCR.MODE[2:0]` | 外部引脚 `PA4`/`PA5` 物理状态 | 自校准支持 |
|---|---|---|---|---|---|---|
| `OS_DAC_OUTPUT_BUFFERED` (0) | `DISABLE` | `ENABLE` | `EXTERNAL` | `000` | **连接至外部引脚**（必须 `PA4`/`PA5` Analog 独占） | **是** |
| `OS_DAC_OUTPUT_UNBUFFERED` (1) | `DISABLE` | `DISABLE` | `EXTERNAL` | `010` | **连接至外部引脚**（必须 `PA4`/`PA5` Analog 独占） | 否（无缓冲器） |
| `OS_DAC_OUTPUT_INTERNAL_ONLY` (2) | `DISABLE` | `DISABLE` | `INTERNAL` | `011` | **物理断开外部引脚**（`PA4`/`PA5` 可自由用于 FMC/GPIO/SPI！） | 否 |
| `OS_DAC_OUTPUT_INTERNAL_SAMPLE_HOLD` (3) | `ENABLE` | `DISABLE` | `INTERNAL` | `111` | **物理断开外部引脚**（需 LSI 32 kHz 时钟运行） | 否 |

> **关键硅片与电气安全警示**：`MCR = 001`（`DAC_OUTPUTBUFFER_ENABLE | DAC_CHIPCONNECT_INTERNAL`）在 STM32H7 硬件上**仍然连接外部引脚 `PA4`/`PA5`**！只有 `011` 与 `111` 才在硅片内部断开外部焊盘连接。同时 ST 官方 `HAL_DACEx_SelfCalibrate()` 会临时把通道 `MCR` 覆写为 `000`（连接外部焊盘），因此本设计采用双层纵深防御：① `probe()` 拒绝无 `BUFFERED` 通道时的 `OS_DAC_CAP_SELF_CALIBRATE`；② `dac_calibrate_channel()` 运行期二次核验 `output_mode == OS_DAC_OUTPUT_BUFFERED`，100% 杜绝 H723 `PA4`/`PA5` FMC SDRAM `D8`/`D9` 电气冲突！

**双目标板实仓引脚与资源核查结论**：

1. **`ics-stm32h743xi`（`modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs`）**：
   - `PA4`（`DAC1_OUT1`）与 `PA5`（`DAC1_OUT2`）：**完全空闲**；
   - `TIM6`：**完全空闲**；`PCLK1 = 120 MHz` → `TIM6` 内核时钟 `240 MHz`，配 `sampleHz: 48_000` 解得 **`PSC = 0, ARR = 4999`（精确 0 ppm 误差）**；
   - `DMA1.Stream4`：**完全空闲**；
   - **实仓修补项**：`H743PinAfData.BuildTfbga240Bondout()` 当前仅注入数字 AF 信号，WP2 补齐 `PA4` `"DAC1_OUT1"` 与 `PA5` `"DAC1_OUT2"`（DS12110 Table 8），与 H723 XML 完全一致；
   - **主板拓扑**：挂载全功能外部双路缓冲 `dac0`（`PA4` + `PA5` + `TIM6 @ 48 kHz` + `DMA1.Stream4`），设备总数 `+2`（`tim6` + `dac0`）。

2. **`ics-stm32h723zg`（`modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs`）**：
   - **实仓核实（`board.cs:64`）**：`sdram0`（U9 W9825G6KH-6I 16-bit FMC SDRAM）**物理占用了 `H723.PA4`（`FMC_D8`, AF12）与 `H723.PA5`（`FMC_D9`, AF12）**；
   - `TIM7`：**完全空闲**（`TIM6` 已给 `adc1_wave`）；`PCLK1 = 137.5 MHz` → `TIM7` 内核时钟 `275 MHz`，配 `sampleHz: 50_000` 解得 **`PSC = 0, ARR = 5499`（精确 0 ppm 误差）**；
   - `DMA1.Stream7`：**完全空闲**；
   - **主板拓扑**：以 **`DacChannelSpec.InternalOnly(1)` + `DacChannelSpec.InternalOnly(2)`**（`MCR = 011`，物理断开 `PA4`/`PA5`，与 91.67 MHz SDRAM 零电气干扰）+ `TIM7 @ 50 kHz` + `DMA1.Stream7` 挂载 `dac0`，设备总数 `+2`（`tim7` + `dac0`，需同步 `BootArtifactsChecks.cs` 与 `OspiFlashChecks.cs` 断言）；衍生板（不接 SDRAM）可用同一份固件通过 `board.dtb` 切换为外部 `Buffered(PA4/PA5)`；`derived/board_b.cs` 省略可选别名 `dac` 零改动。

---

## 4. STM32H7 后端实现（`stm32h7_dac.c` + 共享 `stm32h7_dma` TX 扩展）

### 4.1 驱动头与私有状态（`modules/ST/soc/stm32/h7/native/include/stm32h7_dac.h`）

> **DTB 数组指针+伴随计数 & IRQ 单一真相**：
> 1. `channels` 为指针 `const stm32h7_dac_hw_channel *`，紧接 `uint32_t channel_count`（对齐 `stm32h7_adc.h:42-43,53,57`），精准激活 `dtb_decode.c:2003-2015` Gate 6 `is_companion_count_field` 校验（确保 DTB 中 `channels` 子节点个数与 `channel_count` 绝对一致）；
> 2. 移除冗余 `irqn`/`irq_priority` 字段，`TIM6_DAC_IRQn = 54` 与 NVIC 优先级完全以 `Stm32H7Providers.Irq`（`stm32h7_irq_config_t`）为唯一事实来源。

```c
#ifndef __MODULES_ST_STM32H7_INCLUDE_STM32H7_DAC_H
#define __MODULES_ST_STM32H7_INCLUDE_STM32H7_DAC_H

#include <arch/chip/stm32h7_variant.h>
#include <nuttx/typed/dac.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef USE_HAL_DRIVER

struct os_device_desc;

typedef struct stm32h7_dac_hw_channel
{
  uint32_t hal_channel;     /* DAC_CHANNEL_1 (0x00) or DAC_CHANNEL_2 (0x10) */
  uint16_t sh_sample_time;  /* 0..1023 (used when output_mode == INTERNAL_SAMPLE_HOLD) */
  uint16_t sh_hold_time;    /* 0..1023 */
  uint8_t  sh_refresh_time; /* 0..255 */
  uint8_t  output_mode;     /* os_dac_output_mode */
} stm32h7_dac_hw_channel;

struct stm32h7_dac_driver_config
{
  DAC_TypeDef                  *instance;      /* DAC1_BASE (0x40007400) */
  const struct os_device_desc  *trigger_tim;   /* Optional Stage-20 stm32h7_tim host */
  const stm32h7_dac_hw_channel *channels;      /* DTB ARRAY pointer (1..2 entries in config_arena) */
  uint32_t                      channel_count; /* Companion count for channels (1 or 2; Gate 6 checked) */
  uint32_t                      tim_trigger;   /* DAC_TRIGGER_T6_TRGO etc. (0 if no DMA) */
  bool                          has_dma;       /* True iff Trigger + Dma configured */
};

typedef struct stm32h7_dac_driver_config stm32h7_dac_driver_config_t;

typedef struct stm32h7_dac_priv_storage
{
  _Alignas(8) uint8_t opaque[256]; /* Guarded by _Static_assert in stm32h7_dac.c */
} stm32h7_dac_priv_storage;

OS_DRIVER_DECLARE(stm32h7_dac_driver, struct stm32h7_dac_driver_config);

#endif /* USE_HAL_DRIVER */

#ifdef __cplusplus
}
#endif

#endif /* __MODULES_ST_STM32H7_INCLUDE_STM32H7_DAC_H */
```

### 4.2 实仓 ST HAL DAC 缺陷审计与 100% 官方 HAL/LL 封堵方案（H1..H7）

逐行审阅仓库真实 `stm32h7xx_hal_dac.h`、`stm32h7xx_hal_dac.c`、`stm32h7xx_hal_dac_ex.h`、`stm32h7xx_hal_dac_ex.c` 与 `stm32h7xx_ll_dac.h` 后，全量封堵以下 **7 项真实 ST HAL / 硅片陷阱**：

| # | 实仓位置 | 根因与风险 | 本驱动 100% 官方 HAL/LL 封堵方案 |
|---|---|---|---|
| **H1** | `stm32h7xx_hal_dac.c:1093-1135` | `HAL_DAC_ConfigChannel()` 在 `DAC_SAMPLEANDHOLD_ENABLE` 下等待 `DAC_SR_BWST1/2` 清零（依赖 LSI 32 kHz 时钟）；超时（1 ms）时**直接 `return HAL_TIMEOUT` 且泄漏 `__HAL_LOCK(hdac)`**，导致句柄永久死锁；同时 `RCC->CSR` 使能 LSI 为共享寄存器 RMW。 | ① 若通道配置为 `INTERNAL_SAMPLE_HOLD`，先检查 `__HAL_RCC_GET_FLAG(RCC_FLAG_LSIRDY)`；未就绪则在 **`up_irq_save()` / `up_irq_restore()` 临界区内**调用 `__HAL_RCC_LSI_ENABLE()`，并设有限截止期 **`OS_DEADLINE_MS(50)`** 轮询 `LSIRDY`（超时返回 `OS_UNAVAILABLE + OS_DAC_ERR_SH_CLOCK_FAULT`）；② 凡 `HAL_DAC_ConfigChannel() == HAL_TIMEOUT`，立即补 `__HAL_UNLOCK(&st->hdac)` 并置 `st->hdac.State = HAL_DAC_STATE_READY`。 |
| **H2** | `stm32h7xx_hal_dac.c:613-789`, `hal_dac_ex.c:213-380` | `HAL_DAC_Start_DMA()` / `HAL_DACEx_DualStart_DMA()` 强耦合私有 `DMA_HandleTypeDef` 并直调 `HAL_DMA_Start_IT()`，绕开全芯片共享 `stm32h7_dma` Provider；且启动后将 `hdac->State` 永久停留在 `BUSY`，失败时遗留 `DMAEN` 与 `DMAUDRIE` 置位。 | **严禁调用 `HAL_DAC_Start_DMA` / `HAL_DACEx_DualStart_DMA` / `HAL_DAC_Stop_DMA`**！流数据面严格遵循 `stm32h7_adc_stream.c` 架构：通过共享 `stm32h7_dma` Provider 驱动 DMA1/2 TX，配合官方 `LL_DAC_DMA_GetRegAddr()` / `LL_DAC_EnableDMAReq()` / `LL_DAC_DisableDMAReq()` + `__HAL_DAC_ENABLE_IT` / `__HAL_DAC_DISABLE_IT` + `HAL_DAC_Start` / `HAL_DACEx_DualStart`！ |
| **H3** | `stm32h7xx_hal_dac_ex.c:658, 728-737` | `HAL_DACEx_SelfCalibrate()` 入口清除 `DAC_CR.ENx`（关闭通道），校准完成恢复 `MCR` 后**从不重新使能通道**，且后续重调 `HAL_DAC_ConfigChannel()` 若仍传 `DAC_TRIMMING_FACTORY` 会忽略或丢弃用户校准态；此外其内部将 `MCR` 临时写为 `000`（连接外部焊盘）。 | ① `dac_calibrate_channel()` 纵深防御核验 `output_mode == OS_DAC_OUTPUT_BUFFERED`（否则 `OS_UNSUPPORTED`）；② 校准成功后持久化保存 `st->trim_valid[ch] = true; st->trim_value[ch] = sConfig.DAC_TrimmingValue;`；③ 每次 `dac_config_channel_hal()`（含 `stream_start`/`stream_stop` 切换触发源）均按 `trim_valid[ch]` 自动透传 `DAC_TRIMMING_USER` + `trim_value[ch]`；④ 校准后立即调 `HAL_DAC_Start(&st->hdac, hal_ch)` 并等待 `tWAKEUP`（`up_udelay(15u)`）。 |
| **H4** | `stm32h7xx_hal_dac.c:411-448` | `HAL_DAC_DeInit()` 仅清 `ErrorCode`、置 `State = RESET`、解锁，**完全不关闭硬件 `EN1/EN2`、`DMAEN1/DMAEN2`、`DMAUDRIE1/DMAUDRIE2`**！ | `close()` 与 `probe()` 清理序强制在 `HAL_DAC_DeInit()` 与 `os_device_clock_disable()` **之前**执行：`stm32h7_tim_trgo_stop` → `__HAL_DAC_DISABLE_IT` + `os_device_irq_disable/detach` + `__DSB(); __ISB();` → `LL_DAC_DisableDMAReq` → `stm32h7_dma_stop_sync` → `__HAL_DAC_CLEAR_FLAG` → `HAL_DAC_Stop`（单路）或 `HAL_DACEx_DualStop`（双路）。 |
| **H5** | `stm32h7xx_hal_dac.c:800-857` & ARM AN321 | `HAL_DAC_IRQHandler()` 依赖全局弱回调（无法携带多实例上下文），欠载后保留 `DMAUDRIE` 并将 `hdac->State` 锁死在 `ERROR`；Cortex-M7 写缓冲可能导致 APB1 清标志尚未落盘就退出 ISR 引发二次伪重入；`STM32H7_DMA_EV_ERROR` 后若不断开 `DMAEN`，下个 TRGO 会级联触发伪欠载。 | ① 通过 `Stm32H7Providers.Irq`（`os_device_irq_attach/enable`）挂接侵入式 `os_irq_listener`（`on_dac_underrun_irq`），用 `__HAL_DAC_GET_IT_SOURCE` / `__HAL_DAC_GET_FLAG` 判别 `DMAUDR1/2`，立即 `__HAL_DAC_CLEAR_FLAG` + `__HAL_DAC_DISABLE_IT` + `LL_DAC_DisableDMAReq` + **`__DSB();`**（ARM AN321 屏障），再通知 `OS_DAC_EV_UNDERRUN`；② `on_dac_dma_event` 收到 `STM32H7_DMA_EV_ERROR` 时立即执行 `LL_DAC_DisableDMAReq` + `__HAL_DAC_DISABLE_IT(DMAUDR)` + `__HAL_DAC_CLEAR_FLAG(DMAUDR)` + **`__DSB();`**，再通知 `OS_DAC_EV_DMA_ERROR`，彻底阻断级联伪欠载！ |
| **H6** | RM0433 §27.4.8（One-Shot 1-TRGO 流水线延迟与竞态） | STM32H7 DAC DMA 存在 **1-TRGO 硬件流水线延迟**（首样本在第 1 个 TRGO 装入 `DHR`、第 2 个 TRGO 才锁存进 `DOR`；同理 One-Shot 末样本 `samples[N-1]` 在 DMA 触发 `TC` 时刚写入 `DHR`，须等待**下 1 个 `TIMx_TRGO`** 才锁存至 `DOR`）。若 ISR 不关 `DMAEN` 则下个 TRGO 必触发伪 `DMAUDR`；若应用收到 `OS_DAC_EV_COMPLETE` 后 1 µs 内调用 `os_dac_stream_stop()` 立刻停 TIM，则末样本 `samples[N-1]` 永不锁存进 `DOR`！ | ① One-Shot `on_dac_dma_event` 收到 `STM32H7_DMA_EV_TC` 时：立即 `LL_DAC_DisableDMAReq` + `__HAL_DAC_DISABLE_IT(DMAUDR)` + `__HAL_DAC_CLEAR_FLAG(DMAUDR)` + `__DSB();`，记录 **`st->oneshot_tc_ns = os_typed_now_ns(); st->oneshot_tc_seen = true;`**（保持 TIM 继续运行），再通知 `OS_DAC_EV_COMPLETE`；② `dac_stream_stop(hw, deadline)` 若 `!st->stream_circular && st->oneshot_tc_seen`，在调用 `stm32h7_tim_trgo_stop(st->tim)` **之前**计算 1 个 TRGO 周期保护窗 `guard_us = (1_000_000u + stream_sample_hz - 1u) / stream_sample_hz + 2u`，有界等待至 `now - oneshot_tc_ns >= guard_us * 1000u`（受 `deadline` 约束），确保 `samples[N-1]` 100% 锁存进 `DOR` 且零伪欠载！ |
| **H7** | `stm32h7xx_hal_dac.c:1070-1074` | Normal 模式关闭输出缓冲时禁止 `DAC_CHIPCONNECT_BOTH`；且通道刚使能时需等待 `tWAKEUP`（典型 5 µs，最大 7.5–15 µs）模拟输出才稳定至 ±1 LSB。 | ① Host 与 `probe()` 严格按 §3.2 4 态映射，绝不产生非法组合；② `open()` 与 `calibrate_channel()` 使能通道后执行确定性 `up_udelay(15u)`（覆盖 DS12110/DS13313 最坏 `tWAKEUP`）。 |

### 4.3 共享 `stm32h7_dma` Provider 的极简正交扩展（DRY，零拷贝粘贴）

实仓核实 `modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_dma_provider.c` 当前暴露 `circular_rx`（`u8`/`u16`）与 `oneshot`（`u8`/`u16`）。为同时服务 STM32H7 `DAC1` 单通道 12-bit（`u16` → `DHR12R1/2`）与双通道同步 12-bit（`u32` → `DHR12RD`），在 `stm32h7_dma_provider.c` 中：
- 将 `dma_start_circular_rx_width` 泛化为 `dma_start_circular_width(..., bool mem_to_periph, uint8_t width_bytes, ...)`，将 `dma_start_oneshot_width` 的 `bool is_u16` 泛化为 `uint8_t width_bytes`（`1 / 2 / 4` → `BYTE / HALFWORD / WORD`）；
- **精确地址方向与对齐校验**：
  - `src_addr = mem_to_periph ? (uint32_t)mem_bus_addr : (uint32_t)periph_addr;`
  - `dst_addr = mem_to_periph ? (uint32_t)periph_addr : (uint32_t)mem_bus_addr;`（与现有 `dma_start_oneshot_width:657-658` 100% 一致）；
  - `width_bytes == 2u` 强制 `((periph_addr & 1u) == 0u && (mem_bus_addr & 1u) == 0u)`，`width_bytes == 4u` 强制 `((periph_addr & 3u) == 0u && (mem_bus_addr & 3u) == 0u)`，否则返 `OS_ALIGNMENT_ERROR`。
- `stm32h7_dma.h` 新增 3 个强对齐公开函数（既有 4 个函数签名与行为 100% 不变）：
  1. `stm32h7_dma_start_circular_tx_u16(token, periph_addr, mem_bus_addr, count_u16, listener)`（2 B 对齐、`MEMORY_TO_PERIPH`、`CIRCULAR`、`HALFWORD`、`HT | TC | TE | DME`）；
  2. `stm32h7_dma_start_circular_tx_u32(token, periph_addr, mem_bus_addr, count_u32, listener)`（4 B 对齐、`MEMORY_TO_PERIPH`、`CIRCULAR`、`WORD`、`HT | TC | TE | DME`）；
  3. `stm32h7_dma_start_oneshot_u32(token, mem_to_periph, mem_inc, periph_addr, mem_bus_addr, count_u32, listener)`（4 B 对齐、`NORMAL`、`WORD`、`TC | TE | DME`）。
- 目标外设地址获取：
  - 单通道 12-bit 右对齐：`LL_DAC_DMA_GetRegAddr(inst, ll_ch, LL_DAC_DMA_REG_DATA_12BITS_RIGHT_ALIGNED)`（等价 `&DAC1->DHR12R1` / `&DAC1->DHR12R2`）；
  - 双通道同步 12-bit 右对齐：`(uintptr_t)&inst->DHR12RD`（官方 CMSIS 结构体成员取址传给 DMA `PAR`——**说明**：ST 官方 `stm32h7xx_ll_dac.h` 仅提供单通道 `LL_DAC_DMA_REG_DATA_12BITS_*`，未定义双通道 `LL_DAC_DMA_REG_DATA12R_DUAL` 枚举常量，此处直接取 CMSIS 成员地址与 `stm32h7xx_hal_dac_ex.c:268` 实现完全一致，不属于裸寄存器位写）。

### 4.4 `probe()` / `open()` / `stream_start()` / `stream_stop()` / `close()` 精确时序

> **实仓平台 DMA/IRQ API 与 `IsSessionParked` 生命周期交接**：
> - `boot.c:1182-1203`（`park_session_dma_reservations()`）在所有设备 `probe()` 结束后，会对 `IsSessionParked == true` 族的设备统一调用 `os_device_dma_release(dev)` 停泊 DMA 通道（与关闭时钟对称）。
> - 因此：`probe()` 期间通过 `"stm32h7_res_helpers.h"` 的 `stm32h7_find_dma_config(dev, 0u)` 与 `stm32h7_find_irq_config(dev, 0u)` 核验静态资源，并用 `os_device_dma_token(dev, 0u, &tmp_tok)` 核验启动期预留有效；`open()` 期间通过 **`os_device_dma_reserve(st->dev)`** + **`os_device_dma_token(st->dev, 0u, &st->dma_tok)`** 申请会话级独占 DMA 通道；`close()` 期间无条件调用 **`os_device_dma_release(st->dev)`** 归还。

1. **`stm32h7_dac_probe(dev, cfg)`（Gate 6 全量校验）**：
   - 校验 `dev != NULL`、`cfg != NULL`、`dev->family == OS_FAMILY_DAC`、`dev->family_config != NULL`、`dev->drv_priv != 0u`、`cfg->instance == DAC1`、`cfg->channels != NULL`、`cfg->channel_count ∈ {1u, 2u}`、`fam_cfg->channel_count == cfg->channel_count`；
   - 校验各通道 `hal_channel ∈ {DAC_CHANNEL_1, DAC_CHANNEL_2}`（双通道强制 `[DAC_CHANNEL_1, DAC_CHANNEL_2]`）、`output_mode <= OS_DAC_OUTPUT_INTERNAL_SAMPLE_HOLD`、`sh_sample_time <= 1023u`、`sh_hold_time <= 1023u`，且与 `fam_cfg->output_modes_packed` 逐字节一致（未用通道字节须为 `0u`）；
   - 计算 `has_buffered`（是否存在任一通道 `output_mode == OS_DAC_OUTPUT_BUFFERED`）并严格校验 `fam_cfg->caps` 与硬件事实一致性：
     - `(fam_cfg->caps & OS_DAC_CAP_SELF_CALIBRATE) != 0u` 必须满足 `has_buffered == true`（**严禁在无缓冲通道的 H723 `InternalOnly` 板上放行自校准！**）；
     - `OS_DAC_CAP_DUAL_SYNC` 置位当且仅当 `cfg->channel_count == 2u`；
     - `OS_DAC_CAP_DMA_STREAM` 与 `OS_DAC_CAP_UNDERRUN_DETECT` 置位当且仅当 `cfg->has_dma == true`；
     - `OS_DAC_CAP_DUAL_STREAM` 置位当且仅当 `cfg->has_dma && cfg->channel_count == 2u`；
     - **`fam_cfg->stream_channel_mask == (cfg->has_dma ? 0x01u : 0x00u)`**；
   - 若 `cfg->has_dma`：
     - 校验 `cfg->trigger_tim != NULL`，`tim = stm32h7_tim_find_by_device(cfg->trigger_tim)` 非空且 `stm32h7_tim_is_trgo_update(tim) == true`；
     - 校验 `cfg->tim_trigger` **精确匹配** `stm32h7_tim_get_instance_number(tim)` 对应的 `DAC_TRIGGER_T*_TRGO`（查表校验 `TIM1/2/4/5/6/7/8/15`，以及 `#ifdef DAC_TRIGGER_T23_TRGO` 下的 `TIM23/24`）；
     - 通过 `stm32h7_find_irq_config(dev, 0u)` 校验 `irq_cfg != NULL && irq_cfg->irqn == TIM6_DAC_IRQn && irq_cfg->priority >= 8u && irq_cfg->priority <= 15u`；
     - 通过 `stm32h7_find_dma_config(dev, 0u)` 校验 `dma_cfg != NULL && !dma_cfg->is_bdma`、`dma_cfg->request == (cfg->channels[0].hal_channel == DAC_CHANNEL_1 ? DMA_REQUEST_DAC1_CH1 : DMA_REQUEST_DAC1_CH2)`、`fam_cfg->dma_master_id == dma_cfg->master_id`；
     - 调用 `os_device_dma_token(dev, 0u, &tmp_tok)` 核验启动期 DMA 预留有效（随后由 `boot.c` 停泊）；
   - 初始化硬件静默态（`boot.c` 已在 probe 前开启 APB1 时钟）：`HAL_DAC_Init` → 逐通道关闭 `EN` / `DMAEN` / `DMAUDRIE` 并清 `DMAUDR` → `HAL_DAC_DeInit`；
   - 调用 `os_dac_backend_register(dev, &st->backend)`；`boot.c` 见 `IsSessionParked = true` 自动门控关闭 APB1 `DAC12EN` 并停泊 DMA。
2. **`dac_open(hw, out_calibrated_mask)`**：
   - `os_device_clock_enable(st->dev)` → 若 `cfg->has_dma` 则依次调 `os_device_dma_reserve(st->dev)` 与 `os_device_dma_token(st->dev, 0u, &st->dma_tok)`（置 `st->dma_reserved = true`）→ 清零 `st->hdac` 并 `st->hdac.Instance = cfg->instance` → `HAL_DAC_Init(&st->hdac)` → 对已配置通道调 `dac_config_channel_hal(st, i, DAC_TRIGGER_NONE)`（自动应用已持久化的 `trim_valid[i]`）→ 写初始 0 码并启动通道（**单通道板只调 `HAL_DAC_SetValue` + `HAL_DAC_Start`，严禁调 `HAL_DACEx_Dual*`；双通道板调 `HAL_DACEx_DualSetValue` + `HAL_DACEx_DualStart`**）→ `up_udelay(15u)` → 填充 `*out_calibrated_mask`（由 `trim_valid[]` 组装）。任一步失败严格逆序回滚（含 `os_device_dma_release(st->dev)` 与 `os_device_clock_disable(st->dev)`）。
3. **`dac_stream_start(hw, channel, dual, bus_addr, count, mode)`**：
   - 仅当 `cfg->has_dma && st->tim != NULL && st->dma_reserved`；
   - **单/双通道隔离与 `DMAEN2` 铁律**：
     - 当 `dual == false`（单通道流，仅逻辑通道 `channel == 0`，映射物理 `ch0 = cfg->channels[0].hal_channel`）：**仅**停止并重配 `ch0` 为 `cfg->tim_trigger`（双通道板上**完全不触碰 `CH2`，保持 `CH2` 当前直流输出电平稳定不变！**），仅使能 `ch0` 对应的 `LL_DAC_EnableDMAReq` 与 `DAC_IT_DMAUDR1/2`；
     - 当 `dual == true`（双通道 `DHR12RD` 同步流，仅 `cfg->channel_count == 2u`）：停止并配置 `CH1` 与 `CH2` 共享 `cfg->tim_trigger`，但**仅使能 `LL_DAC_EnableDMAReq(inst, LL_DAC_CHANNEL_1)` 与 `__HAL_DAC_ENABLE_IT(&st->hdac, DAC_IT_DMAUDR1)`，显式保持 `DMAEN2 = 0` 且 `DMAUDRIE2 = 0`**！（因为单路 DMA1/2 流绑定 `DMA_REQUEST_DAC1_CH1 = 67` 并以 32-bit 一次写入 `DHR12RD` 同时喂双通道；若误开 `DMAEN2`，首拍 TRGO 无人应答 CH2 请求会立刻触发致命 `DMAUDR2`！）。
   - 启动精确次序：重配触发源 → 清除 `DAC_FLAG_DMAUDR1/2` → 复位 `st->oneshot_tc_seen = false` → `os_device_irq_attach(st->dev, 0u, &st->irq_listener)` + `os_device_irq_enable(st->dev)` → 使能目标通道 `DMAUDRIE` 与 `DMAEN` → 启动共享 `stm32h7_dma` TX（`circular_tx_u16` / `circular_tx_u32` / `oneshot_u16` / `oneshot_u32`）→ 启动目标 DAC 通道（单路 `HAL_DAC_Start` / 双路 `HAL_DACEx_DualStart`）→ **最后一步**调用 `stm32h7_tim_trgo_start(st->tim)`！任一步失败严格逆序回滚并恢复 `DAC_TRIGGER_NONE`。
4. **`dac_stream_stop(hw, deadline)`**：
   - ① **H6 One-Shot 末样本保护窗**：若 `!st->stream_circular && st->oneshot_tc_seen`，等待至 `os_typed_now_ns() - st->oneshot_tc_ns >= (uint64_t)guard_us * 1000u`（受 `deadline` 约束）；
   - ② `stm32h7_tim_trgo_stop(st->tim)`；
   - ③ `__HAL_DAC_DISABLE_IT(&st->hdac, DAC_IT_DMAUDR1 | DAC_IT_DMAUDR2)` + `os_device_irq_disable(st->dev)` + `os_device_irq_detach(st->dev, 0u)` + **`__DSB(); __ISB();`**（ARM AN321 屏障）；
   - ④ `LL_DAC_DisableDMAReq(inst, LL_DAC_CHANNEL_1)`（及双通道板 `LL_DAC_CHANNEL_2`）；
   - ⑤ `stm32h7_dma_stop_sync(&st->dma_tok, st->active_count)`；
   - ⑥ `__HAL_DAC_CLEAR_FLAG(&st->hdac, DAC_FLAG_DMAUDR1 | DAC_FLAG_DMAUDR2)`；
   - ⑦ 停目标通道（单路 `HAL_DAC_Stop` / 双路 `HAL_DACEx_DualStop`）→ 恢复 `DAC_TRIGGER_NONE`（保留校准偏移）并重新 `HAL_DAC_Start` / `HAL_DACEx_DualStart`（单路流停流时仍不扰动 CH2），无缝恢复单次直写！
5. **`dac_close(hw, deadline)`**：
   - 无条件关闭通道（单路 `HAL_DAC_Stop` / 双路 `HAL_DACEx_DualStop`）、清零 `DMAEN`/`DMAUDRIE`/`DMAUDR`、`HAL_DAC_DeInit(&st->hdac)`；
   - 若 `st->dma_reserved`：无条件调用 `os_device_dma_release(st->dev)` 并清零 `st->dma_tok`、`st->dma_reserved = false`；
   - 无条件调用 `os_device_clock_disable(st->dev)`。
6. **HAL 编译接入**：
   - `stm32h7xx_hal_conf.h`：在 `#ifdef CONFIG_STM32H7_DAC` 下定义 `HAL_DAC_MODULE_ENABLED`、`USE_HAL_DAC_REGISTER_CALLBACKS 0U` 并 `#include <stm32h7xx_hal_dac.h>`（其内部自动包含 `stm32h7xx_hal_dac_ex.h`）；
   - `native/chip/CMakeLists.txt`：在 `CONFIG_TYPED_DRIVER_FRAMEWORK AND CONFIG_STM32H7_DAC` 下编入 `typed/stm32h7_dac.c`、`stm32h7xx_hal_dac.c` 与 `stm32h7xx_hal_dac_ex.c`。

---

## 5. 内存布局、结构体尺寸与任务栈预算

| 结构体 / 栈帧 | 32-bit ARM Cortex-M7 | 64-bit LP64 Host | 归属与静态断言 |
|---|---|---|---|
| `os_dac`（值句柄） | **4 B** | **4 B** | `_Static_assert(sizeof == 4u)` |
| `os_dac_info` | **28 B** | **28 B** | `_Static_assert(sizeof == 28u)`（零填充） |
| `os_dac_state` | **40 B** | **40 B** | `_Static_assert(sizeof == 40u)` + 尾字节 `offsetof` 零隐式填充断言 |
| `os_dac_family_config_t` | **28 B** | **28 B** | `_Static_assert(sizeof == 28u)`（`output_modes_packed` 标量打包，零填充） |
| `struct os_dac_dev` | **320 B** | **336 B** | CSConfig `g_os_dac_devs[EXACT_N]`（含 224 B `sync_storage`，零内部填充） |
| `stm32h7_dac_hw_channel` | **12 B**（align 4） | **12 B**（align 4） | DTB `config_arena` 动态元素数组（1..2 项 = 12..24 B） |
| `stm32h7_dac_driver_config` | **24 B**（align 4） | **40 B**（align 8） | DTB `config_arena`（指针+伴随 `uint32_t channel_count`） |
| `stm32h7_dac_priv_storage` | **256 B** | — | `OS_DRIVER_WITH_PRIV`（实际 `stm32h7_dac_hw` ≈ 128 B，含 24 B `DAC_HandleTypeDef` + `os_dma_token` + `stm32h7_dma_listener` + `os_irq_listener` + `oneshot_tc_ns`） |
| `dac.c` / `stm32h7_dac.c` 单函数栈帧 | **< 128 B** | — | 严禁大聚合临时对象，WP3 附 `-fstack-usage` `.su` 复核 |

---

## 6. DeviceTree DSL v3 节点与 CSConfig 族包

### 6.1 族包（`nuttx/tools/CSConfig/Hosts/NuttX/Families/DacFamily.cs`）

- 实现 `IFamilyPackage` 并声明 `public static DacFamily Package { get; } = new();`（由 `NuttXFamilyRegistry` 反射自动发现，**0 行修改 `NuttXFamilyRegistry.cs`**）：
  - `Name = "dac"`、`ConfigSymbol = "OS_DAC"`、`CFamilyEnumMacro = "OS_FAMILY_DAC"`；
  - `PublicHeader = "<nuttx/typed/dac.h>"`、`StorageHeader = "<nuttx/typed/backend/dac_storage.h>"`；
  - `IsSessionParked => true`、`ResetFunction => "os_dac_family_reset"`、`TeardownOrder => 48`；
  - **纯净 `FamilyConfigSchemaPrototype`（零 `CIdent` HAL 宏，固定形态覆盖 1..4 通道）**：
    ```csharp
    private static readonly CType FamilyConfigStructType =
        new("os_dac_family_config_t", "<nuttx/typed/backend/dac.h>");

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("full_scale_code",     new CInt(4095UL, CIntKind.U32)),
            new CField("vref_mv",             new CInt(3300UL, CIntKind.U32)),
            new CField("stream_sample_hz",    new CInt(0UL,    CIntKind.U32)),
            new CField("max_stream_samples",  new CInt(0UL,    CIntKind.U32)),
            new CField("caps",                new CInt(0UL,    CIntKind.Hex32)),
            new CField("output_modes_packed", new CInt(0UL,    CIntKind.Hex32)),
            new CField("resolution_bits",     new CInt(12UL,   CIntKind.U8)),
            new CField("channel_count",       new CInt(1UL,    CIntKind.U8)),
            new CField("stream_channel_mask", new CInt(0UL,    CIntKind.U8)),
            new CField("dma_master_id",       new CInt(0UL,    CIntKind.U8))
        ]);
    ```
  - `DescribeDevice(IDeviceNode node)`：输出人类可读摘要（如 `"12-bit 2ch (buffered), 3300 mV, DMA @ 48000 Hz"` 或 `"12-bit 1ch (buffered), 3300 mV, single-shot"`）；
  - **`Support` 与 `Max`（严格对齐 `RngFamily.cs` 与 `UartFamily.cs`）**：
    - `Support(DriverRef driver, uint maxDevices = 1, bool withDma = false, ...)`: 校验 `driver.Family == Ref` 与 `maxDevices > 0u`，显式传递 `Budgets = { ["devices"] = maxDevices }`、`ExtraConfigSymbols = withDma ? ["OS_DMA"] : null` 与 **`TransportModes = withDma ? [TransportMode.Poll, TransportMode.Dma] : [TransportMode.Poll]`**；
    - `Max(uint devices, ...)`（`uint` 类型，无符号）；
    - `AggregateUsage64` + **`ulong` 饱和加法 `MergeCapacity()`**：完整校验 `sup.MaxDevices > 0u`、`sup.Budgets` 键值匹配与未知键报错、总容量超 `uint.MaxValue` 报 `OSCFG_VALUE_RANGE`、显式 `Limits` 低于 `minDevices` 报 `OSCFG_CONFIG_MISSING`；`CheckSubset()` 核验衍生板设备数不越界；
  - `BuildStoragePools()` 生成 `g_os_dac_devs`（`os_dac_dev`, `IsDevicePool: true`, `CFamilyEnumMacro: "OS_FAMILY_DAC"`）；
  - `public abstract record DacNodeBase : DeviceNode, IDacNode, IBindableDeviceNode, IDmaTransportNode`：
    - `Level => InitLevel.Bus`；`UsesDmaTransport => HasDmaStream`；
    - 显式覆写 `public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };` 与 **`public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);`**；
    - `FamilyConfig` 按 `output_modes_packed = sum((uint)mode[i] << (i * 8))` 打包；
    - `Validate()` 校验独立设备名、`ResolutionBits ∈ [6..24]`（DMA 模式 `<= 16`）、`ChannelCount ∈ [1..4]`、`FullScaleCode > 0 && FullScaleCode <= (1UL << ResolutionBits) - 1`、`VrefMv > 0`、各通道 `OutputMode` 合法、DMA 模式下 `StreamSampleHz > 0` & `MaxStreamSamples > 0` & `DmaMasterId ∈ [1..63]`。

### 6.2 STM32H7 模型路由与 DSL v3 节点（`modules/ST/soc/stm32/h7/`）

1. **芯片模型补全（`Resources.cs`、`STM32H7.cs`、`Stm32H7BaseRoutes.cs`、`H743HalRoutes.cs`、`H723HalRoutes.cs`、`H743PinAfData.cs`）**：
   - `DACPeripheral` 增加：`RegisterBase`（`0x40007400u`）、`RegisterBaseMacro`（`"DAC1_BASE"`）、`InterruptNumber`（`54`）、`IrqMacro`（`"TIM6_DAC_IRQn"`）、`Ch1DmaRequest`（`67`, `"DMA_REQUEST_DAC1_CH1"`）、`Ch2DmaRequest`（`68`, `"DMA_REQUEST_DAC1_CH2"`）、`BusGroupMacro`（`"STM32H7_LL_BUS_APB1_GRP1"`, `5UL`）、`BusPeriphMacro`（`"LL_APB1_GRP1_PERIPH_DAC12"`, `0x20000000UL`）；
   - `Stm32H7LineProfile` 增加 `Dac1TimTrgoTriggers`：`CommonDac1TimTrgoTriggers`（`TIM1/2/4/5/6/7/8/15`）+ `H723HalRoutes.LineProfile` 额外合并 `TIM23`（`0x3A`）与 `TIM24`（`0x3E`）；
   - `H743PinAfData.BuildTfbga240Bondout()` 为 `PA4` 追加 `"DAC1_OUT1"`、为 `PA5` 追加 `"DAC1_OUT2"`（与 H723 XML 100% 对齐）。
2. **时钟消费者注册（`modules/ST/soc/stm32/h7/host/IStm32H7ClockConsumer.cs`）**：
   - 在 `Stm32H7AlsoSupportClockRegistry.Validators` 中注册 `[Dac.DriverRef.ConfigSymbol] = Dac.ValidateAlsoSupportClock`（校验 `fwClock.Plan.Pclk1Hz > 0`）。
3. **STM32H7 DSL v3 节点（`modules/ST/soc/stm32/h7/host/Dac.cs`）**：
   - **纯净 `DacDriverConfigSchema`（零 `CIdent` HAL 宏，支持单次主板引导 DMA/双路衍生板）**：
     ```csharp
     private static readonly CType ChannelHwType = new("stm32h7_dac_hw_channel", DacHeader);

     private static readonly CStruct ChannelHwSchema = new(
         ChannelHwType,
         [
             new CField("hal_channel",     new CInt(0UL, CIntKind.U32)),
             new CField("sh_sample_time",  new CInt(0UL, CIntKind.U16)),
             new CField("sh_hold_time",    new CInt(0UL, CIntKind.U16)),
             new CField("sh_refresh_time", new CInt(0UL, CIntKind.U8)),
             new CField("output_mode",     new CInt(0UL, CIntKind.U8))
         ]);

     private static readonly CStruct DacDriverConfigSchema = new(
         new CType("stm32h7_dac_driver_config_t", DacHeader),
         [
             new CField("instance",      new CInt(0UL, CIntKind.UIntPtr)),
             new CField("trigger_tim",   new CRefNode(null!)),
             new CField("channels",      new CArray(ChannelHwType, [ChannelHwSchema, ChannelHwSchema])),
             new CField("channel_count", new CInt(1UL, CIntKind.U32)),
             new CField("tim_trigger",   new CInt(0UL, CIntKind.Hex32)),
             new CField("has_dma",       new CBool(false))
         ]);
     ```
   - 强类型通道描述 `DacChannelSpec`：
     - `DacChannelSpec.Buffered(ChipPin pin)` / `Unbuffered(ChipPin pin)`（自动按 `DAC1_OUT1`/`DAC1_OUT2` 识别通道 `1`/`2`）；
     - `DacChannelSpec.InternalOnly(byte channel)`（`channel ∈ {1, 2}`，不声明 GPIO 资源）；
     - `DacChannelSpec.InternalSampleHold(byte channel, ushort sampleTime = 16, ushort holdTime = 16, byte refreshTime = 16)`；
   - 触发源与参考电压：`DacTrigger.TimTrgo(Tim tim)`、`DacVref.External(uint millivolts)`（默认 `3300 mV`，范围 `1600..3600 mV`）；
   - `public sealed record Dac : DacNodeBase, IStm32H7ClockConsumer`：
     - `DriverRef`：`Symbol = "stm32h7_dac_driver"`, `Compatible = "st,stm32h7-dac"`, `Header = "<arch/chip/stm32h7_dac.h>"`, `ConfigSymbol = "STM32H7_DAC"`, `Family = DacFamily.Ref`, `ConfigSchema = DacDriverConfigSchema`, `SupportsPoll = true`, `SupportsIrq = false`, `SupportsDma = true`, `SupportedMasterMask = Dma1Mask | Dma2Mask`, `PrivStateType = stm32h7_dac_priv_storage`；
     - `MaxStreamSamples => HasDmaStream ? 65_535u : 0u`（STM32H7 DMA1/2 16-bit `NDTR` 上限；Circular 模式要求偶数，因此有效循环最大样本/帧数为 `65_534u`）；
     - `StreamChannelMask => HasDmaStream ? (byte)0x01 : (byte)0x00`；
     - `IBindableDeviceNode.DeclaredReferences` 返回 `Trigger?.Tim is { } t ? [t] : []`；
     - **完整 `Bind(NodeBindContext)` 与叶节点 `GetHashCode()`（对齐 `Adc.cs:1199-1214`）**：
       ```csharp
       public override IDeviceNode Bind(NodeBindContext ctx)
       {
           var clone = (Dac)base.Bind(ctx);
           var remappedTrigger = Trigger is not null
               ? DacTrigger.TimTrgo(ctx.Resolve(Trigger.Tim))
               : null;

           if (ctx.IsRemapOnly)
               return clone with { Trigger = remappedTrigger };

           var part = Stm32H7BindHelpers.BindPart(ctx, Source, Name);
           var clock = Stm32H7BindHelpers.BindClock(ctx, Source, Name);
           return clone with { BoundPart = part, BoundClock = clock, Trigger = remappedTrigger };
       }

       public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
       ```
     - **`Resources`**：
       1. `Stm32H7Providers.Rcc`：`LL_APB1_GRP1_PERIPH_DAC12`（`hal_periph_clk = 0UL`）；
       2. `Stm32H7Providers.Gpio`：仅对 `Buffered`/`Unbuffered` 通道通过 `Stm32H7Providers.BuildPinSpec(pin, alternate: 0u, mode: Stm32H7GpioPinMode.Analog, pull: PinPull.None, speed: PinSpeed.Low, closeAnalogSwitch: false)` 发出引脚资源与 `ResourceKey("pin", pin.GpioName)`；`InternalOnly`/`InternalSampleHold` 零引脚声明；
       3. 若 `Dma != null`：
          - `Stm32H7Providers.Dma`（CH1 或双通道选 `DMA_REQUEST_DAC1_CH1 = 67`；单通道 CH2 选 `DMA_REQUEST_DAC1_CH2 = 68`）；
          - **`Stm32H7Providers.Irq`**（对齐 `Wwdg.cs:90-99`：`irqn = TIM6_DAC_IRQn (54)`、`priority = IrqPriority`，资源键 `new ResourceKey("irq", $"IRQ:{Instance.InterruptNumber}")`）。单次直写模式（`Dma == null`）**不发出 `Irq` 资源**（与 `Timer("...", TIM6)` 零冲突！）；
     - **完整 Host 构建期校验（`Validate()`）**：
       1. `Instance` 归属当前 `Part` 且可路由，独占 `ResourceKey("dac", Instance.Name)`；
       2. `Channels.Count ∈ {1, 2}`，无空项、无重复物理通道；双通道强制顺序 `[CH1, CH2]`；外部引脚须 `ReferenceEquals(pin.Part, Part)` 且携带 `${Instance.Name}_OUT1/2` 信号；
       3. `Vref.Millivolts ∈ [1600, 3600]`；`InternalSampleHold` 参数 `sampleTime <= 1023, holdTime <= 1023, refreshTime <= 255`；
       4. `Trigger` 与 `Dma` 必须**同时为 null 或同时非 null**（单边配置报 `OSCFG_TOPOLOGY`）；
       5. DMA 流模式下：
          - 校验 `ReferenceEquals(Dma.Controller.Part, Part)`、`ReferenceEquals(Trigger.Tim.Part, Part)`；
          - 独占 **`ctx.Claim(new ResourceKey("tim-trgo", Trigger.Tim.Name), Source, Name, "OSCFG_RESOURCE_CONFLICT")`**（因 `stm32h7_tim_host.trgo_running` 为单布尔非引用计数）；
          - 拒 BDMA（`DAC1` 仅限 `DMA1`/`DMA2`，`OSCFG_DMA_DOMAIN`）、验 `IrqPriority ∈ [8..15]`、验 `Trigger.Tim` 为 `Tim.Trigger()` 且在 `Part.LineProfile.Dac1TimTrgoTriggers` 中、验 `ActualSampleHz <= (hasBuffered ? 1_000_000u : 2_000_000u)` 且 `ActualSampleHz <= Pclk1Hz / 4`；
       6. `ValidateAgainstClockPlan` 与 `ValidateAlsoSupportClock` 校验主板与衍生板 `Pclk1Hz` 一致且非零。

### 6.3 双目标板声明示例

```csharp
// modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs (外部双路缓冲 + TIM6 48 kHz + DMA1.S4)
var tim6 = Tim.Trigger("tim6", H743.TIM6, sampleHz: 48_000);
// Devices 中：
tim6,
new Dac("dac0", H743.DAC1)
{
    Channels = [DacChannelSpec.Buffered(H743.PA4), DacChannelSpec.Buffered(H743.PA5)],
    Trigger  = DacTrigger.TimTrgo(tim6),
    Dma      = H743.DMA1.Stream4,
},
// Aliases 中：
Alias.Optional("dac", "dac0"),
```

```csharp
// modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs (内部双路隔离 PA4/PA5 SDRAM + TIM7 50 kHz + DMA1.S7)
var tim7 = Tim.Trigger("tim7", H723.TIM7, sampleHz: 50_000);
// Devices 中：
tim7,
new Dac("dac0", H723.DAC1)
{
    Channels = [DacChannelSpec.InternalOnly(1), DacChannelSpec.InternalOnly(2)],
    Trigger  = DacTrigger.TimTrgo(tim7),
    Dma      = H723.DMA1.Stream7,
},
// Aliases 中：
Alias.Optional("dac", "dac0"),
```

---

## 7. 三层验证方案与互斥工作包（`DAC-WP1..3`）

### 7.1 三层验证矩阵

| 验证层 | 测试载体 | 必测核心用例 |
|---|---|---|
| **Layer 1: Host C (Clang ASan)** | `nuttx/drivers/typed/tests/test_dac_family.c`（注册至 `typed/tests/CMakeLists.txt`：`typed_dac_family`） | ① 独占 `open`/`open_path`/`open_device`/`close`（二次 `open` 返 `OS_BUSY`、失败回滚与无条件 `finish_close`）、旧代际句柄返 `OS_NOT_FOUND`；② **ISR 安全矩阵**：`os_dac_abort`/`get_info`/`get_state` ISR-safe，全部线程态 API 在 ISR 下优先返 `OS_INVALID_CONTEXT` 且**不篡改 `*out`**；③ `write_raw`/`write_mv` 整数四舍五入边界（`0 / 1650 mV → 2048 / 3300 mV → 4095`）、越界拒返 `OS_INVALID_ARGUMENT`、`write_dual_raw/mv` 原子写与单通道 `OS_UNSUPPORTED`、`read_output_raw` 三态读回；④ `calibrate` 逐通道校准更新 `calibrated_mask`/`calibration_count`、支持 `os_dac_abort()` 通道间取消返 `OS_CANCELLED`、流非 `IDLE` 返 `OS_BUSY`、无能力位返 `OS_UNSUPPORTED`、`open*()` 重置遥测并同步 `calibrated_mask`；⑤ **DMA 可达性与 D-Cache Clean 托管**：不可达窗口返 `OS_DMA_UNREACHABLE`、非对齐返 `OS_ALIGNMENT_ERROR`、Circular 奇数样本返 `OS_INVALID_ARGUMENT`、`stream_alloc_u16/dual` 溢出边界与 `stream_free_*`（`NULL`/ISR）契约、`stream_commit_region` 持 `ctrl_lock` 串行与越界拒返；⑥ **三态流与双计数防 UAF**：`IDLE → RUNNING → HALTED → IDLE` 完整流转、`HALTED` 下 `write_*`/`calibrate` 返 `OS_BUSY`、`commit_region` 返 `OS_INVALID_CONTEXT`、幂等 `stream_stop()` 排空在途监听器、双计数 ISR 分发与 `Detach → Drain` 并发防 UAF、`os_dac_close()` 在 `RUNNING`/`HALTED` 下自动停流收尾与超时回滚；⑦ `os_dac_family_reset()` 幂等清理与 `os_dac_backend_register()` 全量 fail-closed 负例（含 `output_modes_packed` 未用字节非零、`resolution_bits > 16` + DMA、`dma_master_id >= 64`、活跃会话重注册拒绝）。 |
| **Layer 2: Host CSConfig (C#)** | `nuttx/tools/CSConfig/Tests/DacFamilyChecks.cs` + `BlockFamilyChecks.cs`（同步家族表） | ① H743 外部双路 Buffered + TIM6 + DMA1.S4 端到端生成 `typed_firmware.c` / `devices.h` / `board.dtb` 验证（`OS_FAMILY_DAC`、`IsSessionParked=true`、`TeardownOrder=48`、DMA req `67`、`Stm32H7Providers.Irq` `TIM6_DAC_IRQn=54`、`DAC_TRIGGER_T6_TRGO`、`output_modes_packed`、指针+`channel_count` 伴随解码、模拟引脚 `PA4/PA5` `closeAnalogSwitch=false`、纯净 `ConfigSchema` 零 HAL 宏泄漏）；② H723 `InternalOnly(1,2)` + `sdram0` (`PA4/PA5`) 零冲突通过且 `OS_DAC_CAP_SELF_CALIBRATE` 自动清位；③ **共存与负例矩阵**：H723 `Buffered(PA4)` 与 `sdram0` 撞脚报 `OSCFG_RESOURCE_CONFLICT`；DMA `Dac` 与另一 `IRQ:54` 节点冲突报 `OSCFG_RESOURCE_CONFLICT`；DMA `Dac` 与 `Tim.Trigger("tim6", TIM6)` 共存零冲突；单次直写 `Dac`（无 DMA）与 `IRQ:54` 定时器共存零冲突；两消费者共享同一 `Tim.Trigger` 报 `OSCFG_RESOURCE_CONFLICT`（`tim-trgo`）；单边配置 `Trigger`/`Dma`、`TIM3` 触发、双通道反序/重复报 `OSCFG_TOPOLOGY`；`BDMA` 报 `OSCFG_DMA_DOMAIN`；`sampleHz > 1 MHz`（Buffered）报 `OSCFG_VALUE_RANGE`；单次直写板不注入 `OS_DMA`；④ Gate 1 衍生板测试：单次直写 1 通道主板或 `AlsoSupport = [Dac.Support(withDma: true)]` 编译单固件，衍生板切换双路 `Buffered(PA4/PA5)` + DMA 或省略 `dac0` 固件指纹 100% 恒等。 |
| **Layer 3: NSH 实板测试 (`dac_test`)** | `apps/testing/typed_dac_test`（NSH 命令 **`dac_test`**） | ① `dac_test info`：打印能力、通道模式、`vref_mv`、`stream_sample_hz`、三态 `stream_state`、实时 `DOR` 与遥测；② `dac_test set <ch\|dual> <val[mv]>`：单次/双通道直写并 `DOR` 读回校验；③ `dac_test ramp [ms]`：单/双路斜坡步进输出；④ `dac_test sine [dual] [freq_hz] [ms]`：分配 DMA 缓冲（单路正弦或双路 90° 正交 sin/cos），TIM+DMA 循环流运行并核验 `HT`/`TC` 速率与 `underrun_count == 0`、`dma_error_count == 0`；⑤ `dac_test bench`：单次/双路写延迟（µs/op）、自校准耗时与 DMA 半区抖动基准；⑥ `dac_test all`：一键自动化回归（覆盖单次/双路 `DOR` 校验、越界拒绝、自校准、DTCM 栈缓冲 `OS_DMA_UNREACHABLE` 拦截、**One-Shot 停流后 `DOR == samples[N-1]` 核验 + 零伪欠载**、Circular 动态 `commit_region` 重填 + `OS_BUSY` 守卫 + 停流后恢复直写、独占 `OS_BUSY` 与旧句柄 `OS_NOT_FOUND`）。 |

### 7.2 互斥工作包拆分（`DAC-WP1..3`）

| 工作包 | 职责范围 | 独占文件清单 | 验收门禁 |
|---|---|---|---|
| **DAC-WP1** | 内核族层 `OS_FAMILY_DAC = 25u` 运行时、公开/后端/存储头、CSConfig/Kconfig 声明与 Host C ASan 单测 | `nuttx/include/nuttx/typed/types.h`、`nuttx/include/nuttx/typed/dac.h`、`nuttx/include/nuttx/typed/backend/dac.h`、`nuttx/include/nuttx/typed/backend/dac_storage.h`、`nuttx/drivers/typed/dac/{dac.c,family.cmake,CSConfig.cs,Kconfig}`、`nuttx/drivers/typed/{CSConfig.cs,Kconfig}`、`nuttx/drivers/typed/tests/{test_dac_family.c,CMakeLists.txt}` | Clang `-Wall -Wextra -Werror` + ASan/UBSan `ctest -R typed_dac_family` 100% 全绿；零 `void*`、零 `MAX_N`、零孤儿宏、零 `boot.c`/`dtb_decode.c` 改动 |
| **DAC-WP2** | Host `DacFamily.cs` 族包、STM32H7 `DACPeripheral` / 路由 / `H743PinAfData` 模拟信号 / `Dac.cs` DSL v3 节点 / `IStm32H7ClockConsumer.cs` 注册、H7 `CSConfig.cs`/`Kconfig`、`BlockFamilyChecks.cs` 家族表同步与 `DacFamilyChecks.cs` 校验单测 | `nuttx/tools/CSConfig/Hosts/NuttX/Families/DacFamily.cs`、`modules/ST/soc/stm32/h7/devicetree/STM32H7/{Resources.cs,STM32H7.cs,STM32H743/H743PinAfData.cs}`、`modules/ST/soc/stm32/h7/host/{Stm32H7BaseRoutes.cs,STM32H743/H743HalRoutes.cs,STM32H723/H723HalRoutes.cs,IStm32H7ClockConsumer.cs,Dac.cs}`、`modules/ST/soc/stm32/h7/{CSConfig.cs,Kconfig}`、`nuttx/tools/CSConfig/Tests/{DacFamilyChecks.cs,BlockFamilyChecks.cs}` | `dotnet build` + `DacFamilyChecks.cs` + `BlockFamilyChecks.cs` + 既有全量 CSConfig Tests 全绿；零 `NuttXFamilyRegistry.cs` 改动 |
| **DAC-WP3** | `stm32h7_dma` TX `u16`/`u32` 泛化扩展、`stm32h7_dac.c` 100% HAL/LL 后端、双板 `board.cs` 与 `nsh.csconfig` 接入、`apps/testing/typed_dac_test`（`dac_test`）、回归基线更新（H723/H743 +2 设备数）、`API-INDEX.md` 重生与符号核验、双板交叉编译与 `-fstack-usage` 复核 | `modules/ST/soc/stm32/h7/native/include/{stm32h7_dma.h,stm32h7_dac.h}`、`modules/ST/soc/stm32/h7/native/chip/{stm32h7xx_hal_conf.h,CMakeLists.txt,typed/stm32h7_dma_provider.c,typed/stm32h7_dac.c}`、`modules/ICS/boards/{ics-stm32h743xi,ics-stm32h723zg}/{devicetree/board.cs,configs/nsh.csconfig}`、`apps/testing/typed_dac_test/*`、`apps/testing/{CSConfig.cs,Kconfig}`、`nuttx/tools/CSConfig/Tests/{BootArtifactsChecks.cs,OspiFlashChecks.cs}`（同步 +2 设备数/池断言）、`nuttx/Documentation/design/typed-driver-framework/API-INDEX.md`（由 `generate_typed_api_index.py` 重生） | `ics-stm32h743xi` 与 `ics-stm32h723zg` 均零警告编译链接 `nuttx.elf` + `board.dtb`；Host Clang ASan 全套 + CSConfig 全套全绿；`check_typed_doc_symbols.py` 通过；`-fstack-usage` 单函数帧 **< 128 B**；独立 Gate B 设计评审委员会 ≥ 9.0/10 `APPROVE` |
