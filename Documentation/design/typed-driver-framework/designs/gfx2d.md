# 强类型 2D 图形加速外设族（`OS_FAMILY_GFX2D`）与 STM32H7 DMA2D 设计规范

> **文档状态**：**IMPLEMENTED**（已按 Gate A v2 规范落地实现于 `nuttx/drivers/typed/gfx2d/` 与 `modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_dma2d.c`，并通过 Host Clang ASan、CSConfig 及实板验收）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-1..17 & ADR-005 全可缓存内存 + 内核全托管 DMA）、[designs/display-ltdc.md](display-ltdc.md)（`OS_FAMILY_DISPLAY = 17u` 与自动写域所有权）、[designs/memory-manager.md](memory-manager.md)（双表正交 + 多域独立堆）、[designs/sdram-runtime-partitioning.md](sdram-runtime-partitioning.md)（路径 B 运行期 SDRAM 切分）  
> **核心标识**：**`OS_FAMILY_GFX2D = 18u`**、错误域 **`OS_DOMAIN_GFX2D = 20u`**、STM32H7 总线主控 **`STM32H7_DMA2D_MASTER_ID = 11u`**（`AXI INI5`）、启动层级 **`OS_INIT_LEVEL_BUS = 30u`**、逆序卸载秩 **`TeardownOrder = 45`**（追加于 `usb_net = 44` 之后，逆序卸载时早于 `usb_*`、`DisplayFamily = 40` 与 DMA/GPIO 停止）  
> **核心原则**：**零耦合共享表面契约（`<nuttx/typed/surface.h>`，`<= 32 B` on 32-bit / `<= 40 B` on 64-bit，100% ISA 无关）、双行带自动写域缓存状态机（零手工 `NO_CACHE_SYNC` 陷阱）、代数命令联合（零 `void*` / 零互斥双空指针）、共享多会话 + ISR 链式同步批处理、100% ST 官方 `HAL_DMA2D_*` + 官方 `LL_DMA2D_Get*`（零裸寄存器写入）**，统一覆盖 **STM32H743 / H723 `DMA2D`（Chrom-ART v2）**、**NXP i.MX RT `PXP`**、**ESP32-P4 `PPA`**、**Renesas `DRW`** 与 **无头软件 Mock**。

---

## 1. 产品定位、正交架构边界与铁律落位

### 1.1 职责边界：什么属于 / 什么绝不属于 `OS_FAMILY_GFX2D`

按照“高内聚、绝对正交、零兼容性包袱（Delete-First）”原则，`OS_FAMILY_GFX2D` 严格聚焦于**内存到内存 2D 光栅加速（填充、半透明叠加、格式转换拷贝、Porter-Duff SrcOver 混合、固定背景展平、抗锯齿 `A8` 掩码着色）**，与显示扫描输出、摄像头采集和编解码彻底解耦：

| 关注点 | 归属决策 | 架构理由 |
| --- | --- | --- |
| **2D 填充 / 半透明填充 / Blit+PFC / SrcOver 混合 / 固定背景展平 / `A8` 字形掩码着色 / ISR 链式同步批处理** | **属于 `OS_FAMILY_GFX2D = 18u`** | 覆盖所有嵌入式 2D 硬件加速器（`DMA2D` / `PXP` / `PPA` / `DRW`）的最小正交代数核；既服务有屏 UI 加速，也支持无屏板（`CONFIG_OS_DISPLAY=n`）离线图像处理。 |
| **像素格式枚举、`os_rect`、`os_surface` 描述符与自动写域缓存状态机** | **下沉至零依赖共享契约 `<nuttx/typed/surface.h>`** | `display`、`gfx2d` 以及未来 `camera`（DCMI）/ `jpeg`（JPGDEC）共享同一像素表面值对象；彻底消灭跨族 `#ifdef CONFIG_OS_DISPLAY` 耦合与 $O(N^2)$ 适配层。 |
| **显示面板时序、连续扫描输出、VSYNC 翻页、背光与复位** | **不属于**（`OS_FAMILY_DISPLAY = 17u`） | 扫描输出与内存光栅引擎时钟/总线/会话语义完全正交（显示为单会话独占，2D 加速为共享多会话无状态计算）。 |
| **3D 管线、矢量路径光栅化、字体解析、窗口管理器** | **不属于**（应用 / LVGL / Avalonia / Skia） | 内核驱动框架仅提供确定性、零堆热路径、带截止时间的同步硬件原语。 |
| **JPEG 硬解（`JPGDEC`）/ 摄像头采集（`DCMI`）/ `CLUT` 调色板与 `YCbCr` 解码** | **不属于 Phase 1** | `JPGDEC` / `DCMI` 属独立外设族；`CLUT`（`L8`/`L4`）与 `YCbCr` 4:2:0/4:2:2 仅在需要时通过增量能力位扩展，一期严守总纲 §2.5“不为假想需求预留机制”。 |

> **命名说明**：[designs/display-ltdc.md](display-ltdc.md) 第 1.1 / 9.2 节中曾以 `OS_FAMILY_BLIT` 作为 Phase 2 占位名。鉴于本族同时涵盖纯色填充、半透明叠加、像素格式转换、双源混合、固定背景展平及 `A8` 掩码字形着色（且面向 `PXP` / `PPA` / `DRW` 可增量扩展缩放与旋转），正式定名为 **`OS_FAMILY_GFX2D`**；WP5 同步更新 `display-ltdc.md` 占位引用以保持全仓唯一命名。

### 1.2 总体分层架构

```mermaid
flowchart TB
  subgraph App["应用与图形栈（100% 芯片无关，零 void*，零手工 Cache 标志）"]
    CSApp["C# NativeAOT / Avalonia / Skia\n(TypedGfx2d + OsSurface + Devices.g.cs)"]
    CApp["C 应用 / LVGL v9 lv_draw_dma2d / typed_gfx2d_test\n(OS_ALIAS_GFX2D -> os_gfx2d_open)"]
  end

  subgraph Shared["零依赖共享像素表面契约 (<nuttx/typed/surface.h>, platform/surface.c)"]
    SURF["os_pixel_format · os_rect · os_surface (<=32 B 32-bit / <=40 B 64-bit)\n双行带自动写域状态机: cpu_dirty [y0,y1) ∩ hw_dirty [y0,y1) = ∅\nos_surface_map_cpu / map_cpu_rect / map_cpu_ro / unmap_cpu / wrap_ro / free"]
  end

  subgraph Families["绝对正交的外设族（彼此零 #ifdef 交叉依赖）"]
    DISP["OS_FAMILY_DISPLAY = 17u\n(<nuttx/typed/display.h>)\n3槽邮箱 (含解析后 dma_addr) · VSYNC/RRIF · 背光"]
    GFX["OS_FAMILY_GFX2D = 18u\n(<nuttx/typed/gfx2d.h>)\n共享多会话 · FIFO 仲裁 · 原子批校验\nISR 链式分块执行 (chunk = 16)"]
    FUT["未来扩展族 (Zero Churn)\nCAMERA (DCMI) / JPEG (JPGDEC)"]
  end

  subgraph Mem["OS 多内存域管理器 (<nuttx/typed/dma.h>)"]
    WIN["表 1: /memory-windows\nos_dma_resolve_range · os_dma_sync_range"]
    HEAP["表 2: 独立堆链表\nos_dma_alloc(master_id, FAST | LARGE)"]
  end

  subgraph Backends["异构 2D 后端（4 槽零 void* os_gfx2d_backend_ops）"]
    DMA2D["STM32H7 DMA2D 驱动 (Stage 30)\n100% HAL_DMA2D_* + LL_DMA2D_Get* (零裸寄存器)\nDMA2D_LOM_BYTES · AXI INI5 (QoS=0)\nAMTCR DeadTime · H743/H723 共用"]
    OTHER["未来后端: NXP PXP / ESP32-P4 PPA\nRenesas DRW / Host Software Mock"]
  end

  CSApp --> DISP
  CSApp --> GFX
  CApp --> DISP
  CApp --> GFX
  DISP --> SURF
  GFX --> SURF
  FUT -.-> SURF
  SURF --> WIN
  SURF --> HEAP
  GFX --> WIN
  GFX --> DMA2D
  GFX -.-> OTHER
```

### 1.3 七条架构美学铁律与六条资源树/CSConfig 铁律落位核对

| 铁律 | 本设计中的强制落位措施 |
| --- | --- |
| **纯声明式真相** | `board.cs` 仅需 **1 行** `new Dma2d("gfx0", H743.DMA2D)`；0 GPIO 引脚、无需传 `ClockPlan`（固定直连 `HCLK3`，无核时钟 MUX）；`AHB3` RCC 时钟（`hal_periph_clk = 0UL`）、`DMA2D_IRQn = 90`（`stm32h7_irq`）与 `STM32H7_DMA2D_MASTER_ID = 11u` 由芯片路由表自动推导。 |
| **零防呆标志（Zero Footgun Flags）** | 彻底拒绝 `NO_CACHE_CLEAN` / `SKIP_INVALIDATE` 等手工标志；`os_surface` 内建双行带 `[cpu_dirty_y0, y1)` + `[hw_dirty_y0, y1)` + `_cpu_band_croppable` 自动维护一致性。拒绝 `bg == NULL` 隐式双含义，拒绝 `alpha = 0` 零初始化隐形陷阱（`alpha_mode = OS_GFX2D_ALPHA_PASSTHROUGH = 0`）。 |
| **绝对正交分层、零实现泄露** | `gfx2d.c` 与 `display_{core,commit,fb}.c` **零相互 `#include`、零 `#ifdef CONFIG_OS_DISPLAY` / `CONFIG_OS_GFX2D`**；`os_surface` 零 `_dma_addr` 残留且标志采用族无关 `OS_SURFACE_DEVICE_MANAGED`；公开头零 `void*`、零 ST 专有概念（无 `FGPFCCR` / `LOM` / `OCOLR` / `RedBlueSwap` / `DeadTime`）；`boot.c` 与 `NuttXFamilyRegistry.cs` **0 行改动**；后端虚表严格拆离 ISR 安全非阻塞 `start()`（返回 `OS_PENDING` / `OS_OK`）与线程态阻塞 `abort_hw()`。 |
| **Delete-First & 零拷贝粘贴** | 直接删除 `display.h` 中重复的 `os_display_fb` / `os_display_pixel_format` / `os_display_rect` / `os_display_fb_map_cpu`（零兼容性 typedef 包装层）；H743 与 H723 100% 共享同一份 `stm32h7_dma2d.c`；6 个 `static inline` 便捷函数与 6 个 `os_gfx2d_op` 严格 1:1 对称，底层只有 **1 套** `os_gfx2d_submit_batch()` 执行引擎。 |
| **优先官方 HAL，零裸寄存器** | `stm32h7_dma2d.c` **100% 使用 ST 官方 `HAL_DMA2D_*` API、官方 `__HAL_DMA2D_*` 宏、`<stm32h7xx_ll_dma2d.h>` 只读 `LL_DMA2D_Get*` 探针与既有加锁 `stm32h7_ll_bus_clock_control()`**，零手写 `WRITE_REG` / `MODIFY_REG` / 裸位域操作；`AXI INI5` 保持硬件复位默认 QoS `0`（低于 LTDC `INI6 = 15`），无需直写 `GPV`。 |
| **架构优雅优先于极致省字节** | `os_surface` 删除 `_dma_addr` 后自然收敛为 **32 B**（32 位目标）/ **40 B**（64 位目标）；`os_gfx2d_hw_op` 传递完整 `uint32_t *_stride_bytes`（32 位 `40 B` / 64 位 `56 B`）保持跨 ISA 与跨 SoC 通用性；`chunk_ops[CONFIG_OS_GFX2D_BATCH_CHUNK]`（默认 `16 × 40 = 640 B` @ 32-bit）驻留 `os_gfx2d_dev` 池，零栈污染。 |
| **资源树 & CSConfig 六条铁律** | ① 资源树只放物理事实（`DMA2D_BASE`、`IRQ 90`、`AHB3`、可选 `deadTimeCycles`）；② 唯一软件调优参数 `CONFIG_OS_GFX2D_BATCH_CHUNK` 声明于 `nuttx/drivers/typed/gfx2d/CSConfig.cs`（及同步 `Kconfig`，默认 `16`，范围 `1..64`），零孤儿 `OS_CFG_*` 宏；③ 零 `static g_*[MAX_N]` 静态池（族层 `os_typed_registry` 侵入式单链表 + CSConfig `dev_pool`，底层 `OS_DRIVER_WITH_PRIV`）；④ 无限动态会话（低频 `open` 调 `os_typed_zalloc`），I/O 热路径与 ISR **0 堆分配**；⑤ 零写死 `32u` 缓存行宽（后端报 `surface_align_bytes = 1u`，由 `os_dma_cache_line_bytes()` 自动推导）；⑥ 零冗余定长字符串槽。 |

### 1.4 跨 SoC 可移植性证明矩阵

公开头 `<nuttx/typed/gfx2d.h>` 不含任何 ST `DMA2D` 概念。同一套 6 元代数操作与能力位可无缝映射到主流 MCU 2D 引擎：

| 抽象概念 | STM32H7 `DMA2D` | NXP i.MX RT `PXP` | ESP32-P4 `PPA` | Renesas RA8 `DRW` (Dave2D) | Host Software Mock |
| --- | --- | --- | --- | --- | --- |
| `OS_GFX2D_OP_FILL` | `DMA2D_R2M` | `PS` solid fill | `PPA_TRANS_MODE_FILL` | `d2_renderbox` (opaque) | `for` pixel fill (`OS_OK`) |
| `OS_GFX2D_OP_FILL_BLEND` | `DMA2D_M2M_BLEND_FG`（0 FG 读带宽） | `AS` color-key/const over `PS` | `PPA_BLEND` (fixed FG) | `d2_renderbox` (alpha) | SrcOver const (`OS_OK`) |
| `OS_GFX2D_OP_BLIT` | `DMA2D_M2M` / `DMA2D_M2M_PFC`（自动） | `PS/AS` copy + CSC | `PPA_SRM` (scale=1) | `d2_setblitsrc` + `d2_blitcopy` | pixel convert (`OS_OK`) |
| `OS_GFX2D_OP_BLEND` | `DMA2D_M2M_BLEND` | `AS` SrcOver `PS` | `PPA_BLEND` (2-input) | `d2_blitcopy` (SrcOver) | SrcOver 2-src (`OS_OK`) |
| `OS_GFX2D_OP_BLEND_BG` | `DMA2D_M2M_BLEND_BG`（0 BG 读带宽） | `AS` over `PS` solid bg | `PPA_BLEND` (fixed BG) | 2-step fill+blit | SrcOver const bg (`OS_OK`) |
| `OS_GFX2D_OP_MASK_BLEND` | `DMA2D_M2M_BLEND` + `DMA2D_INPUT_A8` | `A8` overlay tint | `PPA_BLEND` (`A8` fix color) | `d2_blitcopy` (`d2_mode_alpha8`) | tinted `A8` blend (`OS_OK`) |
| 非 `bpp` 整除步长 | `DMA2D_LOM_BYTES` (`CAP_BYTE_STRIDE`) | 字节 pitch 原生支持 | 字节 stride / 对齐约束 | 按 `src_align_bytes` 校验 | 原生字节步长 |
| `surface_align_bytes` | `1u`（核层自动取 `max(cache_line, 1)` = `32u`） | `8u` / `16u` | `4u` / cache-line | `4u` | `1u` |
| `src_align_bytes` | `1u`（叠加格式自然对齐 `1/2/4 B`） | `4u` 或 `8u` | `4u` / cache-line | `4u` | `1u` |
| 硬件步长输入 | `stride - width * bpp`（`<= 65535`） | 直接读取 `op->*_stride_bytes` | 直接读取 `op->*_stride_bytes` | 直接读取 `op->*_stride_bytes` | 直接读取 |
| 异步 / 同步返回 | `start()` 返 `OS_PENDING` + IRQ `on_done` | `OS_PENDING` + IRQ | `OS_PENDING` + IRQ | `OS_PENDING` + IRQ | 返 `OS_OK`（迭代无递归）或模拟 `OS_PENDING` |
| Phase 2 增量扩展 | `CLUT` / `YCbCr`（新增 `CAP_*` 位） | 缩放/旋转（新增 `OP_TRANSFORM`） | 缩放/旋转/镜像 | 抗锯齿矢量扩展 | 参考实现 |

---

## 2. 零耦合共享像素表面契约（`<nuttx/typed/surface.h>`）与双行带自动写域状态机

### 2.1 三方案深度权衡与 Delete-First 拍板

`display` 与 `gfx2d` 如何在零耦合的前提下共享帧缓冲、离线纹理与只读 Flash 资源？对比三种架构方案：

| 方案 | 描述 | 优点 | 致命缺陷 | 裁决 |
| --- | --- | --- | --- | --- |
| **方案 1：双份类型 + `#ifdef` 互调** | `gfx2d.h` 另造 `os_gfx2d_pixel_format` 与 `os_gfx2d_buf`，`gfx2d.c` 内 `#ifdef CONFIG_OS_DISPLAY` 调 `os_display_fb_begin_hw_write()` | 不改 `display.h` | ① `gfx2d` 反向耦合 `display`；② 像素格式枚举与 `bpp` 表重复维护；③ 应用需手工互转或调两套 `map_cpu`；④ 未来 `camera` / `jpeg` 接入时退化为 $O(N^2)$ `#ifdef` 蜘蛛网。 | **否决** |
| **方案 3：非拥有视图 + 外部投影** | `os_gfx2d_surface` 作为轻量非拥有视图，提供 `os_gfx2d_from_display_fb()` 投影 | 表面上不改 `display.h` | **写域所有权分裂！** 投影副本无法自动把 `HW_DIRTY` 回写至原 `os_display_fb`（否则必须藏回指 `uint8_t *_domain_ptr` 破坏平坦值类型语义、引入悬垂指针风险并让 C# NativeAOT 无法安全 blittable 传递）。 | **否决** |
| **方案 2：共享 `<nuttx/typed/surface.h>`（Delete-First）** | 提炼极简零依赖共享值对象 `os_surface`（**32 B**）、`os_pixel_format`、`os_rect` 及双行带自动写域状态机（`platform/surface.c`）；`display.h` 直接采用并删除重复定义 | ① **`display_{core,commit,fb}.c` ↔ `gfx2d.c` 绝对零耦合**；② 无头板（`CONFIG_OS_DISPLAY=n`）原生可用；③ 同一 `os_surface` 无缝贯穿 `display` / `gfx2d` / 未来 `camera` / `jpeg`，**0 强转、0 适配、0 手工同步**；④ C# NativeAOT 单一平坦值类型；⑤ 复用统一 `alloc/wrap` 校验代码。 | 需一次性升级既有 `display` 及构建/测试配套文件（零兼容性 typedef 残留）。 | **采纳** |

**实查精确 Delete-First 影响面（完整清单，零遗漏）**：
1. `nuttx/include/nuttx/typed/display.h`（采用 `os_surface` / `os_pixel_format` / `os_rect` / `os_surface_spec`，删除旧重复类型与 `os_display_fb_map_cpu`/`unmap_cpu`）
2. `nuttx/include/nuttx/typed/backend/display.h`（`start_scanout` / `submit_layers` 经 `os_display_layer_hw` 携带解析后的 `uintptr_t dma_addr`，删除 `os_display_fb_begin_hw_write`/`end_hw_write`）
3. `nuttx/include/nuttx/typed/backend/display_storage.h`（多层 3 槽扫描邮箱使用内部 `os_display_layer_slot { os_surface surf; uintptr_t dma_addr; ... }`）
4. `nuttx/drivers/typed/display/display_{core,commit,fb}.c`（及 `display_internal.h`，复用 `os_surface_*_for_master` / `os_surface_clean_cpu_band` / `os_surface_sync_for_cpu_read`，`present()` / `commit()` 现场 `os_dma_resolve_range` 并校验 `OS_SURFACE_DEVICE_MANAGED | OS_SURFACE_EXTERNAL`）
5. `modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_ltdc.c`（从 `os_display_layer_hw.dma_addr` 读取解析后的总线地址，零 `fb->_dma_addr` 残留）
6. `nuttx/drivers/typed/tests/test_display_family.c`（迁移类型名；更新 `:580-584` 惰性 `CPU_DIRTY` 断言；更新 `:595` Flash RO 开机图改用 `os_surface_wrap_ro()`）
7. `apps/testing/typed_display_test/typed_display_test_main.c`（迁移 `os_surface` / `os_pixel_format` / `os_surface_map_cpu`）
8. `nuttx/drivers/typed/tests/CMakeLists.txt`（按 `TYPED_NEED_SURFACE` 将 `platform/surface.c` 加入 `TYPED_FAMILY_SRCS`）
9. `nuttx/drivers/typed/Kconfig` + 新增 `nuttx/drivers/typed/gfx2d/Kconfig`（保持上游 `Kconfig` 与 `convert.py --sync-upstream` 同步）
10. Host C#：`nuttx/tools/CSConfig/Hosts/NuttX/Families/DisplayFamily.cs`（`MapPixelFormat` 宏名改为 `OS_PIXEL_FMT_*`，**底层枚举数值 `1..4` 不变**）、`nuttx/tools/CSConfig/Tests/DisplayFamilyChecks.cs`、`nuttx/tools/CSConfig/Tests/BlockFamilyChecks.cs`（`:65-91` 期望包序追加于 `"usb_net"` (`44`) 之后加入 `"gfx2d"`，映射表加入 `("gfx2d", "OS_FAMILY_GFX2D")`）
11. *(诊断检视)* NSH 统一检视命令 `lsdev`（`apps/system/lsdev/lsdev_main.c`，见 [designs/lsdev.md](lsdev.md)）经 `os_platform_find_family()` 动态解析 `OS_FAMILY_GFX2D` 族名，零硬编码 `switch` 表

> **零兼容性包袱铁律**：不保留 `typedef os_surface os_display_fb;` 或旧 `OS_DISPLAY_FMT_*` 兼容宏别名，WP1 一步到位收敛为全仓唯一真相源。

### 2.2 自描述像素格式（`os_pixel_format`）与自然对齐

不向公开命令结构体暴露厂商专有的 `bool red_blue_swap` 标志；而是将 **RGB 与 BGR 字节序**直接编码进自描述的 `os_pixel_format` 枚举中（按**显式低址 → 高址内存字节序**定义，同时覆盖小端与大端 ISA；打包 16-bpp 格式采用小端内存字节序，大端 CPU 按 16 位字读写时须做字节交换，与 DRM FourCC / Skia / LVGL / PNG 精确对齐），并附带通用**自然像素对齐** `os_pixel_format_natural_align(fmt)`：

