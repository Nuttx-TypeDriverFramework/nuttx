# 强类型显示外设族（`OS_FAMILY_DISPLAY`）与 STM32H7 LTDC 设计规范

> **文档状态**：**IMPLEMENTED**（Phase 3A/3B/3C 单层核心与 Phase 2 双层硬件叠加均已落地；双层 LTDC 叠加规范见 [designs/display-overlay.md](display-overlay.md)，涵盖 `Layer 0 + Layer 1`、`os_display_commit()`、硬件色键 `OS_DISPLAY_CAP_COLOR_KEY`、`Ltdc.MaxLayers = 2` 与 `display_test overlay`）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（ADR-005 全可缓存内存 + 内核全托管 DMA）、[designs/memory-manager.md](memory-manager.md)（双表正交 + 多域独立堆）、[designs/sdram-runtime-partitioning.md](sdram-runtime-partitioning.md)（路径 B 运行期 SDRAM 切分）及《资源树与 CSConfig 优先六条铁律》  
> **核心标识**：**`OS_FAMILY_DISPLAY = 17u`**、错误域 **`OS_DOMAIN_DISPLAY = 19u`**、STM32H7 总线主控 **`STM32H7_LTDC_MASTER_ID = 10u`**；片上显示控制器 Stage 30（`OS_INIT_LEVEL_BUS`），外部总线显示屏器件包（如 SPI LCD）Stage 40（`OS_INIT_LEVEL_EXTERNAL`）。  
> **设计原则**：**芯片无关优先、声明式硬件真相、自动化缓存所有权（零手工 Cache 开关陷阱）**，统一覆盖 STM32H743 / H750 / H723 / N6、i.MX RT eLCDIF、未来 MIPI-DSI 与 SPI/并口屏，以 **STM32H743XIH6 Core Board V1.1 + 7" `WKS70WSV078-WCT`** 作为首个全链路参考平台。

---

## 1. 产品定位、正交架构边界与资源树铁律

### 1.1 职责边界：什么属于 / 什么绝不属于 `OS_FAMILY_DISPLAY`

按照“高内聚、正交解耦、零兼容性包袱（Delete-First）”原则，`OS_FAMILY_DISPLAY` 严格聚焦于**显示像素扫描输出（Scanout）、帧缓冲写域所有权追踪与面板生命周期编排**，绝不演化为混装触控、2D 渲染与旧 VFS 帧缓冲的大泥球：

| 关注点 | 归属决策 | 架构理由 |
| --- | --- | --- |
| **显示控制器 + 面板时序 + 帧缓冲扫描输出 + 无撕裂翻页 + 写域缓存所有权 + 电源/背光编排** | **属于 `OS_FAMILY_DISPLAY = 17u`** | 这是所有显示子系统（RGB LTDC、eLCDIF、MIPI-DSI、SPI LCD）的最小公共正交核心。 |
| **触控（CTP `I2C2` / RTP `SPI`）** | **不属于**（独立输入/总线器件包） | 触控本质是输入事件源（如配套 7" 屏 `WKS70WSV078-WCT` 板载的 FocalTech `FT5446U` 或 `GT911`，挂 `II2cBus` + `IGpioNode` `CTP-INT`/`CTP-RST`），与显示控制器无硬件时钟/总线耦合，且常存在不同屏幕复用同一触控 IC 或无触控屏的场景。 |
| **2D 图形加速 / Blit / Alpha 合成（STM32H7 DMA2D / Chrom-ART）** | **不属于**（独立正交族 `OS_FAMILY_GFX2D = 18u`，见 [designs/gfx2d.md](gfx2d.md)） | **关键拍板**：DMA2D 是内存到内存异步加速引擎，可用于无屏离线图像格式转换/缩放/摄像头 ISP，也可跨多块屏幕（LTDC + SPI LCD）共用；而 SPI LCD 或低端 MCU 可能无 DMA2D。将其强塞进 `OS_FAMILY_DISPLAY` 会破坏芯片无关性与单一职责，两者通过零依赖共享表面契约 `<nuttx/typed/surface.h>`（`os_surface`）无缝协作。 |
| **NuttX 遗留 `/dev/fb0`（`fb_register`）** | **核心零耦合**；仅按需提供可选独立薄桥 | `OS_FAMILY_DISPLAY` 核心 100% 纯强类型 API（严禁 `#include <nuttx/video/fb.h>`）。若未来确需对接未改造的上游 NuttX `fb` 应用，可仿照 `os_netdev_bridge` 在 `drivers/typed/display/display_fb_bridge.c` 提供默认关闭的可选薄桥，不污染核心族层，不新增上游核心改动。 |
| **面板复位（`LCD_RST`）与背光（`BL_CTR`）** | **复用既有 `IGpioNode` / `IPwmChannelNode`** | 通过 `DisplayBacklight` 可辨识联合与 `CRefNode` 引用板级 GPIO（`PH5`）或 PWM 通道（`PB0` / `TIM3_CH3`），LTDC 与 SPI LCD 驱动**零重复编写 GPIO/TIM 寄存器操作**，且由内核族层统一编排防白屏闪烁的上下电时序。 |

### 1.2 总体分层架构

```mermaid
flowchart TB
  subgraph App["应用与图形栈（完全芯片/控制器无关）"]
    CSApp["C# NativeAOT / Avalonia / Skia\n(Devices.g.cs -> os_display_open_path + MapCpu)"]
    CApp["C 应用 / LVGL v9 Direct Mode / typed_display_test\n(OS_ALIAS_DISPLAY -> os_display_open)"]
  end

  subgraph Core["内核强类型显示族：OS_FAMILY_DISPLAY = 17u (<nuttx/typed/display.h>)"]
    API["公开强类型 API（零 void* / 零 HAL 泄漏）\nopen/close/abort · get_info/get_state · set_power/set_brightness\nfb_alloc/fb_free/fb_wrap/fb_in_use · present · wait_vsync\n(共享 <nuttx/typed/surface.h>: os_surface_map_cpu/unmap_cpu)"]
    SM["统一翻页、写域所有权与电源编排内核\n3槽软件邮箱 · 双行带自动写域状态机(CLEAN/CPU_DIRTY/HW_DIRTY/MIXED) · 背光/复位安全时序"]
    API --> SM
  end

  subgraph Mem["OS 多内存域管理器 (<nuttx/typed/dma.h>) + 路径 B SDRAM"]
    WIN["表 1：/memory-windows\nos_dma_resolve_range + os_dma_sync_range"]
    HEAP["表 2：独立堆链表\nos_dma_alloc(master, OS_DMA_ALLOC_LARGE): EXTERNAL_BULK -> ONCHIP_FAST"]
  end

  subgraph Backends["异构后端（均通过零 void* os_display_backend 接入）"]
    LTDC["STM32H7 LTDC 驱动 (Stage 30)\n24-bit RGB888 · AXI 64B Burst (INI6 QoS=15)\nHAL_LTDC_ConfigLayer_NoReload + CFBLR + VBR/RRIE/LIE/ER"]
    SPILCD["外部 SPI LCD 器件包 (Stage 40, Phase 2)\n如 ST7789/ILI9341 (OS_DMA_MASTER_CPU + ISpiBus)\n零芯片类型依赖"]
  end

  subgraph Aux["复用正交外设族（单一 backlight_dev + reset_gpio_dev）"]
    PWM["OS_FAMILY_PWM\nbl0 (PB0 / TIM3_CH3)"]
    GPIO["OS_FAMILY_GPIO\nlcd_rst (PH5) / 或开关背光"]
  end

  CSApp --> API
  CApp --> API
  SM --> WIN
  SM --> HEAP
  SM --> LTDC
  SM --> SPILCD
  SM -.->|"CRefNode"| PWM
  SM -.->|"CRefNode"| GPIO
```

### 1.3 资源树与 CSConfig 优先六条铁律落位检查

| 铁律编号 | 本设计中的强制落位措施 |
| --- | --- |
| **1. 资源树只放物理事实** | `board.dtb` 仅描述 LTDC 寄存器基址、28 根 AF14 引脚、IRQ、`PLL3R` 核时钟与完整物理面板规格 `RgbPanel`；绝不写入帧缓冲物理地址或静态切分 SDRAM。 |
| **2. 软件可调参数进 `CSConfig.cs`** | 所有软件可调参数（如一期 `CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS`，默认 `16`，语义为**全帧清理合并阈值**——传入超过该数量的合法脏矩形时绝不拒收，自动合并为 1 次全帧 Clean，杜绝人为硬顶；二期可选 `CONFIG_OS_DISPLAY_FB_BRIDGE`）一律声明于 `nuttx/drivers/typed/display/CSConfig.cs`，零孤儿 `OS_CFG_*` 宏。 |
| **3. 严禁驱动 `.c` 静态 `g_*[MAX_N]` 池** | 族层采用侵入式设备注册表 `g_display_reg` + CSConfig 精确生成的 `dev_pool`；底层 `stm32h7_ltdc_driver` 使用 `OS_DRIVER_WITH_PRIV(stm32h7_ltdc_driver, struct stm32h7_ltdc_driver_config, stm32h7_ltdc_priv_storage, stm32h7_ltdc_probe)`（`dev->drv_priv` 指向 `g_os_drv_priv_stm32h7_ltdc_driver[EXACT_N]`），零未用槽位 `.bss` 浪费，100% 守护 Gate 1 单固件多板。 |
| **4. 链接产物与构建期精确推导** | `Stm32H7Pll3Solver` 自动跨主板与衍生板联合求解 `(Pll3M, Pll3N, Pll3R)`；`DisplayFamily.ValidateBoard()` → `DisplayFamily.ValidateDisplayBandwidth()`（`DisplayFamily.cs`）自动发现同板 SDRAM 执行 `OSCFG_DISPLAY_BANDWIDTH` 带宽校验；LTDC 寄存器位宽上限与 28 路 AF14 引脚冲突全部在 Host 构建期拦截。 |
| **5. 瞬态上下文不设静态硬顶** | 帧缓冲由调用方以轻量共享值结构体 `os_surface`（定义于 `<nuttx/typed/surface.h>`，32 位目标 `<= 32 B` / 64 位目标 `<= 40 B`，内建双行带自动写域状态机）持有，帧缓冲个数无人工静态槽位上限；帧缓冲经 `os_dma_alloc(..., OS_DMA_ALLOC_LARGE, ...)` 从独立堆分配，绝不混入 `typed_firmware.c` 静态 `.bss`。 |
| **6. 消除冗余定长字符串槽** | 后端与家族结构不保存冗余定长面板名数组；设备/别名路径直接复用 DTB 节点常量指针，做到零浪费、零截断。 |

---

## 2. 帧缓冲所有权、纯正交 `dma.h` 原语与自动写域缓存状态机

### 2.1 帧缓冲体量与多内存域定位

以 **STM32H743XIH6 Core Board V1.1**（512 KB AXI SRAM + 32 MB 32-bit `IS42S32800J-7BLI` SDRAM @ `FMC_SDRAM2 0xD0000000`）为例，典型面板单帧与多缓冲内存占用如下：

