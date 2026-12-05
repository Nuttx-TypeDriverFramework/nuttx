# STM32H7 24 槽统一 DMA / BDMA Provider 与 D3 外设解锁设计规范

> **文档状态**：终版权威设计规范（资深架构师评审定稿，可直接实施）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)、**[OS 多内存管理器设计规范（memory-manager.md）](memory-manager.md)**（纯净 DTB `/memory-windows` + Post-Link ELF `SHF_ALLOC` 推导 `D3_SRAM4` 独立堆 + 三级优先级 + 零自定义段 + 动态 Bounce）  
> **本文范围**：聚焦 STM32H7 芯片包 `stm32h7_dma_provider` 从 16 槽扩展至 24 槽（DMA1 + DMA2 + BDMA）、解锁 `ADC3` / `I2C4` / `SPI6` 的 BDMA 模式，以及抽取共享高速 I/O 补偿底座。多内存域独立堆架构、Post-Link 推导器与 `os_dma_*` 内核机制请直接查阅 [memory-manager.md](memory-manager.md)。

---

## 1. 统一 24 槽 `stm32h7_dma_provider`（DMA1 + DMA2 + BDMA）

### 1.1 STM32H723 硬件与通道映射（RM0468）

| 属性 | DMA1 / DMA2（D2 AHB1） | BDMA（D3 AHB4） |
| --- | --- | --- |
| 控制器与通道 | `DMA1` (`0x40020000`) `Stream0..7`<br>`DMA2` (`0x40020400`) `Stream0..7` | `BDMA` (`0x58025400`)<br>`BDMA_Channel0..7`（`0x58025408 + ch * 0x14`） |
| Provider 槽位（24 槽） | `0..7`: DMA1，`8..15`: DMA2 | **`16..23`: BDMA** |
| 总线门控时钟 | `LL_AHB1_GRP1_PERIPH_DMA1 / DMA2` | **`LL_AHB4_GRP1_PERIPH_BDMA`**（走 `STM32H7_LL_BUS_AHB4_GRP1`） |
| NVIC 中断向量 | `DMA1_Stream0..7_IRQn`, `DMA2_Stream0..7_IRQn` | **`BDMA_Channel0..7_IRQn = 129..136`** |
| 请求多路器与请求号 | `DMAMUX1`（Ch0..15） | **`DMAMUX2`（Ch0..7）**：`SPI6_RX=11`, `SPI6_TX=12`, `I2C4_RX=13`, `I2C4_TX=14`, `ADC3=17` |
| 主控 ID 与内存堆 | `DMA1=2`, `DMA2=3`（`axi_heap` `pref=0` / `sdram_heap` `pref=1` / `D2_SRAM` `pref=2`） | **`BDMA=4`**（唯一可达 `D3_SRAM4` `pref=2` 独立堆，见 [memory-manager.md](memory-manager.md)） |
| FIFO 与错误标志 | 4-word FIFO；`TC / HT / TE / DME / FE` | **无 FIFO / 无 DME / 无 FE**；仅 `TC / HT / TE` + `GL` |

### 1.2 零 `void*` 路由配置与控制面 / 数据面分流（`<arch/chip/stm32h7_dma.h>`）

```c
typedef struct stm32h7_dma_route_hw_config
{
  uintptr_t controller_base; /* DMA1_BASE / DMA2_BASE / BDMA_BASE */
  uintptr_t channel_base;    /* DMA1_Stream0_BASE.. / BDMA_Channel0_BASE.. */
  uint32_t  stream_number;   /* 0..7（DMA Stream 号或 BDMA Channel 号） */
  uint32_t  master_id;       /* STM32H7_DMA1 / DMA2 / BDMA_MASTER_ID */
  uint32_t  request;         /* DMA_REQUEST_* 或 BDMA_REQUEST_* */
  uint32_t  priority;        /* DMA_PRIORITY_* */
  IRQn_Type irqn;            /* DMAx_StreamY_IRQn 或 BDMA_ChannelY_IRQn */
  uint8_t   irq_priority;    /* 8..15 */
  bool      is_bdma;         /* true = BDMA + DMAMUX2；false = DMA1/2 + DMAMUX1 */
} stm32h7_dma_route_hw_config;
```