| 枚举常量 | 值 | Bpp | 自然对齐 | 小端内存字节序（低址 → 高址） | 含 Alpha？ | DMA2D 输入 | DMA2D 输出 |
| --- | :---: | :---: | :---: | --- | :---: | --- | --- |
| `OS_PIXEL_FMT_RGB565` | `1u` | 2 | **2 B** | `[G2:0\|B4:0, R4:0\|G5:3]` | 否 | `INPUT_RGB565` | `OUTPUT_RGB565` |
| `OS_PIXEL_FMT_RGB888` | `2u` | 3 | **1 B** | `[B8, G8, R8]`（LE `0x00RRGGBB`） | 否 | `INPUT_RGB888` | `OUTPUT_RGB888` |
| `OS_PIXEL_FMT_XRGB8888` | `3u` | 4 | **4 B** | `[B8, G8, R8, X8]`（`X` 读忽略） | 否 | `INPUT_ARGB8888` + `REPLACE(0xFF)` | `OUTPUT_ARGB8888` |
| `OS_PIXEL_FMT_ARGB8888` | `4u` | 4 | **4 B** | `[B8, G8, R8, A8]`（直通 Alpha） | **是** | `INPUT_ARGB8888` | `OUTPUT_ARGB8888` |
| `OS_PIXEL_FMT_ARGB1555` | `5u` | 2 | **2 B** | `[G2:0\|B4:0, A1\|R4:0\|G4:3]` | **是** | `INPUT_ARGB1555` | `OUTPUT_ARGB1555` |
| `OS_PIXEL_FMT_ARGB4444` | `6u` | 2 | **2 B** | `[G3:0\|B3:0, A3:0\|R3:0]` | **是** | `INPUT_ARGB4444` | `OUTPUT_ARGB4444` |
| `OS_PIXEL_FMT_A8` | `7u` | 1 | **1 B** | `[A8]`（抗锯齿覆盖掩码/字形） | **是**（仅 α） | `INPUT_A8`（仅 `MASK_BLEND`） | **不支持**（无 `OUTPUT_A8`） |
| `OS_PIXEL_FMT_BGR888` | `8u` | 3 | **1 B** | `[R8, G8, B8]`（PNG/JPEG 字节序） | 否 | `INPUT_RGB888` + `RB_SWAP` | `OUTPUT_RGB888` + `RB_SWAP` |
| `OS_PIXEL_FMT_XBGR8888` | `9u` | 4 | **4 B** | `[R8, G8, B8, X8]`（Skia `RGBX`） | 否 | `INPUT_ARGB8888` + `RB_SWAP` + `REPLACE(0xFF)` | `OUTPUT_ARGB8888` + `RB_SWAP` |
| `OS_PIXEL_FMT_ABGR8888` | `10u` | 4 | **4 B** | `[R8, G8, B8, A8]`（Skia/stb `RGBA`） | **是** | `INPUT_ARGB8888` + `RB_SWAP` | `OUTPUT_ARGB8888` + `RB_SWAP` |

> **自然对齐说明**：`A8`/`RGB888`/`BGR888` 自然对齐为 **`1 B`**（完整保留 64 B 填充 `RGB888` 步长 `1472 B` 与 FreeType 紧排 `A8` 字形 `stride = 13 B`）；16-bpp 格式要求 **`2 B`** 对齐，32-bpp 格式要求 **`4 B`** 对齐。Phase 1 对所有 `src`/`fg`/`bg`/`mask` 强制校验 `(bus_addr % max(info.src_align_bytes, nat_align)) == 0u` 且 **`(height == 1u) || (stride_bytes % max(info.src_align_bytes, nat_align) == 0u)`**，违者返回 `OS_ALIGNMENT_ERROR`。

**刻意排除项说明（硅片诚实性与勘误）**：
- **为何一期不含 `L8`**：STM32H7 `DMA2D_INPUT_L8`（`stm32h7xx_hal_dma2d.h:239`）为 **CLUT 间接索引格式**，并非直接 `R=G=B=L` 灰度，需预先通过 `HAL_DMA2D_CLUTStartLoad_IT` 加载 256 项 `FGCMAR` 查表；一期不引入 CLUT 机制。
- **为何一期不含 `A4` / `L4`**：4-bit 打包格式要求像素宽 `NLR.PL` 为偶数（奇数触发 `CEIF`）且 `bpp` 非整字节；一期所有格式均为整数 `1/2/3/4` 字节。
- **为何 `RGB565_BE` 归入 Phase 2 SPI LCD（含 ST Errata ES0392 §2.2.29 警示）**：① STM32H7 `DMA2D_OPFCCR.SB`（`DMA2D_BYTES_SWAP`）仅存在于**输出 FIFO**（输入 `FGPFCCR` 无 `SB` 位）；② **依据 ST 勘误表 ES0392 §2.2.29，STM32H742/743/750/753 硅片实际上未实现 `DMA2D_OPFCCR.SB` 位（写入无效、恒读 `0`）！** 因此在 H743 上驱动 `ST7789`/`ILI9341` 大端 RGB565 SPI LCD 时应直接使用 SPI 16-bit 帧模式传输（无需 DMA2D 交换字节）；在后续支持该位的新款 H7 型号上，Phase 2 须在 `probe()` 中通过 **`LL_DMA2D_GetOutputSwapMode()`**（`stm32h7xx_ll_dma2d.h:797`）回读探测确认后再将 `OS_PIXEL_FMT_RGB565_BE` 置入 `supported_dst_formats`。

### 2.3 `os_surface` 内存布局（`<= 32 B` 32-bit / `<= 40 B` 64-bit）、只读安全与误释守卫

**彻底删除 `_dma_addr`**：在多主控、可重映射总线地址或运行期更新 `/memory-windows` 的系统中，把单一主控的 `_dma_addr` 缓存进跨族共享值对象会破坏正交性（`gfx2d` 本就每次调用 `os_dma_resolve_range()`，且 `os_display_present()` 运行在 60 Hz 线程态，单次解析 7 个窗口仅耗时 ~30 ns）。移除 `_dma_addr` 后，**`os_surface` 紧凑收敛至 `32 B`（32 位目标，4 B `uintptr_t`）/ `40 B`（64 位目标，8 B `uintptr_t`）**，跨 ARM / AArch64 / RISC-V / PowerPC / x86 完全 ISA 无关：

```c
/* 32-bit (sizeof(uintptr_t)==4, -fno-short-enums): 32 B; 64-bit (sizeof(uintptr_t)==8): 40 B */
typedef struct os_surface
{
  union
  {
    uint8_t       *rw;        /* 私有：可写 RAM 缓冲基址 */
    const uint8_t *ro;        /* 私有：只读 ROM/Flash/XIP 缓冲基址（零去 const 强转） */
  } _addr;                    /* 32-bit:  0..3  (4 B) | 64-bit:  0..7  (8 B) */
  uint32_t        size_bytes; /* 32-bit:  4..7  (4 B) | 64-bit:  8..11 (4 B) */
  uint32_t        stride_bytes;/* 32-bit: 8..11 (4 B) | 64-bit: 12..15 (4 B) */
  os_pixel_format format;     /* 32-bit: 12..15 (4 B) | 64-bit: 16..19 (4 B) */
  uint16_t        width;      /* 32-bit: 16..17 (2 B) | 64-bit: 20..21 (2 B) */
  uint16_t        height;     /* 32-bit: 18..19 (2 B) | 64-bit: 22..23 (2 B) */
  uint16_t        _cpu_dirty_y0; /* 32-bit: 20..21 (2 B) | 64-bit: 24..25 (2 B) */
  uint16_t        _cpu_dirty_y1; /* 32-bit: 22..23 (2 B) | 64-bit: 26..27 (2 B) */
  uint16_t        _hw_dirty_y0;  /* 32-bit: 24..25 (2 B) | 64-bit: 28..29 (2 B) */
  uint16_t        _hw_dirty_y1;  /* 32-bit: 26..27 (2 B) | 64-bit: 30..31 (2 B) */
  uint8_t         flags;         /* 32-bit: 28     (1 B) | 64-bit: 32     (1 B): os_surface_flags */
  uint8_t         _map_state;    /* 32-bit: 29     (1 B) | 64-bit: 33     (1 B): 0=NONE, 1=RW, 2=RO */
  bool            _cpu_band_croppable; /* 32-bit: 30 (1 B) | 64-bit: 34 (1 B): 仅整面 map_cpu 允许按 dirty_rects 裁剪 */
  /* 自然尾对齐填充: 32-bit 1 B -> 32 B | 64-bit 5 B -> 40 B */
} os_surface;
```

**五项关键优雅设计**：
1. **显示多层 3 槽邮箱独占解析后 `dma_addr`**：`os_display_commit()` / `os_display_present()` 在线程态调用 `os_dma_resolve_range(d->hw->dma_master_id, os_surface_cpu_addr_uptr(fb), frame_bytes, OS_MEMORY_ACCESS_READ, &dma_addr)` 并校验 `(dma_addr % eff_align) == 0`，将 `os_display_layer_slot`（含按值 `os_surface surf` 与解析后 `uintptr_t dma_addr`）存入 `os_display_dev` 内部多层 3 槽邮箱（`layers[i].{front,pending,queued}`），在 `start_scanout(backend, initial_layers, layer_count, bg)` 与 ISR 安全 `submit_layers(backend, layers, layer_count)` 中经 `os_display_layer_hw.dma_addr` 直接传给 `stm32h7_ltdc.c`。
2. **消灭冗余 `_domain` 影子字段**：`os_surface_domain` 直接由两行带派生（`os_surface_domain_get(s)`）：
   - `cpu_empty && hw_empty` → `OS_SURFACE_DOMAIN_CLEAN`
   - `!cpu_empty && hw_empty` → `OS_SURFACE_DOMAIN_CPU_DIRTY`
   - `cpu_empty && !hw_empty` → `OS_SURFACE_DOMAIN_HW_DIRTY`
   - `!cpu_empty && !hw_empty` → `OS_SURFACE_DOMAIN_MIXED`（严格满足 $C \cap H = \emptyset$）
3. **族无关误释与扫描 UAF 守卫（`OS_SURFACE_DEVICE_MANAGED`）**：
   - 标志命名完全去 `display` 化（未来 `camera` 采集环可直接复用）；
   - `os_display_fb_alloc()` 设置 `OS_SURFACE_DEVICE_MANAGED`；`os_surface_free()` 见到该标志立即拒绝返回 **`OS_BUSY`**，强制经由 `os_display_fb_free(disp, &fb)` 释放（后者校验 LTDC 3 槽均空闲）；
   - **`os_display_present()` 所有权白名单**：**仅接受** `OS_SURFACE_DEVICE_MANAGED`（`os_display_fb_alloc()` 分配）与 `OS_SURFACE_EXTERNAL`（`os_display_fb_wrap()` 或 `os_surface_wrap_ro()` Flash 开机图）；**确定性拒绝**由 `os_gfx2d_surface_alloc()` 分配的普通自有表面（既非 `EXTERNAL` 也无 `DEVICE_MANAGED`，返回 `OS_INVALID_ARGUMENT`），**彻底封死 `gfx2d_alloc → display_present → os_surface_free()` 的扫描输出 UAF 路径！**
   - `os_surface_wrap_for_master()`（服务 `os_display_fb_wrap` 与 `os_gfx2d_surface_wrap`）**严格要求 `OS_MEMORY_ACCESS_RW`**；Flash/XIP 只读开机图统一通过 `os_surface_wrap_ro()` 零拷贝包装。
4. **`os_surface_wrap_ro()` 严格窗口校验（规避 `os_dma_check_cpu_access` 未映射放行语义）**：
   - 实查 `nuttx/drivers/typed/platform/dma_topology.c:998-1047`：既有 `os_dma_check_cpu_access()` 仅排查"是否重叠于缺权限的已知窗口"，对**完全未映射的野指针（如 `0xDEAD0000`）会返回 `OS_RESULT_OK`**！
   - 因此 `os_surface_wrap_ro()` 必须按以下两步调用 **`os_dma_resolve_range()`**：
     1. 先算 `used_bytes = (size_t)stride_bytes * (size_t)spec->height`（溢出安全检查 `stride_bytes >= width * bpp`、`stride_bytes <= UINT32_MAX / height`、`size_bytes >= used_bytes`）；
     2. **第一步（硬拦截）**：调用 `os_dma_resolve_range(OS_DMA_MASTER_CPU, (uintptr_t)cpu_addr, size_bytes, OS_MEMORY_ACCESS_READ, NULL)` — 拒绝野指针（`OS_DMA_UNREACHABLE`）、`OS_MEMORY_ACCESS_NONE` 保护窗（`OS_PERMISSION_DENIED`）与地址溢出（`OS_INVALID_ARGUMENT`）；
     3. **第二步（只读 vs RAM 分类）**：调用 `os_dma_resolve_range(OS_DMA_MASTER_CPU, (uintptr_t)cpu_addr, size_bytes, OS_MEMORY_ACCESS_WRITE, NULL)` — 若失败（Flash `0x08000000` / OSPI XIP `0x90000000` 只读窗），置 `C = ∅`（永久 `CLEAN`，后续 0 次同步）；若成功（可写 RAM，如刚解码 PNG 或 FreeType 动态字形），置 `C = [0, height)`、`_cpu_band_croppable = false`（首次读取自动 `CLEAN` 一次后转 `∅`）。
   - **FreeType / LVGL 动态紧排 RAM `A8` 字形工作流**：对非 32 B 对齐步长（如 `width = 13, stride = 13`）的临时软件光栅化字形，CPU 写完后以零分配 `os_surface_wrap_ro()` 包装（1 B 自然对齐、免 Cache-Line 步长要求），`submit_batch()` 自动向外安全 `CLEAN` 并通过 `OP_MASK_BLEND` 渲染；若复用同一块 RAM 写入下一个字形，重新调用一次 `os_surface_wrap_ro()` 即可重置 `C = [0, height)`（或改用 `os_gfx2d_surface_alloc()` 分配 32 B 对齐的持久 `A8` 图集 + `map_cpu_rect()`）。
5. **与迁入 `os_surface` 前 `display_fb.c` 行为差异的诚实说明（惰性优化）**：
   - 实查 `nuttx/drivers/typed/display/display_{core,commit,fb}.c` 迁入前行为：旧版 `os_display_fb_wrap()` 在调用 `fb_fill_desc()` **之前曾急切执行**了一次全帧 `os_dma_sync_range(..., OS_DMA_SYNC_CLEAN)`（并由 `test_display_family.c:580-584` 断言）。
   - 统一迁移至 `os_surface_wrap_for_master()` 后，改为**惰性初始化 `C = [0, height)`、`_cpu_band_croppable = false`**（不立即刷 Cache）：这并非修复漏 Clean，而是一项**零副作用性能优化**——当外部缓冲紧接着被 `GFX2D(dst)` 覆盖或 `map_cpu(WRITE_DISCARD)` 重绘时，省去无意义的首次全帧 Clean；若直接 `present()`，仍保证 100% 刷出整帧（同步更新 `test_display_family.c:580-584`）。

#### 三条显式所有权与生命周期契约

1. **单一规范可写描述符**：同一块可写物理 RAM 区域只允许由**一个**规范可写 `os_surface` 描述符追踪写域状态（禁止对同一 RAM 区间创建两份独立可写 `wrap` 句柄交替读写导致 `C/H` 脱同步）；只读 Flash/XIP `wrap_ro()`（永久 `C = ∅`）允许任意多份别名及多线程并发只读 `GFX2D(src)`。
2. **在扫帧缓冲写入与结构体并发**：向 LTDC 当前正在扫描的 `fb_front` 发起 DMA2D 写入在**硬件层面安全**（AXI 正常仲裁，无总线异常），但会产生视觉撕裂；应用应使用双/三缓冲配合 `OS_DISPLAY_PRESENT_SYNC` 或 `os_display_fb_in_use()`。禁止两个线程在无外部同步下并发对**同一个 `os_surface` 结构体**调用 `os_display_present()` 与 `map_cpu()`/`submit()`。
3. **异常排空与释放顺序**：若发生 `OS_GFX2D_ERR_ABORT_TIMEOUT`（DMA2D 硬件未能在 1 s 内停机，设备锁存 `faulted`），调用方**必须保留**该批次涉及的所有源/目标缓冲，直至关闭该设备的全部 `os_gfx2d` 会话（触发加锁 RCC 脉冲复位 `DMA2D`）后再释放内存。所有 `OS_SURFACE_DEVICE_MANAGED` 显示帧缓冲**必须在 `os_display_close(disp, deadline)` 之前**通过 `os_display_fb_free(disp, &fb)` 释放。

### 2.4 双行带自动写域状态机与形式化正确性证明

#### 核心几何前提（所有可写表面）

对所有通过 `os_display_fb_alloc` / `os_gfx2d_surface_alloc` / `os_display_fb_wrap` / `os_gfx2d_surface_wrap` 创建的**可写表面**：
- `eff_align = os_surface_effective_align(hw_align_bytes) = max(os_dma_cache_line_bytes(), hw_align_bytes)`（向上取 2 的幂；STM32H7 DMA2D 后端报 `1u` → 自动推导 `32u`，LTDC 后端报 `64u` → `64u`）；
- **无 Cache 目标自然像素对齐（`dst` 统一取 `req_align = max(eff_align, os_pixel_format_natural_align(fmt))`）**：基址 `_addr.rw`、解析后 `dma_addr` 及 `stride_bytes` 均为 `req_align` 整数倍（确保即便在无 D-Cache、`os_dma_cache_line_bytes() == 1` 且 `hw_align_bytes == 1` 的目标上，16-bpp 仍保证 `2 B` 对齐、32-bpp 仍保证 `4 B` 对齐）；`size_bytes >= stride_bytes * height`。
- **消除双重清零（实查 `dma_heap.c:1330-1344`）**：现役 `os_dma_alloc()` 返回前**已无条件执行 `memset(ptr, 0, aligned_bytes)` + `cache_ops->clean(ptr, aligned_bytes)`**！因此 `os_surface_alloc_for_master()` **删除多余的 `bool zero_init` 参数**，不再重复 `memset(0)` 或二次 `CLEAN_INVALIDATE`（单块 1.76 MB 帧缓冲分配立省 **~8 ms**！），返回瞬间即严格满足 `(I1)–(I3)` 且 `C = ∅, H = ∅`（L1 中仅有与 SDRAM 全零一致的干净行，永不发生脏行 Eviction！）。

**引理 1（行带 Cache-Line 隔离性）**：任意行带 $[y_0, y_1) \subseteq [0, H]$ 对应字节区间 $[\text{base} + y_0 S,\; \text{base} + y_1 S)$ 起止地址均为 `cache_line_bytes` 整数倍：不相交行带绝不共享 L1 D-Cache 行，且 `os_dma_sync_range(..., OS_DMA_SYNC_INVALIDATE)` 必通过 `dma_map.c:57` 对齐校验。

#### 核心状态不变式与 `_cpu_band_croppable` 铁律

记 $C = [\text{\_cpu\_dirty\_y0}, \text{\_cpu\_dirty\_y1})$，$H = [\text{\_hw\_dirty\_y0}, \text{\_hw\_dirty\_y1})$（规范空表示为 `(0, 0)`）。每条操作前后**恒满足**：

$$\textbf{(I1)}\quad C \cap H = \emptyset \qquad \textbf{(I2)}\quad \forall \text{dirty line } \ell \in \text{L1}:\; \ell \subseteq C \qquad \textbf{(I3)}\quad \forall \text{stale clean line } \ell \in \text{L1 (written by HW)}:\; \ell \subseteq H$$

**`_cpu_band_croppable` 精确规则（封堵 `(I2)` 两大裁剪漏洞）**：
- 若仅以 `C == [0, height)` 判断是否允许按 `present(dirty_rects)` 裁剪，会在两处破坏 `(I2)`：① `wrap_rw()` 后传入局部 `dirty_rects`；② `map_cpu_rect([0, 10))` + `map_cpu_rect([590, 600))` 包围盒合并为 `[0, 600)` 后传入局部 `dirty_rects`。
- **修复**：引入私有 `bool _cpu_band_croppable`：
  - `alloc` / `wrap_rw` / `wrap_ro` / `map_cpu_rect` / 每次清空 `C = ∅`：**一律置 `false`**；
  - 整面 `os_surface_map_cpu(s, mode, &ptr)`：**置 `_cpu_band_croppable = (C == ∅ || prev_croppable)`**（若此前已有未清理的 `wrap_rw` / `map_cpu_rect` 脏行，仍禁止裁剪！）；
  - `os_surface_clean_cpu_band(s, dirty_rects, n, threshold, domain)`（始终保持 `H` 不变）：
    - 若 `_map_state == RW`（LVGL 持久映射）：按 `dirty_rects` 清理（`n == 0 || n > threshold` 时清整帧），保持 `C` 与 `_cpu_band_croppable` 不变；
    - 否则若 `C == ∅`：直接返回 `OS_OK`（**0 B Clean**）；
    - 否则若 **`_cpu_band_croppable && dirty_rects != NULL && n > 0 && n <= threshold`**：逐条清理 `dirty_rects` 行带（**调用方契约**：`dirty_rects` 必须覆盖本次整面 `map_cpu()` 期间 CPU 修改的全部行），随后置 `C = ∅, _cpu_band_croppable = false`；
    - 否则：**强制清理完整 `C = [y0, y1)`**（即使 `C == [0, height)` 且调用方传入了局部 `dirty_rects`！），随后置 `C = ∅, _cpu_band_croppable = false`。

```mermaid
stateDiagram-v2
  [*] --> CLEAN : alloc() [os_dma_alloc 已清零+Clean]\n或 wrap_ro(Flash/XIP)
  [*] --> CPU_DIRTY : wrap_rw() 或 wrap_ro(RAM)\n[C=[0,h), croppable=false]

  CLEAN --> CPU_DIRTY : map_cpu() [croppable=true]\n或 map_cpu_rect(r) [croppable=false]
  CLEAN --> HW_DIRTY : GFX2D dst[r] -> H=r (0 B 同步)

  CPU_DIRTY --> CLEAN : GFX2D src[r] 重叠 C -> CLEAN(C), C=empty\n或 present() -> clean_cpu_band, C=empty
  CPU_DIRTY --> HW_DIRTY : GFX2D dst[r] 重叠 C\n-> CLEAN_INVALIDATE(C), C=empty, H=r
  CPU_DIRTY --> MIXED : GFX2D dst[r] 与 C 不相交\n-> 0 B 同步! 保留 C, H=r

  HW_DIRTY --> HW_DIRTY : GFX2D dst[r2] -> H=union(H,r2) (0 B)\n或 present(HW_SCANOUT) -> 0 B (< 1 us)
  HW_DIRTY --> CLEAN : map_cpu_ro() / present(SPI LCD)\n-> INVALIDATE(H), H=empty
  HW_DIRTY --> CPU_DIRTY : map_cpu(RW) -> INVALIDATE(H), C=[0,h)\n或 map_cpu(WRITE_DISCARD) -> 跳过 INV, C=[0,h)
  HW_DIRTY --> MIXED : map_cpu_rect(r) 与 H 不相交\n-> 0 B 同步! C=r, 保留 H

  MIXED --> HW_DIRTY : union(H, r) 重叠 C\n-> 仅 CLEAN_INVALIDATE(C), C=empty
  MIXED --> CPU_DIRTY : union(C, r) 重叠 H\n-> 全量 INVALIDATE(H), H=empty
  MIXED --> HW_DIRTY : present(HW_SCANOUT) -> 仅 CLEAN(C), 保留 H
```