| 面板规格 | 像素格式 | 字节/像素 | 行步长（64B 对齐） | 单帧体量 | 双缓冲体量 | 三缓冲体量 | 自动落位域（`OS_DMA_ALLOC_LARGE`） |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 320×240 (QVGA) | `RGB565` | 2 B | 640 B | 150 KB | 300 KB | 450 KB | `EXTERNAL_BULK`（无 SDRAM 板自动回退 `ONCHIP_FAST`） |
| 480×272 (4.3") | `RGB565` | 2 B | 960 B | 255 KB | 510 KB | 765 KB | `EXTERNAL_BULK`（`sdram_heap`） |
| 480×272 (4.3") | `RGB888` | 3 B | 1,472 B | 391 KB | 782 KB | 1.15 MB | `EXTERNAL_BULK`（`sdram_heap`） |
| 800×480 (5"/7") | `RGB565` | 2 B | 1,600 B | 750 KB | 1.46 MB | 2.20 MB | `EXTERNAL_BULK`（`sdram_heap`） |
| 800×480 (5"/7") | `RGB888` | 3 B | 2,432 B | 1.11 MB | 2.23 MB | 3.34 MB | `EXTERNAL_BULK`（`sdram_heap`） |
| 1024×600 (7") | `RGB565` | 2 B | 2,048 B | 1.17 MB | 2.34 MB | 3.52 MB | `EXTERNAL_BULK`（`sdram_heap`） |
| **1024×600 (`WKS70WSV078-WCT`)** | **`RGB888`** | **3 B** | **3,072 B** | **1.76 MB** | **3.52 MB** | **5.27 MB** | **`EXTERNAL_BULK`（`sdram_heap`）** |
| 1024×600 (7") | `XRGB8888` | 4 B | 4,096 B | 2.34 MB | 4.69 MB | 7.03 MB | `EXTERNAL_BULK`（`sdram_heap`） |

> **关键结论**：480×272 以上或真彩 RGB888 多缓冲在 **1 MB ~ 7 MB** 量级，必须落在 **Path B 运行期移交的片外 32-bit `sdram_heap`** 中，严禁在 `typed_firmware.c` 静态池或 `KRN_HEAP`（片上 AXI SRAM）中硬塞大帧缓冲。

### 2.2 `STM32H7_LTDC_MASTER_ID = 10u` 硬件可达性矩阵

在 STM32H7 既有 DMA 主控编号体系（`1=CPU, 2=DMA1, 3=DMA2, 4=BDMA, 5=MDMA, 6=SDMMC1, 7=SDMMC2, 8=ETH, 9=USB1`）后，按序分配：
- **`STM32H7_LTDC_MASTER_ID = 10u`**（一期 LTDC AXI 读主控）；
- **`STM32H7_DMA2D_MASTER_ID = 11u`**（二期 DMA2D 预留编号，一期不实现驱动）。

依据 STM32H743 参考手册（RM0433 Bus Matrix），LTDC 作为 D1 域 AXI 总线主控的物理可达性如下：

| 内存窗口（`/memory-windows`） | 物理基址 | LTDC 可达（`1ULL << 10`） | 备注 |
| --- | --- | --- | --- |
| `FMC_SDRAM2`（V1.1 主板 32 MB） | `0xD0000000` | **是**（主力推荐） | 32-bit 总线 @ 100 MHz，~250–300 MB/s 持续读带宽 |
| `FMC_SDRAM1`（衍生板可选） | `0xC0000000` | **是** | 复用相同 `FmcSdram` 驱动 |
| `AXI_SRAM`（512 KB on H743） | `0x24000000` | **是** | 适合无 SDRAM 小屏或超高速单帧缓存 |
| `FLASH` / `QUADSPI` / `OCTOSPI1/2` | `0x08000000` / `0x90000000` | **是（只读）** | 可零拷贝扫描静态只读开机 Logo（`os_surface_wrap_ro()`） |
| `D2_SRAM12` / `D2_SRAM3`（256 KB + 32 KB on H743） | `0x30000000` / `0x30040000` | **是**（次选） | 经 D1→D2 AXI/AHB 桥可达，按 MPU R6/R14 1:1 拆分 |
| `ITCM` / `DTCM` | `0x00000000` / `0x20000000` | **否（`0`）** | 仅 CPU/MDMA 可达，传入 LTDC 必返 `OS_DMA_UNREACHABLE` |

### 2.3 纯正交、域无关的 `<nuttx/typed/dma.h>` 升级（Delete-First 唯一分配入口）

遵循“零向后兼容、先删除”铁律，不在 `dma.h` 中叠加平行的 `os_dma_alloc_preferred` 兼容包装函数，也不向应用 API 暴露 `"sdram_heap"` 这类板级字符串；而是直接把 `<nuttx/typed/dma.h>` 提炼为**三项干净正交的通用原语**（全仓既有 `os_dma_alloc` 仅 ~5 处调用，一步同步升级）：

```c
/* <nuttx/typed/dma.h> 纯正交通用原语（100% 芯片无关，Host ASan 安全） */

/* master_id == 0 表示仅要求 CPU 可读写（跳过 DMA master_mask 过滤，仍严格遵守分配策略） */
#define OS_DMA_MASTER_CPU UINT8_C(0)

/* 与 os_dma_heap_desc.preference 数值一一对应的强类型层级枚举 */
typedef enum os_dma_heap_tier
{
  OS_DMA_HEAP_ONCHIP_FAST      = 0u, /* 片上高速主力堆（如 axi_heap / KRN_HEAP） */
  OS_DMA_HEAP_EXTERNAL_BULK    = 1u, /* 片外大容量堆（如 Path B sdram_heap） */
  OS_DMA_HEAP_ONCHIP_DEDICATED = 2u  /* Post-Link 推导的专有片上小堆（如 D2/D3 SRAM） */
} os_dma_heap_tier;

typedef enum os_dma_alloc_policy
{
  OS_DMA_ALLOC_FAST  = 0u, /* 路由顺序：ONCHIP_FAST(0) -> EXTERNAL_BULK(1) -> ONCHIP_DEDICATED(2) */
  OS_DMA_ALLOC_LARGE = 1u  /* 路由顺序：EXTERNAL_BULK(1) -> ONCHIP_FAST(0) -> ONCHIP_DEDICATED(2) */
} os_dma_alloc_policy;

typedef enum os_dma_sync_op
{
  OS_DMA_SYNC_CLEAN            = 1u,
  OS_DMA_SYNC_INVALIDATE       = 2u,
  OS_DMA_SYNC_CLEAN_INVALIDATE = 3u
} os_dma_sync_op;

/* 统一多域路由分配（全仓唯一入口；同级堆内按 popcount(master_mask) ASC -> largest_free DESC 择优） */
os_result os_dma_alloc(uint8_t master_id,
                       os_dma_alloc_policy policy,
                       size_t bytes,
                       size_t align,
                       uint8_t **out_cpu_addr,
                       uintptr_t *out_dma_addr);

/* 锁安全校验 [cpu_addr, cpu_addr + len) 的窗口权限/主控可达性并换算总线地址 */
os_result os_dma_resolve_range(uint8_t master_id,
                               uintptr_t cpu_addr,
                               size_t len,
                               uint8_t req_access,
                               uintptr_t *out_dma_addr);

/* 窗口校验 + 缓存行对齐 + 平台内存屏障（__DSB() 内置于 cache_ops）+ clean 回退的对称缓存同步 */
os_result os_dma_sync_range(uintptr_t cpu_addr,
                            size_t len,
                            os_dma_sync_op op);
```

**这一抽象的惊艳之处**：
- 硬件直扫后端（LTDC，`backend->dma_master_id = STM32H7_LTDC_MASTER_ID`）与非直扫后端（SPI LCD，`backend->dma_master_id = OS_DMA_MASTER_CPU`）在 `os_display_fb_alloc()` 中执行**完全相同的 1 行代码**：
  ```c
  os_dma_alloc(backend->dma_master_id, OS_DMA_ALLOC_LARGE, size_bytes, eff_align, &cpu, &dma);
  ```
- 有 32 MB SDRAM 的板子（如 STM32H743 Core Board V1.1）自动命中 `EXTERNAL_BULK`（`sdram_heap`），**绝不抽干 512 KB `KRN_HEAP`**；无 SDRAM 的小屏板自动无缝回退 `ONCHIP_FAST`（`axi_heap`）；
- 应用层完全不需要知道堆名（彻底删除 `heap_name` 参数！）；若极少数高级应用确需指定自定义可写内存堆，自行调用 `os_dma_alloc_from_heap()` 后走 `os_display_fb_wrap()`（要求 `OS_MEMORY_ACCESS_RW`）零拷贝导入即可；静态只读 Flash / QSPI / OSPI 开机图则直接经 `<nuttx/typed/surface.h>` 的 `os_surface_wrap_ro()` 零拷贝包装导入；
- `os_dma_sync_range()` 对齐并校验 `/memory-windows` 窗口（对 `OS_CACHE_POLICY_NONE` 如 ITCM/DTCM 自动空操作，对仅提供 `clean_invalidate` 的平台自动回退，并在 `cache_ops` 内完成架构内存屏障），让芯片无关的 `display_{core,commit,fb}.c` 彻底**零 `#ifdef __ARM_ARCH` 与零 `__DSB()`**！

### 2.4 自动写域所有权（`+0 B` RAM）：彻底消灭 `NO_CACHE_CLEAN` 人为陷阱

如果向应用暴露 `OS_DISPLAY_PRESENT_NO_CACHE_CLEAN` 布尔标志，无异于把 Cortex-M7 D-Cache 一致性（包括写回脏行 eviction 踩踏 DMA2D 输出这种极其隐蔽的硅级故障）甩锅给每一位上层 C/C# 开发者。

**第一性原理重构（已统一至 `<nuttx/typed/surface.h>`，详见 [designs/gfx2d.md](gfx2d.md) §2）**：像素数据永远只有两个可能的写者——**CPU** 或 **硬件总线主控（`OS_FAMILY_GFX2D` / `DCMI` 等）**。共享值对象 `os_surface`（`<= 32 B` on 32-bit / `<= 40 B` on 64-bit，无单一主控 `_dma_addr` 残留）内建不相交双行带自动写域状态机（`[_cpu_dirty_y0, _cpu_dirty_y1)` 与 `[_hw_dirty_y0, _hw_dirty_y1)`，`_cpu_band_croppable` 及 `_map_state`），并将 `_addr` 设为私有字段，强制所有 CPU 像素写入经由自包含的 `os_surface_map_cpu()` / `os_surface_map_cpu_rect()` / `os_surface_map_cpu_ro()` / `os_surface_unmap_cpu()` 门禁（不依赖 `os_display` 句柄，无头板离线 `OS_FAMILY_GFX2D` 同样完全自包含）：

- **`os_surface_domain_get(s) ∈ { CLEAN (0), CPU_DIRTY (1), HW_DIRTY (2), MIXED (3) }`**
- **`_map_state ∈ { NONE (0), RW (1), RO (2) }`**

#### 全场景自动缓存一致性状态迁移表（零手工标志，零冗余 Clean，零错漏）

| 场景 / 操作 | 前置状态 `(domain, _map_state)` | 框架自动执行的硬件同步动作 | 迁移后状态 | 工程价值 |
| --- | --- | --- | --- | --- |
| **`os_display_fb_alloc()`** | — | `os_dma_alloc` 归零并刷出 | `(CLEAN, NONE)` | 初始即纯净，DMA2D 可直接开写 |
| **`os_display_fb_wrap()`** | — | 仅校验 `RW` 窗口与对齐（惰性 `CPU_DIRTY`, `croppable=false`） | `(CPU_DIRTY, NONE)` | 保守初态：外部传入缓冲可能已被 CPU 写过，首次提交必 Clean 不丢像素 |
| **纯 CPU 作用域渲染（推荐）**：`os_surface_map_cpu(WRITE_DISCARD)` → 绘制 → `os_surface_unmap_cpu()` → `present(dirty)` | `(CLEAN, NONE)` → `(CPU_DIRTY, RW)` → `(CPU_DIRTY, NONE)` → `present` | `os_surface_map_cpu(WRITE_DISCARD)` 零开销；**`unmap_cpu()` 延迟清理至 `present()`**，保留脏带 30× 提速；`present()` 仅对 `dirty_rects` 调 `os_dma_sync_range(CLEAN)` | `(CLEAN, NONE)` | 100% 保留脏带加速，零额外开销 |
| **LVGL v9 Direct Mode 持久映射**：初始化调 1 次 `os_surface_map_cpu(WRITE_DISCARD)` 保持映射，每次 `flush_cb` 调 `present(dirty)` | 始终 `(CPU_DIRTY, RW)` | 每次 `present()` 见到 `_map_state == RW` 即安全按 `dirty_rects` 调 `os_dma_sync_range(CLEAN)`，保持 `(CPU_DIRTY, RW)` | `(CPU_DIRTY, RW)` | 零改造成本完美对接 LVGL 持久指针模型 |
| **混合链路 DMA2D → CPU 补画文字**：DMA2D 完结后 CPU 调 `os_surface_map_cpu(READ_WRITE)` | `(HW_DIRTY, NONE)` | `os_surface_map_cpu(READ_WRITE)` 检测到 `HW_DIRTY`，**自动执行 `os_dma_sync_range(INVALIDATE)`** 后返回有效指针（`WRITE_DISCARD` 仅用于整帧覆盖） | `(CPU_DIRTY, RW)` | 彻底杜绝 CPU 读到陈旧 L1 缓存像素 |
| **混合链路 CPU → DMA2D（`OS_FAMILY_GFX2D`）** | `(CPU_DIRTY, RW)` | 立即返回 **`OS_BUSY`** 拦截并发破坏 | 不变 | 编译期之外的强运行期防呆 |
| **混合链路 CPU → DMA2D（已 `os_surface_unmap_cpu`）** | `(CPU_DIRTY, NONE)` | `OS_FAMILY_GFX2D` 启动前**对重叠行带自动执行 `os_dma_sync_range(CLEAN_INVALIDATE)`**，硬件完结并入 `HW_DIRTY` | `(HW_DIRTY, NONE)` | 根除写回缓存脏行 eviction 踩踏硬件输出 |
| **纯硬件链路 DMA2D / DCMI → LTDC**：直接调 `os_display_present()` | `(HW_DIRTY, NONE)` | 检测到 `HW_DIRTY`（`C == ∅` 且 `_map_state != RW`），**自动 0 字节跳过 CPU D-Cache Clean**，直写 `CFBAR + VBR`（< 1 µs） | `(HW_DIRTY, NONE)` | **零标志、零 Clean、零 Invalidate、零缓存污染！** |
| **非直扫后端（SPI LCD）的 `present()`** | 任意 | 忽略硬件直扫优化，交由 `os_spi_transfer()` 自动完成 SPI DMA/Cache 一致性 | 保持一致 | 后端完全正交无耦合 |

#### 脏矩形带状清理与自动合并阈值（无硬上限）

严格遵守 **ADR-005 全可缓存 WBWA 内存铁律**（`FMC_SDRAM2` 保持完整 MPU R11 WBWA 32 B 可缓存，CPU 光栅化速度比 Non-Cacheable 快 **8×–15×**）：
- 当 `present()` 经 `os_surface_clean_cpu_band()` 判定需要 CPU 刷出（`_map_state == RW` 或 CPU 脏带非空）时：
  - 若 `dirty_rects == NULL || dirty_count == 0`：对完整 CPU 脏带（或持久映射整帧）调用 `os_dma_sync_range(..., OS_DMA_SYNC_CLEAN)`；
  - 若 `dirty_rects != NULL && dirty_count > 0`：先校验全部脏矩形边界合法（越界返回 `OS_INVALID_ARGUMENT`）；若 **`_cpu_band_croppable && dirty_count <= CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS`**（默认 `16`，定义为**全帧合并阈值**），逐一将 `[x, y, w, h]` 映射为连续行带 `[y * stride, (y + h) * stride)` 调用 `os_dma_sync_range(..., OS_DMA_SYNC_CLEAN)`；若超出阈值或 `!_cpu_band_croppable`（如 `wrap_rw()` / `map_cpu_rect()` 合并带），绝不拒收，自动清理完整 CPU 脏带；
  - 对 1024×600 RGB888（1.76 MB）：全帧 Clean 约 ~2.0 ms，而典型 100×80 状态栏/按钮局部脏带（~24 KB）骤降至 **< 40 µs**（提速 **50×**）；
  - 刷出完成后，若 `_map_state != RW`，清空 CPU 脏带并置 `_cpu_band_croppable = false`（保持硬件脏带 `H` 不变）。

### 2.5 LTDC AXI 64 字节突发对齐与 `CFBLR` 硬件铁律

STM32H7 LTDC 内部 64×64-bit 行 FIFO 通过 D1 AXI 主口发起 **64 字节突发读（INCR8 × 64-bit / INCR16 × 32-bit）**：
- `info.fb_align_bytes = 64u`（芯片驱动声明）；族层取 `eff_align = max(os_dma_cache_line_bytes(), 64u) = 64u`；
- 帧缓冲基址（`os_display_present()` 在线程态经 `os_dma_resolve_range()` 解析并存入 3 槽内部邮箱的 `dma_addr`）与行步长 `stride_bytes` 均为 **64 字节整数倍**，消除跨 64 B 突发边界的拆分事务，最大化 SDRAM 行命中率并防止 FIFO Underrun；
- **STM32H7 RM0433 §33.7.15 `LxCFBLR` 必守硬件公式**（切忌漏掉 `+ 7`！）：

$$\text{CFBP} = \text{stride\_bytes}, \qquad \text{CFBLL} = (\text{width} \times \text{bpp}) + 7$$

$$\text{LxCFBLR} = (\text{CFBP} \ll 16) \mid \text{CFBLL}, \qquad \text{LxCFBLNR} = \text{height}$$

> 若漏加 `+ 7`（RM0433 §33.7.15 硬性规定），LTDC 行末最后 1–7 字节可能无法弹出 FIFO，导致每行右侧出现错位/黑边或随机 FIFO Underrun！

---

## 3. 无撕裂翻页状态机、3 槽邮箱并发模型与总线带宽预算

### 3.1 为何选用 `RRIE`（重载完成中断）+ `LIE`（行中断）而非朴素 VSYNC 轮询

STM32H7 LTDC 的图层地址寄存器 `LxCFBAR` 具有**双缓冲影子机制**：CPU 写入的新 `LxCFBAR` 不会立刻生效，直到向 `LTDC->SRCR` 写入 `LTDC_SRCR_VBR`（Vertical Blanking Reload），硬件会在**下一个垂直消隐期开始时**原子将影子寄存器拷贝至工作寄存器，并在拷贝完成瞬间置位 **`LTDC_ISR_RRIF`**（触发 `LTDC_IRQn`）。

| 机制 | 工作方式 | 关键缺陷 / 工程优势 |
| --- | --- | --- |
| 朴素 `VSYNC` 轮询或仅 `LIE` 翻页 | 等到 VSYNC 后改地址并立即返回上一缓冲 | 若提交略晚错过重载窗，硬件仍在扫描旧 `d->layers[0].front`，CPU 立即覆写导致**严重画面撕裂与半帧花屏**。 |
| **`LIE`（首垂直前肩行）+ `RRIE`（硬件重载完成）双中断协同**（本规范采用） | `LIPCR = AAH + 1 = AVBP + height + 1`（首个垂直前肩 VFP 行触发 `LIE` 通知 `wait_vsync` 与 `EV_VSYNC`）；`present()` 写 `LxCFBAR` + `SRCR = VBR` 并等待 `RRIF` 硬件确权。 | **硬件级零撕裂保证**：`RRIF` 是硅片级证明——仅当 `RRIF` 触发后，`d->layers[i].pending` 才正式接管扫描，旧 `d->layers[i].front` 才 100% 脱离 LTDC 读总线、可安全交还 CPU 重绘！ |

### 3.2 翻页与生命周期状态机（3 槽软件邮箱：根除 `CFBAR`/`VBR`/`RRIF` 竞态）

**核心硬件并发铁律（禁止在 `VBR` 已武装期间覆写 `LxCFBAR`）**：一旦软件置位 `SRCR = VBR`，硬件可能在任意像素周期进入垂直消隐并触发 `RRIF`；若在 `VBR` 武装期间直接覆写 `LxCFBAR`，将与 `RRIF` 产生无法分辨“硬件到底重载了旧地址还是新地址”的致命竞态。因此族层按图层维护 **`d->layers[i].{front, pending, queued, stage}`**（`display_storage.h:45-51`，单层 `present()` 操作 `d->layers[0]`；其中 3 槽运行时邮箱均在 `priv->sync.session.lock` 下原子维护，线程态 `stage` 严格由 `priv->op_lock` 保护）：
- **`d->layers[i].front`**：当前正在被硬件扫描输出的前缓冲槽（`op == OS_DISPLAY_SLOT_ENABLE` 或 `NONE`）；
- **`d->layers[i].pending`**：已写入硬件影子寄存器且 `VBR` 已武装的在途缓冲槽（`d->pending_active == true`，**武装期间严禁改写硬件影子寄存器**）；
- **`d->layers[i].queued`**：仅保存在软件内存中的下一帧待排队槽（`d->queued_active == true`，供 `ASYNC` Mailbox 覆写或 `OFF` 态预装）；
- **`d->layers[i].stage`**：线程态提交暂存槽（严格由 `priv->op_lock` 保护，供校验、写域同步与 `set_power(ON)` 失败回滚，零栈数组分配）。

```mermaid
stateDiagram-v2
  [*] --> OFF : probe() 完成（时钟与背光关闭）
  OFF --> SCANNING : set_power(ON) -> 无首帧扫纯黑背景；有首帧开 Layer1 / 等N帧 / 亮背光
  SCANNING --> FLIP_PENDING : present(fb_next) -> 自动写域同步 -> layers[i].pending=stage -> submit_layers(VBR)
  FLIP_PENDING --> FLIP_PENDING : ASYNC 且 pending_active -> 仅替换软件槽 layers[i].queued (present_drops++)
  FLIP_PENDING --> FLIP_PENDING : RRIF 且 queued_active -> front=pending; pending=queued; queued=NONE; submit_layers(VBR)
  FLIP_PENDING --> SCANNING : RRIF 且 !queued_active -> front=pending; pending=NONE; 唤醒 reload_waiters
  SCANNING --> QUIESCING : set_power(OFF) 或 close(deadline)
  FLIP_PENDING --> QUIESCING : set_power(OFF) 或 close(deadline) -> 清空 layers[i].queued 并排空/静默
  QUIESCING --> OFF : 灭背光 -> ltdc_disable_all_layers_noreload + HAL_LTDC_Reload(VBR) 等消隐 -> __HAL_LTDC_DISABLE + __DSB() + 100us -> 关钟
  SCANNING --> FAULT : TERRIF (总线致命传输错)
  FLIP_PENDING --> FAULT : TERRIF (总线致命传输错)
  FAULT --> QUIESCING : close(deadline) 或 set_power(OFF)
```

#### 精确语义与 3 槽缓冲占用诚实账本

1. **格式/步长锁存规则（Phase 1 简洁铁律）**：
   - 面板扫描像素格式与 `stride_bytes` 在首次启用图层（`start_scanout` 或 `power == ON` 后首次 `present()`）时锁存；
   - **`power != OFF` 期间，若 `os_display_present()` 传入的 `fb` 与当前锁存的 `format`、`width`、`height` 或 `stride_bytes` 不一致，立即确定性返回 `OS_CONFIG_CONFLICT`**（切换像素格式/步长须先 `set_power(OFF)` 再重新预装与点亮，一期不做运行期重配图层像素格式）。
   - 当 `os_display_set_power(ON)` 在尚未预装首帧（`initial_fb == NULL`）时调用：硬件开启 `LTDCEN = 1` 但保持 `Layer1.LEN = 0`，此时屏幕稳定输出内部默认消隐背景色（`default_bg_rgb888`，默认纯黑防花屏）；直到应用调用首次 `present(fb)` 时才锁存格式、配置 `CFBLR/CFBAR` 并使能 `Layer1.LEN = 1` + `VBR`。

2. **双缓冲同步模式（`mode = OS_DISPLAY_PRESENT_SYNC`）**：
   - 应用持有 2 块缓冲 `fb[0]`、`fb[1]`；
   - `os_display_present(disp, &fb[back], dirty, n, OS_DISPLAY_PRESENT_SYNC, deadline)`（内部委托 `os_display_commit()` 操作 `layer_index = 0`）：
     1. 获取 `priv->op_lock`（`os_typed_pi_lock`），校验句柄与 `fb` 合法性并写入 `d->layers[0].stage`；若 `power == OFF`（`!disp_scanout_active_locked()`），同步完成必要的 CPU 写域 Clean 后登记至 `d->layers[0].queued`（`OS_DISPLAY_SLOT_ENABLE` 预装槽）并立即返回 `OS_OK`；
     2. 按 §2.4 写域状态机在 **`priv->sync.session.lock` 之外**（仍持 `priv->op_lock`）执行脏带 `os_dma_sync_range(..., OS_DMA_SYNC_CLEAN)`（若为未映射的 `HW_DIRTY` 自动跳过！）并初始化栈上侵入式 `display_seq_waiter sync_waiter`；
     3. 持短自旋锁 `priv->sync.session.lock`：若 `d->pending_active || d->queued_active` 返回 `OS_BUSY`；否则记录 `target_seq = d->reload_seq + 1u`、将 `d->layers[i].stage` 转入 `d->layers[i].pending`（置 `d->pending_active = true`）、调用 `backend->ops->submit_layers(d->hw, d->submit_buf, k)`（经 `HAL_LTDC_ConfigLayer_NoReload` 写影子寄存器并触发 `HAL_LTDC_Reload(LTDC_RELOAD_VERTICAL_BLANKING)`）、将 `&sync_waiter.base` 挂入 `priv->reload_waiters`（`os_typed_wait_queue`），释放 `priv->sync.session.lock`、清空 `d->layers[i].stage` 并释放 `priv->op_lock`；
     4. 调用 `display_wait_linked_seq_waiter(d, &priv->reload_waiters, &sync_waiter, NULL, deadline)` 阻塞等待直至 `d->reload_seq >= target_seq`（或被 `abort()` / `close()` / 总线故障摘除并唤醒）；
     5. `RRIF` 到达时：`os_display_backend_on_reload_done()` 持 `priv->sync.session.lock` 原子将 `d->layers[i].pending` 晋升为 `d->layers[i].front`、清空 `pending` 与 `d->pending_active = false`、递增 `d->reload_seq++` 与 `d->frame_count++`、经 `display_detach_seq_waiters_locked(&priv->reload_waiters, ...)` 摘除已达标等待者，解锁后经 `os_typed_wq_post()` 唤醒；
     6. 返回 `OS_OK`——旧 `d->layers[0].front` 100% 脱离硬件扫描，可立刻安全重绘。
   - **超时 / `abort()` 保护**：提前返回 `OS_TIMEOUT` / `OS_CANCELLED` 时，`d->layers[i].pending` 仍保留在 `priv->sync.session.lock` 保护中直至 `RRIF` 完成（`os_display_fb_in_use()` 返回 `true`，`os_display_fb_free()` 返回 `OS_BUSY`）；依赖每等待者独立的栈上 `display_seq_waiter` 与单调 `target_seq`，迟到 `RRIF` 绝不会误唤醒后续 `present()` / `commit()`。

3. **异步 3 槽邮箱模式（`mode = OS_DISPLAY_PRESENT_ASYNC`）与诚实缓冲账本**：
   - 在 `priv->sync.session.lock` 之外完成写域同步后持 `priv->sync.session.lock`：若 `!d->pending_active` 直接将 `stage` 转入 `d->layers[i].pending` 并武装硬件 `submit_layers()`；若 `d->pending_active` **严禁触碰硬件影子寄存器**，仅将 `stage` 写入软件槽 `d->layers[i].queued` 并置 `d->queued_active = true`（覆写非空旧 `queued` 时饱和累加 `d->present_drops++`），立即返回 `OS_OK`；
   - `RRIF` ISR 原子晋升 `d->layers[i].pending -> front`、`d->pending_active = false`、`d->reload_seq++`、`d->frame_count++`；若此时 `d->queued_active` 为真，当场将全部非空 `d->layers[i].queued` 晋升至 `d->layers[i].pending`（清 `queued` 与 `queued_active`）并调用 `submit_layers()` 武装下一帧 `VBR`；
   - **诚实的缓冲占用账本（重要！）**：因为 `d->layers[i].front`（扫描中）+ `d->layers[i].pending`（硬件已武装）+ `d->layers[i].queued`（软件排队中）在 `RRIF` 到达前最多可**同时占用 3 块缓冲**：
     - **3 缓冲配置**：下一次绘制前通过 **`os_display_fb_in_use(disp, &fb[i])`** 挑选空闲槽；若 3 块全在途，等待一次 `os_display_wait_vsync()` 或 `OS_DISPLAY_EV_RELOAD_DONE` 即可释放旧 `d->layers[i].front`；
     - **4 缓冲配置**（渲染帧率持续高于 60 Hz 且追求完全无等待 Mailbox 覆盖时）：1 扫描 + 1 硬件待重载 + 1 软件排队 + 1 当前渲染，永远至少有 1 块缓冲立即可写！

4. **并发锁纪律、`abort()` 与 `close(deadline)` 安全停机铁律**：
   - **锁分级（`display_internal.h:31-39`）**：`priv->op_lock`（`os_typed_pi_lock`，位于 `d->sync_storage` 内的 `display_sync_priv`）串行化电源/提交/配置、线程态 `d->layers[i].stage` 与 `close()` 排空；`priv->sync.session.lock`（`spinlock_t`，位于 `os_typed_dev_sync`）仅保护各层 `d->layers[i].{front, pending, queued}`、会话状态与 `abort_seq`、`reload_seq`/`vsync_seq`、`priv->reload_waiters`/`priv->vsync_waiters`（`os_typed_wait_queue`）、统计计数器及 `listener`（临界区 < 2 µs，绝不持自旋锁做 D-Cache 同步或阻塞等待）；
   - **`os_display_abort(disp)`**：持 `priv->sync.session.lock` 递增 `priv->sync.session.abort_seq++` 并经 `display_detach_all_seq_waiters_locked(priv, OS_CANCELLED)` 摘除 `priv->reload_waiters` 与 `priv->vsync_waiters` 上的全部在途等待者，解锁后经 `os_typed_wq_post()` 唤醒，使其有界返回 `OS_CANCELLED`；
   - **`os_display_close(disp, deadline)`（覆盖 `ON` / `STANDBY` / `FAULT` 全态安全停机红线）**：
     1. 经 `os_typed_reg_begin_close()` 阻断新提交，摘除并唤醒 `priv->reload_waiters` / `priv->vsync_waiters`，等待会话在途操作排空（`os_typed_session_wait_quiesce()`），随后获取 `priv->op_lock` 并在 `priv->sync.session.lock` 下清空所有 `d->layers[i].queued`；
     2. 无论处于 `ON`、`STANDBY` 还是 `FAULT`，统一执行确定性静默关机序列（`stm32h7_ltdc.c:192, 674-768`）：**先灭背光** → 在 `stm32h7_ltdc_stop_scanout()` 持 `st->lock` 判定优雅停扫条件 `should_vbr_stop`（`LTDCEN` 已开、`(layer_enabled_mask | pending_layer_mask)` 非零或 `SRCR.VBR` 挂起且 `deadline` 未过期）→ 若满足优雅停扫：`__HAL_LTDC_DISABLE_IT(&st->hltdc, LTDC_IT_ALL)` + `__DSB()` + `__HAL_LTDC_CLEAR_FLAG(&st->hltdc, LTDC_FLAG_ALL)` → 调用 **`ltdc_disable_all_layers_noreload(st)`** 对全部图层（`LTDC_LAYER_1 .. MAX_LAYER - 1`）执行整寄存器非 RMW **`WRITE_REG(LTDC_LAYER(&st->hltdc, hal_layer)->CR, 0u)`**（严禁对 RM0433 影子寄存器执行 `CR &= ~LEN` RMW！）→ **`HAL_LTDC_Reload(&st->hltdc, LTDC_RELOAD_VERTICAL_BLANKING)`**（自动使能 `LTDC_IT_RR` 并置位 `VBR`）+ `__DSB()` → 锁外在 `deadline` 内于 `st->stop_reload_sem` 等待 1 次 `RRIF`（最多 1 帧 ~16.7 ms）确认 LTDC AXI 读事务自然停歇 → 随后 `os_device_irq_disable(st->dev)` 并持 `st->lock` 再次 `__HAL_LTDC_DISABLE_IT(&st->hltdc, LTDC_IT_ALL)`；若未走优雅 VBR（超时、`OS_DEADLINE_IMMEDIATE` 或本就处于 `FAULT` 态），补调 `ltdc_disable_all_layers_noreload(st)` + **`__HAL_LTDC_RELOAD_IMMEDIATE_CONFIG(&st->hltdc)`** → 统一执行 **`__HAL_LTDC_DISABLE(&st->hltdc)`** + `__DSB()` → 锁外 `up_udelay(STM32H7_LTDC_AXI_DRAIN_US)`（`100 us` 待 AXI 在途 64 B 读突发排空）→ 清全中断标志 `__HAL_LTDC_CLEAR_FLAG(&st->hltdc, LTDC_FLAG_ALL)`、复位驱动状态并调用 `os_device_clock_disable(st->dev)` 关闭 APB3 LTDC 时钟；
     3. 成对关闭 `os_display_open()` 打开的 `CRefNode` 背光与复位句柄（按 `backlight_dev->family` 调 `os_pwm_close` / `os_gpio_close`），清空 `d->layers[i].{front, pending, queued, stage}` 并 `os_typed_session_finish_close()` 递增句柄代际号回收会话。
     - **保证**：`os_display_close()` 返回后，紧接着调用 `os_display_fb_free()` 或 `os_dma_unregister_heap("sdram_heap")` 绝对安全，LTDC 永不踩踏已释放 SDRAM！

### 3.3 `FUIF`（FIFO Underrun）与 `TERRIF`（Transfer Error）故障处理

STM32H7 LTDC 拥有独立错误中断线 **`LTDC_ER_IRQn = 89`**（常规事件线 **`LTDC_IRQn = 88`**）：
- **FIFO Underrun（`LTDC_ISR_FUIF`）**：因 AXI/SDRAM 瞬时带宽拥堵导致像素 FIFO 抽空。ISR 清除 `LTDC_ICR_CFUIF`，原子累加 `underrun_count`，并通过侵入式监听器投递 `OS_DISPLAY_EV_UNDERRUN`（**帧级限流**：触发后屏蔽 `FUIE` 直至下一 `LIE` 恢复，防止 Underrun 中断风暴锁死 CPU！）；
- **Transfer Error（`LTDC_ISR_TERRIF`）**：AXI 读总线返回 SLVERR/DECERR（通常因非法地址或 MPU 越界）。ISR 清除 `LTDC_ICR_CTERRIF`，累加 `tx_error_count`，进入 `FAULT` 态并投递 `OS_DISPLAY_EV_ERROR`。

### 3.4 STM32H7 AXI 总线 QoS 与 32-bit vs 16-bit SDRAM 带宽预算

计算公式（以有效行期实时突发需求为关键瓶颈，因 LTDC 在消隐期不取像素，而在有效像素期必须以全像素时钟速率连续吞吐）：

$$B_{\text{avg}} = W \times H \times \text{bpp} \times f_{\text{refresh}}, \qquad B_{\text{active}} = f_{\text{PCLK}} \times \text{bpp}$$

**参考平台实算对照表（均按 60 Hz 刷新率，STM32H743 `FMC_SDRAM2` @ 100 MHz 实测有效持续读带宽：32-bit `IS42S32800J-7BLI` ≈ **250–300 MB/s**；对比 16-bit SDRAM ≈ **110–130 MB/s**）**：

| 面板规格 | 典型 $f_{\text{PCLK}}$ | 像素格式 | 平均带宽 $B_{\text{avg}}$ | **有效行期峰值 $B_{\text{active}}$** | 32-bit SDRAM 占比（按 260 MB/s） | 16-bit SDRAM 占比（按 120 MB/s） | 工程判定 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 480×272 | 9.0 MHz | `RGB565` (2B) | 15.7 MB/s | **18.0 MB/s** | 6.9% | 15.0% | 极宽松 |
| 480×272 | 9.0 MHz | `RGB888` (3B) | 23.5 MB/s | **27.0 MB/s** | 10.4% | 22.5% | 极宽松 |
| 800×480 | 33.0 MHz | `RGB565` (2B) | 46.1 MB/s | **66.0 MB/s** | 25.4% | 55.0% | 32-bit 宽松；16-bit 中等 |
| 800×480 | 33.0 MHz | `RGB888` (3B) | 69.1 MB/s | **99.0 MB/s** | 38.1% | **82.5%（高危！）** | 32-bit 稳态零 Underrun；16-bit 并发必抖动 |
| 800×480 | 33.0 MHz | `ARGB8888` (4B) | 92.2 MB/s | **132.0 MB/s** | 50.8% | **110%（必然失败）** | 仅 32-bit SDRAM 可行 |
| 1024×600 | 51.2 MHz | `RGB565` (2B) | 73.7 MB/s | **102.4 MB/s** | 39.4% | **85.3%（高危！）** | 32-bit 稳态零 Underrun |
| **1024×600 (`WKS70WSV078-WCT`)** | **51.2 MHz** | **`RGB888` (3B)** | **110.6 MB/s** | **153.6 MB/s** | **59.1%** | **128%（不可能）** | **32-bit 稳定可行（留 ~41% 裕量给 CPU/DMA）** |
| 1024×600 | 51.2 MHz | `XRGB8888` (4B) | 147.5 MB/s | **204.8 MB/s** | 78.8%（告警） | 171%（不可能） | 仅 32-bit 单层可行，重负载需转 RGB888/565 |

**STM32H7 AXI QoS 调优与 Host 编译期预算守门**：
1. **AXI 互联 QoS（GPV）**：依据 RM0433 与 `stm32h743xx.h`（`INI3` 为 SDMMC1，**`INI6` 为 LTDC**，`INI5` 为 DMA2D），在 `stm32h7_ltdc_probe()` 中显式提升 LTDC 主口读 QoS（**`GPV->AXI_INI6_READ_QOS = 0x0Fu`**），并保持 FMC SDRAM `ReadBurst = ENABLE`、`ReadPipeDelay` 最优，保证 LTDC 行突发优先于 CPU/MDMA 常规 SDRAM 访问，根除 CPU 重度读写 SDRAM 时的偶发 Underrun。
2. **Host CSConfig 编译期带宽守门（`OSCFG_DISPLAY_BANDWIDTH`，自动发现零冗余参数）**：通过 `DisplayFamily.ValidateBoard()` → `DisplayFamily.ValidateDisplayBandwidth()`（`DisplayFamily.cs:303-313`）在板级校验阶段**自动发现**同板实现 `IExternalRamBandwidthProvider` 的外部 SDRAM（如 `FmcSdram`，板子作者无需手填 `sdramRef:`！），读取其真实 `BusWidth` 与 `SdclkHz`，估算保守有效读带宽 $B_{\text{bus}} \approx \text{SdclkHz} \times (\text{BusWidth} / 8) \times 0.65$：
   - 若 $B_{\text{active}} / B_{\text{bus}} > 0.90$（例如在 16-bit SDRAM 板上错配 1024×600 RGB888）：**编译期直接报错 `OSCFG_DISPLAY_BANDWIDTH` 阻断构建**；
   - 若 $0.75 < B_{\text{active}} / B_{\text{bus}} \le 0.90$：输出编译期警告提示建议降低像素格式、刷新率或切换 32-bit SDRAM。

---

## 4. 单层一期 vs 多层二期演进与异构控制器统一模型

### 4.1 Single-Layer-First vs Dual-Layer-Day-1 对比拍板

STM32H7 LTDC 硬件支持 2 个独立混合图层（Layer 1 + Layer 2，含窗口裁剪、常值/像素 Alpha、色键与 CLUT）。对比两种交付范围：

| 维度 | 一期全屏单层（Single-Layer MVP） | 一期直接双层（Dual-Layer Day-1） |
| --- | --- | --- |
| **覆盖场景** | 100% 覆盖 LVGL、Avalonia/Skia、C# NativeAOT 全屏渲染与工业 HMI 主流需求 | 仅额外覆盖极少数硬件 OSD 叠层 / 摄像头直通叠加场景 |
| **SDRAM 带宽压力** | 单层 1× 读带宽（1024×600 RGB888 仅占 59%） | 双全屏图层读带宽直接翻倍（> 118% 击穿 SDRAM 上限），极易引发 Underrun |
| **API 与状态机复杂度** | 单一主层 3 槽邮箱状态机，极简清晰、Host 单测 100% 全覆盖 | 需同时处理多图层原子提交事务、图层间 Z-order 与独立电源门控，代码量膨胀 2.5× |

**Delete-First 拍板**：
- **Phase 1（核心 MVP）**：实现**全屏单层扫描（Layer 1）** + 内部默认消隐背景色（`LTDC_BCCR`）+ 完整像素格式支持（`RGB565`、`RGB888`、`XRGB8888`、`ARGB8888`）；
- **Phase 2 硬件多层叠加（已落地，见 [designs/display-overlay.md](display-overlay.md)）**：
  - `os_display_info.max_layers`（STM32H7 `Ltdc.MaxLayers` 默认为 `2`，单层 SPI LCD 为 `1`，上限由 `OS_DISPLAY_MAX_LAYERS_ABI` 约束）与 `OS_DISPLAY_CAP_OVERLAY` / `OS_DISPLAY_CAP_COLOR_KEY` 已全面启用；
  - `<nuttx/typed/display.h>` 已以零破坏增量方式引入声明式原子多图层提交接口 `os_display_commit()`（配套 `os_display_layer_cfg`、`os_display_blend_mode` 与 `os_display_state.active_layers_mask`），原有 `os_display_present()` 直接委托 `os_display_commit()` 操作主层 `layer_index = 0`（保持 100% 源码兼容）；
  - 后端契约 `<nuttx/typed/backend/display.h>` 已按 Delete-First 收敛为多图层 `start_scanout` / `validate_layer` / `submit_layers`，STM32H7 LTDC 驱动全面采用 `HAL_LTDC_ConfigLayer_NoReload` + 硬件色键 + 原子 `HAL_LTDC_Reload` 并新增 `ARGB1555` / `ARGB4444` 像素格式支持，真机验证命令 `display_test overlay` 见 `apps/testing/typed_display_test/typed_display_test_main.c`。

### 4.2 异构控制器无缝统一：`LCD2` SPI LCD（ST7789 / ILI9341）接入推演

**STM32H743XIH6 Core Board V1.1** 板载 `LCD2`（20-pin FPC：`SPI4` `PE2/PE4/PE5/PE6` + `LCD_DC = PC3` + 与 `LCD1` 共享 `LCD_RST = PH5` / `BL_CTR = PB0`），验证 `OS_FAMILY_DISPLAY` 芯片无关性与控制器无关性：

| 能力维度 | `Ltdc`（RGB888 并口，Stage 30） | `St7789SpiDisplay`（外部 SPI 器件包，Stage 40） |
| --- | --- | --- |
| **所属位置** | `modules/ST/soc/stm32/h7/` | `modules/Sitronix/devices/st7789/`（**零引用任何芯片类型**） |
| **后端 `dma_master_id`** | `STM32H7_LTDC_MASTER_ID` (`10u`) | `OS_DMA_MASTER_CPU` (`0u`) |
| **总线依赖** | 自有 LTDC + 28 根 AF14 引脚 + `PLL3R` | `CRefNode` 引用 `ISpiBus`（`spi4`）+ `IGpioNode`（`LCD_DC`） |
| **复位与背光** | `DisplayBacklight`（单一 `backlight_dev`）+ 可选 `reset_gpio_dev` | 完全相同的统一机制 |
| **`info.caps`** | `VSYNC \| DIRTY_RECT \| BACKLIGHT \| HW_SCANOUT` | `DIRTY_RECT \| BACKLIGHT`（无连续扫描，可选 `TE` 撕裂同步输入） |
| **`fb_alloc`** | 统一 1 行 `os_dma_alloc(backend->dma_master_id, OS_DMA_ALLOC_LARGE, ...)` | 完全相同的 1 行代码（`OS_DMA_MASTER_CPU` 跳过 DMA 掩码过滤） |
| **`present()`** | 自动写域同步 → 3 槽邮箱 `CFBAR + VBR` → `RRIF` 确权 | 遍历 `dirty_rects` 下发 `0x2A/0x2B/0x2C` 经 `os_spi_transfer()` DMA 推送 |
| **共享引脚裁决** | 主板选 `LCD1`；衍生板可无缝切换为 `LCD2` 指向同一 `OS_ALIAS_DISPLAY`（同板同时启用两者时 Host `ResourceKey` 自动报引脚冲突！） | 应用层打开 `OS_ALIAS_DISPLAY`，**业务渲染代码零修改** |

---

## 5. STM32H743 LTDC 自动时钟求解器（`Stm32H7Pll3Solver`）、时序公式与 `RgbPanel` 模型

### 5.1 `Stm32H7Pll3Solver` 自动跨板联合求解（零手算 `Pll3M/N/R`）

STM32H743 / H723 的 LTDC 像素时钟源固定直连 **`PLL3R`**（无独立外部选择复用器）：

$$\text{HSE}\,(25\,\text{MHz}) \xrightarrow{\div \text{PLL3M}} f_{\text{ref3}}\,(1\text{–}16\,\text{MHz}) \xrightarrow{\times \text{PLL3N}} f_{\text{VCO3}}\,(192\text{–}836\,\text{MHz}) \xrightarrow{\div \text{PLL3R}\,(1\text{–}128)} f_{\text{PCLK}}$$

仿照已落地的 `Stm32H7I2cTimingSolver` 与 `Stm32H7FdcanBitTimingSolver`，新增 **`Stm32H7Pll3Solver`**，彻底解放板子作者手算分频：
1. **声明即求解**：当主板 `H743ClockPlan` / `H723ClockPlan` 中省略 `Pll3M / Pll3N / Pll3R`（默认 `0`）时，`Stm32H7ClockPlan.BuildFirmwareObject(firmwareDevices)` 自动收集**主板 + 全部衍生板**上所有 `Ltdc` 的 `Panel`（`PclkMinHz`、`PclkTypHz`、`PclkMaxHz`）以及任何其他 `PLL3` 消费者（如 `UsbSource == Pll3Q`）；
2. **跨板联合求解单一 `VCO3`**：求解器在合规范围内自动搜索一组最优 `(Pll3M, Pll3N)`（以及可选 `Pll3Q`），使得**每块板子的面板**都能找到整数分频 `pll3r_div ∈ [1..128]` 精准落入 `[PclkMinHz, PclkMaxHz]` 且综合误差最小；
3. **跨板不可解立即编译报错**：若某衍生板面板与主板或其他 `PLL3` 消费者无法共用同一 `VCO3`，Host 构建期直接报 `OSCFG_CLOCK_CONFLICT` 并给出精确原因；
4. **手动覆写逃生口**：板子作者仍可在 `H743ClockPlan` 中显式填写 `Pll3M / Pll3N / Pll3R` 作为覆盖，求解器转入纯校验模式。

**求解器对 25 MHz HSE 的主线实测自动解（主板 `ics-stm32h743xi` 独立求解 `VCO3 = 665.625 MHz`，并与衍生板共用同一 `VCO3`，见 [display-overlay.md](display-overlay.md) §4.4 与 [emitter-v3.md](emitter-v3.md) §4.3）**：

| 目标面板（`RgbPanel`） | 目标 $f_{\text{PCLK}}$（范围） | 自动解 `PLL3M` / `PLL3N` | $f_{\text{VCO3}}$ | `PLL3Q`（`UsbSource=Hsi48`） | 各板 DTB `pll3r_div` | 实际 $f_{\text{PCLK}}$ | 实测刷新率 | 误差 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **`Wks70Wsv078Wct`（1024×600）** | **51.2 MHz**（40.8–67.2） | **`8` / `213`** | **665.625 MHz** | `0` | **`13`** | **51.202 MHz**（`51,201,923 Hz`） | **59.995 Hz** | +0.004% |
| `Panel800x480`（800×480） | 33.0 MHz（26.4–46.8） | `8` / `213` | 665.625 MHz | `0`（衍生板共用主板 `VCO3`） | **`20`** | **33.281 MHz** | 59.9 Hz | +0.85% |
| `Panel480x272`（480×272） | 9.0 MHz（5.0–12.0） | `8` / `213` | 665.625 MHz | `0`（衍生板共用主板 `VCO3`） | **`74`** | **8.995 MHz** | 59.2 Hz | -0.06% |

> **注（共用 USB 48 MHz `PLL3Q` 或手动覆写参考）**：当三面板联合求解且开启 `requireUsb48MHz: true`（或板子显式覆写 `Pll3M = 5, Pll3N = 144, Pll3R = 14`）时，求解器/校验路径对应 `VCO3 = 720 MHz`（`PLL3Q = 15` = 48 MHz），三款面板分频分别为 `R = 14 / 22 / 80`（`51.429 / 32.727 / 9.000 MHz`）。

### 5.2 LTDC 寄存器时序公式与 Host 静态边界校验

依据 RM0433 第 33 章，所有时序字段均为面板物理参数（单位：像素周期 / 扫描行），在 Host 构建期与固件 `probe()` 双重校验范围后直接映射至 LTDC 寄存器：

| 寄存器与位域 | 精确计算公式 | STM32H7 硬件位宽上限（存值上限） |
| --- | --- | --- |
| `SSCR.HSW` / `SSCR.VSH` | `hsw - 1` / `vsh - 1` | `1 <= hsw <= 4096`（12-bit） / `1 <= vsh <= 2048`（11-bit） |
| `BPCR.AHBP` / `BPCR.AVBP` | `(hsw + hbp) - 1` / `(vsh + vbp) - 1` | `ahbp <= 4095` / `avbp <= 2047` |
| `AWCR.AAW` / `AWCR.AAH` | `(hsw + hbp + width) - 1` / `(vsh + vbp + height) - 1` | `aaw <= 4095` / `aah <= 2047` |
| `TWCR.TOTALW` / `TWCR.TOTALH` | `(hsw + hbp + width + hfp) - 1` / `(vsh + vbp + height + vfp) - 1` | `totalw <= 4095` / `totalh <= 2047`，且强制 **`vfp >= 1`**（确保 `LIPCR = AAH + 1 = AVBP + height + 1 <= TOTALH` 位于首个垂直前肩 VFP 行内可触发 `LIE`！） |
| `LxCFBLR` / `LxCFBLNR` | `CFBP = stride_bytes`，`CFBLL = width * bpp + 7`，`CFBLNR = height` | 13-bit **`CFBP <= 8191`**、13-bit **`CFBLL <= 8191`**、11-bit **`CFBLNR <= 2047`**（Host 构建期与固件 `probe()` 双重校验） |
| `GCR.HSPOL / VSPOL / DEPOL` | `ActiveLow -> 0`，`ActiveHigh -> 1` | 强类型枚举 `DisplaySignalPolarity` |
| `GCR.PCPOL` | `SampleRising (LTDC_PCPOLARITY_IIPC) -> 1`（输出时钟反相使数据在上升沿稳定），`SampleFalling (LTDC_PCPOLARITY_IPC) -> 0` | 强类型枚举 `DisplayPixelClockEdge`，彻底消除正反极性误读 |

### 5.3 完整规格书数据记录 `RgbPanel`（零伪面板驱动膨胀）

无内部控制寄存器的纯并行 RGB 面板（Dumb RGB Panel）**严禁为其编写空壳 C 驱动**；`nuttx/` 核心 `DisplayFamily.cs` 仅提供纯数据记录类型 **`RgbPanel`**（零硬编码面板预设），具体面板规格目录声明于独立面板预设模块（如 `modules/Panels/presets/host/RgbPanels.cs`，`Panels.presets` 纯 Host 服务模块，0 B 固件开销），完整封装规格书全部物理事实（分辨率、前后肩、极性、`PclkMinHz/TypHz/MaxHz`、`DefaultFormat`、`ResetPulseMs`、`ResetSettleMs`、`PowerOnBlankFrames`），直接随 `Ltdc` 编码进 `board.dtb`：

| 典型 `RgbPanel` 实例 | 归属位置 | 分辨率 | HSW/HBP/HFP | VSH/VBP/VFP | $f_{\text{PCLK}}$（Min / **Typ** / Max） | 默认格式 / 消隐帧 |
| --- | --- | --- | --- | --- | --- | --- |
| **`Panels.Presets.RgbPanels.Wks70Wsv078Wct`** | **`modules/Panels/presets/`** | **1024×600** | **20 / 140 / 160** | **3 / 20 / 12** | 40.8 / **51.2** / 67.2 MHz | `Rgb888` / `2` 帧 |
| 通用 800×480 RGB 面板示例 | 板包 / 面板模块 | 800×480 | 1 / 46 / 210 | 1 / 23 / 22 | 26.4 / **33.0** / 46.8 MHz | `Rgb888` / `2` 帧 |
| 通用 480×272 RGB 面板示例 | 板包 / 面板模块 | 480×272 | 1 / 40 / 5 | 1 / 8 / 8 | 5.0 / **9.0** / 12.0 MHz | `Rgb565` / `2` 帧 |

### 5.4 STM32H7 LTDC 官方 HAL 优先边界与硅片避坑红线

1. **禁用 `HAL_LTDC_ConfigLayer()` + 采用 `HAL_LTDC_ConfigLayer_NoReload()` 与 RM0433 非 RMW 补位 + `XRGB8888` 不透明混合（必守红线！）**：
   - **严禁调用 `HAL_LTDC_ConfigLayer()`**：ST HAL 该函数内部将 `LxCFBLR.CFBP` 写死为 `ImageWidth * bpp`（直接破坏 64B 对齐填充步长导致画面斜撕！）且末尾立刻触发 `SRCR = IMR`；
   - **正确写法（对齐 `stm32h7_ltdc.c` 实装）**：控制器初始化调用 `HAL_LTDC_Init()` 与 `HAL_LTDC_ProgramLineEvent()` 配置时序、`BCCR` 与行中断；图层配置统一经 `ltdc_apply_layer_noreload()` 使用 52 B 局部 `LTDC_LayerCfgTypeDef` 调用官方 **`HAL_LTDC_ConfigLayer_NoReload()`** 与（启用色键时）**`HAL_LTDC_ConfigColorKeying_NoReload()`**；遵循 RM0433 影子寄存器非 RMW 规则（读取返回旧生效值而非新影子值），当 `stride_bytes != width * bpp` 时整寄存器 `WRITE_REG()` 覆写 `LxCFBLR = ((uint32_t)fb->stride_bytes << LTDC_LxCFBLR_CFBP_Pos) | ((active_bytes + 7u) << LTDC_LxCFBLR_CFBLL_Pos)`，并以整寄存器 `WRITE_REG()` 写入 `LxCR`（`LEN` 与可选 `COLKEN`），再触发单次 `HAL_LTDC_Reload(LTDC_RELOAD_VERTICAL_BLANKING)`（详见 [designs/display-overlay.md](display-overlay.md) §4.1）；
   - **`OS_PIXEL_FMT_XRGB8888` 不黑屏红线**：对主层（`layer_index == 0`，含 `XRGB8888` 及所有全屏不透明扫描），必须配置 **`BF1 = LTDC_BLENDING_FACTOR1_CA`**、**`BF2 = LTDC_BLENDING_FACTOR2_CA`**、**`CACR = 0xFF`**（绝不能配 `PAxCA`，否则 `X = 0x00` 高字节会被当成全透明与黑色 `BCCR` 混成纯黑屏！）；
   - 数据面原子提交（`submit_layers` → `stm32h7_ltdc_submit_layers()`）与 ISR（`stm32h7_ltdc_isr` / `stm32h7_ltdc_er_isr`）**严禁调用 `HAL_LTDC_SetAddress` 或 `HAL_LTDC_IRQHandler`**，统一采用 `ltdc_validate_batch()` + `ltdc_apply_layer_noreload()` + `HAL_LTDC_Reload(LTDC_RELOAD_VERTICAL_BLANKING)` 以及 `__HAL_LTDC_{GET_FLAG,GET_IT_SOURCE,CLEAR_FLAG,ENABLE_IT,DISABLE_IT}` 宏（退出中断的 AN321 `__DSB()` 由共享 `stm32h7_irq_trampoline()` 统一执行）。
2. **必须开启共享 `stm32h7_enable_io_compensation()`**：28 路 `VeryHigh` 速率并行 RGB 线叠加 33–51 MHz 像素时钟，未开 SYSCFG I/O 补偿单元会导致严重振铃与像素色偏。
3. **开机防白屏雪花与 `CRefNode` 延迟打开铁律（`OS_FAMILY_FLAG_SESSION_PARKED`）**：
   - `DisplayFamily.IsSessionParked => true`（`DisplayFamily.cs:206`）在发射期为 `OS_FAMILY_DISPLAY` 置位通用标志 **`OS_FAMILY_FLAG_SESSION_PARKED`**，`boot.c:159-165` 通过通用标志判定自动停钟（`boot.c` 零族枚举硬编码）；
   - **严禁在 `probe()` 阶段打开 `CRefNode` 背光/复位设备**：`bl0`（`Pwm`）与 `lcd0`（`Ltdc`）同处 Stage 30（`InitLevel.Bus`，同级 probe 顺序不保证固定），虽然 `lcd_rst`（`Gpio`）位于 Stage 20（`InitLevel.SocInfra`），但统一推迟打开所有 `CRefNode` 辅助外设是最简洁对称的设计——`probe()` 仅保存 `const os_device_desc *` 指针、保持 LTDC 时钟停机；在 **`os_display_open()`** 阶段才按 `backlight_dev->family`（`OS_FAMILY_PWM` / `OS_FAMILY_GPIO`）通过新增的 **`os_pwm_open_device(const struct os_device_desc *dev, os_pwm *out)`**（在 `<nuttx/typed/pwm.h>` 补齐，与 `<nuttx/typed/gpio.h>` 对称）或 `os_gpio_open_device()` 打开背光与复位设备，并在 **`os_display_close()`** 中成对关闭归还！
   - 上电点亮顺序由应用或启动画面明确掌控：`os_display_open()` → `fb_alloc()` → `map_cpu()` 绘制首帧 → `unmap_cpu()` → `present()` 预装首帧 → `os_display_set_power(ON)`（按“复位面板 → 开 LTDC 扫描 → 等 `power_on_blank_frames` 稳态帧 → 按 `default_brightness_ppm` 开启背光”严格时序点亮，彻底根除开机白屏闪烁！）。
4. **总线时钟、中断号与 HAL 头文件门控**：STM32H743 与 STM32H723 上 LTDC 均位于 `APB3`（`LL_APB3_GRP1_PERIPH_LTDC`，`LTDC_BASE = 0x50001000`），中断号固定为 `LTDC_IRQn = 88` 与 `LTDC_ER_IRQn = 89`；在 `stm32h7xx_hal_conf.h` 中按 `#ifdef CONFIG_STM32H7_LTDC` 条件开启 `#define HAL_LTDC_MODULE_ENABLED`。

---

## 6. 公开 C API 与后端契约规范（零 HAL 泄漏、零冗余仪式）

### 6.1 `<nuttx/typed/types.h>` 增量

```c
/* os_error_domain 增量 */
OS_DOMAIN_DISPLAY = 19u

/* os_family_kind 增量 */
OS_FAMILY_DISPLAY = 17u
```

### 6.2 公开应用头文件（`<nuttx/typed/display.h>`）

逐条核对全平台 7 条宏观一致性宪法与美学审视剥离的 5 处 HAL 泄漏：
1. 4 B 代际值句柄 `os_display` + `_Static_assert(sizeof(os_display) == 4u)` + `OS_DISPLAY_INVALID`；
2. 标配 `os_display_open_path(const char *path, os_display *out)` 供 C# NativeAOT `Devices.g.cs` 零胶水直调；
3. `os_display_info`（纯物理静态几何/能力，**移除了后端私有 `dma_master_id`**）与 `os_display_state`（纯动态运行态与计数，**移除裸硬件 DMA 地址改用 `bool flip_pending` + `os_display_fb_in_use()`**）严格分家，零 `bool open` 废字段；
4. `os_display_set_listener` 掩码参数统一为 `uint32_t`；**移除 `os_display_set_background_rgb()`**（STM32 `LTDC_BCCR` 泄漏）与 `heap_name`、**复用 `<nuttx/typed/surface.h>` 的 `os_pixel_format` / `OS_PIXEL_FMT_BIT(fmt)` / `os_rect` / `os_surface_spec` / `os_surface` 与 `os_surface_map_cpu()` / `os_surface_unmap_cpu()`**（Delete-First，零重复类型与兼容包装）；
5. 严格遵守 `close()` 二元铁律：`os_display_close(os_display disp, os_deadline deadline)` 必带 `os_deadline`；
6. 统一参数顺序：`handle`, 输入..., 输出..., `os_deadline`；
7. 所有模式/格式/电源均用 C `enum`，全文件**零 `void*`**；帧缓冲写域所有权 100% 自动化（零 `NO_CACHE_CLEAN` 标志）。

```c
#ifndef __INCLUDE_NUTTX_TYPED_DISPLAY_H
#define __INCLUDE_NUTTX_TYPED_DISPLAY_H

#include <nuttx/typed/surface.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_display
{
  uint32_t v; /* (generation << 16) | slot_index */
} os_display;

_Static_assert(sizeof(os_display) == 4u, "os_display handle must be 4 bytes");
#define OS_DISPLAY_INVALID ((os_display){ 0u })

typedef struct os_display_alias
{
  const char *name;
  bool        optional;
} os_display_alias;

typedef enum os_display_power_state
{
  OS_DISPLAY_POWER_OFF     = 0u, /* 灭背光 + 停扫描 + 停控制器时钟 */
  OS_DISPLAY_POWER_STANDBY = 1u, /* 灭背光（可选面板休眠，保帧缓冲配置） */
  OS_DISPLAY_POWER_ON      = 2u  /* 正常扫描 + 按 brightness_ppm 亮背光 */
} os_display_power_state;

typedef enum os_display_caps
{
  OS_DISPLAY_CAP_NONE       = 0u,
  OS_DISPLAY_CAP_HW_SCANOUT = 1u << 0, /* 硬件连续帧扫描（如 LTDC / eLCDIF） */
  OS_DISPLAY_CAP_VSYNC      = 1u << 1, /* 支持硬件 VSYNC / 行中断同步 */
  OS_DISPLAY_CAP_DIRTY_RECT = 1u << 2, /* 支持局部脏矩形优化（脏带清缓存或局部推屏） */
  OS_DISPLAY_CAP_BACKLIGHT  = 1u << 3, /* 具备可控背光（PWM 调光或 GPIO 开关） */
  OS_DISPLAY_CAP_BL_DIMMING = 1u << 4, /* 背光支持连续亮度调节（IPwmChannelNode） */
  OS_DISPLAY_CAP_OVERLAY    = 1u << 5  /* 已启用：支持多硬件叠加层（配套 OS_DISPLAY_CAP_COLOR_KEY，详见 display-overlay.md） */
} os_display_caps;

typedef enum os_display_present_mode
{
  OS_DISPLAY_PRESENT_SYNC  = 0u, /* 默认双缓冲同步：阻塞至本次提交完成硬件重载 */
  OS_DISPLAY_PRESENT_ASYNC = 1u  /* 3 槽软件邮箱异步：完成写域同步并排队重载后立即返回 */
} os_display_present_mode;

typedef enum os_display_event_mask
{
  OS_DISPLAY_EV_VSYNC       = 1u << 0, /* 有效画面末行 / VSYNC 到达 */
  OS_DISPLAY_EV_RELOAD_DONE = 1u << 1, /* 影子寄存器重载完成，新帧开始扫描 */
  OS_DISPLAY_EV_UNDERRUN    = 1u << 2, /* 硬件像素 FIFO Underrun（每帧限流） */
  OS_DISPLAY_EV_ERROR       = 1u << 3  /* 总线传输错误或控制器故障 */
} os_display_event_mask;

#define OS_DISPLAY_EV_ALL \
  (OS_DISPLAY_EV_VSYNC | OS_DISPLAY_EV_RELOAD_DONE | \
   OS_DISPLAY_EV_UNDERRUN | OS_DISPLAY_EV_ERROR)

#define OS_DISPLAY_BRIGHTNESS_MAX_PPM UINT32_C(1000000)

typedef struct os_display_listener
{
  void (*on_event)(struct os_display_listener *self, uint32_t events);
} os_display_listener;

/* 静态面板几何与能力快照（像素格式与表面契约统一定义于 <nuttx/typed/surface.h>） */
typedef struct os_display_info
{
  uint16_t        width;
  uint16_t        height;
  uint32_t        refresh_mhz;       /* 毫赫兹，例如 59994 ≈ 59.995 Hz */
  uint32_t        pixel_clock_hz;    /* 实际像素时钟，例如 51201923 Hz (51.202 MHz) */
  os_pixel_format default_format;
  uint32_t        supported_formats; /* OS_PIXEL_FMT_BIT(...) 组合 */
  uint32_t        caps;              /* os_display_caps 组合 */
  uint16_t        fb_align_bytes;    /* 硬件要求首址与行步长对齐（LTDC = 64） */
  uint8_t         max_layers;        /* LTDC 默认 2（见 display-overlay.md），SPI LCD = 1 */
} os_display_info;

/* 动态运行态与硬件统计（零裸硬件 DMA 地址泄漏） */
typedef struct os_display_state
{
  os_display_power_state power;
  uint32_t               brightness_ppm; /* 0..1000000 (OS_DISPLAY_BRIGHTNESS_MAX_PPM) */
  bool                   flip_pending;   /* 是否有翻页正在等待硬件重载 */
  uint64_t               frame_count;    /* 已完成硬件切换的累计帧数 */
  uint64_t               vsync_count;    /* 累计 VSYNC / 末行中断计数 */
  uint32_t               underrun_count; /* 累计 FIFO Underrun 次数 */
  uint32_t               tx_error_count; /* 累计 AXI/总线传输错误次数 */
  uint32_t               present_drops;  /* ASYNC 3 槽邮箱覆盖丢弃的未扫帧数 */
} os_display_state;

/* 生命周期（单会话独占；close 必带 deadline 以安全停机排空扫描总线） */
os_result os_display_open(const os_display_alias *alias, os_display *out);
os_result os_display_open_path(const char *path, os_display *out);
os_result os_display_open_device(const struct os_device_desc *dev,
                                 os_display *out);
os_result os_display_close(os_display disp, os_deadline deadline);
os_result os_display_abort(os_display disp);

/* 静态能力与动态状态查询 */
os_result os_display_get_info(os_display disp, os_display_info *out);
os_result os_display_get_state(os_display disp, os_display_state *out);

/* 电源与背光亮度控制（ppm 与 OS_FAMILY_PWM duty_ppm 单位一致） */
os_result os_display_set_power(os_display disp,
                               os_display_power_state state,
                               os_deadline deadline);
os_result os_display_set_brightness(os_display disp, uint32_t brightness_ppm);

/* 帧缓冲分配 / 释放 / 外部可写导入 / 在用查询（spec == NULL 表示面板原生规格）
 * - os_display_fb_alloc() 置位 OS_SURFACE_DEVICE_MANAGED（须先于 close 经 fb_free 释放）
 * - 只读 ROM/XIP 资源使用 <nuttx/typed/surface.h> 的 os_surface_wrap_ro()
 * - CPU 访问统一使用 os_surface_map_cpu* / os_surface_unmap_cpu()
 */
os_result os_display_fb_alloc(os_display disp,
                              const os_surface_spec *spec,
                              os_surface *out_fb);
os_result os_display_fb_free(os_display disp, os_surface *fb);
os_result os_display_fb_wrap(os_display disp,
                             uint8_t *cpu_addr,
                             uint32_t size_bytes,
                             uint32_t stride_bytes,
                             const os_surface_spec *spec,
                             os_surface *out_fb);
bool      os_display_fb_in_use(os_display disp, const os_surface *fb);

/* 无撕裂翻页提交与 VSYNC 节拍等待（自动双行带写域同步；仅接受 DEVICE_MANAGED / EXTERNAL） */
os_result os_display_present(os_display disp,
                             os_surface *fb,
                             const os_rect *dirty_rects,
                             uint32_t dirty_count,
                             os_display_present_mode mode,
                             os_deadline deadline);
os_result os_display_wait_vsync(os_display disp,
                                uint64_t *out_vsync_seq,
                                os_deadline deadline);

/* 侵入式轻量底层事件回调（仅限 C 侧零阻塞唤醒信号量；传 NULL 注销） */
os_result os_display_set_listener(os_display disp,
                                  os_display_listener *listener,
                                  uint32_t event_mask);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_DISPLAY_H */
```

> **多层扩展同步**：上文 `<nuttx/typed/display.h>` 为 Phase 1 单层初版契约归档；当前实时代码已按 [designs/display-overlay.md](display-overlay.md) 完成 Delete-First 多图层升级（公开侧新增 `os_display_commit()`、`os_display_layer_cfg`、`os_display_blend_mode`、`OS_DISPLAY_CAP_COLOR_KEY` 与 `os_display_state.active_layers_mask`；§6.3 后端契约已同步升级为多图层 `start_scanout` / `validate_layer` / `submit_layers`）。
>
> **安全边界提示**：`os_display_fb_in_use(disp, &fb)` 与 `os_display_fb_free(disp, &fb)` 均在 `priv->sync.session.lock` 下检查表面地址是否命中全部图层 `0..max_layers-1` 的 3 槽内部邮箱（`d->layers[i].{front, pending, queued}`，各槽持有 `os_surface` 及线程态解析后的 `dma_addr`）中的任意一槽，命中任意一槽时 `fb_free` 立即返回 **`OS_BUSY`**；此外在 `<nuttx/typed/pwm.h>` 增量补齐 `os_pwm_open_device(const struct os_device_desc *dev, os_pwm *out)`，供 `os_display_open()` 延迟打开 `CRefNode` 背光通道。

#### 极简 C 用法示例（15 行裸机点屏 + 7 行 LVGL v9 Direct Mode `flush_cb`）

```c
/* 示例 A：15 行裸机双缓冲无撕裂点屏（零堆名、零手工 Cache、零白屏） */
os_display disp;
os_surface fb[2];
uint8_t *px;
int back = 0;

OS_TRY(os_display_open(OS_ALIAS_DISPLAY, &disp));
OS_TRY(os_display_fb_alloc(disp, NULL, &fb[0])); /* NULL = 面板原生规格，自动落 sdram_heap */
OS_TRY(os_display_fb_alloc(disp, NULL, &fb[1]));

OS_TRY(os_surface_map_cpu(&fb[0], OS_SURFACE_MAP_WRITE_DISCARD, &px));
draw_splash(px, fb[0].width, fb[0].height, fb[0].stride_bytes);
OS_TRY(os_surface_unmap_cpu(&fb[0]));
OS_TRY(os_display_present(disp, &fb[0], NULL, 0u, OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100)));
OS_TRY(os_display_set_power(disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(200))); /* 自动按默认亮度开背光 */
```

```c
/* 示例 B：7 行 LVGL v9 Direct Mode flush_cb（初始化时对 fb[0..1] 调一次 map_cpu 持久保持） */
static void lvgl_flush_cb(lv_display_t *lv_disp, const lv_area_t *area, uint8_t *px_map)
{
  app_ui_ctx *ctx = lv_display_get_user_data(lv_disp);
  os_surface *fb = (px_map == ctx->px[0]) ? &ctx->fb[0] : &ctx->fb[1];
  os_rect r = { area->x1, area->y1, area->x2 - area->x1 + 1, area->y2 - area->y1 + 1 };
  os_display_present(ctx->disp, fb, &r, 1u, OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100));
  lv_display_flush_ready(lv_disp); /* RRIF 已确权，另一块缓冲 100% 脱离扫描 */
}
```

### 6.3 后端契约（`<nuttx/typed/backend/display.h>`）与私有池存储

```c
/* <nuttx/typed/backend/display.h> 核心零 void* 侵入式后端契约 */
typedef struct os_display_backend os_display_backend;

typedef struct os_display_family_config_t
{
  const os_device_desc *reset_gpio_dev;         /* 可选 CRefNode -> IGpioNode (LCD_RST) */
  const os_device_desc *backlight_dev;          /* 单一可选 CRefNode：按 ->family 派发 PWM 或 GPIO */
  uint32_t              default_brightness_ppm; /* 上电点亮默认亮度，例如 800000 = 80% */
  uint32_t              default_bg_rgb888;      /* 内部消隐纯色（默认 0x000000，不暴露公开 API） */
  uint16_t              reset_pulse_ms;         /* 面板复位低脉冲时长（来自 RgbPanel） */
  uint16_t              reset_settle_ms;        /* 复位释放后稳定延时（来自 RgbPanel） */
  uint8_t               power_on_blank_frames;  /* 启扫后等 N 个稳定帧再开背光（来自 RgbPanel） */
} os_display_family_config_t;

typedef struct os_display_backend_ops
{
  os_result (*session_open)(os_display_backend *backend);
  void      (*session_close)(os_display_backend *backend);

  /* 控制面：带可选预装图层 initial_layers[0..layer_count-1] 启停硬件扫描（layer_count == 0 仅扫 default_bg） */
  os_result (*start_scanout)(os_display_backend *backend,
                             const os_display_layer_hw *initial_layers,
                             uint32_t layer_count,
                             uint32_t default_bg_rgb888);
  os_result (*stop_scanout)(os_display_backend *backend, os_deadline deadline);

  /* 可选硬件图层前置校验（仅线程态，避免 ASYNC 在 ISR 才失败） */
  os_result (*validate_layer)(os_display_backend *backend,
                              const os_display_layer_hw *layer);

  /* 数据面（按 OS_DISPLAY_CAP_HW_SCANOUT 正交分流）：
   * - submit_layers：仅限 HW_SCANOUT 后端（LTDC），非阻塞且 ISR 安全，原子更新触及图层影子寄存器并触发 1 次 VBR（由 RRIF 确权）
   * - push_frame：仅限非连续扫描后端（SPI LCD），阻塞线程上下文推送 dirty_rects 至面板 GRAM 并同步返回
   */
  os_result (*submit_layers)(os_display_backend *backend,
                             const os_display_layer_hw *layers,
                             uint32_t layer_count);
  os_result (*push_frame)(os_display_backend *backend,
                          const os_surface *fb,
                          const os_rect *dirty_rects,
                          uint32_t dirty_count,
                          os_deadline deadline);
} os_display_backend_ops;

struct os_display_backend
{
  const os_display_backend_ops *ops;
  os_display_info               info;
  uint8_t                       dma_master_id; /* 后端私有：LTDC = 10u，SPI LCD = OS_DMA_MASTER_CPU (0u) */
  struct os_display_dev        *owner;         /* 由 os_display_register_device() 绑定 */
};

/* 驱动注册与 ISR 零阻塞通知钩子 */
os_result os_display_register_device(const os_device_desc *dev,
                                     os_display_backend *backend);
void      os_display_backend_on_vsync(os_display_backend *backend);
void      os_display_backend_on_reload_done(os_display_backend *backend);
void      os_display_backend_on_error(os_display_backend *backend,
                                      bool underrun,
                                      bool transfer_error);
```

- **零静态 `MAX_N` 数组**：
  - 核内 `nuttx/drivers/typed/display/display_{core,commit,fb}.c`（配内部头 `display_internal.h`）仅维护侵入式设备注册表（无静态 `MAX_N` 数组）；每个设备的运行期实例 `os_display_dev`（定义在 `backend/display_storage.h`）由 CSConfig 按主板 + `AlsoSupport` + `Capacity` 精确生成于 `os_family_entry.dev_pool`；
  - 底层驱动通过 `OS_DRIVER_WITH_PRIV(stm32h7_ltdc_driver, struct stm32h7_ltdc_driver_config, stm32h7_ltdc_priv_storage, stm32h7_ltdc_probe)` 声明，CSConfig 精确生成 `g_os_drv_priv_stm32h7_ltdc_driver[EXACT_N]` 并绑定至 `dev->drv_priv`。

---

## 7. 声明式 CSConfig 建模与 STM32H743XIH6 Core Board V1.1 `board.cs` 实例

### 7.1 `DisplayFamily`、`DisplayBacklight` 与 28 路单 Cell 引脚包

- 族包位置：`nuttx/tools/CSConfig/Hosts/NuttX/Families/DisplayFamily.cs`，定义 `DisplayFamily`（实现 `IFamilyPackage`，声明 `OS_FAMILY_DISPLAY`、`CONFIG_OS_DISPLAY`）、芯片无关接口 `IDisplayNode : IDeviceNode`、完整面板数据记录 `RgbPanel` 以及类型安全可辨识联合 **`DisplayBacklight`**（`DisplayBacklight.Pwm(IPwmChannelNode)` / `DisplayBacklight.Gpio(IGpioNode)` / `DisplayBacklight.None`，在 C# 编译期彻底消除 PWM/GPIO 背光双填冲突！）。
- **DTB 极致瘦身（沿用 Wave C 22-bit `stm32h7_pin_spec` 标量数组）**：通过 `LtdcPins`（`Red`/`Green`/`Blue` 各 8 根自动推导 `Rgb888`）打包的 28 根并行 RGB888 引脚合并于单条 `stm32h7_gpio` 资源节点的 `uint32_t pins[28]` 标量 cell 数组中，在 `board.dtb` 内仅占 **`28 × 4 = 112 字节`**！

**STM32H743XIH6 Core Board V1.1 `LCD1`（40-pin FPC）精确引脚核对表（全部 AF14，零冲突）**：

| LTDC 信号组 | MCU 引脚（TFBGA240+25） | 复用 AF | 速率 / 电气约束 |
| --- | --- | --- | --- |
| `R0..R7`（8 根） | `PI15`, `PJ0`, `PJ1`, `PJ2`, `PJ3`, `PJ4`, `PJ5`, `PJ6` | **全 AF14** | `VeryHigh` 推挽 + 开启 SYSCFG I/O 补偿 |
| `G0..G7`（8 根） | `PJ7`, `PJ8`, `PJ9`, `PJ10`, `PJ11`, `PK0`, `PK1`, `PK2` | **全 AF14** | `VeryHigh` 推挽 + 开启 SYSCFG I/O 补偿 |
| `B0..B7`（8 根） | `PJ12`, `PJ13`, `PJ14`, `PJ15`, `PK3`, `PK4`, `PK5`, `PK6` | **全 AF14** | `VeryHigh` 推挽 + 开启 SYSCFG I/O 补偿 |
| 同步与时钟（4 根） | `PCLK = PI14`, `HSYNC = PI12`, `VSYNC = PI13`, `DEN = PK7` | **全 AF14** | `VeryHigh` 推挽（PCLK 走线等长控制） |
| 复位与背光（2 根，独立外设族） | `LCD_RST = PH5`（核心板已布线，`WKS70WSV078-WCT` 屏端 NC）, `BL_CTR = PB0`（`TIM3_CH3` 高有效） | `GPIO` / `AF2 (TIM3_CH3)` | 通过 `DisplayBacklight` + `CRefNode` 注入 |

### 7.2 主板 `board.cs` 声明式实例（STM32H743XIH6 Core Board V1.1 + 7" `WKS70WSV078-WCT`）

严格对齐真实仓库 C# DSL v3（`modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs`：`H743ClockPlan` 直接实现 `IClockPlan`、零手算 `Pll3M/N/R`、`new Tim(...)` 持 `PeriodNs` 与 `Channels = [bl0]`、`new Pwm("bl0", TimChannel.Ch3, H743.PB0)`、`new FmcSdram(...)` 由引脚列表自动推导 32-bit 宽度与容量、`new Ltdc(...)` 声明面板与引脚）：

```csharp
public sealed class IcsStm32H743XiBoard : BoardDefinition
{
    internal static readonly PartSelection H743 = STM32H743XIH6.Chip;

    // 40-pin FPC LCD1 24-bit RGB888 wiring (all 28 signals AF14; format derived from 8/8/8).
    internal static readonly LtdcPins CoreV11Lcd1Pins = new()
    {
        Red   = [H743.PI15, H743.PJ0,  H743.PJ1,  H743.PJ2,  H743.PJ3,  H743.PJ4,  H743.PJ5,  H743.PJ6],
        Green = [H743.PJ7,  H743.PJ8,  H743.PJ9,  H743.PJ10, H743.PJ11, H743.PK0,  H743.PK1,  H743.PK2],
        Blue  = [H743.PJ12, H743.PJ13, H743.PJ14, H743.PJ15, H743.PK3,  H743.PK4,  H743.PK5,  H743.PK6],
        Pclk  = H743.PI14, Hsync = H743.PI12, Vsync = H743.PI13, Den = H743.PK7,
    };

    public override string Name => "ics-stm32h743xi";
    public override IChip Chip => H743;

    // 零手算 PLL3M/N/R！Stm32H7Pll3Solver 在 BuildFirmwareObject() 时跨主板+衍生板自动联合求解
    public override IClockPlan Clock { get; } = new H743ClockPlan
    {
        HseCrystalHz = 25_000_000,
        SupplyMode   = H743SupplyMode.LdoOnly, // 外部 1.8V LDO 供 VDDLDO，H743 无片内 SMPS
        Pll1Source   = Pll1ClockSource.HseCrystal,
        Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4, // SYS=480 MHz (VOS0), HCLK=240 MHz
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
        Pll2M = 5, Pll2N = 80, Pll2R = 2,      // PLL2R = 200 MHz
        FmcSource = FmcClockSource.Pll2R,      // 200 MHz / 2 = 100.0 MHz SDCLK (严守 DS12110 上限)
        UsbSource = UsbClockSource.Hsi48,      // HSI48 + CRS，释放 PLL3 专供 LTDC 自动求解
        HasLseCrystal = true,
    };

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var bl0 = new Pwm("bl0", TimChannel.Ch3, H743.PB0);
            return
            [
                // 1. Stage 10: 32 MB 32-bit SDRAM (IS42S32800J-7BLI @ Bank 2 0xD0000000，宽度与容量由引脚列表自动推导)
                new FmcSdram("sdram0", H743.FMC, FmcSdramBank.Bank2)
                {
                    Address = [H743.PF0, /* ... A0..A11 ... */ H743.PG1],
                    BankAddress = [H743.PG4, H743.PG5],
                    Data = [H743.PD14, /* ... D0..D31 ... */ H743.PI10],
                    ByteMasks = [H743.PE0, H743.PE1, H743.PI4, H743.PI5],
                    Sdclk = H743.PG8, Sdcke = H743.PH7, Sdne = H743.PH6,
                    Sdnras = H743.PF11, Sdncas = H743.PG15, Sdnwe = H743.PC0,
                    ColumnBits = 9,
                    Timing = new(LoadToActive: 2, ExitSelfRefresh: 8, SelfRefresh: 5,
                        RowCycle: 7, WriteRecovery: 3, RpDelay: 2, RcdDelay: 2),
                    ReadPipeDelay = 1,
                    AllowExecute = true,
                },

                // 2. Stage 20/30: PWM 调光背光（20 kHz TIM3_CH3 on PB0，空闲拉低防开机白闪）
                new Tim("tim3", H743.TIM3) { PeriodNs = PwmFamily.FreqHz(20_000), Channels = [bl0] },

                // 3. Stage 30: 极简声明 24-bit LTDC（带宽由 DisplayFamily.ValidateBoard() -> ValidateDisplayBandwidth() 自动校验，PLL3 自动求解）
                //    注：核心板 LCD1 已布线 LCD_RST=PH5，但 WKS70WSV078-WCT 屏端 NC，故省略 ResetPin（默认 null）
                new Ltdc("lcd0", H743.LTDC)
                {
                    Panel = RgbPanels.Wks70Wsv078Wct, // 定义于 modules/Panels/presets/host/RgbPanels.cs (Panels.presets)
                    Pins = CoreV11Lcd1Pins,
                    Backlight = DisplayBacklight.Pwm(bl0),
                },
            ];
        }
    }

    public override Aliases Aliases =>
    [
        Alias.Optional("display", "lcd0"),
        /* ... */
    ];
}
```

### 7.3 Gate 1 单固件多板验证场景（1 行切换衍生板面板 / 无头板）

同一份 `nuttx.elf` 固件镜像通过替换外部 Flash DTB 分区即可无缝适配以下衍生板：
1. **主板（`WKS70WSV078-WCT` 1024×600 IPS RGB888 7" 屏）**：默认 DTB，应用查询 `os_display_get_info()` 动态获取 `1024×600 / RGB888 / 60.0 Hz`；
2. **衍生板 B（1 行换屏 + 启用 `PH5` 硬件复位）**：
   ```csharp
   var lcdRst = Gpio.Reset("lcd_rst", H743.PH5.ActiveLow());
   var lcd0   = Base.Device<Ltdc>("lcd0") with { Panel = MyPanel480x272, ResetPin = lcdRst };
   ```
   `Stm32H7Pll3Solver` 在构建期已为主板自动解出 `VCO3 = 665.625 MHz`（`M=8, N=213`：主板 `pll3r_div = 13 → 51.202 MHz`，衍生板 `pll3r_div = 74 → 8.995 MHz`），`stm32h7_ltdc` 在开启 LTDC 前按 DTB 的 `pll3r_div` 经共享 `stm32h7_pll3r_reconfigure()` 安全重分频 `PLL3R`，零重编固件即可跨分辨率精配 60 Hz 像素时钟！
3. **衍生板 C（无头工业网关板）**：不声明 `lcd0`（主板将 `display` 放进 `OptionalAliases` 时），`os_display_open(OS_ALIAS_DISPLAY, &disp)` 确定性返回 `OS_NOT_FOUND`，且 **28 路 `PI/PJ/PK` 引脚可全部释放复用作普通 GPIO / 通信口**，零资源浪费！

---

## 8. STM32H743XIH6 SoC Bring-Up 差量清单（Gap Analysis）

基于实查当前 `modules/ST/soc/stm32/h7/` 代码基线（面向 `STM32H723ZGT6`），在实现 LTDC 驱动之前必须补齐以下精准 SoC 差量（遵守 Gate 2：系列公共驱动零修改，型号差异封装在 `stm32h743/` 变体与数据中）：

| 编号 | 差量项 | 现有 `STM32H723` 基线现状 | `STM32H743XIH6` 必需变更（精准定位） | 风险等级 |
| --- | --- | --- | --- | --- |
| **G1** | **D2 SRAM MPU Region 6/14、RCC 时钟与 `/memory-windows` 1:1 拆分（关键隐患！）** | `stm32h7_start.c` R6 在 `#ifdef STM32H723xx` 为 32 KB，而 `#else` 粗放写死 **`512 KB`（`0x30000000..0x3007FFFF`）**；`Stm32H7Chip.cs` 尚未参数化 `D2SramBytes`/`D3Sram4Bytes`；`stm32h7_query_mpu_window_policy()` 要求每条 `/memory-windows` 完整落于单个 MPU 区域内。 | ① 将 H743 D2 SRAM（288 KB = SRAM1 128 KB + SRAM2 128 KB + SRAM3 32 KB）精准拆分为 **R6 = 256 KB（`0x30000000`）+ R14 = 32 KB（`0x30040000`）**，彻底消除 `0x30048000..0x3007FFFF` 空洞的 Cortex-M7 投机预取 BusFault；<br/>② H743 `/memory-windows` 对应 1:1 拆分为 **`D2_SRAM12`（256 KB）+ `D2_SRAM3`（32 KB）**，100% 满足 `stm32h7_query_mpu_window_policy()` 单区包含不变式（Post-Link 自动各自派生独立片上堆）；<br/>③ 在 `stm32h743_clock.c` 显式调用 **`__HAL_RCC_D2SRAM1_CLK_ENABLE()` / `D2SRAM2` / `__HAL_RCC_D2SRAM3_CLK_ENABLE()`**；<br/>④ 在 `Stm32H7Chip.cs` 参数化 `D2SramBytes` / `D3Sram4Bytes`。Flash R2（2 MB）、AXI R5（512 KB）、D3 R7（64 KB）在 `#else` 分支已吻合。 | **极高（必改）** |
| **G2** | **供电握手与 `VOS0` 480 MHz** | `stm32h723_clock.c` 面向 SMPS/LDO 双模与 550 MHz VOS0 | 新增 `native/chip/stm32h743/stm32h743_clock.c` 与 `stm32h743_soc.c`：H743 **无片内 SMPS**，外部 1.8V LDO 供 `VDDLDO`，强制 `PWR_LDO_SUPPLY`；Rev V 通过 `SYSCFG_PWRCR_ODEN` 解锁 `VOS0`（480 MHz Max SYSCLK / 240 MHz D1HCLK），Rev Y 限 `VOS1`（400 MHz）。 | 高 |
| **G3** | **240-pin TFBGA 芯片模型与 AF14 引脚表** | 仅有 `STM32H723/{VGT6,ZGT6}`（无 `PI/PJ/PK` 端口封装与 AF 表） | 新增 `devicetree/STM32H7/STM32H743/`（`STM32H743.cs`、`STM32H743XIH6.cs`、`H743ClockPlan.cs`、`H743PinAfData.cs`，通过 `H743PinAfData.BuildTfbga240Bondout()` 依据数据手册 DS12110 Tables 8–11 构建 TFBGA240+25 封装与 AF 表）及 `modules/ST/soc/stm32/h7/host/STM32H743/H743HalRoutes.cs`，补齐 `PH/PI/PJ/PK` 端口与全部 LTDC AF14 / FMC 32-bit AF12 映射。 | 高 |
| **G4** | **FMC SDRAM Bank 2 + 32-bit 适配** | **喜讯**：实查 `stm32h7_fmc_sdram.c` 与 `FmcSdram.cs` **已原生支持 `Bank2 (0xD0000000)`、MPU R11 与 `BusWidth = 32`**！ | 仅需 3 处增量：① 参数化 `SDCLK` 上限（H743 按 DS12110 配置 100 MHz 约束，配合 `FmcClockSource.Pll2R` `200 MHz / 2 = 100 MHz`，区别于 H723 的 137.5 MHz）；② `FmcSdram` 贡献的 `/memory-windows` `master_mask` 加入 `STM32H7_LTDC_MASTER_ID`；③ 补齐 32-bit 模式 50+ 根引脚的便捷构造与引脚校验。 | 中 |
| **G5** | **DMA Master ID 扩展（`LTDC = 10u`）与堆掩码同步** | `stm32h7_memory.c` 当前覆盖 ID `1..9`，且 `KRN_HEAP`/`SdramHeap` 掩码不含 LTDC | 在 `PartSelection.cs` 与 `stm32h7_variant.h` / `stm32h7_memory.c` 新增 `STM32H7_LTDC_MASTER_ID = 10u`（加 `_Static_assert` 双向锁死）：<br/>① 加入 `AXI_SRAM`、`D2_SRAM12`、`D2_SRAM3`、`FLASH`、`FMC_SDRAM1/2` 窗口的 `master_mask`；<br/>② 同步将 `STM32H7_LTDC_MASTER_ID` 加入 **`STM32H7_KRN_HEAP_MASTERS_MASK`**（保障无 SDRAM 小屏经 `OS_DMA_ALLOC_LARGE` 自动回退 `axi_heap`）与 **`PartSelection.SdramHeapMastersMask`**（保障 Path B `sdram_heap` 路由命中）。 | 中 |
| **G6** | **时钟树扩展（`Stm32H7Pll3Solver`、`PLL3R`-only & HAL 门控）** | `H723ClockPlan` 的 `UsesPll3R` 当前仅检查 I2C/ADC；且 H723 为 `OCTOSPI1/2` | ① 新增 `Stm32H7Pll3Solver` 在 `BuildFirmwareObject()` 跨主板与衍生板自动联合求解 `PLL3`；`H743ClockPlan` / `H723ClockPlan` 新增 `LtdcKerHz` 并支持 **`PLL3R`-only 模式（`Pll3P == 0 && Pll3Q == 0`，仅开 `RCC_PLLCFGR_DIVR3EN`）**；<br/>② 在 `stm32h7xx_hal_conf.h` 中按 `#ifdef CONFIG_STM32H7_LTDC` 启用 `HAL_LTDC_MODULE_ENABLED`；<br/>③ H743 双 Bank `QUADSPI`（2× `W25Q256JVEIQ` 64 MB）归入独立后续工作包，不阻塞 Display Phase 1。 | 中 |
| **G7** | **`ADC3` 16-bit 差异** | `stm32h7_adc.c` 已有 `is_adc3_v90` 分支与 `adc_scale_to_cal_bits` | H743 `ADC3` 为 16-bit（`is_adc3_v90 = false`），在 `modules/ST/soc/stm32/h7/host/STM32H743/H743HalRoutes.cs` 正确标注即可，C 驱动**零修改**！ | 低（已兼容） |

---

## 9. C# NativeAOT 集成预览、分阶段实施路线与验证计划

### 9.1 C# NativeAOT 零拷贝渲染与 RAII 写域映射预览

遵循全平台宏观宪法第 2 条与第 7 条（UTF-8 路径直调 + 零胶水 + `CancellationToken -> os_display_abort()`，不在 C# 侧注册 ISR `listener`；零堆名字符串、零手工 Cache 标志、零冗余 `SetBrightness`）：

```csharp
// 由 CSConfig 自动生成在 Devices.g.cs：
// public static ReadOnlySpan<byte> Display => "/dev/typed/display\0"u8;

using var disp = TypedDisplay.Open(Devices.Display); // 内部直调 os_display_open_path()
var info = disp.GetInfo();                           // WKS70WSV078-WCT: 1024x600, RGB888, fb_align=64

// 零堆名：内核经 OS_DMA_ALLOC_LARGE 自动落 Path B sdram_heap（无 SDRAM 板自动回退 axi_heap）
using var fb0 = disp.AllocFramebuffer();
using var fb1 = disp.AllocFramebuffer();
var buffers = new[] { fb0, fb1 };
int back = 0;

// 1. RAII MapCpu 自动追踪 CPU_DIRTY；先绘首帧再开电源（自动按 default_brightness_ppm 亮背光）
using (var view = buffers[back].MapCpu(DisplayMapMode.WriteDiscard))
{
    RenderSplash(view.AsSpan(), info.Width, info.Height, buffers[back].StrideBytes);
}
disp.Present(buffers[back], dirtyRects: default, DisplayPresentMode.Sync, deadlineMs: 100);
disp.SetPower(DisplayPowerState.On, deadlineMs: 200);

// 2. 主渲染循环（CancellationToken 自动挂接 os_display_abort()）
while (!ct.IsCancellationRequested)
{
    back ^= 1;
    ReadOnlySpan<DisplayRect> dirty;
    using (var view = buffers[back].MapCpu(DisplayMapMode.WriteDiscard))
    {
        dirty = RenderNextFrame(view.AsSpan(), info, buffers[back].StrideBytes);
    }
    disp.Present(buffers[back], dirty, DisplayPresentMode.Sync, ct, deadlineMs: 100);
}
// Dispose() 调用 os_display_close(h, deadline) 先停扫描静默总线，随后再释放 fb0/fb1
```

### 9.2 分阶段实施路线

| 阶段 | 工作包范围 | 核心交付物 |
| --- | --- | --- |
| **Phase 0：STM32H743XIH6 底座与 32-bit Bank2 SDRAM** | G1–G5 差量落地（`stm32h743/` 变体、MPU R6/R14 256K+32K 与 `D2_SRAM12`/`D2_SRAM3` 1:1 窗口、`__HAL_RCC_D2SRAM3_CLK_ENABLE()`、240-pin 封装表 `H743PinAfData.BuildTfbga240Bondout()` 与 AF 表、`dma.h` 3 项纯正交原语升级） | 串口控制台 + `FMC_SDRAM2 (0xD0000000)` 32 MB 32-bit @ 100 MHz memtest 与带宽实测通过 + Path B `sdram_heap` 挂载验证 |
| **Phase 1：显示族核心 + LTDC 单层全链路闭环（MVP）** | `OS_FAMILY_DISPLAY = 17u`（`display.h` / `backend/display.h` / `display_storage.h` / `display_internal.h` / `display_{core,commit,fb}.c` / `DisplayFamily.cs` + `os_pwm_open_device`）+ `Stm32H7Pll3Solver` + `stm32h7_ltdc.{h,c}` + `Ltdc.cs` + Host ASan 单测 + `typed_display_test` | STM32H743 Core Board V1.1 接 7" **`WKS70WSV078-WCT`**（`1024×600` IPS RGB888）59.995 Hz 稳态零撕裂、零 Underrun 实板验收 |
| **Phase 2：图形加速、双层叠加、SPI LCD 与触控协同** | 1. **已落地** 硬件双层叠加（`Layer 0 + Layer 1`、`os_display_commit()`、硬件色键、`Ltdc.MaxLayers = 2`、`display_test overlay`，详见 [designs/display-overlay.md](display-overlay.md)）；<br/>2. **已落地** 独立正交族 `OS_FAMILY_GFX2D = 18u`（见 [designs/gfx2d.md](gfx2d.md)，DMA2D `STM32H7_DMA2D_MASTER_ID = 11u`、保持 `AXI INI5` 默认 QoS `0` 低于 LTDC `INI6 = 15`，共享 `<nuttx/typed/surface.h>` `os_surface` 双行带自动写域状态机零冗余 Clean）；<br/>3. 芯片无关 SPI LCD 器件包（`LCD2` `SPI4` + `ST7789`/`ILI9341`）；<br/>4. **已落地** 独立电容触控器件包（`modules/Panels/devices/{ft5446u,gt9xx}/`，含 `I2C2` FocalTech **`FT5446U`** `CTP_INT=PB5`/`CTP_RST=PB12` 与 Goodix **`GT9xx`**）；<br/>5. **已落地** 双 Bank `QUADSPI`（`modules/ST/soc/stm32/h7/host/QspiFlash.cs` / `stm32h7_qspi_flash.c`，支持 2× `W25Q256JVEIQ`） | 全功能工业 HMI 演示（LVGL v9 / C# NativeAOT + `FT5446U` 5 点触控 + DMA2D 60 FPS 动画） |

### 9.3 验证与验收测试矩阵

1. **Host ASan 单元测试（`display_test` & `dma_test`）**：
   - `dma.h` 3 项纯正交原语全覆盖：`os_dma_alloc` 的 `OS_DMA_ALLOC_FAST` vs `OS_DMA_ALLOC_LARGE` 与 `OS_DMA_MASTER_CPU (0u)` 路由、`os_dma_resolve_range`、`os_dma_sync_range(CLEAN / INVALIDATE / CLEAN_INVALIDATE)`（含 `OS_CACHE_POLICY_NONE` 跳过与 `clean` 回退）；
   - 自动写域状态机 8 条迁移全覆盖：`fb_alloc` (`CLEAN`) / `fb_wrap` (`CPU_DIRTY`) / 作用域 `map_cpu`→`unmap_cpu`→`present`（验证延迟清理仅清脏带）/ LVGL 持久映射（每帧清理脏带）/ `HW_DIRTY`→`map_cpu(READ_WRITE)` 自动 `INVALIDATE` / `HW_DIRTY && !_cpu_mapped` 调用 `present()` 断言 **0 次 `CLEAN`** / `_cpu_mapped == true` 拒收并发硬件写（`OS_BUSY`）；
   - 双缓冲 `SYNC` 与 3 槽软件邮箱 `ASYNC`（核验绝不在 `VBR` 武装期间二次调用 `submit_layers`，`RRIF` 自动晋升 `d->layers[i].queued`、`os_display_fb_in_use()` 与 `fb_free` 拒收 3 槽任意在用缓冲、`flip_pending`、`frame_count`、`present_drops`）；
   - 运行中切换 `format`/`stride` 返 `OS_CONFIG_CONFLICT`；`fb_wrap` 传入 DTCM 返 `OS_DMA_UNREACHABLE`、非 64B 对齐返 `OS_ALIGNMENT_ERROR`；超 `CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS` 自动合并全帧 Clean；超时/`abort` 后迟到 `RRIF` 不误唤醒下一帧；`close(deadline)` 从 `ON`/`STANDBY`/`FAULT` 全态安全静默；
   - Host CSConfig 单测覆盖 `Stm32H7Pll3Solver` 跨主板+衍生板联合求解与冲突报错、`DisplayFamily.ValidateBoard()` → `DisplayFamily.ValidateDisplayBandwidth()`（`DisplayFamily.cs:303-313`）自动发现 SDRAM 的 `OSCFG_DISPLAY_BANDWIDTH` 拦截、`DisplayBacklight` 派发、`CFBP/CFBLL <= 8191` / `vfp >= 1` 与 28 引脚冲突拦截。
2. **STM32H743XIH6 Core Board V1.1 + `WKS70WSV078-WCT` 实板验收（`typed_display_test`）**：
   - `info`：核对 `1024×600`、`RGB888`、`59.995 Hz`（`59994 mHz`）、`pixel_clock_hz = 51201923`（`51.202 MHz`，`M=8/N=213/R=13`）、`fb_align = 64`；
   - `bars`：分别验证 `RGB888`（原生步长 `3072 B` 及通过 `fb_wrap` 传入填充步长 `3136 B` 验证 `HAL_LTDC_ConfigLayer_NoReload` + 显式 `CFBLR + 7` 0 像素偏移）与 `XRGB8888`（`X=0x00` 验证 `BF1=CA / CACR=0xFF` 不黑屏）标准 8 色阶彩条与 1 px 边框，开启 `BL_CTR (PB0)` 背光全程无白屏闪烁；
   - `tear`：60 FPS 高速横向滚动高亮竖线（双缓冲 `SYNC` 与 3 槽邮箱 `ASYNC`），肉眼/高速相机零撕裂，统计实际帧率 ≈ 60.0 FPS（`59.995 Hz`）；
   - `dirty`：对比 1024×600 全帧（1.76 MB）刷新 vs 64×64 局部脏矩形刷新的 CPU 耗时（验证 D-Cache Clean 耗时从 ~2.0 ms 降至 < 50 µs）；
   - `stress`：在 `WKS70WSV078-WCT` 1024×600 RGB888 59.995 Hz（`51.202 MHz` PCLK，153.6 MB/s 有效行期峰值）连续翻页的同时，并行起后台线程对 `sdram_heap` 执行大块 `memcpy` 压力测试 60 秒，核验 **`underrun_count == 0` 且 `tx_error_count == 0`**（验证 `GPV->AXI_INI6_READ_QOS = 0x0Fu` 与 100 MHz 32-bit SDRAM 裕量）；
   - `lifecycle`：循环执行 20 次 `open → fb_alloc → map_cpu/unmap_cpu → present → power ON → close → fb_free`，遍历 `os_dma_heap_count()` 并以 4 参 `os_dma_get_heap_info(idx, &info, name_buf, sizeof(name_buf))` 定位 `"sdram_heap"` 核验 `alloc_count == 0`（零泄漏），随后干净执行 `os_dma_unregister_heap("sdram_heap")`。

---

## 10. 已拍板架构决策（Locked Decisions）

1. **纯净显示扫描族（`OS_FAMILY_DISPLAY = 17u` / `OS_DOMAIN_DISPLAY = 19u`）**：严禁混入触控（独立 `FT5446U` 输入器件包）、DMA2D（独立正交族 `OS_FAMILY_GFX2D = 18u`，见 [designs/gfx2d.md](gfx2d.md)）或上游 `/dev/fb0` 耦合；背光统一通过可辨识联合 `DisplayBacklight` 收敛为单字段 `backlight_dev`（按 `->family` 派发 `OS_FAMILY_PWM` / `OS_FAMILY_GPIO`，补齐 `os_pwm_open_device()` 并延迟至 `os_display_open()` 打开）。
2. **共享 `<nuttx/typed/surface.h>` 自动写域缓存所有权（零手工 Cache 标志）**：采用跨族共享值对象 `os_surface`（`<= 32 B` on 32-bit / `<= 40 B` on 64-bit，私有 `_addr`，无 `_dma_addr` 残留）与双行带状态机，提供自包含 `os_surface_map_cpu` / `os_surface_map_cpu_rect` / `os_surface_map_cpu_ro` / `os_surface_unmap_cpu` / `os_surface_wrap_ro`；彻底删除 `NO_CACHE_CLEAN` 陷阱标志，`os_display_present()` 收敛为二元 `os_display_present_mode`（`SYNC` / `ASYNC`），自动同时满足纯 CPU 30× 脏带提速、LVGL 持久映射、CPU↔DMA2D 混合一致性与纯 DMA2D→LTDC 零 Clean (< 1 µs) 直通。
3. **纯正交域无关 `<nuttx/typed/dma.h>`**：Delete-First 统一 `os_dma_alloc(master_id, policy, ...)`（`OS_DMA_MASTER_CPU = 0u`、`OS_DMA_ALLOC_FAST / LARGE`）+ `os_dma_resolve_range` + 对称 `os_dma_sync_range(CLEAN / INVALIDATE / CLEAN_INVALIDATE)`，LTDC 与 SPI LCD 共享同一行分配代码，彻底删除公开 API 中的 `heap_name`。
4. **剥离全部 HAL 泄漏与仪式**：`dma_master_id` 退居 `os_display_backend`；删除 `os_display_set_background_rgb()`、`os_display_fmt_mask`（改用 `OS_PIXEL_FMT_BIT`）与 `os_display_state` 裸 DMA 地址（改用 `bool flip_pending` + `os_display_fb_in_use()`）；以共享 3 字段 `os_surface_spec` 服务 `fb_alloc`（支持 `NULL`）与 6 参 `fb_wrap`。
5. **硅级红线与 3 槽软件邮箱**：禁用 `HAL_LTDC_ConfigLayer()`，强制 `HAL_LTDC_ConfigLayer_NoReload()` + 显式 `CFBLR = (stride << 16) | (active_bytes + 7)`、`XRGB8888` 必配 `BF1=CA / CACR=0xFF`、`GPV->AXI_INI6_READ_QOS = 0x0Fu`；以 `d->layers[i].{front, pending, queued, stage}` 根除 `CFBAR`/`VBR`/`RRIF` 竞态并明确 3/4 缓冲占用模型；`close(deadline)` 全态安全静默停机。
6. **声明式 `board.cs`（~5 行点屏，零手算 PLL3）**：新增 `Stm32H7Pll3Solver` 自动跨主板与衍生板联合求解 `PLL3`；以完整 `RgbPanel` 数据记录、`LtdcPins` 与 1 行 `with { Panel = ... }` 衍生板切换落位 Gate 1；`DisplayFamily.ValidateBoard()` → `DisplayFamily.ValidateDisplayBandwidth()`（`DisplayFamily.cs:303-313`）自动发现同板 SDRAM 校验 `OSCFG_DISPLAY_BANDWIDTH`；`CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS` 为全帧合并阈值（绝不拒收合法调用）。
7. **STM32H743XIH6 关键前置修补**：H743 D2 SRAM 精准拆分为 **MPU R6（`D2_SRAM12` 256 KB）+ R14（`D2_SRAM3` 32 KB）** 1:1 窗口并显式开启 `__HAL_RCC_D2SRAM3_CLK_ENABLE()`，参数化 `Stm32H7Chip.cs` 的 `D2/D3` 尺寸，补齐 `PWR_LDO_SUPPLY`、`FmcClockSource.Pll2R` 100 MHz SDCLK、`STM32H7_LTDC_MASTER_ID = 10u`（同步纳入 `KRN_HEAP` 与 `SdramHeap` 掩码）及 `HAL_LTDC_MODULE_ENABLED` 门控。