- **控制面统一复用 `HAL_DMA_Init`**：ST H7 HAL 通过 `IS_BDMA_CHANNEL_INSTANCE(hdma->Instance)` 原生识别 `BDMA_Channel_TypeDef *` 并自动编程 `DMAMUX2_Channel0..7`（仅在 `is_bdma` 分支忽略 `FIFOMode` / `MemBurst` / `PeriphBurst`），零裸写 `DMAMUX2` 寄存器。
- **数据面按 `is_bdma` 分流至 `<stm32h7xx_ll_bdma.h>`**：
  - 启动：`LL_BDMA_DisableChannel` → 编程 `SetPeriphAddress` / `SetMemoryAddress` / `SetDataLength` / `SetDataTransferDirection` / `SetMode`（`NORMAL` / `CIRCULAR`）/ `SetMemoryIncMode` / `SetPeriphSize` & `SetMemorySize`（8-bit `BYTE` 或 16-bit `HALFWORD`）→ 清 `GI/TC/HT/TE` 标志 → 使能 `IT_TC | IT_TE`（Circular 叠加 `IT_HT`）→ `LL_BDMA_EnableChannel`；
  - 中断：`on_dma_stream_irq` 在 `is_bdma` 路径仅检查/清除 `TC/HT/TE`，通过同一侵入式 `stm32h7_dma_listener` 向上汇报 `STM32H7_DMA_EV_HT / TC / ERROR`；
  - 停止与残余计数：`stm32h7_dma_stop_sync` 走 `LL_BDMA_DisableChannel` 轮询关闭并屏蔽中断；`stm32h7_dma_get_ndtr` 走 `LL_BDMA_GetDataLength(BDMA, ch)`。
- **时钟引用计数**：`dma_reserve` / `dma_release` 按 `controller_base` 分别路由 `STM32H7_LL_BUS_AHB1_GRP1`（DMA1/2）或 `STM32H7_LL_BUS_AHB4_GRP1`（BDMA），仅在同控制器无剩余占用槽位时关闭门控时钟。

---

## 2. 解锁三大 D3 外设与共享 I/O 补偿底座

1. **`ADC3`（H723 12-bit `ADC_VER_V5_V90` 按需规则组 + 连续流）**：
   - **修复 `ADC3_CFGR.DMAEN/DMACFG` 硅坑**：ADC3 不使用 ADC1/2 的 `DMNGT[1:0]`，必须调用 ST LL 正规接口 **`LL_ADC_REG_SetDMATransferMode(ADC3, LL_ADC_REG_DMA_TRANSFER_LIMITED / UNLIMITED)`**；
   - **按需规则组 DMA**：`stm32h7_adc.c` 统一经内核 **`os_dma_prepare_rx(..., allow_bounce = true)`** 映射接收缓冲，应用位于 AXI / DTCM 栈 / SDRAM 的缓冲由 `D3_SRAM4` 独立堆透明动态中转；
   - **连续流扩容**：`STM32H7_ADC_MAX_STREAMS` 从 `2u` 扩至 **`3u`**（同时覆盖 `ADC1`/`ADC2`/`ADC3`），`ADC3` 循环流环通过 **`os_dma_alloc(STM32H7_BDMA_MASTER_ID, ring_bytes, 32u, ...)`** 从 `D3_SRAM4` 独立堆申请，停止/关闭时 `os_dma_free()` 归还。
2. **`I2C4` DMA 模式**：`Stm32H7I2cNode` 放开 `I2C4` 绑定 `H723.BDMA.Channel0..7`（请求 `13/14`），`stm32h7_i2c.c` 零改动，跨内存域读写缓冲由 `D3_SRAM4` 独立堆透明中转。
3. **`SPI6` DMA 模式**：`Stm32H7SpiNode` 放开 `SPI6` 绑定 `H723.BDMA.Channel0..7`（请求 `11/12`），`stm32h7_spi.c` 零改动，全双工定值字节填充与收发缓冲自动落入 `D3_SRAM4` 独立堆。
4. **抽取共享幂等 `stm32h7_enable_io_compensation()`**：将原内嵌在 `stm32h7_fmc_sdram.c` 的 SYSCFG CSI + I/O 补偿单元激活代码抽离至 `stm32h7_start.c` 并声明于 `<arch/chip/stm32h7_variant.h>`，供 `FMC SDRAM (91.7 MHz)`、`ETH RMII (50 MHz)` 与 `OCTOSPI1 (100 MHz)` 共同调用。

---