#### 全场景精确迁移表（22 条全覆盖）

| # | 序列 / 操作 | 前置 `(C, H, map, crop)` | 自动硬件 Cache 动作 | 迁移后 `(C, H, map, crop)` | 正确性 / 性能要点 |
| :---: | --- | --- | --- | --- | --- |
| 1 | `os_display_fb_alloc()` / `os_gfx2d_surface_alloc()` | — | 复用 `os_dma_alloc` 内置清零 + `CLEAN`（免二次清零） | `(∅, ∅, NONE, F)` | 无脏行 Eviction，单帧省 ~8 ms |
| 2 | `wrap_rw()`（`display` / `gfx2d`） | — | 仅校验 `RW` 窗口与 `eff_align` | `([0,h), ∅, NONE, F)` | 惰性优化；`crop=F` 保证 partial `present` 仍清整帧 |
| 3 | `wrap_ro(Flash / XIP)` | — | `resolve(READ)` 通过、`resolve(WRITE)` 失败 | `(∅, ∅, NONE, F)` | 永久 `CLEAN`，自然对齐（`A8`/`RGB888` 1 B 紧排） |
| 4 | `wrap_ro(RAM)` | — | `resolve(READ)` & `resolve(WRITE)` 均通过 | `([0,h), ∅, NONE, F)` | 首读自动 `CLEAN` 一次后转 `∅` |
| 5 | `CPU -> GFX2D(src[sy..ey))` | `(C, H, NONE, *)` | 若 `[sy, ey) ∩ C ≠ ∅`：`CLEAN(C)` | `(∅/C, H, NONE, F/*)` | 不重叠 **0 B 刷新**；重叠仅刷紧致 `C` |
| 6 | `CPU[10..20) -> GFX2D(dst[100..120))` | `([10,20), ∅, NONE, F)` | `new_H=[100,120)` 与 `C` 不相交 → **无** | `([10,20), [100,120), NONE, F)` | **保留 `CPU_DIRTY`，0 B 刷新** |
| 7 | 续上：再 `GFX2D(dst[0..5))` | `([10,20), [100,120), NONE, F)` | `new_H=[0,120)` 重叠 `C` → **`CLEAN_INVALIDATE([10,20))`** | `(∅, [0,120), NONE, F)` | 仅刷 10 行（~40 µs），恢复 $C \cap H = \emptyset$ |
| 8 | 同行半行混合：`CPU[15] x=0..15 -> GFX2D[15] x=16..31` | `([15,16), ∅, NONE, F)` | 重叠 → `CLEAN_INVALIDATE([15,16))` | `(∅, [15,16), NONE, F)` | CPU 半行先落盘再作废，SDRAM 完整合并 |
| 9 | `map_cpu_rect(r=[10..20))` 与 `H` 不相交 | `(∅, [100,120), NONE, F)` | `new_C=[10,20)` 与 `H` 不相交 → **无** | `([10,20), [100,120), RW, F)` | **0 B Invalidate** |
| 10 | `map_cpu_rect(r=[110..130))` 与 `H` 部分重叠 | `(∅, [100,120), NONE, F)` | **全量 `INVALIDATE([100,120))`**（绝不分裂 `H`！） | `([110,130), ∅, RW, F)` | 恢复 $C \cap H = \emptyset$ |
| 11 | `map_cpu_rect(r=[150..160))` 吞并 `H`（Case A） | `([10,20), [100,120), NONE, F)` | `new_C=[10,160)` 吞并 `H` → **全量 `INVALIDATE([100,120))`** | `([10,160), ∅, RW, F)` | 仅作废 20 行，绝不破坏 `[10,20)` 脏行 |
| 12 | `map_cpu_rect([0,10))` + `map_cpu_rect([590,600))` → `present(dirty=[0,10))` | `([0,600), ∅, NONE, F)` | 因 `crop == F`，**强制 `CLEAN([0,600))`** | `(∅, ∅, NONE, F)` | 封堵包围盒合并导致的漏 Clean |
| 13 | `map_cpu(RW)`（从 `CLEAN` 或 `HW_DIRTY`） | `(∅, H, NONE, F)` | 若 `H ≠ ∅`：`INVALIDATE(H)` | `([0,h), ∅, RW, T)` | `crop=T` 保留 `present(dirty)` 30× 提速 |
| 14 | `map_cpu(RW)`（已有 `crop=F` 未清 `C`） | `([10,20), ∅, NONE, F)` | 无 | `([0,h), ∅, RW, F)` | **继承 `crop=F`**，防遗弃旧 `[10,20)` |
| 15 | `map_cpu(WRITE_DISCARD)` 整面覆写 | `(∅, H, NONE, F)` | 跳过 `INVALIDATE`（仅限整面覆写） | `H ≠ ∅ → ([0,h), ∅, RW, F)`；`H = ∅ → ([0,h), ∅, RW, T)` | `H ≠ ∅` 跳过 `INVALIDATE` 时禁裁剪防漏刷；`H = ∅` 保 LVGL 局部脏带加速；`map_cpu_rect()` 禁用 `WRITE_DISCARD` |
| 16 | `GFX2D(dst) -> GFX2D(dst / src)`（同批或跨批） | `(∅, H, NONE, F)` | **无（0 B）** | `(∅, H ∪ r, NONE, F)` | 单主控 `AXI INI5` 保序 |
| 17 | `GFX2D(dst) -> present(HW_SCANOUT)` | `(∅, [0,600), NONE, F)` | **无（0 B）** | `(∅, [0,600), NONE, F)` | 直写 `CFBAR + VBR`（**< 1 µs**）；保留 `H` |
| 18 | `MIXED -> present(HW_SCANOUT)` | `([10,20), [100,120), NONE, F)` | **仅 `CLEAN([10,20))`** | `(∅, [100,120), NONE, F)` | 保留 `H` 防后续 CPU 读旧缓存 |
| 19 | `MIXED/HW_DIRTY -> present(SPI LCD)` | `(C, H, NONE/RW, *)` | `sync_for_cpu_read` **始终 `INVALIDATE(H)`**（不跳过 `RW`！） | `(C, ∅, NONE/RW, *)` | 即使 `_map_state == RW` 也安全作废 `H` |
| 20 | `map_cpu_ro()` | `(C, H, NONE, c)` | 若 `H ≠ ∅`：`INVALIDATE(H)`；**保留现有 `C` 与 `c`** | `(C, ∅, RO, c)` | 嵌套 `map_cpu_ro()` 返 `OS_BUSY` |
| 21 | `RO` 映射期间 `GFX2D(src[sy..ey))` | `(C, ∅, RO, c)` | **允许！** 若 `[sy,ey) ∩ C ≠ ∅` 执行 **`CLEAN(C)`** 并清 `C=∅` | `(∅/C, ∅, RO, F/c)` | 多读者并发安全且不丢已有 `C` |
| 22 | `RW` 映射期间 `GFX2D(src/dst)` 或 `RO` 期间 `GFX2D(dst)` | `(*, *, RW/RO, *)` | **拒绝返回 `OS_BUSY`** | 不变 | `OS_GFX2D_ERR_SURFACE_MAPPED` |

> **写回缓存投机预取证明（ISA 无关）**：在标准非一致性 WBWA（Write-Back Write-Allocate）数据缓存中（如 ARM / AArch64 / RISC-V / PowerPC 嵌入式处理器），仅脏行（`dirty=1`）替换时会写回内存；干净行（`dirty=0`，含投机预取行）替换时直接丢弃。由 `(I2)`，任何不在 $C$ 中的行均 `dirty == 0`，故硬件写入 `CLEAN` 区域前无需 pre-DMA `INVALIDATE`；硬件完成后并入 $H$，下次 CPU 读 $H$ 前执行的 **post-DMA `INVALIDATE(H)`** 一次性清除 DMA 前后全部陈旧干净行。

#### 混合渲染 D-Cache 耗时实算对比（1024×600 `RGB888` = 1.76 MB @ 480 MHz H743 SDRAM）

| 渲染模式 | 朴素全帧同步 | 本设计双行带状态机 | 提速倍数 |
| --- | --- | --- | --- |
| 纯 DMA2D（清屏 + 图标 + 64 字形 + `present`） | ~2.0 ms Clean | **0 µs（0 字节）** | **∞（全消除）** |
| CPU 顶部状态栏（`y=0..32`, 96 KB）+ DMA2D 主画面（`y=32..600`）→ `present` | 1.76 MB Clean (~2.0 ms) | **仅 96 KB Clean (~110 µs)** | **~18×** |
| CPU 局部抗锯齿曲线（10 行, 30 KB）→ DMA2D 叠加同一区域 | 1.76 MB C+I (~2.6 ms) | **仅 30 KB C+I (~40 µs)** | **~65×** |

### 2.5 完整 `<nuttx/typed/surface.h>` 与 `<nuttx/typed/backend/surface.h>` 草案

```c
/* nuttx/include/nuttx/typed/surface.h — 零依赖跨族共享像素表面契约 */
#ifndef __INCLUDE_NUTTX_TYPED_SURFACE_H
#define __INCLUDE_NUTTX_TYPED_SURFACE_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum os_pixel_format
{
  OS_PIXEL_FMT_RGB565   = 1u,  /* 16 bpp: R5 G6 B5 (LE) */
  OS_PIXEL_FMT_RGB888   = 2u,  /* 24 bpp: B8 G8 R8 in memory */
  OS_PIXEL_FMT_XRGB8888 = 3u,  /* 32 bpp: B8 G8 R8 X8 in memory (opaque) */
  OS_PIXEL_FMT_ARGB8888 = 4u,  /* 32 bpp: B8 G8 R8 A8 in memory (straight alpha) */
  OS_PIXEL_FMT_ARGB1555 = 5u,  /* 16 bpp: A1 R5 G5 B5 (LE) */
  OS_PIXEL_FMT_ARGB4444 = 6u,  /* 16 bpp: A4 R4 G4 B4 (LE) */
  OS_PIXEL_FMT_A8       = 7u,  /*  8 bpp: A8 alpha-only coverage mask */
  OS_PIXEL_FMT_BGR888   = 8u,  /* 24 bpp: R8 G8 B8 in memory */
  OS_PIXEL_FMT_XBGR8888 = 9u,  /* 32 bpp: R8 G8 B8 X8 in memory (opaque) */
  OS_PIXEL_FMT_ABGR8888 = 10u  /* 32 bpp: R8 G8 B8 A8 in memory (straight alpha) */
} os_pixel_format;

#define OS_PIXEL_FMT_BIT(fmt) (UINT32_C(1) << (uint32_t)(fmt))

static inline uint32_t os_pixel_format_bpp(os_pixel_format fmt)
{
  switch (fmt)
    {
      case OS_PIXEL_FMT_A8:
        return 1u;
      case OS_PIXEL_FMT_RGB565:
      case OS_PIXEL_FMT_ARGB1555:
      case OS_PIXEL_FMT_ARGB4444:
        return 2u;
      case OS_PIXEL_FMT_RGB888:
      case OS_PIXEL_FMT_BGR888:
        return 3u;
      case OS_PIXEL_FMT_XRGB8888:
      case OS_PIXEL_FMT_ARGB8888:
      case OS_PIXEL_FMT_XBGR8888:
      case OS_PIXEL_FMT_ABGR8888:
        return 4u;
      default:
        return 0u;
    }
}

/* Natural per-pixel alignment in bytes: 1 B for 8/24-bpp, 2 B for 16-bpp,
 * 4 B for 32-bpp, and 0 for unknown formats.
 */
static inline uint32_t os_pixel_format_natural_align(os_pixel_format fmt)
{
  switch (fmt)
    {
      case OS_PIXEL_FMT_A8:
      case OS_PIXEL_FMT_RGB888:
      case OS_PIXEL_FMT_BGR888:
        return 1u;
      case OS_PIXEL_FMT_RGB565:
      case OS_PIXEL_FMT_ARGB1555:
      case OS_PIXEL_FMT_ARGB4444:
        return 2u;
      case OS_PIXEL_FMT_XRGB8888:
      case OS_PIXEL_FMT_ARGB8888:
      case OS_PIXEL_FMT_XBGR8888:
      case OS_PIXEL_FMT_ABGR8888:
        return 4u;
      default:
        return 0u;
    }
}

static inline bool os_pixel_format_has_alpha(os_pixel_format fmt)
{
  return fmt == OS_PIXEL_FMT_ARGB8888 || fmt == OS_PIXEL_FMT_ABGR8888 ||
         fmt == OS_PIXEL_FMT_ARGB1555 || fmt == OS_PIXEL_FMT_ARGB4444 ||
         fmt == OS_PIXEL_FMT_A8;
}

static inline bool os_pixel_format_is_alpha_only(os_pixel_format fmt)
{
  return fmt == OS_PIXEL_FMT_A8;
}

static inline bool os_pixel_format_is_bgr(os_pixel_format fmt)
{
  return fmt == OS_PIXEL_FMT_BGR888 ||
         fmt == OS_PIXEL_FMT_XBGR8888 ||
         fmt == OS_PIXEL_FMT_ABGR8888;
}

typedef enum os_surface_flags
{
  OS_SURFACE_OWNED          = 0u,      /* Allocated via os_dma_alloc() */
  OS_SURFACE_EXTERNAL       = 1u << 0, /* Caller-owned buffer (wrap / wrap_ro) */
  OS_SURFACE_READ_ONLY      = 1u << 1, /* Immutable source (Flash/XIP/const asset) */
  OS_SURFACE_DEVICE_MANAGED = 1u << 2  /* Owned by async device lifecycle; free via owning family */
} os_surface_flags;

typedef enum os_surface_map_mode
{
  OS_SURFACE_MAP_READ_WRITE    = 0u, /* CPU RW (invalidates overlapping hw_band) */
  OS_SURFACE_MAP_WRITE_DISCARD = 1u  /* Full-surface overwrite (skips invalidate) */
} os_surface_map_mode;

typedef enum os_surface_domain
{
  OS_SURFACE_DOMAIN_CLEAN     = 0u,
  OS_SURFACE_DOMAIN_CPU_DIRTY = 1u,
  OS_SURFACE_DOMAIN_HW_DIRTY  = 2u,
  OS_SURFACE_DOMAIN_MIXED     = 3u
} os_surface_domain;

typedef struct os_rect
{
  uint16_t x;
  uint16_t y;
  uint16_t width;
  uint16_t height;
} os_rect;

_Static_assert(sizeof(os_rect) == 8u, "os_rect must be 8 bytes");

typedef struct os_surface_spec
{
  uint16_t        width;  /* Active width in pixels (0 = family native default when supported) */
  uint16_t        height; /* Active height in lines (0 = family native default when supported) */
  os_pixel_format format; /* Pixel format (0 = family native default when supported) */
} os_surface_spec;

/* Value-typed pixel surface descriptor (<= 32 B on 32-bit, <= 40 B on 64-bit targets) */
typedef struct os_surface
{
  union
  {
    uint8_t       *rw;
    const uint8_t *ro;
  } _addr;
  uint32_t        size_bytes;
  uint32_t        stride_bytes;
  os_pixel_format format;
  uint16_t        width;
  uint16_t        height;
  uint16_t        _cpu_dirty_y0;
  uint16_t        _cpu_dirty_y1;
  uint16_t        _hw_dirty_y0;
  uint16_t        _hw_dirty_y1;
  uint8_t         flags;               /* os_surface_flags bitmask */
  uint8_t         _map_state;          /* Private: 0=NONE, 1=RW, 2=RO */
  bool            _cpu_band_croppable; /* Private: true only for whole-surface map_cpu() */
} os_surface;

_Static_assert(sizeof(uintptr_t) != 4u || sizeof(os_surface) <= 32u,
               "os_surface must fit within 32 bytes on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(os_surface) <= 40u,
               "os_surface must fit within 40 bytes on 64-bit targets");

static inline os_surface_domain os_surface_domain_get(const os_surface *s)
{
  bool c;
  bool h;

  if (s == NULL)
    {
      return OS_SURFACE_DOMAIN_CLEAN;
    }
  c = s->_cpu_dirty_y0 < s->_cpu_dirty_y1;
  h = s->_hw_dirty_y0 < s->_hw_dirty_y1;
  return (os_surface_domain)((c ? 1u : 0u) | (h ? 2u : 0u));
}

/* Standalone surface APIs report errors in OS_DOMAIN_CORE. */

/* Wrap immutable Flash/XIP/const asset or tight RAM glyph (zero alloc).
 * Validates [cpu_addr, cpu_addr + size_bytes) via os_dma_resolve_range(READ).
 */
os_result os_surface_wrap_ro(const uint8_t *cpu_addr,
                             uint32_t size_bytes,
                             uint32_t stride_bytes,
                             const os_surface_spec *spec,
                             os_surface *out_surf);

/* Release non-device-managed surface:
 * - OS_SURFACE_DEVICE_MANAGED -> OS_BUSY (must free via owning device API)
 * - Active CPU map (_map_state != NONE) -> OS_BUSY
 * - OS_SURFACE_EXTERNAL -> zeroes *surf without calling os_dma_free()
 * - OS_SURFACE_OWNED -> calls os_dma_free() and zeroes *surf
 */
os_result os_surface_free(os_surface *surf);

/* Self-contained CPU write-domain gates (thread-context; no device handle required):
 * - Nested map_cpu / map_cpu_rect / map_cpu_ro -> OS_BUSY
 * - map_cpu / map_cpu_rect on OS_SURFACE_READ_ONLY -> OS_PERMISSION_DENIED
 * - unmap_cpu when unmapped -> OS_INVALID_ARGUMENT
 */
os_result os_surface_map_cpu(os_surface *surf,
                             os_surface_map_mode mode,
                             uint8_t **out_ptr);
os_result os_surface_map_cpu_rect(os_surface *surf,
                                  os_rect rect,
                                  uint8_t **out_base_ptr);
os_result os_surface_map_cpu_ro(os_surface *surf,
                                const uint8_t **out_ptr);
os_result os_surface_unmap_cpu(os_surface *surf);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_SURFACE_H */
```

> **`os_surface_map_cpu_rect(surf, rect, &out_base_ptr)` 精确语义**：返回表面基址 `_addr.rw`（调用方统一以 `base + y * surf->stride_bytes + x * bpp` 寻址）；计算 `new_C = union(C, [rect.y, rect.y + rect.height))`，若 `new_C` 与 `H` 重叠则对**整个 `H`** 执行 `OS_DMA_SYNC_INVALIDATE` 并置 `H = ∅`（绝不局部作废导致 `H` 分裂！）；随后置 `C = new_C` 与 `_cpu_band_croppable = false`。**刻意不接受 `WRITE_DISCARD`**。

```c
/* nuttx/include/nuttx/typed/backend/surface.h — 族层内部共享原语（零 void*） */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_SURFACE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_SURFACE_H

#include <nuttx/typed/dma.h>
#include <nuttx/typed/surface.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_SURFACE_MAP_STATE_NONE UINT8_C(0)
#define OS_SURFACE_MAP_STATE_RW   UINT8_C(1)
#define OS_SURFACE_MAP_STATE_RO   UINT8_C(2)

static inline uintptr_t os_surface_cpu_addr_uptr(const os_surface *s)
{
  return (s->flags & OS_SURFACE_READ_ONLY) != 0u
           ? (uintptr_t)s->_addr.ro
           : (uintptr_t)s->_addr.rw;
}

uint32_t os_surface_effective_align(uint32_t hw_align_bytes);

/* Reuses os_dma_alloc() built-in memset(0) + clean (dma_heap.c:1330-1344) -> CLEAN */
os_result os_surface_alloc_for_master(uint8_t master_id,
                                      os_dma_alloc_policy policy,
                                      uint16_t hw_align_bytes,
                                      const os_surface_spec *spec,
                                      uint8_t extra_flags,
                                      uint8_t domain,
                                      os_surface *out_surf);

/* Strictly enforces OS_MEMORY_ACCESS_RW; initializes lazy C=[0,h), croppable=false */
os_result os_surface_wrap_for_master(uint8_t master_id,
                                     uint16_t hw_align_bytes,
                                     uint8_t *cpu_addr,
                                     uint32_t size_bytes,
                                     uint32_t stride_bytes,
                                     const os_surface_spec *spec,
                                     uint8_t extra_flags,
                                     uint8_t domain,
                                     os_surface *out_surf);

/* O(1) row-band synchronization (on sync error, neither C nor H is mutated!) */
os_result os_surface_prepare_hw_write(os_surface *s,
                                      uint16_t y0,
                                      uint16_t y1,
                                      uint8_t domain);
os_result os_surface_prepare_hw_read(os_surface *s,
                                     uint16_t y0,
                                     uint16_t y1,
                                     uint8_t domain);
/* Invalidates full H whenever H != empty (EVEN if _map_state == RW in MIXED state!) */
os_result os_surface_sync_for_cpu_read(os_surface *s,
                                       uint16_t y0,
                                       uint16_t y1,
                                       uint8_t domain);
os_result os_surface_clean_cpu_band(os_surface *s,
                                    const os_rect *dirty_rects,
                                    uint32_t dirty_count,
                                    uint32_t coalesce_threshold,
                                    uint8_t domain);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_SURFACE_H */
```

---

## 3. 代数命令模型、重叠自拷贝安全证明与公开 C API（`<nuttx/typed/gfx2d.h>`）

### 3.1 `<nuttx/typed/types.h>` 增量

```c
/* os_error_domain（紧接 OS_DOMAIN_DISPLAY = 19u） */
OS_DOMAIN_GFX2D = 20u

/* os_family_kind（紧接 OS_FAMILY_DISPLAY = 17u） */
OS_FAMILY_GFX2D = 18u
```

### 3.2 六元代数命令模型与 Alpha 混合数学契约

全部 6 个操作均定义于**直通（Straight / Unpremultiplied）Alpha 空间**，颜色字统一采用规范位序 **`0xAARRGGBB`**（`A=[31:24], R=[23:16], G=[15:8], B=[7:0]`）：

| 操作枚举 | 数学定义（对每个像素 $(x, y) \in [0, W) \times [0, H)$） | 零初始化安全 |
| --- | --- | --- |
| `OS_GFX2D_OP_FILL = 1u` | $\text{DST}(x,y) \leftarrow \text{pack}_{\text{dst}}(c)$ | `op == 0` 必拒 `OS_GFX2D_ERR_INVALID_OP` |
| `OS_GFX2D_OP_FILL_BLEND = 2u` | $\text{DST}(x,y) \leftarrow c \;\text{over}\; \text{BG}(x,y)$ | `bg` 非空校验 |
| `OS_GFX2D_OP_BLIT = 3u` | $\text{DST}(x,y) \leftarrow \text{pack}_{\text{dst}}(\text{mod}_\alpha(\text{SRC}(x,y)))$ | `alpha_mode = 0` (`PASSTHROUGH`) 保留原 Alpha |
| `OS_GFX2D_OP_BLEND = 4u` | $\text{DST}(x,y) \leftarrow \text{mod}_\alpha(\text{FG}(x,y)) \;\text{over}\; \text{BG}(x,y)$ | `fg_alpha_mode = 0` (`PASSTHROUGH`)，零初始化**不会**变全透明 |
| `OS_GFX2D_OP_BLEND_BG = 5u` | $\text{DST}(x,y) \leftarrow \text{mod}_\alpha(\text{FG}(x,y)) \;\text{over}\; c_{\text{bg}}$ | 适合把透明图标/PNG 展平到固定底色（0 BG 读带宽） |
| `OS_GFX2D_OP_MASK_BLEND = 6u` | $\text{DST}(x,y) \leftarrow (c_{\text{rgb}}, \lfloor c_a \cdot M(x,y) / 255 \rfloor) \;\text{over}\; \text{BG}(x,y)$ | 要求 `mask->format == OS_PIXEL_FMT_A8` |

**Porter-Duff Straight SrcOver 公式（RM0433 §16.4.7 硬件精确行为）**：

$$A_{\text{out}} = A_{\text{fg}} + A_{\text{bg}} - \frac{A_{\text{fg}} \cdot A_{\text{bg}}}{255}$$

$$(A_{\text{out}}, C_{\text{out}}) = \begin{cases} (0,\; C_{\text{unspec}}), & A_{\text{out}} = 0 \\[4pt] \left(A_{\text{out}},\; \dfrac{C_{\text{fg}} \cdot A_{\text{fg}} + C_{\text{bg}} \cdot A_{\text{bg}} \cdot (1 - A_{\text{fg}} / 255)}{A_{\text{out}}}\right), & A_{\text{out}} > 0 \end{cases}$$

当背景不透明（$A_{\text{bg}} = 255$，如 `RGB565`/`RGB888`/`BGR888`/`XRGB8888`/`XBGR8888`）时退化为：

$$A_{\text{out}} = 255, \qquad C_{\text{out}} = \frac{C_{\text{fg}} \cdot A_{\text{fg}} + C_{\text{bg}} \cdot (255 - A_{\text{fg}})}{255}$$

> **精度、零 Alpha、预乘与 `X` 通道契约（STM32H743XIH6 Rev V 硅片实测验证）**：
> - **$A_{\text{out}} = 0$（$A_{\text{fg}} = 0 \land A_{\text{bg}} = 0$）**：输出 Alpha **严格保证为 `0x00`**，但直通 Alpha 下的 RGB 通道**由硬件定义（未指定）**——软件参考实现通常输出 `0x00000000`，而 **STM32H743 Rev V Chrom-ART 实片在无符号 `0/0` 除法时将 RGB 饱和钳位为 `0xFF`（输出 `0x00FFFFFF`）**；
> - **定点舍入/截断误差**：单级 8-bit 定点除法（`FILL_BLEND`、无乘法调制的 `BLEND`/`BLEND_BG`、`ink_a == 0xFF` 的 `MASK_BLEND`）相对理想四舍五入参考允许 **±1 LSB**（`|hw - ref| <= 1`）；当启用两级 Alpha 乘法调制（`OS_GFX2D_ALPHA_MULTIPLY` 或 `ink_a < 0xFF` 的 `OS_GFX2D_OP_MASK_BLEND`，对应 `DMA2D_COMBINE_ALPHA` + SrcOver 混合器**双重截断 `/255`**）时，允许 **±2 LSB**（`|hw - ref| <= 2`，全输入空间 $[0..255]^4$ 严格上界为 `round255(round255) - floor255(floor255) ∈ [-1, +2]`；H743 Rev V 实片实证：`MASK_BLEND` 槽 5 像素 `(86,1)`，`cov=47 (0x2F)`、`ink=0x80C13953`、`bg=0xFF102030`，硬件 `a_hw = floor(128×47/255) = 23`、`R_hw = floor((193×23 + 16×232)/255) = floor(8151/255) = 31 (0x1F)`，理想四舍五入 `eff_a = 24`、`R_ref = 33 (0x21)`，实测 `0xFF1F2233` vs `0xFF212233`）；
> - 若上层图形库（Skia / Avalonia）使用**预乘 Alpha** 纹理，不得直接套用 Straight SrcOver，须转为直通 Alpha 资产或由软件合成；
> - `XRGB8888` / `XBGR8888`：**读取时**始终强制 $A = 255$；**写入时** `FILL` 与 `BLIT(PFC)` 规范化写入 `X = 0xFF`，`BLIT(同格式 M2M)` 原始拷贝 4 字节，`BLEND*` 若 `bg` 为半透明（如 `ARGB8888`）则写出混合后 $A_{\text{out}}$（读端始终忽略 `X`）。

### 3.3 重叠自拷贝与物理别名几何安全证明

STM32H7 DMA2D 仅支持**从左到右、从上到下**单向光栅扫描，而 NXP `PXP` 等引擎采用宏块（8×8 / 16×16）流水线。为防范任何 FIFO/宏块覆写破坏（包括物理地址别名），Phase 1 基于 **`os_dma_resolve_range()` 换算后的物理总线地址**执行溢出安全的闭区间判定：

对命令中每个源矩形 $S$（基址 $B_s$、步长 $P_s$、像素字节 $b_s$、起点 $(s_x, s_y)$、子矩形首址 $a_s = B_s + s_y P_s + s_x b_s$）与目标矩形 $D$（$B_d, P_d, b_d, (d_x, d_y), a_d$），共同宽高 $(W, H) \ge (1, 1)$：

1. **线性物理闭区间不相交（溢出安全快径）**：
   $$L_s = (H - 1) P_s + W b_s \ge 1, \qquad L_d = (H - 1) P_d + W b_d \ge 1$$
   采用闭区间末字节判定（防止 `0xFFFFxxxx + L` 在 32-bit `uintptr_t` 回绕！）：
   $$(a_s + (L_s - 1) < a_d) \;\lor\; (a_d + (L_d - 1) < a_s)$$
   满足则 **安全放行**。
2. **精确原地操作（In-Place Blend / Convert）**：
   若 $a_s = a_d \;\land\; P_s = P_d \;\land\; b_s = b_d$ → **安全放行**（RM0433 §16.4.4 / AN4943）；若 $b_s \ne b_d$（如原地 `RGB565 -> RGB888`）→ **拒绝**！
3. **同表面 2D 不相交子矩形**：
   若 $B_s = B_d \;\land\; P_s = P_d \;\land\; b_s = b_d$ 且：
   $$(s_x + W \le d_x) \;\lor\; (d_x + W \le s_x) \;\lor\; (s_y + H \le d_y) \;\lor\; (d_y + H \le s_y)$$
   → **安全放行**。
4. **其余一切重叠** → **原子拒绝，返回 `OS_INVALID_ARGUMENT` + `OS_GFX2D_ERR_OVERLAP_HAZARD`**！（原地滚屏请采用双缓冲或小型 `OS_DMA_ALLOC_FAST` 行条暂存表面两步搬运。）

### 3.4 17 族宏观一致性核对

- 4 B 代际值句柄 `os_gfx2d` + `_Static_assert(sizeof(os_gfx2d) == 4u)` + `OS_GFX2D_INVALID`；
- 别名 `os_gfx2d_alias` 与 `DevicesHeaderEmitter.cs:43`（`os_<family>_alias`）100% 匹配；
- 标准三入口 `os_gfx2d_open` / `os_gfx2d_open_path` / `os_gfx2d_open_device`；
- 带 `os_deadline` 的 `os_gfx2d_close(gfx, deadline)` + 非阻塞、ISR 安全、按会话精准 `os_gfx2d_abort(gfx)`；
- 静态 `os_gfx2d_info`（零 `dma_master_id` 泄漏）与动态 `os_gfx2d_state`（零 `bool open` 废字段、`uint64_t pixel_count`）均 **ISR 安全**；
- `os_gfx2d_error_detail` + `os_gfx2d_result_detail(res)` 与 `i2c.h:68` / `can.h:187` 完全同构；
- 所有模式/格式/操作均使用 C `enum`，全文件**零 `void*`**；
- **6 个 `static inline` 便捷函数**（`fill` / `fill_blend` / `blit` / `blend` / `blend_bg` / `draw_mask`）与 6 个 `os_gfx2d_op` **1:1 完全对称**，全部委托给唯一执行引擎 `os_gfx2d_submit_batch()`。

### 3.5 完整 `<nuttx/typed/gfx2d.h>` 头文件草案

```c
/* nuttx/include/nuttx/typed/gfx2d.h — 强类型 2D 图形加速族公开 API */
#ifndef __INCLUDE_NUTTX_TYPED_GFX2D_H
#define __INCLUDE_NUTTX_TYPED_GFX2D_H

#include <nuttx/typed/dma.h>
#include <nuttx/typed/surface.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_gfx2d
{
  uint32_t v; /* (generation << 16) | session_id */
} os_gfx2d;

_Static_assert(sizeof(os_gfx2d) == 4u, "os_gfx2d handle must be 4 bytes");
#define OS_GFX2D_INVALID ((os_gfx2d){ 0u })

typedef struct os_gfx2d_alias
{
  const char *name;
  bool        optional;
} os_gfx2d_alias;

typedef enum os_gfx2d_caps
{
  OS_GFX2D_CAP_NONE        = 0u,
  OS_GFX2D_CAP_FILL        = 1u << 0, /* OS_GFX2D_OP_FILL */
  OS_GFX2D_CAP_FILL_BLEND  = 1u << 1, /* OS_GFX2D_OP_FILL_BLEND (0 FG read BW) */
  OS_GFX2D_CAP_BLIT        = 1u << 2, /* OS_GFX2D_OP_BLIT (same-format copy) */
  OS_GFX2D_CAP_PFC         = 1u << 3, /* OS_GFX2D_OP_BLIT (pixel format conversion) */
  OS_GFX2D_CAP_BLEND       = 1u << 4, /* OS_GFX2D_OP_BLEND (straight SrcOver) */
  OS_GFX2D_CAP_BLEND_BG    = 1u << 5, /* OS_GFX2D_OP_BLEND_BG (0 BG read BW) */
  OS_GFX2D_CAP_MASK_BLEND  = 1u << 6, /* OS_GFX2D_OP_MASK_BLEND (tinted A8 mask) */
  OS_GFX2D_CAP_ALPHA_MOD   = 1u << 7, /* REPLACE / MULTIPLY constant alpha */
  OS_GFX2D_CAP_BYTE_STRIDE = 1u << 8  /* Byte-granular line offsets (stride % bpp != 0) */
} os_gfx2d_caps;

typedef enum os_gfx2d_op
{
  OS_GFX2D_OP_FILL       = 1u, /* dst[rect] = color */
  OS_GFX2D_OP_FILL_BLEND = 2u, /* dst[rect] = color over bg[bg_xy] */
  OS_GFX2D_OP_BLIT       = 3u, /* dst[rect] = cvt(src[src_xy], alpha_mod) */
  OS_GFX2D_OP_BLEND      = 4u, /* dst[rect] = mod(fg[fg_xy]) over bg[bg_xy] */
  OS_GFX2D_OP_BLEND_BG   = 5u, /* dst[rect] = mod(fg[fg_xy]) over bg_color */
  OS_GFX2D_OP_MASK_BLEND = 6u  /* dst[rect] = (color * mask_a8[mask_xy]) over bg[bg_xy] */
} os_gfx2d_op;

typedef enum os_gfx2d_alpha_mode
{
  OS_GFX2D_ALPHA_PASSTHROUGH = 0u, /* Safe zero-init default: preserve source alpha */
  OS_GFX2D_ALPHA_REPLACE     = 1u, /* Replace source alpha with constant alpha */
  OS_GFX2D_ALPHA_MULTIPLY    = 2u  /* Multiply source alpha by alpha / 255 */
} os_gfx2d_alpha_mode;

typedef enum os_gfx2d_error_detail
{
  OS_GFX2D_ERR_NONE             = 0u,
  OS_GFX2D_ERR_INVALID_OP       = 1u,
  OS_GFX2D_ERR_INVALID_GEOMETRY = 2u,
  OS_GFX2D_ERR_FORMAT_MISMATCH  = 3u,
  OS_GFX2D_ERR_STRIDE_OVERFLOW  = 4u,
  OS_GFX2D_ERR_OVERLAP_HAZARD   = 5u,
  OS_GFX2D_ERR_SURFACE_READONLY = 6u,
  OS_GFX2D_ERR_SURFACE_MAPPED   = 7u,
  OS_GFX2D_ERR_BUS_ERROR        = 8u,
  OS_GFX2D_ERR_CONFIG_ERROR     = 9u,
  OS_GFX2D_ERR_ABORT_TIMEOUT    = 10u
} os_gfx2d_error_detail;

static inline os_gfx2d_error_detail os_gfx2d_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_GFX2D
           ? (os_gfx2d_error_detail)res.detail
           : OS_GFX2D_ERR_NONE;
}

typedef struct os_gfx2d_cmd_fill
{
  uint32_t color_argb8888;
} os_gfx2d_cmd_fill;

typedef struct os_gfx2d_cmd_fill_blend
{
  os_surface *bg;             /* Non-NULL; pass dst for in-place overlay */
  uint32_t    color_argb8888; /* A=[31:24] opacity, RGB=[23:0] */
  uint16_t    bg_x;
  uint16_t    bg_y;
} os_gfx2d_cmd_fill_blend;

typedef struct os_gfx2d_cmd_blit
{
  os_surface         *src;        /* Non-NULL color surface (not A8) */
  uint16_t            src_x;
  uint16_t            src_y;
  os_gfx2d_alpha_mode alpha_mode; /* 0 = PASSTHROUGH */
  uint8_t             alpha;      /* 0..255 */
} os_gfx2d_cmd_blit;

typedef struct os_gfx2d_cmd_blend
{
  os_surface         *fg;            /* Non-NULL foreground color surface (not A8) */
  os_surface         *bg;            /* Non-NULL background color surface (pass dst for in-place) */
  uint16_t            fg_x;
  uint16_t            fg_y;
  uint16_t            bg_x;
  uint16_t            bg_y;
  os_gfx2d_alpha_mode fg_alpha_mode; /* 0 = PASSTHROUGH */
  uint8_t             fg_alpha;      /* 0..255 */
} os_gfx2d_cmd_blend;

typedef struct os_gfx2d_cmd_blend_bg
{
  os_surface         *fg;                /* Non-NULL foreground color surface (not A8) */
  uint32_t            bg_color_argb8888; /* Canonical 0xAARRGGBB */
  uint16_t            fg_x;
  uint16_t            fg_y;
  os_gfx2d_alpha_mode fg_alpha_mode;     /* 0 = PASSTHROUGH */
  uint8_t             fg_alpha;          /* 0..255 */
} os_gfx2d_cmd_blend_bg;

typedef struct os_gfx2d_cmd_mask_blend
{
  os_surface *mask;           /* Non-NULL OS_PIXEL_FMT_A8 coverage mask */
  os_surface *bg;             /* Non-NULL background color surface (pass dst for in-place) */
  uint32_t    color_argb8888; /* RGB = ink color, A = global opacity multiplier */
  uint16_t    mask_x;
  uint16_t    mask_y;
  uint16_t    bg_x;
  uint16_t    bg_y;
} os_gfx2d_cmd_mask_blend;

/* Flat algebraic tagged command union (40 B on 32-bit, 56 B on 64-bit targets) */
typedef struct os_gfx2d_cmd
{
  os_gfx2d_op op;
  os_surface *dst;  /* Non-NULL writable destination surface */
  os_rect     rect; /* Destination rectangle (width >= 1, height >= 1) */
  union
  {
    os_gfx2d_cmd_fill       fill;
    os_gfx2d_cmd_fill_blend fill_blend;
    os_gfx2d_cmd_blit       blit;
    os_gfx2d_cmd_blend      blend;
    os_gfx2d_cmd_blend_bg   blend_bg;
    os_gfx2d_cmd_mask_blend mask_blend;
  } u;
} os_gfx2d_cmd;

_Static_assert(sizeof(uintptr_t) != 4u || sizeof(os_gfx2d_cmd) <= 40u,
               "os_gfx2d_cmd must fit within 40 bytes on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(os_gfx2d_cmd) <= 56u,
               "os_gfx2d_cmd must fit within 56 bytes on 64-bit targets");

/* Immutable hardware capability snapshot (zero private DMA master ID leak) */
typedef struct os_gfx2d_info
{
  uint32_t caps;                  /* Bitmask of os_gfx2d_caps */
  uint32_t supported_src_formats; /* Bitmask of OS_PIXEL_FMT_BIT(...) */
  uint32_t supported_dst_formats; /* Bitmask of OS_PIXEL_FMT_BIT(...) */
  uint32_t clock_hz;              /* Live accelerator clock in Hz */
  uint32_t max_line_offset_bytes; /* Max (stride - width * bpp); 0 = unlimited */
  uint16_t max_width;             /* Max rect width in pixels */
  uint16_t max_height;            /* Max rect height in lines */
  uint16_t surface_align_bytes;   /* Effective base & stride alignment for writable surfaces */
  uint16_t src_align_bytes;       /* Minimum hardware alignment for read-only sources */
  uint8_t  batch_chunk_size;      /* Configured CONFIG_OS_GFX2D_BATCH_CHUNK */
} os_gfx2d_info;

/* Dynamic runtime counters and status snapshot */
typedef struct os_gfx2d_state
{
  uint64_t op_count;
  uint64_t batch_count;
  uint64_t pixel_count;
  uint32_t error_count;
  uint32_t abort_count;
  uint32_t timeout_count;
  uint16_t open_sessions;
  bool     busy;
  bool     faulted;
} os_gfx2d_state;

/* Shared multi-session lifecycle (open/close thread-only; abort ISR-safe) */
os_result os_gfx2d_open(const os_gfx2d_alias *alias, os_gfx2d *out);
os_result os_gfx2d_open_path(const char *path, os_gfx2d *out);
os_result os_gfx2d_open_device(const struct os_device_desc *dev,
                               os_gfx2d *out);
os_result os_gfx2d_close(os_gfx2d gfx, os_deadline deadline);
os_result os_gfx2d_abort(os_gfx2d gfx);

/* Info & runtime telemetry (ISR-safe snapshots) */
os_result os_gfx2d_get_info(os_gfx2d gfx, os_gfx2d_info *out);
os_result os_gfx2d_get_state(os_gfx2d gfx, os_gfx2d_state *out);

/* Offscreen writable surface alloc/wrap (free via os_surface_free()).
 * Accepts any format in (supported_src_formats | supported_dst_formats) so
 * callers can allocate dynamic RAM A8 glyph caches in AXI SRAM (FAST);
 * using A8 as a hardware dst in submit_batch() is rejected (OS_UNSUPPORTED).
 * Note: os_gfx2d_surface_alloc() buffers are NOT display scanout-managed and
 * are rejected by os_display_present() (use os_display_fb_alloc() for scanout).
 */
os_result os_gfx2d_surface_alloc(os_gfx2d gfx,
                                 const os_surface_spec *spec,
                                 os_dma_alloc_policy policy,
                                 os_surface *out_surf);
os_result os_gfx2d_surface_wrap(os_gfx2d gfx,
                                uint8_t *cpu_addr,
                                uint32_t size_bytes,
                                uint32_t stride_bytes,
                                const os_surface_spec *spec,
                                os_surface *out_surf);

/* Single execution engine: atomic upfront validation + ISR-chained sync batch.
 * Callers MUST NOT mutate cmds[0..count-1] while submit_batch() is in flight.
 */
os_result os_gfx2d_submit_batch(os_gfx2d gfx,
                                const os_gfx2d_cmd *cmds,
                                uint32_t count,
                                uint32_t *out_completed,
                                os_deadline deadline);

static inline os_result os_gfx2d_submit(os_gfx2d gfx,
                                        const os_gfx2d_cmd *cmd,
                                        os_deadline deadline)
{
  return os_gfx2d_submit_batch(gfx, cmd, 1u, NULL, deadline);
}

/* 6 static-inline convenience helpers: 1:1 symmetric with os_gfx2d_op (40 B cmd < 128 B) */
static inline os_result os_gfx2d_fill(os_gfx2d gfx,
                                      os_surface *dst,
                                      os_rect rect,
                                      uint32_t color_argb8888,
                                      os_deadline deadline)
{
  os_gfx2d_cmd cmd;
  cmd.op = OS_GFX2D_OP_FILL;
  cmd.dst = dst;
  cmd.rect = rect;
  cmd.u.fill.color_argb8888 = color_argb8888;
  return os_gfx2d_submit(gfx, &cmd, deadline);
}

static inline os_result os_gfx2d_fill_blend(os_gfx2d gfx,
                                            os_surface *dst,
                                            os_rect rect,
                                            uint32_t color_argb8888,
                                            os_deadline deadline)
{
  os_gfx2d_cmd cmd;
  cmd.op = OS_GFX2D_OP_FILL_BLEND;
  cmd.dst = dst;
  cmd.rect = rect;
  cmd.u.fill_blend.bg = dst;
  cmd.u.fill_blend.color_argb8888 = color_argb8888;
  cmd.u.fill_blend.bg_x = rect.x;
  cmd.u.fill_blend.bg_y = rect.y;
  return os_gfx2d_submit(gfx, &cmd, deadline);
}

static inline os_result os_gfx2d_blit(os_gfx2d gfx,
                                      os_surface *dst,
                                      uint16_t dst_x,
                                      uint16_t dst_y,
                                      os_surface *src,
                                      os_rect src_rect,
                                      os_deadline deadline)
{
  os_gfx2d_cmd cmd;
  cmd.op = OS_GFX2D_OP_BLIT;
  cmd.dst = dst;
  cmd.rect = (os_rect){ dst_x, dst_y, src_rect.width, src_rect.height };
  cmd.u.blit.src = src;
  cmd.u.blit.src_x = src_rect.x;
  cmd.u.blit.src_y = src_rect.y;
  cmd.u.blit.alpha_mode = OS_GFX2D_ALPHA_PASSTHROUGH;
  cmd.u.blit.alpha = 0xFFu;
  return os_gfx2d_submit(gfx, &cmd, deadline);
}

static inline os_result os_gfx2d_blend(os_gfx2d gfx,
                                       os_surface *dst,
                                       uint16_t dst_x,
                                       uint16_t dst_y,
                                       os_surface *fg,
                                       os_rect fg_rect,
                                       uint8_t opacity,
                                       os_deadline deadline)
{
  os_gfx2d_cmd cmd;
  cmd.op = OS_GFX2D_OP_BLEND;
  cmd.dst = dst;
  cmd.rect = (os_rect){ dst_x, dst_y, fg_rect.width, fg_rect.height };
  cmd.u.blend.fg = fg;
  cmd.u.blend.bg = dst;
  cmd.u.blend.fg_x = fg_rect.x;
  cmd.u.blend.fg_y = fg_rect.y;
  cmd.u.blend.bg_x = dst_x;
  cmd.u.blend.bg_y = dst_y;
  cmd.u.blend.fg_alpha_mode = (opacity == 0xFFu)
                                ? OS_GFX2D_ALPHA_PASSTHROUGH
                                : OS_GFX2D_ALPHA_MULTIPLY;
  cmd.u.blend.fg_alpha = opacity;
  return os_gfx2d_submit(gfx, &cmd, deadline);
}

static inline os_result os_gfx2d_blend_bg(os_gfx2d gfx,
                                          os_surface *dst,
                                          uint16_t dst_x,
                                          uint16_t dst_y,
                                          os_surface *fg,
                                          os_rect fg_rect,
                                          uint32_t bg_color_argb8888,
                                          uint8_t opacity,
                                          os_deadline deadline)
{
  os_gfx2d_cmd cmd;
  cmd.op = OS_GFX2D_OP_BLEND_BG;
  cmd.dst = dst;
  cmd.rect = (os_rect){ dst_x, dst_y, fg_rect.width, fg_rect.height };
  cmd.u.blend_bg.fg = fg;
  cmd.u.blend_bg.bg_color_argb8888 = bg_color_argb8888;
  cmd.u.blend_bg.fg_x = fg_rect.x;
  cmd.u.blend_bg.fg_y = fg_rect.y;
  cmd.u.blend_bg.fg_alpha_mode = (opacity == 0xFFu)
                                   ? OS_GFX2D_ALPHA_PASSTHROUGH
                                   : OS_GFX2D_ALPHA_MULTIPLY;
  cmd.u.blend_bg.fg_alpha = opacity;
  return os_gfx2d_submit(gfx, &cmd, deadline);
}

static inline os_result os_gfx2d_draw_mask(os_gfx2d gfx,
                                           os_surface *dst,
                                           uint16_t dst_x,
                                           uint16_t dst_y,
                                           os_surface *mask,
                                           os_rect mask_rect,
                                           uint32_t color_argb8888,
                                           os_deadline deadline)
{
  os_gfx2d_cmd cmd;
  cmd.op = OS_GFX2D_OP_MASK_BLEND;
  cmd.dst = dst;
  cmd.rect = (os_rect){ dst_x, dst_y, mask_rect.width, mask_rect.height };
  cmd.u.mask_blend.mask = mask;
  cmd.u.mask_blend.bg = dst;
  cmd.u.mask_blend.color_argb8888 = color_argb8888;
  cmd.u.mask_blend.mask_x = mask_rect.x;
  cmd.u.mask_blend.mask_y = mask_rect.y;
  cmd.u.mask_blend.bg_x = dst_x;
  cmd.u.mask_blend.bg_y = dst_y;
  return os_gfx2d_submit(gfx, &cmd, deadline);
}

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_GFX2D_H */
```