## 3. Host C# 模型与 `board.cs` 示例

```csharp
// STM32H723.cs 扩展：chip.BDMA 提供 Channel0..7（MasterId = 4, IRQ 129..136）
// 注：遵循 ADC Phase A 约束，OS_FAMILY_ADC_STREAM 流模式仅接外部模拟脚（片内通道由按需族 OS_FAMILY_ADC 采集）
var adc3Stream = Stm32H7AdcStream.Create(
    "adc3_ext_stream", H723, ClockPlan, H723.ADC3,
    resolution: AdcResolution.Bits12,
    vref: AdcVref.External(3300),
    trigger: AdcTrigger.TimTrgo(tim6),
    dma: H723.BDMA.Channel0,        // 自动编码 is_bdma = true, request = BDMA_REQUEST_ADC3 (17)
    ringFrames: 256,                // 256 × 2 × 2B = 1024 B -> 上报 IDmaRegionConsumer 纳入 D3_SRAM4 预算
    channels:
    [
        AdcStreamChannel.SingleEnded(H723.PC2_C, minSampleNs: 300), // 外部模拟脚（保持模拟开关 OPEN）
        AdcStreamChannel.SingleEnded(H723.PC3_C, minSampleNs: 300),
    ]);
```

**Host 构建期强校验**：
- D3 外设（`ADC3`/`I2C4`/`SPI6`）误绑 `DMA1/DMA2` 或 D1/D2 外设误绑 `BDMA` → 立即报 **`OSCFG_DMA_DOMAIN`**；
- `ResourceKey("dma-stream", "BDMA.Ch0")` 跨设备通道冲突检测；
- **Post-Link 预算核查**：`ADC3` 流环字节数与平台 BDMA 2 KB Bounce 预留通过 `IDmaRegionConsumer` / `IChip.PlatformDmaBudgets` 发射至 `onchip_heap_spec.json` 的 `board_budgets`，由 `nuttx/tools/patch_onchip_heaps.py` 在链接后扣减真实 `SHF_ALLOC` 段后的 `D3_SRAM4` 净剩余容量上执行 **`OSCFG_MEMORY_BUDGET`** 守门校验；若客户需自管 `D3_SRAM4`，可使用编译期 `ManualHeapWindows` 或运行期 `os_dma_unregister_heap("D3_SRAM4")` + `os_dma_register_heap(...)` 逃生口。

---

## 4. 实施文件边界、实板验收与已拍板决策

| 层 | 文件 | 核心改动 |
| --- | --- | --- |
| STM32H7 Host | `STM32H723.cs`、`DmaPeripheral.cs`、`H723HalRoutes.cs`、`Stm32H7AdcNode.cs`、`Stm32H7I2cNode.cs`、`Stm32H7SpiNode.cs` | 新增 `chip.BDMA.Channel0..7`（DMAMUX2 请求与 IRQ 129..136）；放开 `ADC3`/`I2C4`/`SPI6` 绑定 BDMA 并增加 `OSCFG_DMA_DOMAIN` 与 `IDmaRegionConsumer` 上报 |
| STM32H7 固件 | `stm32h7_dma.h`、`stm32h7_dma_provider.c`、`stm32h7_adc.c`、`stm32h7_start.c`、`stm32h7_variant.h`、`stm32h7_fmc_sdram.c` | 24 槽统一 Provider（零 `void*`、`LL_BDMA_*`）；`ADC3` 修正 `LL_ADC_REG_SetDMATransferMode` + `STM32H7_ADC_MAX_STREAMS = 3u` + `os_dma_alloc/free(BDMA)`；抽取共享 `stm32h7_enable_io_compensation()` |

- **实板验收**：`typed_adc_test` 验证 `ADC3` 经 `BDMA.Channel0` 完成片内三通道（`VREFINT`/`VSENSE`/`VBAT`）按需规则组 DMA 与外部通道连续流采集，调用者栈（DTCM）与 AXI 缓冲透明中转零错误，关流后 `os_dma_get_heap_info` 验证 `D3_SRAM4` 独立堆零泄漏。
- **已拍板决策**：24 槽单 Provider 统一承载 DMA1/DMA2/BDMA（控制面 HAL + 数据面 LL）、`ADC3` 使用正规 `LL_ADC_REG_SetDMATransferMode`、零自定义链接器段、抽取共享 `stm32h7_enable_io_compensation()`。