> **空批边界约定**：`count == 0` 且句柄有效（线程态）时，若 `out_completed != NULL` 写入 `0` 并直接返回 `OS_RESULT_OK`；`cmds == NULL && count > 0` 返回 `OS_INVALID_ARGUMENT`。

---

## 4. 共享多会话并发、ISR 链式同步批处理与栈安全审计

### 4.1 共享多会话 vs 单会话独占

| 维度 | 单会话独占（如 `UART` / `DISPLAY`） | **共享多会话（采用，对齐 `spi.c` / `i2c.c`）** |
| --- | --- | --- |
| 典型场景 | 物理面板扫描 / 串口字节流 | 无状态内存计算引擎：UI 线程 + 后台图像缩略图/转码 + 副屏 SPI LCD 瓦片渲染 + `typed_gfx2d_test` 并发打开 |
| 会话上限 | 1 | **无限动态会话**（复用 `<drivers/typed/core/multi_session.h>` 的 `os_typed_msess_registry` 与动态扩展 `os_typed_msess_slot` 代际槽表，低频 `open()` 调 `os_typed_zalloc(sizeof(os_typed_msess_node))`，零 `MAX_N`） |
| 电源门控 | 开关即开/关钟 | **引用计数首开/末关**：由 `os_typed_msess_ops` 的 `gfx2d_on_first_open`（`gate.msess.open_count: 0 → 1` 调 `session_open()`）与 `gfx2d_on_last_close`（`1 → 0` 调 `session_close()` 并在成功后清 `d->faulted = false`）统一托管 |
| 硬件仲裁与 `abort(h)` | 单锁 | **共享 FIFO 硬件仲裁门 `os_typed_msess_gate`（`<drivers/typed/core/multi_session.h>`，栈上侵入式 `os_typed_waiter`）**：`os_gfx2d_abort(sess_B)` 经 `os_typed_msess_abort(&g_gfx2d_reg, ...)` + `gfx2d_on_abort_session_locked()` 仅精准唤醒 `sess_B`，**绝不误杀 `sess_A` 正在执行的 DMA2D 传输** |

### 4.2 严格全序锁层级（死锁自由证明）

全路径严格遵守**包含全局注册表锁的 5 级全序锁层级**（见 `gfx2d.c:16-19`）：

$$\texttt{gate.msess.lifecycle\_lock}\;(\text{pi\_lock}) \;\prec\; \texttt{gate.gate}\;(\text{FIFO}) \;\prec\; \texttt{g\_gfx2d\_reg.reg.lock} \;\prec\; \texttt{gate.msess.lock} \;\prec\; \texttt{st->lock}$$

- **绝不反向持锁**：`stm32h7_dma2d.c` 的 `on_hal_cplt()` / `on_hal_error()` **先释放 `st->lock`**，再回调 `os_gfx2d_backend_on_done()`（后者获取 `priv->gate.msess.lock`）；
- **绝不持自旋锁做慢操作**：`os_dma_sync_range`、`os_dma_resolve_range`、信号量阻塞等待与 `backend->ops->abort_hw()` **一律在所有自旋锁之外、开中断的线程态执行**；
- **`os_gfx2d_close()` 锁粒度**（委托共享 `os_typed_msess_close(&g_gfx2d_reg, ...)`，策略 `OS_TYPED_MSESS_KEEP_CLOSING`）：等待会话在途操作 `node->ops` 排空**绝不持有 `gate.msess.lifecycle_lock`**（避免阻塞其他并发会话的 `open()`/`close()`！）：
  1. **Phase 1（`lifecycle_lock` 之外）**：持 `g_gfx2d_reg.reg.lock` → `gate.msess.lock` 经 O(1) 槽表查找到 `node`，固定 `gate.msess.lifecycle_ref`，置 `node->state = OS_TYPED_MSESS_CLOSING`、`node->close_in_progress = true`、递增 `node->abort_seq++`，并通过 `gfx2d_on_abort_session_locked()` 收割该会话在 `priv->gate` 或 `priv->batch_waiters` 上的栈上 `os_typed_waiter`，解锁后 `os_typed_wq_post()` 唤醒；
  2. **Phase 2（严格在 `lifecycle_lock` 之外）**：持 `gate.msess.lock` 调用 `os_typed_drain_wait_deadline_locked(&node->ops, ...)` 带 `deadline` 排空该会话在途操作；若超时则按 `OS_TYPED_MSESS_KEEP_CLOSING` 清除 `close_in_progress`、保留 `CLOSING` 状态并返回 **`OS_TIMEOUT`**（**允许调用方后续再次调用 `os_gfx2d_close()` 重试排空！** 绝不 UAF 释放活跃会话）；
  3. **Phase 3**：归零后获取 `gate.msess.lifecycle_lock`，持 `g_gfx2d_reg.reg.lock` → `gate.msess.lock` 摘链、回收槽位并递减 `gate.msess.open_count`，唤醒 `close_waiters`；仅当 `open_count == 0` 时在 `lifecycle_lock` 下调 `gfx2d_on_last_close()`（必要时先 `abort_hw()`，再 `session_close(d->hw)` 并清 `d->faulted = false`）；释放 `lifecycle_lock` 后释放 `node` 并 `os_typed_drain_leave(&lifecycle_ref)`。

### 4.3 三阶段 ISR 链式同步批处理与 `OS_PENDING` / `OS_OK` 迭代协议

```mermaid
sequenceDiagram
  participant T as 调用线程 (Session A)
  participant C as gfx2d.c (Core)
  participant H as stm32h7_dma2d.c (HAL)
  participant IRQ as DMA2D_IRQn (90)

  T->>C: os_gfx2d_submit_batch(h, cmds, count, &done, deadline)
  Note over C: 入口快检: 非 ISR、os_typed_msess_acquire_op 校验句柄
  C->>C: os_typed_msess_gate_acquire(&priv->gate) (FIFO 门, 支持按会话 abort 与 deadline)
  Note over C: Phase 1: 原子全批校验 + 单块(<=CHUNK)直接填充 chunk_ops[0..count-1]
  Note over C: Phase 2: Pass A dst CLEAN_INVALIDATE -> Pass B src CLEAN (失败零副作用)
  loop offset = 0; offset < count; offset += chunk_len (<= BATCH_CHUNK)
    Note over C: 若 offset > 0: 线程态重验几何/_map_state/对齐/重叠并重跑 resolve_range
    C->>H: [持 gate.msess.lock] 迭代 launch_ops_locked(): OS_OK 续循环, OS_PENDING 挂起等待
    C->>T: os_typed_wq_wait_deadline_locked(&priv->batch_waiters, ...) 直至 !batch_hw_running || batch_cancel_req || timeout
    IRQ->>H: TCIF #0 -> HAL_DMA2D_IRQHandler -> on_hal_cplt (由 stm32h7_irq_trampoline 统一 __DSB 后退 IRQ)
    H->>C: [已释 st->lock] os_gfx2d_backend_on_done(OK)
    C->>H: [持 gate.msess.lock] 迭代链式 launch_ops_locked(); 若出错立即设 batch_err + 收割 batch_waiters!
    IRQ->>H: TCIF #(chunk_len-1) -> on_hal_cplt
    H->>C: os_gfx2d_backend_on_done(OK) -> batch_hw_running=false, harvest(batch_waiters) + os_typed_wq_post()
  end
  C->>C: os_typed_msess_gate_release(&priv->gate) 接力唤醒下一排队会话
  C-->>T: OS_RESULT_OK (*out_completed = count)
```

**五项严格防线（封堵所有 TOCTOU、重入与挂死漏洞）**：
1. **完整 Phase 1 校验清单（单块零二次解析）**：
   - 校验 `op ∈ [1..6]` 及对应能力位（`CAP_FILL` / `CAP_FILL_BLEND` / `CAP_BLIT` / `CAP_PFC` / `CAP_BLEND` / `CAP_BLEND_BG` / `CAP_MASK_BLEND`；当 `alpha_mode != PASSTHROUGH` 时检查 `CAP_ALPHA_MOD` 且 `alpha_mode <= OS_GFX2D_ALPHA_MULTIPLY`）；
   - 校验格式位图（`dst` ∈ `supported_dst_formats`；`src/fg/bg` ∈ `supported_src_formats` 且非 `A8`；`mask` == `OS_PIXEL_FMT_A8`）；
   - 校验 `width ∈ [1..max_width]`、`height ∈ [1..max_height]`、矩形不越界、`(stride - width * bpp) <= max_line_offset_bytes`（当 `max_line_offset_bytes > 0`）；若 `(caps & OS_GFX2D_CAP_BYTE_STRIDE) == 0`，拒绝 `stride_bytes % bpp != 0`（`OS_GFX2D_ERR_STRIDE_OVERFLOW`）；
   - 校验 `dst` 非 `OS_SURFACE_READ_ONLY`、`dst->_map_state == NONE`、所有源 `_map_state != RW`；
   - **重验 `dst` 有效与自然对齐 `max(eff_align, os_pixel_format_natural_align(fmt))`**（同时保障无 Cache 目标的自然像素对齐，以及防范 `os_dma_update_window_policy()` 运行期调大 `cache_line_bytes`）；
   - 调用 `os_dma_resolve_range(dma_master_id, ...)` 验证 `dst` (`WRITE`) 与所有源 (`READ`) 窗口可达性；
   - 对所有源像素偏移总线地址 **`fg_addr` / `bg_addr` 与多行 `stride_bytes`** 校验：`addr % max(info.src_align_bytes, nat_align) == 0u` 且 **`(height == 1u) || (stride_bytes % max(info.src_align_bytes, nat_align) == 0u)`**（`OS_ALIGNMENT_ERROR`）；
   - 执行 §3.3 闭区间物理重叠检测；
   - **单块快径（`count <= CONFIG_OS_GFX2D_BATCH_CHUNK`）**：Phase 1 一遍遍历同步填满 `d->chunk_ops[0..count-1]`，**0 二次 `os_dma_resolve_range`！**
   - **多块路径（`count > CONFIG_OS_GFX2D_BATCH_CHUNK`）**：Phase 1 原子校验全部 `count` 条并填充 chunk 0；**每个后续块（`offset >= BATCH_CHUNK`）启动前**在线程态重验该块的几何、`_map_state`、`eff_align`、`src_align_bytes`、自然对齐、物理重叠并重新调用 `os_dma_resolve_range()`，任一条失败立即中止并诚实返回 **`*out_completed = offset`**。
2. **Phase 2 $O(\text{count})$ 零分配预批 Cache 同步（失败零副作用）**：
   - Pass A（`dst` `CLEAN_INVALIDATE`）先于 Pass B（`src/fg/bg/mask` `CLEAN`）；
   - 若某次 `os_dma_sync_range` 返回错误，**既不清空 `dst->cpu` 也不修改 `dst->hw`**，立即返回且不启动硬件。
3. **`OS_PENDING` vs `OS_OK` 迭代启动协议（零递归、零自旋锁重入！）**：
   - `backend->ops->start()` 契约（复用 `types.h:17` 既有 **`OS_PENDING`**）：
     - 返回 **`OS_PENDING`**：硬件已异步启动，完成后将调用 `os_gfx2d_backend_on_done()`；
     - 返回 **`OS_OK`**：后端已**同步原地完成**（如 Host 软件 Mock），**严禁**再调用 `os_gfx2d_backend_on_done()`！核层用简单的 `while (chunk_index < chunk_len && !batch_cancel_req)` 循环顺序推进（**0 递归、0 自旋锁重入！**）；
     - 返回其他错误码：启动失败，不触发 `on_done()`。
4. **ISR 链式 `start()` 失败防挂死**：
   - 在 `os_gfx2d_backend_on_done()` 中经 `launch_ops_locked()` 推进 `chunk_ops[idx]` 时，若某次 `start()` 返回既非 `OS_OK` 也非 `OS_PENDING` 的错误码，立即设 `batch_hw_running = false`、锁存 `batch_err = res`、累加 `error_count`，在 `gate.msess.lock` 下经 `os_typed_wq_harvest_all_locked(&priv->batch_waiters, OS_TYPED_WAIT_WOKEN)` 收割等待者，释放锁后调 **`os_typed_wq_post(wake)`**，绝不让等待线程死等 `deadline`！
5. **`os_typed_wait_queue batch_waiters` 防双投递与陈旧令牌**：
   - 不持有持久 `sem_t`，彻底消灭跨块残留令牌：`execute_chunk()` 通过 `os_typed_wq_wait_deadline_locked(&priv->batch_waiters, &priv->gate.msess.lock, &flags, 0u, batch_still_running_locked, (uintptr_t)d, deadline, OS_DOMAIN_GFX2D)` 挂入栈上临时 `os_typed_waiter`，谓词 `batch_still_running_locked` 持续核验 `d->batch_hw_running && !d->batch_cancel_req`；
   - `gfx2d_on_abort_session_locked()` **仅在当前门持有者 `was_owner && d->batch_active && !d->batch_cancel_req` 上升沿**置 `d->batch_cancel_req = true` 并经 `os_typed_wq_harvest_all_locked(&priv->batch_waiters, OS_TYPED_WAIT_CANCELLED)` 收割等待者，解锁后由 `os_typed_wq_post()` 单次唤醒；
   - 无论唤醒来自 `on_done()`、跨任务 `abort()` 还是 `deadline` 超时，`os_typed_wq_wait_deadline_locked()` 均严格完成等待者摘链/收割握手后才销毁栈上 `os_typed_waiter`。

### 4.4 中途错误、超时、跨任务 `abort()`、`family_reset()` 与故障恢复

- **跨任务 `os_gfx2d_abort(gfx)`（非阻塞、ISR 安全）**：
  - 委托 `os_typed_msess_abort(&g_gfx2d_reg, gfx.v, OS_DOMAIN_GFX2D)`：持 `g_gfx2d_reg.reg.lock` → `gate.msess.lock` 递增 `node->abort_seq++` 并调用 `gfx2d_on_abort_session_locked()`；
  - 经 `os_typed_msess_gate_abort_session_locked(&priv->gate, node, &was_owner)`：若该会话正在 `priv->gate.gate` FIFO 门排队，精准摘除并收割其栈上 `os_typed_waiter`（解锁后 `os_typed_wq_post()` 唤醒，`*out_completed = 0`，返 `OS_CANCELLED`）；
  - 若 `was_owner && d->batch_active && !d->batch_cancel_req`：置 `d->batch_cancel_req = true` 并收割 `priv->batch_waiters`（`OS_TYPED_WAIT_CANCELLED`，解锁后 `os_typed_wq_post()` 唤醒）；**不在 `abort()` 中直接调 `abort_hw()`**。
- **拥有者线程唤醒后的确定性收尾**：
  1. 持 `gate.msess.lock`：若 `batch_hw_running == true`（超时或取消时有 1 条 op 在途），置 `batch_cancel_req = true`，释放 `gate.msess.lock`，在**线程态开中断无自旋锁**下调用 `backend->ops->abort_hw(d->hw)`；
  2. **`abort_hw()` 返回后重新获取 `gate.msess.lock`**，读取**最终 `d->chunk_completed`**（精准计入在 `abort_hw()` 进入 `st->lock` 前最后一纳秒抢先完成的 `TCIF`！），随后原子复位 `batch_hw_running = false; batch_active = false; batch_cancel_req = false;`；
  3. 若 `abort_hw()` 返回 `OS_TIMEOUT`：锁存 `d->faulted = true`，累加 `error_count`，返回 `OS_IO_ERROR`（`OS_GFX2D_ERR_ABORT_TIMEOUT`）；后续提交快速失败，直至末会话关闭调用 `gfx2d_on_last_close()`（或再次首开 `gfx2d_on_first_open()` 复位恢复）触发加锁 RCC 脉冲复位并清 `d->faulted = false`；
  4. 若最终 `completed == count && batch_err.code == OS_OK`（竞态下整批恰好 100% 完成）：诚实返回 `OS_RESULT_OK`；否则返回 `batch_err` / `OS_CANCELLED` / `OS_TIMEOUT` 及精确 `*out_completed = completed`。
- **`os_gfx2d_family_reset()`（一行委托共享 `os_typed_msess_family_reset(&g_gfx2d_reg)`，`gfx2d.c:1089-1091`）**：
  1. Pass 1a 标全部设备 `msess.registered = false`，置活跃会话为 `OS_TYPED_MSESS_CLOSING` 并调用 `gfx2d_on_abort_session_locked()` 收割唤醒所有排队与 `priv->batch_waiters` 等待者；
  2. Phase B 依次排空全部 `close_in_progress` 与活跃 `node->ops`；Phase C 密封 `slot_state = OS_TYPED_SLOT_EMPTY` 并排空 `lifecycle_ref`；
  3. 持 `lifecycle_lock`，**仅当 `open_count > 0u`、设备已被隔离（`quarantined`）或 `gfx2d_needs_reset_close()` 返回 `true`（`d->faulted`）** 时才调用 `gfx2d_on_last_close()`（先 `abort_hw()`，成功再 `session_close()`，失败则保持 `d->faulted` 与隔离闩锁，避免对已停钟外设误访问寄存器）；
  4. 释放链表上全部动态 `os_typed_msess_node` 与动态槽表 `g_gfx2d_reg.slots`；调用 `gfx2d_on_reset_destroy()` 重置 `priv->gate.gate` / `priv->batch_waiters` 并在未隔离时清空 `d->hw->owner = NULL` / `d->hw = NULL`，最后销毁 `lifecycle_lock`。

### 4.5 栈帧与静态内存审计（遵循 `cpp-no-large-stack-temporaries`）

| 位置 | 对象 / 函数帧 | 精确尺寸（32-bit `-Og`） | 归属存储 | 阈值判定 |
| --- | --- | :---: | --- | --- |
| 公开值对象 | `os_surface`（已删 `_dma_addr`） | **32 B**（64-bit: `40 B`） | 调用方 | `<< 128 B` |
| 公开命令 | `os_gfx2d_cmd`（6 个 `static inline` 局部） | **40 B**（64-bit: `56 B`） | 调用线程栈 | `<< 128 B` |
| 后端已解析 op | `os_gfx2d_hw_op` | **40 B**（64-bit: `56 B`） | `os_gfx2d_dev.chunk_ops[]` | **0 B 栈占用** |
| 族运行期对象 | `os_gfx2d_dev`（含 `chunk_ops[16] = 640 B` + `sync_storage = 192 B`） | **~960 B** | CSConfig `dev_pool`（`.bss`） | 精准按板计数；未启用 **0 B** |
| 芯片私有对象 | `stm32h7_dma2d_state`（含 `DMA2D_HandleTypeDef` `104..108 B`） | **~192 B**（槽 `224 B`） | `g_os_drv_priv_stm32h7_dma2d[EXACT_N]` | 零静态 `MAX_N` |
| 调用线程栈帧 | `os_gfx2d_submit_batch()`（含栈上 `os_typed_waiter`） | **< 192 B** | 调用线程栈 | `<< 1024 B` 红线 |
| ISR 栈帧 | `DMA2D_IRQHandler -> HAL_DMA2D_IRQHandler -> on_hal_cplt -> start` | **< 160 B** | MSP / ISR 栈 | 零 VLA、零 `Init`/`LayerCfg` 栈副本 |

> **关键纪律**：`stm32h7_dma2d_start()` 直接原地逐字段写入 `st->hdma2d.Init` 与 `st->hdma2d.LayerCfg[0/1]`，**禁止**整结构复合字面量赋值物化大栈临时对象。

### 4.6 完整 `<nuttx/typed/backend/gfx2d.h>` 与 `gfx2d_storage.h` 草案

```c
/* nuttx/include/nuttx/typed/backend/gfx2d.h — 极简 4 槽正交后端契约 */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_GFX2D_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_GFX2D_H

#include <nuttx/typed/gfx2d.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_gfx2d_dev os_gfx2d_dev;
typedef struct os_gfx2d_backend os_gfx2d_backend;

typedef struct os_gfx2d_family_config_t
{
  uint32_t flags; /* Reserved (0); satisfies ISO C11 non-empty struct */
} os_gfx2d_family_config_t;

/* Cross-SoC pre-validated, pre-resolved single 2D hardware op (40 B on 32-bit,
 * 56 B on 64-bit targets). Carries full byte strides so PXP/PPA/DRW consume them directly.
 */
typedef struct os_gfx2d_hw_op
{
  uintptr_t dst_addr;         /* Pixel-offset bus address for dst(dx, dy) */
  uintptr_t fg_addr;          /* Pixel-offset bus address for src/fg/mask or 0 */
  uintptr_t bg_addr;          /* Pixel-offset bus address for bg or 0 */
  uint32_t  color_argb8888;   /* Fill / fixed FG / fixed BG / A8 mask tint */
  uint32_t  dst_stride_bytes; /* Full row stride in bytes */
  uint32_t  fg_stride_bytes;  /* Full row stride in bytes (0 if unused) */
  uint32_t  bg_stride_bytes;  /* Full row stride in bytes (0 if unused) */
  uint16_t  width;            /* 1..info.max_width */
  uint16_t  height;           /* 1..info.max_height */
  uint8_t   op;               /* os_gfx2d_op */
  uint8_t   dst_format;       /* os_pixel_format */
  uint8_t   fg_format;        /* os_pixel_format (0 if unused) */
  uint8_t   bg_format;        /* os_pixel_format (0 if unused) */
  uint8_t   fg_alpha_mode;    /* os_gfx2d_alpha_mode */
  uint8_t   fg_alpha;         /* 0..255 */
} os_gfx2d_hw_op;

_Static_assert(sizeof(uintptr_t) != 4u || sizeof(os_gfx2d_hw_op) == 40u,
               "os_gfx2d_hw_op size mismatch on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(os_gfx2d_hw_op) == 56u,
               "os_gfx2d_hw_op size mismatch on 64-bit targets");

typedef struct os_gfx2d_backend_ops
{
  /* Thread context, serialized under lifecycle_lock (open_count 0->1 / 1->0) */
  os_result (*session_open)(os_gfx2d_backend *backend);
  void      (*session_close)(os_gfx2d_backend *backend);

  /* Non-blocking & ISR-safe (invoked under priv->lock):
   * - Return OS_PENDING: async hardware started; backend MUST later call
   *   os_gfx2d_backend_on_done() exactly once (unless cancelled via abort_hw).
   * - Return OS_OK: completed synchronously in-place (e.g. Host software mock);
   *   backend MUST NOT call os_gfx2d_backend_on_done().
   * - Return error code: failed to launch; backend MUST NOT call on_done().
   *
   * Inter-op memory visibility contract:
   * On OS_OK return or on_done(OS_RESULT_OK), all memory writes performed by
   * op i MUST already be visible to op i+1's start() on the same backend
   * instance (backends with private texture read caches MUST flush/invalidate
   * them internally before reporting completion or launching op i+1).
   */
  os_result (*start)(os_gfx2d_backend *backend, const os_gfx2d_hw_op *op);

  /* Thread context ONLY, NO spinlock held, IRQs enabled: abort & clear flags */
  os_result (*abort_hw)(os_gfx2d_backend *backend);
} os_gfx2d_backend_ops;

struct os_gfx2d_backend
{
  const os_gfx2d_backend_ops *ops;
  os_gfx2d_info               info;          /* Core fills batch_chunk_size & clamps surface_align */
  uint8_t                     dma_master_id; /* Private to backend (e.g. STM32H7_DMA2D_MASTER_ID) */
  struct os_gfx2d_dev        *owner;         /* Bound by os_gfx2d_register_device() */
};

os_result os_gfx2d_register_device(const os_device_desc *dev,
                                   os_gfx2d_backend *backend);
void      os_gfx2d_family_reset(void);

/* Zero-blocking ISR completion callback (backend MUST release st->lock first) */
void      os_gfx2d_backend_on_done(os_gfx2d_backend *backend, os_result status);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_GFX2D_H */
```

```c
/* nuttx/include/nuttx/typed/backend/gfx2d_storage.h — 仅生成物与 gfx2d.c 可包含 */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_GFX2D_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_GFX2D_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/gfx2d_storage.h> may only be included by generated firmware code or the kernel gfx2d family runtime."
#endif

#include <nuttx/config.h>

#include <nuttx/typed/backend/gfx2d.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef CONFIG_OS_GFX2D_BATCH_CHUNK
#  define CONFIG_OS_GFX2D_BATCH_CHUNK 16u
#endif

_Static_assert((CONFIG_OS_GFX2D_BATCH_CHUNK >= 1u) &&
                 (CONFIG_OS_GFX2D_BATCH_CHUNK <= 64u),
               "CONFIG_OS_GFX2D_BATCH_CHUNK must be in [1..64]");

#ifdef __cplusplus
extern "C" {
#endif

struct os_gfx2d_dev
{
  os_gfx2d_backend *hw;
  os_gfx2d_info     info;
  bool              faulted;

  /* Active ISR-chained chunk state (guarded by priv->msess.lock) */
  uint32_t          chunk_index;
  uint32_t          chunk_len;
  uint32_t          chunk_completed;
  bool              batch_active;
  bool              batch_hw_running;
  bool              batch_cancel_req;
  os_result         batch_err;

  /* Cumulative runtime telemetry (guarded by priv->msess.lock) */
  uint64_t          op_count;
  uint64_t          batch_count;
  uint64_t          pixel_count;
  uint32_t          error_count;
  uint32_t          abort_count;
  uint32_t          timeout_count;

  /* Device-owned resolved chunk window (zero stack/heap on hot path) */
  os_gfx2d_hw_op    chunk_ops[CONFIG_OS_GFX2D_BATCH_CHUNK];

  _Alignas(uint64_t) uint64_t sync_storage[24];
};

_Static_assert(sizeof(((struct os_gfx2d_dev *)0)->sync_storage) ==
                 24u * sizeof(uint64_t),
               "os_gfx2d_dev.sync_storage must be 192 bytes");
_Static_assert((offsetof(struct os_gfx2d_dev, sync_storage) %
                _Alignof(uint64_t)) == 0u,
               "os_gfx2d_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_GFX2D_STORAGE_H */
```

> **共享多会话内核布局注记**：设备注册槽位、会话链表（`sessions_head`）、`open_count`、`registered`/`slot_state` 与 FIFO 硬件仲裁门已统一收口至 `<drivers/typed/core/multi_session.h>`，并由 `gfx2d.c` 通过 `gfx2d_sync_priv { os_typed_msess_gate gate; os_typed_wait_queue batch_waiters; uint16_t hw_surface_align; }` 托管于 `os_gfx2d_dev.sync_storage[24]` 内（`_Static_assert` 校验对齐与容量）。

---

## 5. STM32H7 `DMA2D` 后端（100% 官方 `HAL_DMA2D_*`）与硅片级红线

### 5.1 硬件规格实证核对（STM32H743 RM0433 Rev V & STM32H723 RM0468 完全同构）

已逐行对照 `stm32h743xx.h`、`stm32h723xx.h`、`stm32h7xx_ll_bus.h`、`stm32h7xx_ll_dma2d.h` 与 `stm32h7_variant.h` 验证以下参数完全一致（100% 共用单一驱动 `stm32h7_dma2d.c`）：

| 属性 | 实证值 | CMSIS / 仓内依据 |
| --- | --- | --- |
| 寄存器基址 | `DMA2D_BASE = 0x52001000` (`D1_AHB1PERIPH_BASE + 0x1000UL`) | `stm32h743xx.h` & `stm32h723xx.h` |
| RCC 时钟门控 | `STM32H7_LL_BUS_AHB3_GRP1 (3u)` / `LL_AHB3_GRP1_PERIPH_DMA2D` (`RCC_AHB3ENR_DMA2DEN = 0x00000010UL`) | `stm32h743xx.h:15318`, `stm32h7_variant.h:51` |
| 核时钟源 | **无独立 MUX**（`hal_periph_clk = 0UL`），直连 `HCLK3`；运行期通过 `os_device_clock_rate_hz()` / `HAL_RCC_GetHCLKFreq()` 实测读取（`240 MHz` H743 / `275 MHz` H723） | `platform.h:276`, `stm32h7xx_hal_rcc.h:7985` |
| NVIC 中断号 | `DMA2D_IRQn = 90`（`stm32h7_irq` Provider，单线全局中断覆盖 `TC`/`TE`/`CE`） | `stm32h743xx.h` & `stm32h723xx.h` |
| GPIO 引脚 | **0 根**（纯片内内存加速器） | — |
| AXI 主口 & ID | **`AXI INI5`**（复位默认 QoS = `0`），`STM32H7_DMA2D_MASTER_ID = 11u` | `stm32h7_variant.h:44` |
| 行偏移模式（`LOM`） | `DMA2D_LOM_BYTES`（`DMA2D_CR_LOM = 0x00000040UL`） | `stm32h743xx.h:9219`, `stm32h7xx_hal_dma2d.h:285` |
| 行偏移位宽 | **16-bit `0..65,535` 字节**（`DMA2D_FGOR_LO_Msk = DMA2D_BGOR_LO_Msk = DMA2D_OOR_LO_Msk = 0x0000FFFFUL`） | `stm32h743xx.h:9297,9309,9502` |
| 宽度 / 高度上限 | `Width`: 14-bit `1..16,383`（`DMA2D_NLR_PL = 0x3FFF0000`）；`Height`: 16-bit `1..65,535`（`DMA2D_NLR_NL = 0xFFFF`） | `stm32h743xx.h:9508,9511` |
| Dead-Time 寄存器 | `AMTCR.DT` 8-bit `0..255` HCLK3 周期（`DMA2D_AMTCR_DT_Msk = 0xFF00`） | `stm32h743xx.h:9526` |
| `DMA2D_FGCOLR` / `BGCOLR` | 仅 `[23:0]` 有效（`RED[23:16]\|GREEN[15:8]\|BLUE[7:0]`），`[31:24]` 保留必须写 `0` | `stm32h743xx.h` |
| 全量 `IFCR` 清标志掩码 | `STM32H7_DMA2D_ALL_FLAGS = DMA2D_FLAG_TC \| DMA2D_FLAG_TE \| DMA2D_FLAG_CE \| DMA2D_FLAG_CTC \| DMA2D_FLAG_CAE \| DMA2D_FLAG_TW`（`0x3FU`，全 6 位） | `stm32h7xx_hal_dma2d.h:334-339` |

> **ST HAL 过时注释 & `DMA2D_LOM_BYTES` 实证**：`stm32h7xx_hal_dma2d.h:74,99` 沿袭 F4 误写 `Max_Data = 0x3FFF`，实际 `IS_DMA2D_OFFSET` 使用 `DMA2D_OFFSET = DMA2D_FGOR_LO = 0xFFFF`（`:606`）。始终启用 `DMA2D_LOM_BYTES` 后，64 B 对齐 `RGB888` 步长（`stride % 3 != 0`）全部原生精确工作：`480×272` = `1472 B`（`offset = 32 B`）、`800×480` = `2432 B`（`offset = 32 B`）、`1024×600` 填充 = `3136 B`（`offset = 64 B`）。

### 5.2 100% 官方 `HAL_DMA2D_*` 映射表（零裸寄存器写入）

`stm32h7_dma2d.c` **全程零手写 `WRITE_REG` / `MODIFY_REG` / 裸位域**，固定 `LineOffsetMode = DMA2D_LOM_BYTES`、`AlphaInverted = DMA2D_REGULAR_ALPHA`、`BytesSwap = DMA2D_BYTES_REGULAR`、`ChromaSubSampling = DMA2D_NO_CSS`：

| `op->op` | `Init.Mode` | `Init.RedBlueSwap` | FG (`LayerCfg[1]`) 配置 | BG (`LayerCfg[0]`) 配置 | 启动 API 与参数 |
| --- | --- | --- | --- | --- | --- |
| **`FILL`** | `DMA2D_R2M` | `DMA2D_RB_REGULAR`（旁路 OPFC） | *(不调用)* | *(不调用)* | `HAL_DMA2D_Start_IT(&h, pack_r2m_color(c, dst_fmt), dst, W, H)` |
| **`FILL_BLEND`**（`A == 0xFF`） | **`DMA2D_R2M` 快径**（省 50% 带宽） | `DMA2D_RB_REGULAR` | *(不调用)* | *(不调用)* | 同 `FILL`（与 `SrcOver(A=255)` 逐位等价） |
| **`FILL_BLEND`**（`A < 0xFF`） | `DMA2D_M2M_BLEND_FG` | `bgr(dst)` | `CM=ARGB8888`, `AM=REPLACE`, `InputAlpha=A`, `RBS=REGULAR`, `Offset=0` | `cfg_color_layer(bg, PASSTHROUGH, 0xFF, false)` | `HAL_DMA2D_BlendingStart_IT(&h, c & 0x00FFFFFFu, bg, dst, W, H)` |
| **`BLIT`**（同格式且 `PASSTHROUGH`） | `DMA2D_M2M` | `DMA2D_RB_REGULAR` | `CM=in(src)`, `AM=NO_MODIF`, `InputAlpha=0`, `RBS=REGULAR`, `Offset=fg_off` | *(不调用)* | `HAL_DMA2D_Start_IT(&h, fg, dst, W, H)` |
| **`BLIT`**（异格式或有 Alpha 调制） | `DMA2D_M2M_PFC` | `bgr(dst)` | `cfg_color_layer(src, alpha_mode, alpha, dst_is_xrgb)` | *(不调用)* | `HAL_DMA2D_Start_IT(&h, fg, dst, W, H)` |
| **`BLEND`** | `DMA2D_M2M_BLEND` | `bgr(dst)` | `cfg_color_layer(fg, fg_alpha_mode, fg_alpha, false)` | `cfg_color_layer(bg, PASSTHROUGH, 0xFF, false)` | `HAL_DMA2D_BlendingStart_IT(&h, fg, bg, dst, W, H)` |
| **`BLEND_BG`** | `DMA2D_M2M_BLEND_BG` | `bgr(dst)` | `cfg_color_layer(fg, fg_alpha_mode, fg_alpha, false)` | `CM=ARGB8888`, `AM=REPLACE`, `InputAlpha=bg_A`, `RBS=REGULAR`, `Offset=0` | `HAL_DMA2D_BlendingStart_IT(&h, fg, bg_c & 0x00FFFFFFu, dst, W, H)` |
| **`MASK_BLEND`** | `DMA2D_M2M_BLEND` | `bgr(dst)` | `CM=DMA2D_INPUT_A8`, `AM=(A==0xFF ? NO_MODIF : COMBINE)`, **`InputAlpha=c (0xAARRGGBB)`**, `RBS=REGULAR`, `Offset=fg_off` | `cfg_color_layer(bg, PASSTHROUGH, 0xFF, false)` | `HAL_DMA2D_BlendingStart_IT(&h, mask, bg, dst, W, H)` |

**关键辅助规则（含修正后的 `cfg_color_layer` 分支顺序）**：
1. **`pack_r2m_color(c, dst_fmt)`**：`R2M` 旁路 OPFC（RM0433 §16.7.12，`OPFCCR.RBS` 无效）。若 `dst_fmt` 为 `XRGB8888`/`XBGR8888` 强制 `c |= 0xFF000000u`；若 `os_pixel_format_is_bgr(dst_fmt)` 为真则交换 `R[23:16]` 与 `B[7:0]`，再交由 `HAL_DMA2D_Start_IT()`（`DMA2D_SetConfig`, `stm32h7xx_hal_dma2d.c:2121-2161`）自动打包。
2. **`cfg_color_layer(layer, fmt, alpha_mode, alpha, dst_is_xrgb)` 精确分支顺序**：
   ```c
   if (dst_is_xrgb)
     {
       /* 必须最先判断！保证 RGB888/RGB565/ARGB8888 -> XRGB/XBGR 的 PFC 均规范化 X=0xFF */
       layer->AlphaMode  = DMA2D_REPLACE_ALPHA;
       layer->InputAlpha = 0xFFu;
     }
   else if (!os_pixel_format_has_alpha(fmt))
     {
       /* 不含 Alpha 格式（含 XRGB8888/XBGR8888）严禁 COMBINE_ALPHA，防乘垃圾 X=0x00 变全透明！ */
       layer->AlphaMode  = DMA2D_REPLACE_ALPHA;
       layer->InputAlpha = (alpha_mode == OS_GFX2D_ALPHA_PASSTHROUGH) ? 0xFFu : alpha;
     }
   else if (alpha_mode == OS_GFX2D_ALPHA_REPLACE)
     {
       layer->AlphaMode  = DMA2D_REPLACE_ALPHA;
       layer->InputAlpha = alpha;
     }
   else if (alpha_mode == OS_GFX2D_ALPHA_MULTIPLY)
     {
       layer->AlphaMode  = DMA2D_COMBINE_ALPHA;
       layer->InputAlpha = alpha;
     }
   else
     {
       layer->AlphaMode  = DMA2D_NO_MODIF_ALPHA;
       layer->InputAlpha = 0x00u;
     }
   ```
   > 在 `BLEND*` 中 `dst_is_xrgb` 传 `false`（不可覆写 `FG`/`BG` 混合用 Alpha）；若 `bg` 不透明（常见场景），$A_{\text{out}} = 255$；若 `bg` 为半透明 `ARGB8888` 混合输出至 `XRGB`/`XBGR`，`X` 字节写出混合后 $A_{\text{out}}$（读端始终忽略 `X`）。
3. **`FGCOLR` / `BGCOLR` 保留位清零**：`M2M_BLEND_FG` 与 `M2M_BLEND_BG` 传入 `HAL_DMA2D_BlendingStart_IT()` 的颜色字必须 `& 0x00FFFFFFu`。
4. **STM32H743 Rev V Chrom-ART 实片定点算术特性（已实板核验）**：
   - 当 $A_{\text{fg}} = 0 \land A_{\text{bg}} = 0$（$A_{\text{out}} = 0$）时，硬件无符号 `0/0` 除法将输出 RGB 饱和为 `0xFF`，写出 **`0x00FFFFFF`**（输出 `A == 0x00` 严格正确）；
   - `DMA2D_COMBINE_ALPHA` 阶段与 SrcOver 混合阶段均采用向零截断 `/255`（非四舍五入），且混合阶段排除纯 `>> 8` 近似（实片通过了槽 3 `(54,4)` `B=0x6B` 而 `>> 8` 会产生 `0x6A`），两级截断叠加相对四舍五入参考最大偏差 **`±2 LSB`**（详见 §3.2）。

### 5.3 六项已实证 ST `HAL_DMA2D` 陷阱与纯 HAL 宏防线

| # | ST HAL 实证陷阱（附 `stm32h7xx_hal_dma2d.c` 精确行号） | 危害 | 本设计纯 HAL 防线 |
| :---: | --- | --- | --- |
| **1** | **`HAL_DMA2D_Abort()` (`:854-895`) 不写 `IFCR` 清 `ISR`** | 下次 `Start_IT()` 开 `TCIE` 瞬间触发虚假 `TC` 中断 | `HAL_DMA2D_Abort()` 返回后 **以及** 每次 `Start_IT`/`BlendingStart_IT` **之前**，均调 `__HAL_DMA2D_CLEAR_FLAG(&st->hdma2d, STM32H7_DMA2D_ALL_FLAGS)`（含 `DMA2D_FLAG_TW`，全 6 位 `0x3FU`） |
| **2** | **`HAL_DMA2D_Abort()` (`:865-883`) 轮询 DWT `HAL_GetTick()`（`stm32h7_start.c:1394`）最长 `1000 ms`** | ISR 或关中断自旋锁内调用会引发 LTDC Underrun | 后端虚表独立 `abort_hw()` 槽，**仅允许线程态、无自旋锁、开中断调用** |
| **3** | **`hdma2d->Lock` 跨异步 IRQ 持续保持 `HAL_LOCKED`**（`Start_IT` `:721` → `IRQHandler` `:1667`） | 并发调用 `ConfigLayer`/`Start_IT` 返 `HAL_BUSY` | `hw_owner` 严格串行；`HAL_DMA2D_IRQHandler` 调 `XferCpltCallback` **之前**（`:1664-1672`）已完成 `State = READY` + `__HAL_UNLOCK`，ISR 链式重入安全 |
| **4** | **`HAL_DMA2D_IRQHandler()` (`:1545-1674`) 复用入口快照 `isrflags`/`crflags`** | `TE+CE` 同拍双调 `XferErrorCallback`；`TE+TC` 同拍报错后误调 `XferCpltCallback` | `st->lock` 保护的幂等 `bool hw_active`：首次回调原子置 `false` + `__HAL_DMA2D_DISABLE_IT(TC\|TE\|CE)` + `__HAL_DMA2D_CLEAR_FLAG(ALL)`；重复回调见 `!hw_active` 立即返回 |
| **5** | **`HAL_DMA2D_ConfigLayer()` (`:1811-1818, 1853-1857`) 双轨 `InputAlpha` 编码** | `A4`/`A8` 需 `0xAARRGGBB`；其余格式需 `0x00..0xFF` | `cfg_mask_layer()` 与 `cfg_color_layer()` 严格分流 |
| **6** | **`HAL_DMA2D_BlendingStart_IT()` (`:817-837`) 重载 & `HAL_DMA2D_DeInit()` (`:326, 364-370`) 无条件写寄存器** | 先关钟再 `DeInit()` 必触发 HardFault；且 `faulted` 时直接 `DeInit()` 会再次触发 1,000 ms `Abort()` 阻塞！ | ① 按 §5.2 传参；② `session_close()` 严格遵循 §5.4 **先加锁脉冲复位（若 `faulted`）→ 再 `HAL_DMA2D_DeInit()` → 最后 `os_device_clock_disable()`** |

> **回调指针验证**：`stm32h7xx_hal_dma2d.h:151-153` 中即使 `USE_HAL_DMA2D_REGISTER_CALLBACKS == 0U`，`XferCpltCallback` 与 `XferErrorCallback` 仍始终存在；`HAL_DMA2D_Init()` 在 `State != RESET` 时不覆写二者，也不触碰 `AMTCR`（DeadTime）。单次 `start()` 耗时 **~150–300 ns**（@ 480 MHz CPU / 240 MHz HCLK3）。

### 5.4 `stm32h7_dma2d.h` 与核心驱动骨架（含 Fail-Closed 硅片版本探针）

```c
/* modules/ST/soc/stm32/h7/native/include/stm32h7_dma2d.h */
#ifndef __MODULES_ST_STM32H7_INCLUDE_STM32H7_DMA2D_H
#define __MODULES_ST_STM32H7_INCLUDE_STM32H7_DMA2D_H

#include <arch/chip/stm32h7_variant.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/types.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef USE_HAL_DRIVER

struct stm32h7_dma2d_driver_config
{
  DMA2D_TypeDef *instance;         /* DMA2D_BASE (0x52001000, CIntKind.UIntPtr) */
  uint32_t       dma_master_id;    /* STM32H7_DMA2D_MASTER_ID (11u) */
  uint8_t        dead_time_cycles; /* 0 = disabled, 1..255 HCLK3 cycles */
};

typedef struct stm32h7_dma2d_priv_storage
{
  _Alignas(8) uint8_t opaque[224]; /* _Static_assert >= sizeof(stm32h7_dma2d_state) (~192 B) */
} stm32h7_dma2d_priv_storage;

OS_DRIVER_DECLARE(stm32h7_dma2d_driver, struct stm32h7_dma2d_driver_config);

#endif /* USE_HAL_DRIVER */

#ifdef __cplusplus
}
#endif

#endif /* __MODULES_ST_STM32H7_INCLUDE_STM32H7_DMA2D_H */
```

**核心函数严格序列（100% HAL / 官方 `LL_DMA2D_Get*`）**：
- **`probe()`（含 Fail-Closed pre-Rev-V 硬件回读探针！）**：
  1. 校验 `dev->family == OS_FAMILY_GFX2D`、`cfg->instance == DMA2D`、`cfg->dma_master_id == STM32H7_DMA2D_MASTER_ID`（`< 64u`）；
  2. **先赋值 `st->hdma2d.Instance = cfg->instance;`**（必须在任何 `HAL_DMA2D_*` 调用之前！）；
  3. 成对 `os_device_clock_enable(dev)`（安全叠加在 `boot.c` Phase A 时钟引用之上）→ `__HAL_DMA2D_RESET_HANDLE_STATE(&st->hdma2d)`；
  4. **Chrom-ART v2 硅片能力回读检验**（防范早期 H743 Rev Y/Z 缺失 `LOM` / `MODE[2]` / 16-bit `LO[15:0]` 导致静默 2×/3×/4× SDRAM 踩踏！）：驱动显式 `#include <stm32h7xx_ll_dma2d.h>`；以 `Mode = DMA2D_M2M_BLEND_FG`、`ColorMode = DMA2D_OUTPUT_ARGB8888`、`LineOffsetMode = DMA2D_LOM_BYTES`、`OutputOffset = 0xFFFFu` 调用并校验 **`HAL_DMA2D_Init(&st->hdma2d) == HAL_OK`**（**不置 `CR.START`**；若失败立即转步骤 5 清理并返回错误），随后调用 `<stm32h7xx_ll_dma2d.h>` 官方只读内联函数校验：
     - `LL_DMA2D_GetLineOffsetMode(cfg->instance) == LL_DMA2D_LINE_OFFSET_BYTES`（`:824`）
     - `LL_DMA2D_GetMode(cfg->instance) == LL_DMA2D_MODE_M2M_BLEND_FIXED_COLOR_FG`（`:682`）
     - `LL_DMA2D_GetLineOffset(cfg->instance) == 0xFFFFu`（`:847`）
  5. 无论回读通过与否，均**先调用 `HAL_DMA2D_DeInit(&st->hdma2d)` 再调用 `os_device_clock_disable(dev)`**；任一位回读不符立即返回 **`OS_UNSUPPORTED`**；
  6. 挂接 `os_device_irq_attach(dev, 0u, &st->irq_listener)`；实测核时钟（调 `os_device_clock_rate_hz(dev, 0u, &hz)`，若 `hal_periph_clk == 0` 返回 `0` 则回落 `HAL_RCC_GetHCLKFreq()`）；
  7. 填充 `backend.info`：**`surface_align_bytes = 1u`**（绝不写死 `32u`，由核层 `os_surface_effective_align(1u)` 经 `os_dma_cache_line_bytes()` 自动推导 `32u`！）、`src_align_bytes = 1u`、`max_width = 16383u`、`max_height = 65535u`、`max_line_offset_bytes = 65535u`、`caps` 位 `0..8`、`supported_src_formats` 10 种、`supported_dst_formats` 9 种（不含 `A8`）→ `os_gfx2d_register_device()`。
- **`session_open()`（含完整失败回滚）**：
  1. `OS_TRY(os_device_clock_enable(st->dev)); st->clock_enabled = true;`；
  2. `__HAL_DMA2D_RESET_HANDLE_STATE(&st->hdma2d)` → 原地填默认 `Init` → 校验 `HAL_DMA2D_Init() == HAL_OK` → 绑定 `XferCpltCallback` / `XferErrorCallback`；
  3. **无条件恢复 `AMTCR`**：若 `cfg->dead_time_cycles > 0u` 调 `HAL_DMA2D_ConfigDeadTime(dt)` + `HAL_DMA2D_EnableDeadTime()`；否则调 **`HAL_DMA2D_ConfigDeadTime(0u)` + `HAL_DMA2D_DisableDeadTime()`**（确保复位后状态确定）；
  4. `__HAL_DMA2D_CLEAR_FLAG(&st->hdma2d, STM32H7_DMA2D_ALL_FLAGS)` → `rc = os_device_irq_enable(st->dev)`；
  5. 任一步失败：`HAL_DMA2D_DeInit(&st->hdma2d)` → `os_device_clock_disable(st->dev)` → `st->clock_enabled = false` → 返回错误码。
- **`session_close()`（加锁安全复位，零二次 1 s 阻塞！）**：
  1. `if (!st->clock_enabled) { return; }`；
  2. `os_device_irq_disable(st->dev)`；
  3. 持 `st->lock` 置 `st->hw_active = false` 后解锁；
  4. **若 `st->faulted == true`**：**先**调用既有带 `g_bus_clk_lock` 自旋锁的 **`stm32h7_ll_bus_clock_control(STM32H7_LL_BUS_AHB3_GRP1, LL_AHB3_GRP1_PERIPH_DMA2D, true, true)`**（`stm32h7_start.c:708`，严禁无锁写 `RCC->AHB3RSTR`！）+ `__DSB()` + `st->faulted = false` — 瞬间清零卡死的 `CR.START`，彻底避免后续 `HAL_DMA2D_DeInit()` 内部再次执行 1,000 ms `HAL_DMA2D_Abort()` 阻塞！
  5. 调用 **`HAL_DMA2D_DeInit(&st->hdma2d)`**（此时 `CR.START == 0`，~50 ns 复位寄存器、`State = RESET`、`__HAL_UNLOCK`）；
  6. 调用 **`os_device_clock_disable(st->dev)`** 并置 `st->clock_enabled = false`。
- **`start(backend, op)`（ISR 安全、全状态检查、返回 `OS_PENDING`）**：
  - 校验 `op->dst_addr <= UINT32_MAX`（及在用 `fg_addr`/`bg_addr <= UINT32_MAX`）；
  - 持 `st->lock`：检查 `st->clock_enabled && !st->faulted && !st->hw_active`；原地写入 `st->hdma2d.Init` 与所需 `LayerCfg[0/1]`；校验每一步 `HAL_DMA2D_Init()` / `HAL_DMA2D_ConfigLayer()` 返回 `HAL_OK`；调 `__HAL_DMA2D_CLEAR_FLAG(&st->hdma2d, STM32H7_DMA2D_ALL_FLAGS)`；**置 `st->hw_active = true`**；调用 `HAL_DMA2D_Start_IT()` / `HAL_DMA2D_BlendingStart_IT()`；若失败则回滚 `st->hw_active = false` + 掩码中断并返回 `OS_IO_ERROR`；成功释放 `st->lock` 并返回 **`OS_PENDING`**！
- **`abort_hw(backend)`（线程态、无自旋锁、开中断）**：
  - 持 `st->lock` 清 `st->hw_active = false` + `__HAL_DMA2D_DISABLE_IT(TC|TE|CE)` → 解锁 → `hal_rc = HAL_DMA2D_Abort(&st->hdma2d)` → `__HAL_DMA2D_CLEAR_FLAG(&st->hdma2d, STM32H7_DMA2D_ALL_FLAGS)` → 若 `hal_rc != HAL_OK` 则 `st->faulted = true` 返 `OS_TIMEOUT`。
- **`stm32h7_dma2d_isr`**：调用 `HAL_DMA2D_IRQHandler(&st->hdma2d)`，回调内按 §5.3 #4 幂等门控后**先释放 `st->lock`** 再调 `os_gfx2d_backend_on_done()`；`stm32h7_dma2d_isr` 本身不直接调用 `__DSB()`，退出中断的 Cortex-M7 AN321 `__DSB()`（确保 `IFCR` 写透缓冲后再退中断，杜绝背靠背虚假重入）集中托管于共享 `stm32h7_irq_trampoline()`（`stm32h7_dma2d.c:413-425`、`stm32h7_irq_provider.c:43`）。
- **Weak `HAL_DMA2D_MspInit` / `MspDeInit`**：复用 `stm32h7xx_hal_dma2d.c:405,421` 弱空实现，不覆写。

### 5.5 HAL 编译门控（3 处最小增量）

1. `modules/ST/soc/stm32/h7/CSConfig.cs`：新增无提示布尔 `Stm32h7Dma2d`（`STM32H7_DMA2D`, default `false`）；
2. `modules/ST/soc/stm32/h7/native/chip/stm32h7xx_hal_conf.h`：仿照 `LTDC`（`:43-45, 103-105, 140-142`）在 `#ifdef CONFIG_STM32H7_DMA2D` 下开启 `HAL_DMA2D_MODULE_ENABLED`、`USE_HAL_DMA2D_REGISTER_CALLBACKS 0U` 与 `#include <stm32h7xx_hal_dma2d.h>`；
3. `modules/ST/soc/stm32/h7/native/chip/CMakeLists.txt`：在 `if(CONFIG_TYPED_DRIVER_FRAMEWORK AND CONFIG_STM32H7_DMA2D)` 下编入 `typed/stm32h7_dma2d.c` 与 `${_stm32h7_hal}/Src/stm32h7xx_hal_dma2d.c`。

---

## 6. STM32H7 多主控内存可达性矩阵与 LTDC 带宽共存预算

### 6.1 `STM32H7_DMA2D_MASTER_ID = 11u` 全窗口可达性矩阵

| 内存窗口（`/memory-windows`） | 物理基址 | H743 容量 | H723 容量 | DMA2D (`1ULL << 11`) | 典型用途 |
| --- | --- | --- | --- | :---: | --- |
| `FLASH` | `0x08000000` | 2 MB | 1 MB | **是（只读）** | 零拷贝 `wrap_ro()` 静态开机图、UI 图标与 `A8` 字体图集 |
| `AXI_SRAM` | `0x24000000` | 512 KB | 320 KB | **是（RW）** | `OS_DMA_ALLOC_FAST` 高速瓦片/字形暂存（> 1.5 GB/s，零 SDRAM 争用） |
| `FMC_SDRAM1` / `FMC_SDRAM2` | `0xC0000000` / `0xD0000000` | 板载（32 MB） | 板载 | **是（RW）** | `OS_DMA_ALLOC_LARGE` 大帧缓冲与离线精灵图集（与 LTDC 共享 `sdram_heap`） |
| `D2_SRAM12` / `D2_SRAM3` (H743)<br/>`D2_SRAM` (H723) | `0x30000000` / `0x30040000` | 256 KB + 32 KB | 32 KB | **是（RW）** | 经 D1→D2 桥可达（与 LTDC 策略一致） |
| `OCTOSPI1` / `OCTOSPI2` XIP | `0x90000000` / `0x70000000` | — | 板载（如 64 MB） | **是（只读 XIP）** | 外部 NOR Flash 零拷贝大图标/字库读取 |
| `ITCM` | `0x00000000` | 64 KB | 64 KB | **否（`0`）** | CPU/MDMA 专属，传入必返 `OS_DMA_UNREACHABLE` |
| `DTCM` | `0x20000000` | 128 KB | 128 KB | **否（`0`）** | CPU/MDMA 专属（含任务栈/常见 `.bss`），必返 `OS_DMA_UNREACHABLE` |
| `D3_SRAM4` | `0x38000000` | 64 KB | 16 KB | **否（`0`）** | 保留给 `BDMA` / `MDMA`（与 `Stm32H7Chip.cs:40` 隔离策略一致），必返 `OS_DMA_UNREACHABLE` |

### 6.2 Path B `sdram_heap` 掩码交集陷阱（必须三处同步！）

实查 `apps/testing/typed_display_test/typed_display_test_main.c:224-245`：路径 B 运行期挂载 `sdram_heap` 时取 `win->master_mask & primary_mask`（来自 `axi_heap` 的 `STM32H7_KRN_HEAP_MASTERS_MASK`）。若遗漏 `stm32h7_memory.c`，交集会**静默剥离 bit 11**！WP3 **必须同步更新以下 3 处**：

1. **`modules/ST/soc/stm32/h7/host/Stm32H7Chip.cs`**：新增 `public const uint Dma2dMasterId = 11u;` 与 `Dma2dMask = 1UL << 11`，并入 `FlashMastersMask`（`:37`）、`AxiSramMastersMask`（`:38`，同步覆盖 `FmcMastersMask` `:42`）、`D2SramMastersMask`（`:39`）与 `SdramHeapMastersMask`（`:43-44`）；**严禁**加入 `D3SramMastersMask`（`:40`）或 `ITCM`/`DTCM`。
2. **`modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_memory.c`**：将 `(UINT64_C(1) << STM32H7_DMA2D_MASTER_ID)` 加入 `STM32H7_KRN_HEAP_MASTERS_MASK`（`:21-28`），并在 `:40` 下新增 `_Static_assert(STM32H7_DMA2D_MASTER_ID == 11u, "DMA2D MasterId mismatch");`。
3. **`modules/ST/soc/stm32/h7/host/OspiFlash.cs`**（结合 `XspiFlashValidation.XipMasterMask`）：将 XIP 窗口 `MasterMask` 扩展为 `(1UL << MdmaMasterId) | (1UL << Dma2dMasterId)`（只读窗口，写请求仍被 `os_dma_resolve_range` 拒收 `OS_PERMISSION_DENIED`）。

### 6.3 LTDC + DMA2D AXI 总线带宽共存与零 Underrun 保障

以 `ics-stm32h743xi`（32-bit `IS42S32800J-7BLI` SDRAM @ 100 MHz，`WKS70WSV078-WCT` `1024×600 RGB888 @ 59.995 Hz`，单帧 `1.76 MB`）为基准（计入 LTDC 并发与 SDRAM 读写换行损耗）：

| 指标 | 实算值 | 备注 |
| --- | :---: | --- |
| SDRAM 理论峰值 / 保守持续有效带宽 | `400 MB/s` / **`~260 MB/s`** | 混合读写 + 换行约 `160–220 MB/s` |
| LTDC 有效行期峰值 / 全帧平均带宽 | **`153.6 MB/s`**（59%）/ **`110.6 MB/s`**（43%） | $51.202\,\text{MHz} \times 3\,\text{B}$ |
| DMA2D 可用 SDRAM 裕量（行期 / 平均） | **`~106 MB/s`** / **`~150 MB/s`** | 垂直消隐期（35 行 ≈ 0.9 ms）可用全速 `~260 MB/s` |
| 全屏 `1.76 MB` `R2M FILL`（LTDC 并发） | **`~12–17 ms`** | `AXI_SRAM` 热瓦片 `FILL` 仅 `< 0.1 ms`（> 1.5 GB/s） |
| 全屏 `1.76 MB` 3 流 `M2M_BLEND`（`FG+BG->DST` = `5.28 MB` 流量，LTDC 并发） | **`~35–55 ms`** | **建议全屏 SDRAM 混合调用方 `deadline >= 100 ms`！** |

**三重硬件防饿死机制（保证 `underrun_count == 0`）**：
1. **AXI GPV QoS 严格分层**：LTDC（`INI6`）在 `stm32h7_ltdc.c:856, 1116` 已设 **`GPV->AXI_INI6_READ_QOS = 0x0Fu`**；DMA2D（`INI5`）**保持硬件复位默认 `READ_QOS = 0` / `WRITE_QOS = 0`**，绝对让位于 LTDC 行突发，无需裸写 `GPV`。
2. **可声明 `deadTimeCycles`（`AMTCR`）**：通过 `HAL_DMA2D_ConfigDeadTime()` / `HAL_DMA2D_EnableDeadTime()` 插入 `0..255` 个 `HCLK3` 周期突发间隔（默认 `0`；若实板 60 秒 3 流全屏压测出现任何 `FUIF`，仅调 `board.cs` 重刷 DTB 即可调优，零 C 代码改动）。
3. **NVIC 优先级分层**：`Dma2d` 默认 `NvicPriority = 11`（严格低于 LTDC 的 `10`）。

---

## 7. 纯声明式 CSConfig 建模与 `board.cs` 1 行接入

### 7.1 `Gfx2dFamily.cs`（`nuttx/tools/CSConfig/Hosts/NuttX/Families/Gfx2dFamily.cs`）

- 实现 `IFamilyPackage`（由 `NuttXFamilyRegistry.cs` 反射自动发现，**0 行改动**）：
  - `Name = "gfx2d"`、`ConfigSymbol = "OS_GFX2D"`、`CFamilyEnumMacro = "OS_FAMILY_GFX2D"`
  - `IsSessionParked => true`（`boot.c` probe 后自动停钟，**0 行改动**）
  - `ResetFunction => "os_gfx2d_family_reset"`
  - **`TeardownOrder => 45`**：依据 `IFamilyPackage.cs:140-144`（`g_os_families[]` 升序发射、`boot.c` **逆序**重置），`45` 精确追加于 **`usb_net` (`44`)** 之后（紧接 `display (40)`、`usb_serial (41)`、`usb_bulk (42)`、`usb_msc (43)`、`usb_net (44)`），确保逆序卸载时最先中止 DMA2D 写总线，再关闭 USB、LTDC 扫描与底层资源！（同步更新 `BlockFamilyChecks.cs:65-91`。）
- 提供 `IGfx2dNode : IDeviceNode`、`Gfx2dNodeBase : IGfx2dNode, IDmaTransportNode`（`UsesDmaTransport => true`）、`Gfx2dFamily.Support(...)`（自动注入 `["OS_DMA"]`，对齐 `DisplayFamily.cs:273`）与 `Gfx2dFamily.Max(devices: N)`。

### 7.2 `Dma2d.cs` 与芯片路由补全

- **`Stm32H7BaseRoutes.cs`**：新增 `Dma2dRoute` 记录与 `CommonDma2d`：
  `0x52001000u, 90, "DMA2D_IRQn", PartSelection.Dma2dMasterId, "STM32H7_LL_BUS_AHB3_GRP1", 3UL, "LL_AHB3_GRP1_PERIPH_DMA2D", 0x00000010UL`（H743 与 H723 默认继承）。
- **`Resources.cs:121` & `STM32H7.cs:248`**：补全既有 `DMA2DPeripheral` 占位类属性（`RegisterBase`, `InterruptNumber`, `IrqMacro`, `DmaMasterId`, `BusGroupMacro/Val`, `BusPeriphMacro/Val`）。
- **`Dma2d.cs`**：
  - `Compatible = "st,stm32h7-dma2d"`、`Symbol = "stm32h7_dma2d_driver"`、`ConfigSymbol = "STM32H7_DMA2D"`、`SupportsDma = true`、`SupportedMasterMask = 1UL << 11`、`PrivStateType = stm32h7_dma2d_priv_storage`；
  - `Level => InitLevel.Bus`（Stage 30）；
  - `Resources`：1 条 **`Stm32H7Providers.Rcc`**（`stm32h7_rcc`，含 `bus_group = STM32H7_LL_BUS_AHB3_GRP1`、`ll_bus_periph = LL_AHB3_GRP1_PERIPH_DMA2D`、显式 **`hal_periph_clk = 0UL`**）+ 1 条 **`Stm32H7Providers.Irq`**（**`stm32h7_irq`**，`DMA2D_IRQn = 90`, `nvicPriority` 校验 `8..15` 默认 `11`）+ 唯一 `new ResourceKey("dma2d", Instance.Name)`（`Dma2d.cs:81, 133`）；**0 条 GPIO 资源**；
  - `HwConfig`（DTB 解码表校验）：**`instance = new CIdent("DMA2D_BASE", HalHeader, 0x52001000UL, CIntKind.UIntPtr)`**（对齐 `Ltdc.cs`）、`dma_master_id = 11u`（`CIntKind.U32`）、`dead_time_cycles = 0..255`（`CIntKind.U8`）。

### 7.3 内核 `CSConfig.cs`、`Kconfig` 与 `family.cmake`

```csharp
// nuttx/drivers/typed/gfx2d/CSConfig.cs
using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Gfx2d;

internal sealed class Gfx2dMenu : Menu
{
    public Config<bool> OsGfx2d { get; private set; } = null!;
    public Config<int>  OsGfx2dBatchChunk { get; private set; } = null!;

    internal Gfx2dMenu()
    {
        if (Symbols.OsDma.Value)
        {
            OsGfx2d = this.Config<bool>("OS_GFX2D")
                .Default(false);

            if (OsGfx2d.Value)
            {
                OsGfx2dBatchChunk = this.Config<int>("OS_GFX2D_BATCH_CHUNK")
                    .Prompt("Gfx2d ISR-chained batch chunk size")
                    .Default(16)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("64"))
                    .Help("Pre-resolved hardware ops chained per thread wakeup in os_gfx2d_submit_batch().");
            }
        }
    }
}
```

- 同步提供 `nuttx/drivers/typed/gfx2d/Kconfig` 并在 `nuttx/drivers/typed/Kconfig` 中 `source`（与 `convert.py --sync-upstream` 保持一致）。
- `nuttx/drivers/typed/CSConfig.cs`：新增 1 行 `this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Gfx2d.Gfx2dMenu>();`。
- `nuttx/drivers/typed/gfx2d/family.cmake`（被既有 `file(GLOB ... "*/family.cmake")` 自动加载，仅检查 `CONFIG_OS_GFX2D` 并声明所需的公共原语标志）：
  ```cmake
  if(CONFIG_OS_GFX2D)
    set(TYPED_NEED_SURFACE ON)
    set(TYPED_NEED_MULTI_SESSION ON)
    list(APPEND TYPED_FAMILY_SRCS "${CMAKE_CURRENT_LIST_DIR}/gfx2d.c")
  endif()
  ```
- `nuttx/drivers/typed/CMakeLists.txt`：由各 `*/family.cmake` 置位 `TYPED_NEED_SURFACE` / `TYPED_NEED_MULTI_SESSION` / `TYPED_NEED_SHARED_BUS` 后按需加入 `platform/surface.c` 与 `core/multi_session.c`（纯串口/CAN 板 0 B Flash 增量！）；Host 测试作用域在 `nuttx/drivers/typed/tests/CMakeLists.txt` 中直接启用所需 `CONFIG_OS_*`。

### 7.4 `board.cs` 1 行声明示例（对齐真实 `ics-stm32h743xi/devicetree/board.cs`）

```csharp
// 有屏主板 modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs（仅增 1 行设备 + 1 行别名！）
new Dma2d("gfx0", H743.DMA2D),
// 可选带宽调优: new Dma2d("gfx0", H743.DMA2D) { DeadTimeCycles = 8, NvicPriority = 11 },

// Aliases:
Alias.Optional("gfx2d", "gfx0"),
```

```csharp
// 无头板（CONFIG_OS_DISPLAY=n）如 ics-stm32h723zg — 完全相同的 1 行！
new Dma2d("gfx0", H723.DMA2D),

// 预留模式（主板未声明，供衍生板启用）:
AlsoSupport = [ Dma2d.Support() ],
```

---

## 8. 应用生态集成示例（C / LVGL v9 / C# NativeAOT）

### 8.1 极简 C 混合渲染 + Flash 零拷贝 Logo + `A8` 字形批处理

```c
#include <nuttx/typed/display.h>
#include <nuttx/typed/gfx2d.h>
#include <generated/typed/devices.h>

/* 32-bpp ABGR8888 须满足 4B 自然对齐（RM0433 §16.7.3）; A8 为 1B 紧排 */
extern _Alignas(4) const uint8_t k_boot_logo_abgr8888[128 * 64 * 4];
extern const uint8_t             k_font_atlas_a8[256 * 32];

os_result render_frame(os_display disp, os_gfx2d gfx, os_surface *fb)
{
  os_surface logo, font;
  os_surface_spec logo_spec = { 128u, 64u, OS_PIXEL_FMT_ABGR8888 };
  os_surface_spec font_spec = { 256u, 32u, OS_PIXEL_FMT_A8 };
  os_gfx2d_cmd glyphs[12];
  uint32_t done = 0u;
  uint8_t *px = NULL;

  /* 1. 零分配、零拷贝包装 Flash 资源（永久 CLEAN，0 次 Cache 同步） */
  OS_TRY(os_surface_wrap_ro(k_boot_logo_abgr8888, sizeof(k_boot_logo_abgr8888),
                            128u * 4u, &logo_spec, &logo));
  OS_TRY(os_surface_wrap_ro(k_font_atlas_a8, sizeof(k_font_atlas_a8),
                            256u, &font_spec, &font));

  /* 2. 纯 DMA2D 背景清屏 + ABGR8888->RGB888 混合 Logo + 半透明蒙层（LTDC 并发 deadline >= 100 ms） */
  OS_TRY(os_gfx2d_fill(gfx, fb, (os_rect){ 0, 0, fb->width, fb->height },
                       0xFF101824u, OS_DEADLINE_MS(100)));
  OS_TRY(os_gfx2d_blend(gfx, fb, 24u, 24u, &logo,
                        (os_rect){ 0, 0, 128, 64 }, 0xFFu, OS_DEADLINE_MS(100)));
  OS_TRY(os_gfx2d_fill_blend(gfx, fb, (os_rect){ 0, 520, fb->width, 80 },
                             0xA0000000u, OS_DEADLINE_MS(100)));

  /* 3. ISR 链式一次提交 12 个抗锯齿 A8 字形（仅 1 次线程唤醒！） */
  for (uint32_t i = 0u; i < 12u; i++)
    {
      glyphs[i] = (os_gfx2d_cmd){
        .op   = OS_GFX2D_OP_MASK_BLEND,
        .dst  = fb,
        .rect = { (uint16_t)(32u + i * 18u), 544u, 16u, 32u },
        .u.mask_blend = {
          .mask = &font, .bg = fb, .color_argb8888 = 0xFFFFFFFFu,
          .mask_x = (uint16_t)(i * 16u), .mask_y = 0u,
          .bg_x   = (uint16_t)(32u + i * 18u), .bg_y = 544u
        }
      };
    }
  OS_TRY(os_gfx2d_submit_batch(gfx, glyphs, 12u, &done, OS_DEADLINE_MS(100)));

  /* 4. 混合 CPU 仅更新顶部 16 行（返回表面基址 px；croppable=false 防漏清！） */
  OS_TRY(os_surface_map_cpu_rect(fb, (os_rect){ 0, 0, fb->width, 16 }, &px));
  draw_cpu_status_line(px, fb->width, fb->stride_bytes);
  OS_TRY(os_surface_unmap_cpu(fb));

  /* 5. 若跳过步骤 4 为 0 B Clean (< 1 us)；含步骤 4 仅 Clean 16 行 (~55 us) */
  return os_display_present(disp, fb, NULL, 0u,
                            OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100));
}
```

### 8.2 LVGL v9 `lv_draw_dma2d` 协同模式

- 硬件绘制单元（`fill` / `image` / `letter`）将 `lv_draw_task_t` 攒批转为 `os_gfx2d_cmd[]`，直接调用 `os_gfx2d_submit_batch()` 写入 `os_surface *fb`（对 FreeType 临时紧排 `A8` 字形直接以 `os_surface_wrap_ro()` 零拷贝包装，无需手动 `SCB_CleanInvalidateDCache`）；
- 软件绘制单元在任务边界调用 `os_surface_map_cpu_rect(fb, clip_rect, &base)` → 绘制 → `os_surface_unmap_cpu(fb)`；
- `flush_cb` 直接调 `os_display_present(disp, fb, &dirty, 1u, OS_DISPLAY_PRESENT_SYNC, deadline)`——纯 DMA2D 帧自动 **0 字节 Clean**，混合帧自动**仅 Clean 精确 CPU 脏带**（`croppable == false`，即便 `dirty` 漏含 CPU 区域也不丢像素）。

### 8.3 C# NativeAOT 平坦 Blittable P/Invoke 预览

```csharp
// Devices.g.cs: public static ReadOnlySpan<byte> Gfx2d => "/dev/typed/gfx2d\0"u8;
using var disp = TypedDisplay.Open(Devices.Display);
using var gfx  = TypedGfx2d.Open(Devices.Gfx2d);
using var fb   = disp.AllocFramebuffer(); // 32 B OsSurface (DEVICE_MANAGED)，先于 disp 释放！
using var tile = gfx.AllocSurface(256, 256, OsPixelFormat.Argb8888, OsDmaAllocPolicy.Fast); // AXI SRAM

gfx.Fill(ref fb.Raw, new OsRect(0, 0, 1024, 600), 0xFF102030u, ct, deadlineMs: 100);
gfx.SubmitBatch(cmdsSpan, out uint completed, ct, deadlineMs: 100); // CancellationToken -> os_gfx2d_abort()
disp.Present(ref fb.Raw, default, OsDisplayPresentMode.Sync, ct, deadlineMs: 100);
```

---

## 9. 分阶段实施工作包与全维度验收测试矩阵

### 9.1 工作包划分（WP1–WP5）

| 工作包 | 核心范围与产物 | 验收门槛 |
| --- | --- | --- |
| **WP1：共享表面契约（Delete-First）** | 新增 `surface.h`、`backend/surface.h`、`platform/surface.c`（`32 B` `os_surface` 无 `_dma_addr`、`_cpu_band_croppable`、`OS_SURFACE_DEVICE_MANAGED`、两步 `resolve_range` `wrap_ro`、无 `zero_init`）；升级 `display.h` / `backend/display.h` / `display_storage.h` / `display_internal.h` / `display_{core,commit,fb}.c` / `stm32h7_ltdc.c`（`:288,:293,:359,:768` 4 行） / `typed_display_test_main.c` / `test_display_family.c`（更新 `:580-584` 惰性断言 & `:595` 改用 `os_surface_wrap_ro()`） / `tests/CMakeLists.txt` / `DisplayFamily.cs` / `DisplayFamilyChecks.cs` | `test_display_family`（ASan）与 `DisplayFamilyChecks` 全绿 |
| **WP2：`OS_FAMILY_GFX2D` 核内族层** | `types.h`（`18u` / `20u`）；新增 `gfx2d.h`（6 个 `static inline`）、`backend/gfx2d.h`（`OS_PENDING`/`OS_OK`）、`backend/gfx2d_storage.h`、`drivers/typed/gfx2d/{gfx2d.c, CSConfig.cs, Kconfig, family.cmake}`；`drivers/typed/{CSConfig.cs, Kconfig, CMakeLists.txt}` 注册（`boot.c` **0 行**）；由统一检视命令 `lsdev`（`apps/system/lsdev/lsdev_main.c`）动态解析族名 | `-Wall -Wextra -Werror` 零警告 |
| **WP3：CSConfig 族包 + STM32H7 后端** | 新增 `Gfx2dFamily.cs`、`Dma2d.cs`（`stm32h7_irq`, `hal_periph_clk=0UL`, `DMA2D_BASE`）、`stm32h7_dma2d.{h,c}`（`#ifdef USE_HAL_DRIVER`、100% HAL + `LL_DMA2D_Get*` 探针、`stm32h7_ll_bus_clock_control` 故障复位、退中断 AN321 `__DSB()` 交由共享 `stm32h7_irq_trampoline()` 统一执行）；更新 `Stm32H7Chip.cs`、`Stm32H7BaseRoutes.cs`、`Resources.cs`、`STM32H7.cs`、`OspiFlash.cs`、`stm32h7_memory.c`（`KRN_HEAP` + `_Static_assert`）、`stm32h7xx_hal_conf.h`、`chip/CMakeLists.txt`、`h7/CSConfig.cs`、`BlockFamilyChecks.cs:65-91`、`modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs` | 静态 grep 断言 `stm32h7_dma2d.c` 零 `WRITE_REG` / `MODIFY_REG` / 直接 `DMA2D->` 写操作 |
| **WP4：Host 单测 + 真板测试应用** | 新增 `test_surface.c`、`test_gfx2d_family.c`（Clang ASan，覆盖同步 `OS_OK` 与异步 `OS_PENDING` 双模式 Mock）；新增 `Gfx2dFamilyChecks.cs`；新增 `apps/testing/typed_gfx2d_test/`（11 个子命令） | 全用例 100% PASS，ASan 0 leak / 0 UAF |
| **WP5：三目标构建、门禁与 Gate B** | 构建 `ics-stm32h743xi`、`ics-stm32h723zg`、`sim:nsh`；跑 `python -B nuttx/tools/CSConfig/Tests/check_architecture_boundaries.py`、更新 `display-ltdc.md` / `ARCHITECTURE-OVERVIEW.md` / `API-INDEX.md` / `README.md` 后跑 `python -B nuttx/tools/check_typed_doc_symbols.py`；复核 `.su` 栈使用；执行 **Gate B 独立设计评审委员会复审（>= 9.5/10 APPROVE）** | 全绿 + Gate B 无条件 `APPROVE` |

### 9.2 Host 自动化验证矩阵

1. **Clang ASan C 单测（`test_surface.c` & `test_gfx2d_family.c`）**：
   - **双行带状态机全 22 条迁移**：`alloc` 免二次清零、`wrap_rw` 惰性 `crop=F` + partial `present(dirty)` 必清整帧、`map_cpu_rect([0,10)) + [590,600)` 合并后 `present(dirty)` 必清整帧、`map_cpu_rect` 3 场景（不相交 0 B / 部分重叠全量 `INV(H)` / Case A 吞并 `H`）、`map_cpu(RW)` 继承旧 `crop=F`、`wrap_ro` 拦截未映射野指针 `0xDEAD0000` & `OS_MEMORY_ACCESS_NONE`、Flash `wrap_ro` 0 Clean、RAM `wrap_ro` 首读 Clean、FreeType `stride=13` 紧排 `A8`、`RO` 映射保留 `C` 且 `GFX2D(src)` 重叠 `C` 触发 `CLEAN(C)`、`MIXED` 态 `_map_state == RW` 下 `sync_for_cpu_read()` 仍 `INV(H)`、Phase 2 `sync` 失败零副作用、`OS_DOMAIN_CORE` 报错域、嵌套 `map_cpu_ro()` → `OS_BUSY`、`OS_SURFACE_DEVICE_MANAGED` 拦截 `os_surface_free()`、**`os_display_present()` 拒绝 `gfx2d_surface_alloc()` 表面**；
   - **代数命令、自然对齐与能力校验**：6 种 `op` + 6 个 `static inline`（含 `os_gfx2d_blend_bg`）像素级比对（Host Mock 在 $A_{\text{out}} = 0$ 时返回 `(0, 0)`，硬件契约要求 `A == 0x00` 且 RGB 未指定；`XRGB`/`XBGR` `X=0xFF`、`A8` 仅限 `MASK_BLEND`）、`CAP_*` 缺失拒收、`!CAP_BYTE_STRIDE` 拒收 `stride % bpp != 0`、`alpha_mode > MULTIPLY` 拒收、16-bpp 奇址/奇步长与 32-bpp 非 4 B 址/步长返 `OS_ALIGNMENT_ERROR`；
   - **内存可达性与闭区间重叠**：DTCM / ITCM / `D3_SRAM4` 返 `OS_DMA_UNREACHABLE`；32-bit 高地址回绕边界闭区间重叠检测；物理别名 2D 不相交放行、精确原地同 `bpp` 放行、原地异 `bpp` 与错位重叠返 `OS_GFX2D_ERR_OVERLAP_HAZARD`；
   - **多会话并发 & 迭代/ISR 链式批处理**：同步 `OS_OK` Mock（验证 0 递归无自旋锁重入）与异步 `OS_PENDING` Mock；`count = 0 / 1 / 16`（单块 0 二次 `resolve_range`）/ `50`（跨 4 块 + 后续块重验 TOCTOU 注入）；ISR 链式 `start()` 返回错误立即唤醒不挂死；`abort()` 上升沿单次 post；`abort_hw()` 后重读最终 `chunk_completed` 覆盖 `TCIF` 竞态；双会话 `abort(sess_B)` 不中断 `sess_A`；`close()` 并发重复返 `OS_BUSY`、超时可重试、16-bit `session_id` 回绕跳活跃 ID、`os_gfx2d_family_reset()` 未开钟时不调 `abort_hw()`、`get_info()`/`get_state()` ISR 安全。
2. **Host C# 单测（`Gfx2dFamilyChecks.cs` & `BlockFamilyChecks.cs`）**：
   - `PartSelection.Dma2dMasterId == 11u`；核验 `FLASH`/`AXI_SRAM`/`FMC_SDRAM`/`D2_SRAM*`/`SdramHeap`/`OCTOSPI` 均含 bit 11，且 `ITCM`/`DTCM`/`D3_SRAM4` **不含** bit 11；
   - `TeardownOrder == 45`（追加于 `usb_net (44)` 之后，早于 `usb_*` 与 `display (40)` 逆序卸载）、`IsSessionParked == true`、自动推导 `OS_GFX2D` + `OS_DMA` + `STM32H7_DMA2D`、`stm32h7_irq` + `hal_periph_clk = 0UL` + `DMA2D_BASE`；
   - 重复 `DMA2D` 节点冲突、非法 `nvicPriority`（`7` / `16`）、Gate 1 衍生板省略 `gfx0` 与 `AlsoSupport` 预留、无头板 DTB 往返。

### 9.3 实板验收命令矩阵（`typed_gfx2d_test` on `ics-stm32h743xi` + `WKS70WSV078-WCT`）

| 命令 | 验收内容与硬指标 |
| --- | --- |
| `typed_gfx2d_test info` | 核对实测 `clock_hz=240000000` (H743) / `275000000` (H723)、`max=16383x65535`、`max_offset=65535`、`surface_align=32`、`src_align=1`、`caps=0x1FF`、`chunk=16` |
| `typed_gfx2d_test fill` | 全部 9 种可写格式 `R2M` 填充（含 `BGR888`/`ABGR8888` R↔B 预交换与 `XRGB8888` `X==0xFF`） |
| `typed_gfx2d_test lom` | `DMA2D_LOM_BYTES`：`480×272` (`stride=1472 B`)、`800×480` (`2432 B`)、`1024×600` (`3136 B`) 0 像素斜移 |
| `typed_gfx2d_test pfc` | `RGB565`/`ARGB1555`/`ARGB4444`/`ARGB8888`/`ABGR8888`/`XRGB8888(X=0x00)` → `RGB888`/`XRGB8888`/`ARGB8888`（核验 `RGB888 -> XRGB8888` `X==0xFF`！） |
| `typed_gfx2d_test blend` | `FILL_BLEND`（含 `A=0xFF` 快径）、原地与 3 表面 `BLEND`、`BLEND_BG`（$A_{\text{out}}=0$ 严格断言 `A==0x00`、RGB 未指定；$A_{\text{out}}>0$ `\|hw - ref\| <= 1 LSB`） |
| `typed_gfx2d_test mask` | Flash `const` 1 B 紧排 `A8` + RAM FreeType 奇步长 `stride=13` `A8`（`ink_a=0xFF` `<= 1 LSB`，`ink_a<0xFF` 两级 `COMBINE_ALPHA` 截断 `<= 2 LSB`）核对 |
| `typed_gfx2d_test batch` | 一次提交 128 条混合命令，核对 `*out_completed == 128` 与单批 `fill(offscreen) -> blit(offscreen -> fb)` 0 中间同步 |
| `typed_gfx2d_test bench` | `AXI_SRAM` & `SDRAM` 上 DMA2D vs CPU `memcpy`/`memset`/软件混合吞吐量（MB/s）与 LTDC 并发耗时（校核 `FILL ~12–17 ms`, `BLEND ~35–55 ms`） |
| `typed_gfx2d_test coherency` | 实板核验 `CPU[10..20) + DMA2D[100..120)`、`CPU[200..210) + DMA2D[10..20)&[500..510)`、`wrap_rw + partial present` 与 `DMA2D -> CPU` 读回 0 失真 |
| **`typed_gfx2d_test stress`** | **核心红线**：LTDC `1024×600 RGB888 @ 59.995 Hz` 连续翻页的同时，DMA2D 满载循环执行全屏 `FILL`/`BLIT`/`BLEND` + `A8` 字形批处理 **60 秒**（`deadline >= 100 ms`），断言 **`display.underrun_count == 0`、`display.tx_error_count == 0`、`gfx2d.error_count == 0`** |
| `typed_gfx2d_test lifecycle` | 20 轮双会话并发 `open -> alloc -> submit/abort -> close -> free`，核验 `sdram_heap` / `axi_heap` `alloc_count == 0` |

### 9.4 文档符号卫生说明

实查 `nuttx/tools/check_typed_doc_symbols.py:193-199`：该脚本扫描 `ARCHITECTURE-OVERVIEW.md`、`API-INDEX.md`、`README.md`、`ROADMAP.md` 及 `adr/*.md`，**不扫描 `designs/*.md`**，因此本设计文档不会在实现前破坏 CI 门禁，且全文**零引用**任何已删除的 v1 废弃符号。WP5 落地源码后同步更新顶层文档并执行 `python -B nuttx/tools/check_typed_doc_symbols.py`。

---

## 10. 已拍板架构决策（Locked Decisions）

1. **独立正交族 `OS_FAMILY_GFX2D = 18u` / `OS_DOMAIN_GFX2D = 20u`**：Stage 30、`IsSessionParked = true`、`TeardownOrder = 45`（追加于 `usb_net (44)` 之后，逆序卸载时早于 `usb_*` 与 `display (40)` 停止），`boot.c` 与 `NuttXFamilyRegistry.cs` **0 行改动**。
2. **零耦合共享表面 `<nuttx/typed/surface.h>`（Delete-First，`<= 32 B` 32-bit / `<= 40 B` 64-bit）**：彻底删除 `_dma_addr`（`os_display_present` 在线程态解析并存于 3 槽内部邮箱）；族无关 `OS_SURFACE_DEVICE_MANAGED` + `os_display_present()` 白名单根除扫描 UAF；两步 `os_dma_resolve_range()` `wrap_ro()` 拦截野指针；复用 `os_dma_alloc()` 内置清零+Clean（删除冗余 `zero_init`）；10 种显式内存字节序自描述 RGB/BGR+`A8` 格式 + 自然对齐（`1/2/4 B`，可写 `dst` 统一取 `max(eff_align, os_pixel_format_natural_align(fmt))`，多行 `src` 校验 `(height == 1u) || (stride_bytes % max(info.src_align_bytes, nat_align) == 0u)`）；`display` `fb_wrap` 由急切 Clean 升级为惰性 `CPU_DIRTY`。
3. **双行带自动写域状态机（$C \cap H = \emptyset$ + `_cpu_band_croppable`）**：消灭冗余 `_domain` 影子字段与 `NO_CACHE_SYNC` 标志；`_cpu_band_croppable` 彻底封堵 `wrap_rw()` 与双 `map_cpu_rect()` 包围盒合并的漏 Clean 隐患；`map_cpu_rect()` 重叠时全量 `INVALIDATE(H)` 且禁用 `WRITE_DISCARD`；`sync_for_cpu_read()` 不跳过 `RW` 态；纯 DMA2D → LTDC **0 B Clean（< 1 µs）**。
4. **六元代数命令联合 `os_gfx2d_cmd`（`40 B` 32-bit / `56 B` 64-bit）**：与 6 个 `static inline` 便捷函数（含 `os_gfx2d_blend_bg`）1:1 对称；直通 SrcOver 明确 $A_{\text{out}} = 0 \implies A = 0$ 且 RGB 由硬件定义（H743 Rev V Chrom-ART 实片除零饱和为 `0x00FFFFFF`），单级定点 **±1 LSB**、两级 `COMBINE_ALPHA` 截断 **±2 LSB**；溢出安全闭区间物理地址重叠检测（`OS_GFX2D_ERR_OVERLAP_HAZARD`）。
5. **共享多会话 + `OS_PENDING`/`OS_OK` 迭代/ISR 链式批处理**：基于 `<drivers/typed/core/multi_session.h>`（`g_gfx2d_reg` + `os_typed_msess_gate` + `os_typed_wait_queue batch_waiters`）的无限动态会话 + 5 级全序锁 `gate.msess.lifecycle_lock ≺ gate.gate ≺ g_gfx2d_reg.reg.lock ≺ gate.msess.lock ≺ st->lock` + `close()` 锁外排空可重试（`OS_TYPED_MSESS_KEEP_CLOSING`）+ 单块快径零二次解析 + 多块逐块防 TOCTOU 重验 + 链式 `start()` 失败立即收割唤醒 + 上升沿单次 `abort` 收割 + `abort_hw()` 后重读最终 `chunk_completed`。
6. **100% 官方 ST `HAL_DMA2D_*` + `LL_DMA2D_Get*`（零裸寄存器）**：`probe()` 内置 pre-Rev-V 硅片能力回读探针（`LOM`/`MODE[2]`/`LO[15:0]`）Fail-Closed 拦截；`cfg_color_layer()` 优先判 `dst_is_xrgb`；`session_close()` 故障态先调加锁 `stm32h7_ll_bus_clock_control(..., true, true)` 避免二次 1 s 阻塞再 `HAL_DMA2D_DeInit()` 后关钟；全 6 位 `IFCR` 清标志（含 `TW`），退中断 AN321 `__DSB()` 交由共享 `stm32h7_irq_trampoline()` 统一执行；记录 ES0392 §2.2.29 `OPFCCR.SB` 勘误；实测 `HCLK`；`stm32h7_irq` + `hal_periph_clk = 0UL` + `DMA2D_BASE`。
7. **多主控三处同步 & LTDC 零 Underrun 共存**：`STM32H7_DMA2D_MASTER_ID = 11u` 同步写入 `Stm32H7Chip.cs`、`stm32h7_memory.c`（`STM32H7_KRN_HEAP_MASTERS_MASK` + `_Static_assert`）与 `OspiFlash.cs`（结合 `XspiFlashValidation.XipMasterMask`，排除 `ITCM`/`DTCM`/`D3_SRAM4`）；`AXI INI5` 默认 QoS `0`、`nvicPriority = 11`、`deadTimeCycles` `0..255` 纯 DTB 可调、校准并发耗时（`FILL ~12–17 ms`, `BLEND ~35–55 ms`, `deadline >= 100 ms`）。
