# 强类型显示外设族（`OS_FAMILY_DISPLAY`）硬件多层叠加（Hardware Overlay & STM32H7 LTDC Dual-Layer）设计规范

> **文档状态**：**IMPLEMENTED**（基于 Gate A v2 规范已落地实现并通过 Host ASan、CSConfig 及真机 `display_test overlay` 验收；见 [designs/display-ltdc.md](display-ltdc.md)）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-1..17 & ADR-005 全可缓存内存 + 内核全托管 DMA）、[designs/display-ltdc.md](display-ltdc.md)（`OS_FAMILY_DISPLAY = 17u` 单层核心架构）、[designs/gfx2d.md](gfx2d.md)（零耦合共享 `<nuttx/typed/surface.h>` 与双行带自动写域状态机）、[designs/memory-manager.md](memory-manager.md) 及《第一性原理架构美学七条铁律》《资源树与 CSConfig 优先六条铁律》《嵌入式大栈临时对象铁律》  
> **核心标识**：沿用 **`OS_FAMILY_DISPLAY = 17u`**、错误域 **`OS_DOMAIN_DISPLAY = 19u`**、STM32H7 总线主控 **`STM32H7_LTDC_MASTER_ID = 10u`**；启用既有能力位 **`OS_DISPLAY_CAP_OVERLAY = 1u << 5`**，新增正交能力位 **`OS_DISPLAY_CAP_COLOR_KEY = 1u << 6`**，ABI 位宽上限常量 **`OS_DISPLAY_MAX_LAYERS_ABI = 32u`**。  
> **核心原则**：**两层正交控制（设备树声明物理层数上限，运行期默认关闭 Layer 1+ 零带宽开销）、声明式原子多图层提交 `os_display_commit()`（零撕裂、零跨层 1 帧脱同步）、零初始化防呆混合枚举（消灭 `opacity = 0` 隐形陷阱）、启动期按 `max_layers` 一次性精确元数据分配（I/O 热路径与 ISR 零堆分配、零栈数组）、100% 官方 ST `HAL_LTDC_*_NoReload` + `HAL_LTDC_Reload` 优先（仅保留 2 处客观不可避的最小局部补位）**。

---

## Round 1 → v2 审计意见闭环对照表

| 编号 | 级别 | 审查发现摘要 | v2 精确闭环落位 |
| --- | :---: | --- | --- |
| `A1-P1-1` | **P1** | 同批多图层引用同一 `os_surface *` 时，首层 `clean_cpu_band()` 清空 `C` 带会导致第二层漏清不相交 `dirty_rects` | §2.4 & §3.2 增补共享表面去重规则（`O(k^2)` 零额外缓冲，出现 `>= 2` 次的 `os_surface *` 仅执行 1 次全 `C` 带 Clean）+ §7.1 Test #7 双向用例 |
| `A1-P1-2` | **P1** | `uint32_t active_layers_mask` 在 `layer_index >= 32` 时左移 UB | §2.3 新增 `OS_DISPLAY_MAX_LAYERS_ABI = 32u`；§3.1 `register_device` 与 §5.1 `DisplayNodeBase.Validate` 统一强校验 `1..32` |
| `A1-P1-3` / `A2-P2-2` | **P1/P2** | `submit_layers()` 中途失败可能留下半更新影子寄存器 | §3.1 后端契约与 §4.1 强制全批预检（含 `layer_index < max_layers`）先于任何寄存器写入；**禁止**在 `submit_layers()` 内同步重入 `os_display_backend_on_error()`（此时族层已持 `priv->sync.session.lock` 会自死锁），不可恢复写入故障直接返回 `OS_IO_ERROR`，由 `display_commit.c` 经 `latch_submit_io_fault_locked()`（及重载 ISR 路径）锁存故障 |
| `A1-P1-4` | **P1** | `register_device()` 在会话已开时重注册、合并分配对齐/溢出、`reg_add` 失败回滚及 `family_reset()` 释放序 | §3.1 补全 `OS_BUSY` 守卫、`_Static_assert` 对齐、溢出检查、先新分配后替换与 `family_reset()` 停扫后释放清零全序 |
| `A1-P2-1` | **P2** | `STANDBY -> ON` 仅开叠加层时恢复判定、`flip_pending` 与 `active_layers_mask` 语义 | §2.3 & §3.2 以 `display_fb.c` 的 `active_latched_l0()`（配合 `display_fb_matches_latched_l0()`）负责 L0 锁存校验，以 `display_core.c` 的 `priv->scanout_running`（`disp_scanout_active_locked()`）负责 `STANDBY -> ON` 恢复；明确 `active_layers_mask` 在 `DISABLE` 期间保持 `1` 至重载完成 |
| `A1-P2-2` | **P2** | `layers[i].stage` 残留陈旧快照风险 | §3.2 明确 `commit()` 与 `set_power(ON)` 在 `op_lock` 入口和出口（含所有错误分支）均清零 `stage` |
| `A1-P2-3` | **P2** | §2.4 缺 `!hw_scanout && ASYNC` / 非法 `dirty_rects` 行、`surface == NULL` 忽略字段、清洁前快速预检、借用指针与 ISR 晋升失败清理 | §2.4 补全校验矩阵与 `surface == NULL` 契约；§3.1 明确回调借用指针与 `fb_slot_valid` 语义；§3.2 补全清洁前后双重检查与 ISR `k > 0` / 错误清零 |
| `A1-P2-4` | **P2** | §3.2 “锁外”表述易误解为释放了 `op_lock` | §3.2 全部精确化为“在 `session.lock` 之外（仍持有 `priv->op_lock`）”，并写明 Clean 后刷新 `stage.surf` |
| `A2-P2-1` | **P2** | 仅 L1 异步关闭紧接 `set_power(OFF)` 时 `layer_enabled_mask` 已为 `0` 导致跳过优雅 VBR 停机 | §4.1 `stop_scanout()` 判定 `(layer_enabled_mask != 0u) \|\| (pending_layer_mask != 0u) \|\| (READ_BIT(SRCR, VBR) != 0u)`（并在 `RRIF` 完成时才清除禁用位） |
| `A2-P2-3` | **P2** | ST HAL `SetAddress/Alpha/..._NoReload` 覆写 `CFBP`、`WindowX1/Y1` 开区间与禁止自拷贝 `&hltdc.LayerCfg[idx]` | §4.1 明确统一走局部 `LTDC_LayerCfgTypeDef cfg`（52 B）+ `HAL_LTDC_ConfigLayer_NoReload` + 步长恢复，标注 `WindowX1/Y1` 为开区间 |
| `A2-P2-4` | **P2** | 实测 `51.202 MHz` (`59.995 Hz`) PCLK、总 FIFO `2 × 512 B`、四舍五入与 SDRAM 同 Bank 切行惩罚 | §4.4 切换为主线实算 `51.202 MHz`（附 `51.429 MHz` 参考），修正精度，补充双层 SDRAM 同 Bank 切行与 `axi_heap` 规避指南 |
| `A1-P3` & `A2-P3` | **P3** | 公共头去 STM32 术语、i386 SysV 对齐注释、`API-INDEX.md` 归属、`Ltdc.Validate` 去重、子屏 L0 `DCCR`、`static` Schema 常量、`1.5–3 µs` 耗时、CLUT/ColorKey/Handle 复位、`CFBP` 掩码、HAL 返回值、`__DSB()`、`display_test` 清理与 `0xF81F` | 分别已全部落位于 §2.4、§3.1、§4.1、§4.3、§5.2、§6.1、§7.2、§7.3 |

---

## 1. 总体架构、两层正交控制与铁律落位

### 1.1 两层正交控制模型（设备树物理真相 × 运行期按需启停）

多图层叠加能力严格拆分为互不越界的两层，兼顾单层零开销、板级声明洁癖与运行期动态灵活性：

| 层次 | 载体 | 职责边界 | 默认行为与代价 |
| --- | --- | --- | --- |
| **物理能力层（DeviceTree / DSL v3）** | `DisplayNodeBase.MaxLayers` / `Ltdc.MaxLayers` → `board.dtb` → `os_display_info.max_layers` | 声明硬件控制器及本板允许使用的最大硬件图层数（ABI 范围 `1..32`）。`DisplayNodeBase` 默认 `1`（覆盖单层 SPI LCD 等）；`Ltdc` 默认 `2`（STM32H7 LTDC 硅片真实上限）；板子作者可按需显式写 `MaxLayers = 1` 将特定板子封顶为单层（如 16-bit SDRAM 衍生板）。 | **`board.cs` 零额外配置行**即自动获得双层硬件能力；未改动 `board.cs` 时 `MaxLayers` 自动取芯片默认值 `2`。 |
| **运行期应用 API 层（`<nuttx/typed/display.h>`）** | `os_display_commit()` + 现有 `os_display_present()` + 现有 `os_display_fb_alloc()` | 所有叠加层（`layer_index = 1 .. max_layers - 1`）在**开机、`os_display_open()` 及 `set_power(OFF)` 后一律默认关闭（`surface == NULL`）**。应用按需通过 `os_display_fb_alloc(&spec, &ov_fb)` 分配任意子窗口尺寸表面（如 `320×160 ARGB8888` 仅占 `200 KB`），并在运行期原子启用、移动、渐变透明度、切换格式/色键或关闭叠加层。 | **未启用叠加层时：0 额外 SDRAM 读带宽、0 额外帧缓冲内存、与单层行为 100% 字节等价。** |

### 1.2 总体分层架构

```mermaid
flowchart TB
  subgraph App["应用与图形栈（100% 芯片/ISA 无关，零 void*，零手工 Cache 标志）"]
    SL["既有单层应用 / LVGL Direct\nos_display_present(L0)"]
    ML["多层 HUD / OSD / 摄像头叠层应用\nos_display_commit(L0 + L1, SYNC | ASYNC)"]
  end

  subgraph Core["内核强类型显示族：OS_FAMILY_DISPLAY = 17u (<nuttx/typed/display.h>)"]
    API["统一声明式原子提交核 (display_{core,commit,fb}.c)\nos_display_present() -> 委托 os_display_commit(layer_index=0)\n全批原子预校验 -> 去重双行带 D-Cache 同步 -> 多层 3 槽原子邮箱 -> 单次 VSYNC 提交"]
    MEM["启动期一次性有界元数据 (os_typed_zalloc, 按 max_layers ∈ 1..32 定长)\nd->layers[0..N-1] (front/pending/queued/stage) + d->submit_buf[0..N-1]\nI/O 热路径与 ISR 零堆分配 · 零栈数组 · 零人工固定池"]
    API --> MEM
  end

  subgraph Shared["零依赖共享表面契约 (<nuttx/typed/surface.h>, platform/surface.c)"]
    SURF["os_surface (32B ILP32 / 40B LP64)\n每层独立双行带自动写域状态机 (CLEAN/CPU_DIRTY/HW_DIRTY/MIXED)\n无缝承接 CPU 绘制 + OS_FAMILY_GFX2D (DMA2D) 0-Clean 直扫"]
  end

  subgraph Backends["异构多平面 / 单平面后端 (Delete-First os_display_backend_ops)"]
    LTDC["STM32H7 LTDC 驱动 (max_layers = 1..2)\nHAL_LTDC_ConfigLayer_NoReload + HAL_LTDC_ConfigColorKeying_NoReload\n非 RMW WRITE_REG(LxCR/LxCFBLR) + HAL_LTDC_Reload(VBR) · AXI INI6 QoS=15\n支持 RGB565/RGB888/XRGB8888/ARGB8888/ARGB1555/ARGB4444"]
    NXP["未来: NXP eLCDIF / LCDIFv2 (2..8 层)\nESP32-P4 PPA/LCD · DRM/KMS Multi-Plane"]
    SPI["单层面板: SPI LCD (ST7789/ILI9341)\nmax_layers=1 · CAP_OVERLAY=0\nlayer_index>=1 返回 OS_UNSUPPORTED"]
  end

  SL --> API
  ML --> API
  API --> SURF
  API --> LTDC
  API -.-> NXP
  API -.-> SPI
```

### 1.3 七条架构美学、六条资源树/CSConfig 与栈安全铁律落位核对

| 铁律类别 | 强制落位措施 |
| --- | --- |
| **1. 第一性原理 & 纯声明式真相** | `Ltdc.MaxLayers` 默认取 STM32H7 硬件真相 `2`，`DisplayNodeBase` 默认 `1`；应用层仅声明目标矩形、格式、混合模式与透明度，框架自动推导 64B 对齐、总线地址、双行带 Cache 同步与硬件混合因子。 |
| **2. 零防呆标志（Zero Footgun Flags）** | 拒绝 `opacity = 0` 默认透明的零初始化静默坑：`os_display_blend_mode` 将 `OS_DISPLAY_BLEND_PIXEL_ALPHA = 0u` 设为默认（此时 `opacity` 视作不透明 `255`），`{0}` 初始化叠加层立即可见；拒绝手工 `NO_CACHE_CLEAN` 标志，全部复用 `os_surface` 自动双行带状态机。 |
| **3. 绝对正交分层、零实现泄露** | `nuttx/include/nuttx/typed/display.h`、`backend/display.h`、`backend/display_storage.h`、`drivers/typed/display/display_internal.h`、`drivers/typed/display/display_{core,commit,fb}.c` **零 `STM32`/`LTDC`/`ARM` 词条与寄存器名（含注释中亦禁用 `LEN`/`RRIF`/`VBR`/`TERRIF`）、零 `#ifdef CONFIG_ARCH_*`、零裸 `void*`、零 `#include "../..."`**；`validate_layer`（线程态）与 `submit_layers`（ISR 安全非阻塞）严格正交分离。 |
| **4. Delete-First & 零拷贝粘贴** | **直接升级** `os_display_backend_ops`（用 `submit_layers` 取代 `submit_scanout`，`start_scanout` 接受 `initial_layers[]`），零平行双轨回调；`os_display_present()` 作为薄便捷封装直接复用 `os_display_commit()`，内核仅维护**一套**多图层状态机。 |
| **5. 优先官方 HAL、零无故裸寄存器** | `stm32h7_ltdc.c` 全面迁移至 ST 官方 `HAL_LTDC_Init`、`HAL_LTDC_ConfigLayer_NoReload`、`HAL_LTDC_ConfigColorKeying_NoReload`、`HAL_LTDC_ProgramLineEvent`、`HAL_LTDC_Reload`、`__HAL_LTDC_*` 宏及 `LL_RCC_PLL3*` / 共享 `stm32h7_pll3r_reconfigure()`；**仅保留 2 处客观不可避的最小局部补位**（① 遵循 RM0433 影子寄存器非 RMW 规则对 `LTDC_LxCR` 及填充步长 `LTDC_LxCFBLR` 执行整寄存器 `WRITE_REG()`，严禁在 `HAL_LTDC_ConfigLayer_NoReload()` 后调用 RMW `_NoReload` 接口；② `GPV->AXI_INI6_READ_QOS = 0x0Fu`，详见 §4.1）。 |
| **6. 资源树 & CSConfig 六条铁律** | ① 资源树只描述硬件 `max_layers` 上限，绝不写死叠加层坐标/缓冲区；② **不造无用的 `CONFIG_OS_DISPLAY_MAX_LAYERS` 宏**（铁律 #6：直接由后端 `info.max_layers ∈ [1..OS_DISPLAY_MAX_LAYERS_ABI]` 在启动期 `os_display_register_device()` 一次性 `os_typed_zalloc` 精确分配，I/O 热路径与 ISR **0 堆分配**）；③ 零 `static g_*[MAX_N]` 池；④ `stm32h7_ltdc_driver_config` 与 `LtdcDriverConfigSchema` 经 `OS_FIELD` 编译器强校验（Gate 4）。 |
| **7. 嵌入式栈安全（`cpp-no-large-stack-temporaries`）** | 全路径禁止 `os_display_layer_slot tmp[N]` 栈数组与 VLA；`os_display_commit()` 与 `set_power(ON)` 回滚全部复用 `d->layers[i].stage`；`stm32h7_ltdc.c` 唯一局部聚合 `LTDC_LayerCfgTypeDef cfg` 仅 **`52 B`**（远低于 128 B 阈值），所有新增/改动函数 `-fstack-usage` 严格 `< 512 B`。 |

### 1.4 跨厂商控制器与跨 ISA 可移植性证明矩阵

| 抽象概念 | STM32H7 `LTDC` | NXP i.MX RT `LCDIFv2 / eLCDIF` | ESP32-P4 `LCD + PPA` | Linux / NuttX `DRM/KMS` | 单层 `SPI LCD`（`ST7789`） |
| --- | --- | --- | --- | --- | --- |
| `info.max_layers` | `1..2`（默认 `2`） | `2..8` | `2` | Plane 数（`2..32`） | `1` |
| `OS_DISPLAY_CAP_OVERLAY` | `max_layers >= 2` 时置位 | 置位 | 置位 | 置位 | `0`（`layer >= 1` 返 `OS_UNSUPPORTED`） |
| `OS_DISPLAY_CAP_COLOR_KEY` | `max_layers >= 2` 时置位 | 置位（`COLORK`） | 可选 | 按平面属性 | `0` |
| 原子多平面提交 | 逐层 `*_NoReload` + 1 次 `HAL_LTDC_Reload(VBR)` | 逐层写 `CTRLDESCLx` + `SHADOW_LOAD_EN` | DMA 链切换 | `drmModeAtomicCommit` | 仅 L0 走 `push_frame` |
| `OS_DISPLAY_BLEND_PIXEL_ALPHA` | `PAxCA`, `CACR=0xFF`, `Alpha0=0` | `GLOBAL_ALPHA_MODE=0`, SrcOver | `PPA_BLEND` SrcOver | `PREMULTIPLIED/COVERAGE` | N/A |
| `OS_DISPLAY_BLEND_PIXEL_X_CONST_ALPHA` | `PAxCA`, `CACR=opacity`, `Alpha0=0` | `GLOBAL_ALPHA_MODE=2` (Multiply) | `PPA_BLEND` Modulate | `alpha` plane prop | N/A |
| `OS_DISPLAY_BLEND_CONST_ALPHA` | `RGB565/888`: `PAxCA` (`PA=0xFF` 内/`0` 外); 全屏 `XRGB/ARGB`: `CA` | `GLOBAL_ALPHA_MODE=1` (Override) | `PPA_BLEND` Const | `alpha` + opaque fmt | N/A |
| 跨 ISA 数据模型 | ILP32 (ARMv7-M, RV32) / LP64 & LLP64 (AArch64, RV64, x86_64) 全零内部空洞；`color_key_rgb888` 为逻辑 24-bit 整数 `(R<<16)\|(G<<8)\|B`，大小端无关。 |

---

## 2. 公开 C API 契约（`<nuttx/typed/display.h>`）

### 2.1 提交模型三方案权衡与拍板

| 候选方案 | 描述 | 优点 | 致命缺陷 | 裁决 |
| --- | --- | --- | --- | --- |
| **方案 1：独立 `os_display_set_overlay()`** | L0 用 `present()`，L1 用独立 `set_overlay()` 各自触发垂直消隐重载 | 接口看似简单 | **无法在同一 VSYNC 原子同步 L0 与 L1！** 滚动背景与跟踪 HUD 必出现 1 帧撕裂/漂移；`ASYNC` 模式下两次独立重载互相竞态。 | **否决** |
| **方案 2：命令式有状态 `stage()` + `commit()`** | 先调 `overlay_stage(L1, &cfg)` 缓存在驱动内，再调 `commit()` | 每次调用参数少 | 引入隐藏第 4 套状态（`staged`），`stage()` 后未 `commit()` 或中途失败时所有权与 `fb_in_use()` 语义模糊，回滚复杂。 | **否决** |
| **方案 3：纯声明式原子提交 `os_display_commit()` + 保留 `os_display_present()` 便捷包装** | 一次调用传入本次要变更的 `layers[0..layer_count-1]`（1 层或全层），未提及的层保持原状，单次 VSYNC 原子生效；`os_display_present()` 直接委托 `commit()` 更新 L0 | ① **单 VSYNC 严格原子提交**（支持仅更 L0、仅更 L1、或 L0+L1 同帧联动）；② 无隐藏暂存状态机；③ 现有 `present()` 调用方零改动、最简洁；④ Delete-First 内核仅 1 套引擎。 | `os_display_commit()` 需构造栈上 32 B 结构体（极轻）。 | **采纳** |

### 2.2 零初始化防呆混合模式与目标矩形契约

#### 2.2.1 `os_display_blend_mode`（彻底消灭 `opacity = 0` 隐形陷阱）

若仅提供 `{ PIXEL_X_CONST = 0, CONST = 1 }` 且把 `uint8_t opacity` 默认值设为 `0`，开发者习惯性写 `os_display_layer_cfg ov = {0};` 忘记填 `opacity = 255` 时，叠加层会**静默全透明消失**（经典 Footgun）。参照 [designs/gfx2d.md](gfx2d.md) 的 `OS_GFX2D_ALPHA_PASSTHROUGH = 0` 模式，定义三元正交枚举：

- **`OS_DISPLAY_BLEND_PIXEL_ALPHA = 0u`（零初始化安全默认）**：仅按像素 Alpha 执行标准直通 Alpha Porter-Duff SrcOver 合成（忽略 `opacity`，硬件恒用 `255`；无 Alpha 像素格式如 `RGB565`/`RGB888` 呈 100% 不透明覆盖，窗口外 100% 透传下层）。
- **`OS_DISPLAY_BLEND_PIXEL_X_CONST_ALPHA = 1u`**：像素 Alpha × 常量不透明度 `opacity`（`0..255`），用于半透明 HUD 淡入淡出动画（对无 Alpha 格式退化为常量 `opacity` 混合）。
- **`OS_DISPLAY_BLEND_CONST_ALPHA = 2u`**：仅使用常量不透明度 `opacity`（`0..255`），忽略像素 Alpha 通道。

> **节能与带宽提示**：设置 `opacity = 0`（搭配 `PIXEL_X_CONST` 或 `CONST`）会使图层视觉透明但硬件**仍持续读取帧存**；应用要隐藏叠加层并彻底归零其总线读带宽时，应提交 **`surface = NULL`** 关闭该图层。

#### 2.2.2 目标矩形 `os_rect dst` 与源裁剪约束权衡

| 方案 | 语义 | 硬件与架构分析 | 裁决 |
| --- | --- | --- | --- |
| 任意 `src_rect` 水平裁剪（`src.x > 0`） | 从大表面中任意 `(src.x, src.y)` 切子块直扫 | 硬件直扫控制器（如 STM32H7 LTDC）要求行起始地址按 **64 字节 AXI 突发对齐**，`src.x * bpp` 几乎永不满足 64 B 对齐，且跨厂商裁剪对齐约束高度碎片化，极易成为运行期隐蔽陷阱。 | **一期不做** |
| **1:1 尺寸精确匹配 + `{x, y, 0, 0}` 自动推导便捷语法** | `dst.x + eff_w <= info.width`、`dst.y + eff_h <= info.height`；当 `dst.width == 0 && dst.height == 0` 时自动取 `surface->width × surface->height`；否则必须满足 `dst.width == surface->width && dst.height == surface->height`（半零如 `w=0, h=100` 返回 `OS_INVALID_ARGUMENT`） | ① 子窗口 HUD（如 `320×160`）通过 `os_display_fb_alloc(&spec, &ov)` 精确按需分配 `200 KB`，**100% 满足 64 B 突发对齐**；② 零静默裁剪歧义；③ `os_rect dst` 结构体保留 `width/height`，未来带硬缩放引擎的 SoC 新增 `OS_DISPLAY_CAP_OVERLAY_SCALE` 时**零 ABI 破坏**！ | **采纳** |

### 2.3 `<nuttx/typed/display.h>` 精确变更清单

在既有 `<nuttx/typed/display.h>` 基础上，零破坏增量扩展如下（严禁裸 `void*`，全零内部填充空洞）：

```c
/* 1. 能力位扩展与 ABI 层数位宽上限 */
#define OS_DISPLAY_MAX_LAYERS_ABI UINT8_C(32) /* Matches 32-bit active_layers_mask width */

typedef enum os_display_caps
{
  OS_DISPLAY_CAP_NONE       = 0u,
  OS_DISPLAY_CAP_HW_SCANOUT = 1u << 0, /* Continuous hardware scanout controller */
  OS_DISPLAY_CAP_VSYNC      = 1u << 1, /* Hardware VSYNC / line interrupt */
  OS_DISPLAY_CAP_DIRTY_RECT = 1u << 2, /* Dirty-rect cache band or partial panel transfer */
  OS_DISPLAY_CAP_BACKLIGHT  = 1u << 3, /* Controllable backlight (PWM or GPIO) */
  OS_DISPLAY_CAP_BL_DIMMING = 1u << 4, /* Continuous PWM brightness dimming */
  OS_DISPLAY_CAP_OVERLAY    = 1u << 5, /* Multi-layer hardware overlay planes (max_layers >= 2) */
  OS_DISPLAY_CAP_COLOR_KEY  = 1u << 6  /* Hardware RGB888 color keying on overlay planes */
} os_display_caps;

/* 2. 正交三元混合模式枚举（零初始化安全） */
typedef enum os_display_blend_mode
{
  OS_DISPLAY_BLEND_PIXEL_ALPHA         = 0u, /* Default: pixel alpha only (opacity treated as 255) */
  OS_DISPLAY_BLEND_PIXEL_X_CONST_ALPHA = 1u, /* Modulate: (pixel_alpha * opacity) / 255 */
  OS_DISPLAY_BLEND_CONST_ALPHA         = 2u  /* Constant opacity (0..255) only, ignoring pixel alpha */
} os_display_blend_mode;

/* 3. 声明式图层更新描述（32 B on ILP32 / 40 B on LP64 & LLP64，零内部填充空洞） */
typedef struct os_display_layer_cfg
{
  os_surface           *surface;          /* NULL disables overlay (layer_index >= 1 only) */
  const os_rect        *dirty_rects;      /* Optional CPU dirty rects for cache clean */
  os_rect               dst;              /* Panel destination rect ({x,y,0,0} => surface w x h) */
  uint32_t              dirty_count;      /* 0 => clean full pending CPU dirty band */
  uint32_t              color_key_rgb888; /* Logical 24-bit 0x00RRGGBB (valid iff color_key_enable) */
  os_display_blend_mode blend;            /* Blend mode (0 = PIXEL_ALPHA, zero-init safe) */
  uint8_t               layer_index;      /* 0 = primary scanout, 1..max_layers-1 = overlay (bottom->top) */
  uint8_t               opacity;          /* Constant alpha 0..255 (used by PIXEL_X_CONST / CONST) */
  bool                  color_key_enable; /* True to key out pixels matching color_key_rgb888 */
} os_display_layer_cfg;

_Static_assert(sizeof(uintptr_t) != 4u || sizeof(os_display_layer_cfg) <= 32u,
               "os_display_layer_cfg must fit within 32 bytes on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(os_display_layer_cfg) <= 40u,
               "os_display_layer_cfg must fit within 40 bytes on 64-bit targets");

/* 4. 动态状态新增 active_layers_mask（ARM/x86_64 复用原 flip_pending 后对齐空洞，+0 B 增长） */
typedef struct os_display_state
{
  os_display_power_state power;
  uint32_t               brightness_ppm;     /* 0..OS_DISPLAY_BRIGHTNESS_MAX_PPM */
  uint32_t               active_layers_mask; /* Bit i set iff layer i front slot is actively scanning */
  bool                   flip_pending;       /* Any layer flip awaiting hardware shadow reload */
  uint64_t               frame_count;        /* Completed atomic hardware frame commits */
  uint64_t               vsync_count;        /* Cumulative VSYNC / line interrupts */
  uint32_t               underrun_count;     /* Cumulative FIFO underruns */
  uint32_t               tx_error_count;     /* Cumulative bus transfer errors */
  uint32_t               present_drops;      /* Superseded ASYNC mailbox layer updates */
} os_display_state;

/* 5. 原子多图层提交接口（layer_count >= 1；未列出的图层保持当前状态） */
os_result os_display_commit(os_display disp,
                            const os_display_layer_cfg *layers,
                            uint32_t layer_count,
                            os_display_present_mode mode,
                            os_deadline deadline);
```

> **既有 API 语义同步增强（零签名改动）**：
> - `os_display_present(disp, fb, dirty_rects, dirty_count, mode, deadline)`：等价于提交 1 个 `layer_index = 0` 的 `os_display_layer_cfg`（保留 Layer 1+ 当前叠加状态不变），直接复用 `os_display_commit()` 实现。
> - `os_display_fb_alloc(disp, spec, out_fb)`：既有代码已完整支持任意子窗口 `spec`（`1 <= width <= info.width`, `1 <= height <= info.height`, `format` 属于 `info.supported_formats`），可直接用于分配叠加层子窗口表面！
> - `os_display_fb_in_use(disp, fb)` 与 `os_display_fb_free(disp, fb)`：原子扫描**全部图层 `0 .. max_layers - 1`** 的 `front` / `pending` / `queued` 三个槽位，只要任意图层仍在扫描、待重载或排队引用该表面，`fb_in_use` 即返回 `true`、`fb_free` 即返回 `OS_BUSY`。
> - `os_display_get_state(disp, out)`：`flip_pending = d->pending_active || (d->power != OS_DISPLAY_POWER_OFF && d->queued_active)`；`active_layers_mask` 第 `i` 位严格反映 `d->layers[i].front.op == OS_DISPLAY_SLOT_ENABLE`（因此在异步禁用叠加层完成硬件重载之前，该位与 `fb_in_use()` 同步保持 `1`，重载完成后原子清 `0`）。

### 2.4 全场景参数校验、共享表面去重与错误码契约表

`os_display_commit()` 在持有 `priv->op_lock` 下执行**全批原子预校验**——在调用任何 `os_surface_clean_cpu_band()` 或修改任何邮箱槽位之前，先校验 `layers[0..layer_count-1]` 全部条目、通过快速 `session.lock` 预检排查故障/L0 锁存冲突/同步忙状态，任一条目不合法即清空 `stage` 并整体拒绝，**零副作用、零部分状态变更**：

| 检查条件 | 返回错误码（`OS_DOMAIN_DISPLAY`） | 说明 |
| --- | --- | --- |
| 在中断上下文调用 | `OS_INVALID_CONTEXT` | `commit` 需持 `op_lock` 与 D-Cache 同步，仅允许线程态 |
| 无效/过期会话句柄 | `OS_NOT_FOUND` | 代际号校验失败 |
| `layers == NULL \|\| layer_count == 0u` 或无效 `mode` | `OS_INVALID_ARGUMENT` | 空批次或非法枚举值 |
| `!hw_scanout && mode == OS_DISPLAY_PRESENT_ASYNC` | `OS_UNSUPPORTED` | 命令模式非直扫面板（如 SPI LCD）不支持异步邮箱 |
| `layer_index >= 1` 且 `info.max_layers <= 1`（或未置 `OS_DISPLAY_CAP_OVERLAY`） | **`OS_UNSUPPORTED`** | 单层控制器/板级封顶为单层时确定性拒收叠加层 |
| `layer_index >= info.max_layers`（当 `max_layers > 1`） | `OS_INVALID_ARGUMENT` | 图层号越界（`max_layers <= OS_DISPLAY_MAX_LAYERS_ABI = 32`） |
| 同一批次内存在重复的 `layer_index` | `OS_INVALID_ARGUMENT` | 通过 `d->layers[idx].stage.op != NONE` $O(1)$ 查重 |
| `layer_index == 0` 且 `surface == NULL` | `OS_INVALID_ARGUMENT` | 主扫描层关闭走 `set_power(OFF)`，与 `present()` 语义一致 |
| `layer_index == 0` 且 `dst.x != 0 \|\| dst.y != 0 \|\| blend != PIXEL_ALPHA \|\| color_key_enable` | `OS_UNSUPPORTED` | 主层为不透明基准层，绝不静默忽略不支持的字段 |
| `surface == NULL`（`layer_index >= 1`）且 `dirty_count > 0` | `OS_INVALID_ARGUMENT` | 关闭叠加层时不得传脏矩形；**其余字段（`dst`/`blend`/`opacity`/`color_key_*`，以及 `dirty_count == 0` 时的 `dirty_rects`）明确忽略** |
| `surface != NULL` 且 `dirty_rects` 非法（`dirty_count > 0 && dirty_rects == NULL`，或任意矩形 `width == 0 \|\| height == 0 \|\| x + width > surf.width \|\| y + height > surf.height`） | `OS_INVALID_ARGUMENT` | 全批在任何 D-Cache Clean 之前校验完毕 |
| `surface != NULL` 且表面不满足所有权白名单（非 `DEVICE_MANAGED` 且非 `EXTERNAL`） | `OS_INVALID_ARGUMENT` | 封死 `gfx2d_alloc -> commit -> os_surface_free()` UAF |
| `surface->format` 不在 `info.supported_formats` 中 | `OS_UNSUPPORTED` | 例如传入 `A8` / `BGR888` 给不支持该格式的控制器 |
| `(dst.width == 0) != (dst.height == 0)` 或非零 `dst.width/height` 与 `surface->width/height` 不等 | `OS_INVALID_ARGUMENT` / `OS_UNSUPPORTED` | 半零返 `OS_INVALID_ARGUMENT`；尺寸不匹配（无硬件缩放）返 `OS_UNSUPPORTED` |
| `dst.x + eff_w > info.width \|\| dst.y + eff_h > info.height` | `OS_INVALID_ARGUMENT` | 越出面板物理边界 |
| 非法 `blend` 枚举值或 `color_key_enable && color_key_rgb888 > 0x00FFFFFFu` | `OS_INVALID_ARGUMENT` | 拒绝越界 RGB888 与非法枚举 |
| `color_key_enable && (info.caps & OS_DISPLAY_CAP_COLOR_KEY) == 0u` | `OS_UNSUPPORTED` | 后端不支持硬件色键 |
| `surface` 不可达 `dma_master_id`（如 DTCM）或地址/步长未按 `eff_align` 对齐 | `OS_DMA_UNREACHABLE` / `OS_ALIGNMENT_ERROR` | 复用 `os_dma_resolve_range` 与 `display_surface_align` |
| `backend->ops->validate_layer()` 拒绝硬件不支持组合（见 §4.3） | 后端返回码（如 `OS_UNSUPPORTED`） | 线程态提前拦截，杜绝 `ASYNC` 入队后在 ISR 才失败 |
| `power != OFF` 且 `layer_index == 0` 与已锁存 L0 几何/格式/步长不一致 | `OS_CONFIG_CONFLICT` | 清洁前快速预检 + 清洁后复检（L1+ **允许**运行期任意变更几何/格式/步长！） |
| `mode == SYNC` 且 `d->pending_active \|\| d->queued_active` | `OS_BUSY` | 清洁前快速预检 + 清洁后复检 |
| `d->faulted == true` | `OS_IO_ERROR` | 发生不可恢复总线传输故障后须 `set_power(OFF)` 恢复 |
| 会话被 `abort()` 或 `close()` 中止 / 超时 | `OS_CANCELLED` / `OS_TIMEOUT` | 同步等待受 `deadline` 严格约束 |

> **同批共享 `os_surface *` 去重 D-Cache 同步规则（封堵重复指针裁剪漏刷）**：
> - 若同一 `os_display_commit()` 批次中有两个及以上图层指向同一个非空 `os_surface *s`（例如 `layers[0].surface == layers[1].surface` 且携带互不相交的 `dirty_rects` 或一路局部、一路全帧），顺序逐层调 `os_surface_clean_cpu_band()` 会在首层清理后清空 `s->_cpu_dirty_y0/y1`，导致第二层的脏行带被跳过！
> - **确定性修复**（$O(k^2)$ 扫描，$k \le 32$，零堆/零栈数组）：全部条目通过 `validate_dirty_rects()` 与前置状态预检后，对每个非空 `layers[i].surface`：
>   1. 若存在更小下标 `j < i` 满足 `layers[j].surface == layers[i].surface`：已由首次出现处清理完毕，跳过；
>   2. 若存在更大下标 `j > i` 满足 `layers[j].surface == layers[i].surface`（本批共享表面）：调用一次 **`os_surface_clean_cpu_band(layers[i].surface, NULL, 0u, threshold, OS_DOMAIN_DISPLAY)`** 清理其完整待刷 CPU 脏带；
>   3. 否则（本批唯一引用）：按 `layers[i].dirty_rects / dirty_count` 正常执行裁剪清理；
>   4. 清理完成后，立即刷新所有 `stage.surf = *layers[i].surface` 快照，保证邮箱内的 `os_surface` 副本反映清理后的干净行带状态。

### 2.5 应用层典型用法速览

```c
/* 1. 按需分配 320x160 ARGB8888 子窗口 HUD（仅占 200 KB SDRAM！） */
os_surface_spec hud_spec = { .width = 320u, .height = 160u, .format = OS_PIXEL_FMT_ARGB8888 };
os_surface hud_fb[2];
OS_TRY(os_display_fb_alloc(disp, &hud_spec, &hud_fb[0]));
OS_TRY(os_display_fb_alloc(disp, &hud_spec, &hud_fb[1]));

/* 2. 单次 VSYNC 原子联动更新 L0 背景 + L1 移动/半透明 HUD（零撕裂、零 1 帧漂移） */
os_display_layer_cfg batch[2] = {
  { .layer_index = 0u, .surface = &bg_fb[bg_back] },
  {
    .layer_index = 1u,
    .surface     = &hud_fb[hud_back],
    .dst         = { .x = hud_x, .y = hud_y }, /* width=0,height=0 自动取 320x160 */
    .blend       = OS_DISPLAY_BLEND_PIXEL_X_CONST_ALPHA,
    .opacity     = alpha,
  }
};
OS_TRY(os_display_commit(disp, batch, 2u, OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(200)));

/* 3. 运行期安全关闭叠加层（L0 保持连续扫描零闪屏，VSYNC 确权后立即释放 200 KB） */
os_display_layer_cfg off = { .layer_index = 1u, .surface = NULL };
OS_TRY(os_display_commit(disp, &off, 1u, OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(200)));
OS_TRY(os_display_fb_free(disp, &hud_fb[0]));
OS_TRY(os_display_fb_free(disp, &hud_fb[1]));
```

---

## 3. 多图层原子 VSYNC 状态机、3 槽邮箱与并发正确性证明

### 3.1 后端契约（`<nuttx/typed/backend/display.h>`）与精确内部存储（`<nuttx/typed/backend/display_storage.h>`）

遵循 **Delete-First** 与 **资源树/CSConfig 铁律 #6**：
1. 后端虚表直接收敛为唯一多图层接口（`start_scanout` / `validate_layer` / `submit_layers`），不保留废弃的 `submit_scanout` 兼容桥；
2. 族层不再在 `os_display_dev` 中写死单层 3 槽或 `layers[MAX_LAYERS]` 静态数组，而是在 **`os_display_register_device()` 启动期一次性 `os_typed_zalloc()`** 按真实 `d->info.max_layers ∈ [1..OS_DISPLAY_MAX_LAYERS_ABI]` 分配合并块 `d->layers` + `d->submit_buf`（`os_display_family_reset()` 停扫后成对 `os_typed_free()`）。I/O 热路径与 ISR **0 次堆分配、0 字节栈 VLA、无人工静态上限、精准支持 `1..32` 硬件图层**！

```c
/* <nuttx/typed/backend/display.h> — 后端硬件层提交契约（零 void*，28 B ILP32 / 40 B LP64） */
typedef struct os_display_layer_hw
{
  const os_surface     *surface;          /* NULL => disable layer on next reload */
  uintptr_t             dma_addr;         /* Resolved display-master bus address (0 if NULL) */
  os_rect               dst;              /* Validated panel rect (resolved non-zero w/h if enabled) */
  uint32_t              color_key_rgb888; /* 24-bit 0x00RRGGBB */
  os_display_blend_mode blend;            /* Blend mode enum */
  uint8_t               layer_index;      /* 0 = primary, 1..max_layers-1 = overlay */
  uint8_t               opacity;          /* Constant alpha 0..255 */
  bool                  color_key_enable; /* True to enable hardware RGB color keying */
} os_display_layer_hw;

typedef struct os_display_backend_ops
{
  os_result (*session_open)(os_display_backend *backend);
  void      (*session_close)(os_display_backend *backend);

  /* Control plane: start scanout with optional preloaded initial_layers[0..layer_count-1]
   * (layer_count == 0 => blanking background only, all layers disabled).
   * Pointer lifetime: initial_layers[] and each entry's surface pointer are borrowed
   * strictly for the duration of this call; backends must not retain them.
   */
  os_result (*start_scanout)(os_display_backend *backend,
                             const os_display_layer_hw *initial_layers,
                             uint32_t layer_count,
                             uint32_t default_bg_rgb888);
  os_result (*stop_scanout)(os_display_backend *backend,
                            os_deadline deadline);

  /* Optional hardware-specific layer validation (thread-context only, invoked BEFORE
   * cache clean and BEFORE queuing/arming so ASYNC never fails silently in ISR).
   * Pointer lifetime: layer and layer->surface are borrowed for this call only.
   */
  os_result (*validate_layer)(os_display_backend *backend,
                              const os_display_layer_hw *layer);

  /* Data plane (mutually orthogonal by OS_DISPLAY_CAP_HW_SCANOUT):
   * - submit_layers: ONLY for OS_DISPLAY_CAP_HW_SCANOUT backends.
   *   Non-blocking and ISR-safe (invoked under session.lock or reload ISR).
   *   All-or-nothing atomicity: MUST verify controller state and pre-validate ALL
   *   layers[0..layer_count-1] BEFORE mutating any hardware shadow register, then
   *   program all touched layers without immediate reload and trigger ONE atomic
   *   vertical-blanking reload.
   *   Re-entrancy constraint: backends MUST NOT call
   *   os_display_backend_on_error() synchronously from inside submit_layers()
   *   because the display core already holds priv->sync.session.lock (which
   *   would self-deadlock). If an unrecoverable mid-batch hardware write fault
   *   occurs and prior shadow state cannot be restored, return OS_IO_ERROR
   *   directly so display_commit.c latches the fault via
   *   latch_submit_io_fault_locked() (or on_reload_done() in ISR).
   *   Pointer lifetime: layers[] and each layer->surface are borrowed for this call only.
   * - push_frame: ONLY for non-HW_SCANOUT single-layer backends (thread-context).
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
```

```c
/* <nuttx/typed/backend/display_storage.h> — 内部状态布局（100% 芯片无关，零厂商术语） */
typedef enum os_display_slot_op
{
  OS_DISPLAY_SLOT_NONE    = 0u, /* No pending/queued update (or layer inactive in front) */
  OS_DISPLAY_SLOT_ENABLE  = 1u, /* Layer active / scheduled to enable or update with surf + attrs */
  OS_DISPLAY_SLOT_DISABLE = 2u  /* Layer scheduled to disable on next shadow reload */
} os_display_slot_op;

/* 56 B on ILP32 / 72 B on LP64 */
typedef struct os_display_layer_slot
{
  os_surface            surf;             /* By-value surface snapshot (prevents stack-descriptor UAF) */
  uintptr_t             dma_addr;         /* Resolved display-master bus address */
  os_rect               dst;              /* Resolved panel rect */
  uint32_t              color_key_rgb888; /* 24-bit 0x00RRGGBB */
  os_display_blend_mode blend;
  uint8_t               op;               /* os_display_slot_op */
  uint8_t               opacity;
  bool                  color_key_enable;
} os_display_layer_slot;

/* 224 B/layer on ILP32 / 288 B/layer on LP64 */
typedef struct os_display_layer_state
{
  os_display_layer_slot front;   /* Currently scanned by hardware (op == ENABLE or NONE) */
  os_display_layer_slot pending; /* Armed in hardware shadow regs awaiting reload completion */
  os_display_layer_slot queued;  /* Waiting in software mailbox (or OFF-state preload) */
  os_display_layer_slot stage;   /* Thread-only scratch strictly protected by priv->op_lock */
} os_display_layer_state;

/* Ensure merged boot allocation (layers[n] followed by submit_buf[n]) is naturally aligned */
_Static_assert((sizeof(os_display_layer_state) % _Alignof(os_display_layer_hw)) == 0u,
               "os_display_layer_state size must preserve os_display_layer_hw alignment");

/* os_display_dev: 3 inline scanout slots replaced by 2 boot-allocated pointers -> SHRINKS .bss by ~96 B!
 * Device registration / slot_state / exclusive session live in sync_storage via
 * display_sync_priv { os_typed_dev_sync sync; ... } (drivers/typed/display/display_internal.h).
 */
struct os_display_dev
{
  os_display_backend         *hw;
  os_display_family_config_t  config;
  os_display_info             info;

  bool                        faulted;
  bool                        pending_active; /* True iff hardware shadow-reload transaction is in flight */
  bool                        queued_active;  /* True iff >= 1 layer has queued.op != NONE */
  uint8_t                     layer_count;    /* == info.max_layers (1..OS_DISPLAY_MAX_LAYERS_ABI) */

  os_display_power_state      power;
  uint32_t                    brightness_ppm;

  /* Merged boot-time allocation via os_typed_zalloc() sized to layer_count:
   * - layers[0..layer_count-1]: per-layer 3-slot mailbox + op_lock stage
   * - submit_buf[0..layer_count-1]: tail of layers block, protected by
   *   session.lock (or op_lock while scanout is stopped in start_scanout)
   */
  os_display_layer_state     *layers;
  os_display_layer_hw        *submit_buf;

  /* Deferred CRefNode handles opened in os_display_open() and closed in
   * os_display_close() (valid iff .v != 0u).
   */
  os_gpio                     reset_gpio;
  os_pwm                      bl_pwm;
  os_gpio                     bl_gpio;

  /* Sequences, counters, and lifecycle drain */
  uint64_t                    reload_seq;
  uint64_t                    vsync_seq;
  uint64_t                    frame_count;
  uint64_t                    vsync_count;
  uint32_t                    underrun_count;
  uint32_t                    tx_error_count;
  uint32_t                    present_drops;

  os_display_listener        *listener;
  uint32_t                    listener_mask;

  /* Preserved across reset: atomic slot_state + sync locks (os_typed_dev_sync in display_sync_priv) */
  _Alignas(uint64_t) uint64_t sync_storage[32];
};
```

> **注册期一致性、防重入与内存生命周期硬契约（`os_display_register_device()` & `os_display_family_reset()`）**：
> 1. **范围与能力归一化**：`backend->info.max_layers == 0u || backend->info.max_layers > OS_DISPLAY_MAX_LAYERS_ABI` 或 `(!hw_scanout && backend->info.max_layers > 1u)` → 返回 `OS_CONFIG_CONFLICT`；框架自动按 `max_layers >= 2` 置位 `OS_DISPLAY_CAP_OVERLAY`、按 `== 1` 清除 `OS_DISPLAY_CAP_OVERLAY | OS_DISPLAY_CAP_COLOR_KEY`。
> 2. **防并发重注册（经 `os_typed_dev_sync` 托管于 `sync_storage`）**：通过 `os_typed_reg_register_or_update()` 与 `display_reg_apply_locked()` / `display_reg_is_busy_locked()` 统一校验；若 `backend->owner != NULL && backend->owner != d`，或设备存在活跃会话（`priv->sync.session` 非 `CLOSED`）或活跃监听器回调，立即拒绝返回 **`OS_BUSY`**，绝不释放活跃会话正在访问的 `d->layers`。
> 3. **安全合并分配与失败回滚**：校验 `size_t` 乘法/加法无溢出后（`layers_bytes = n * sizeof(os_display_layer_state)`、`total_bytes = layers_bytes + n * sizeof(os_display_layer_hw)`，对齐由上述 `_Static_assert` 编译器强保证），在首次注册或重注册且 `d->layers == NULL || d->layer_count != n` 时先将新块预分配至 `ctx.new_layers`；仅当 `os_typed_reg_register_or_update()` 与 `display_reg_apply_locked()` 全部成功后，才安装 `d->layers = ctx.new_layers`、`d->submit_buf = (os_display_layer_hw *)(ctx.new_layers + n)`、`d->layer_count = n` 并在锁外释放旧 `ctx.old_layers`（如有）；任何失败路径仅释放未安装的 `ctx.new_layers`，原有状态保持完好无泄漏。
> 4. **重启清理序（`os_display_family_reset()` 两阶段 `os_typed_reg_reset_two_pass`）**：Pass 1 摘除监听器并唤醒全部序列等待者、排空活跃监听器回调；Pass 2 强制排空会话并获取 `op_lock` → 先停背光 → `call_stop_scanout()` → `session_close()` → `display_close_aux_devices()` → 若停机成功则清空 `d->hw->owner = NULL`（确保之后不会再有 ISR 回调访问 `d->layers`），最后才执行 `os_typed_free(old_layers)` 并清零 `offsetof(os_display_dev, sync_storage)` 之前的全部运行态字段（保留 `sync_storage` 内的自旋锁与 `hw_quarantined` 闩锁）。
> 5. **槽位有效谓词**：`fb_slot_valid(slot)` 明确定义为 `slot->op == OS_DISPLAY_SLOT_ENABLE && os_surface_cpu_addr_uptr(&slot->surf) != 0u`。

### 3.2 原子多图层 3 槽状态机与 `OS_DISPLAY_SLOT_DISABLE` 防 UAF 证明

```mermaid
sequenceDiagram
  autonumber
  participant App as 应用线程 (Task)
  participant Core as display_{core,commit,fb}.c (op_lock / session.lock)
  participant Backend as 硬件后端 (st->lock)
  participant HW as 显示控制器 + VSYNC

  App->>Core: os_display_commit([L0=bg1, L1=hud1], SYNC, dl)
  Note over Core: 持 op_lock：清 stage -> 全批预校验 + dma_resolve + validate_layer<br/>-> 快速 session.lock 预检 -> session.lock 之外(持 op_lock)去重执行双行带 Clean<br/>-> 刷新 stage.surf 快照
  Core->>Backend: (持 session.lock 复检无故障/中止) submit_layers([L0=bg1, L1=hud1])
  Backend->>HW: 全批参数预检 -> 逐层写影子寄存器(不立即重载) -> 单次原子垂直消隐重载
  Note over Core: pending_active=true; 清 stage; 释放 session.lock & op_lock; 阻塞 reload_sem
  HW-->>Backend: 垂直消隐边沿 -> 硬件原子切换 L0 & L1 影子寄存器 -> 触发重载完成中断
  Backend->>Core: os_display_backend_on_reload_done()
  Note over Core: session.lock 下原子晋升 L0.front=bg1, L1.front=hud1;<br/>清空 pending; reload_seq++; frame_count++; 唤醒 reload_sem
  Core-->>App: 返回 OS_OK (bg0 与 hud0 已 100% 脱离总线可安全重绘!)

  App->>Core: os_display_commit([L1=NULL], ASYNC, dl)
  Core->>Backend: submit_layers([L1=DISABLE])
  Backend->>HW: 关闭叠加层影子使能 + 单次垂直消隐重载
  Core-->>App: 立即返回 OS_OK (此时 L1.front 仍保有 hud1 -> fb_in_use==true, active_layers_mask bit1==1!)
  App->>Core: os_display_fb_free(disp, &hud1) [重载完成前]
  Core-->>App: 返回 OS_BUSY (防扫描 UAF 拦截成功!)
  HW-->>Backend: 下一 VSYNC -> 叠加层实际停扫 -> 重载完成中断
  Backend->>Core: on_reload_done() -> 见到 L1.pending.op==DISABLE -> 清空 L1.front!
  App->>Core: os_display_fb_free(disp, &hud1) [重载完成后]
  Core-->>App: 返回 OS_OK!
```

#### 六大并发边界条件形式化验证

1. **`stage` 清零与快照刷新不变式**：
   - `os_display_commit()` 与 `set_power(ON)` 在持有 `priv->op_lock` 期间，于**入口和出口（包括全部错误返回路径）均清零 `d->layers[0..layer_count-1].stage`**，杜绝跨调用陈旧状态残留或误判重复 `layer_index`；
   - 在 `session.lock` 之外（仍持有 `priv->op_lock`）执行完去重 `os_surface_clean_cpu_band()` 后，立即以 `d->layers[i].stage.surf = *layers[i].surface` 刷新快照，再获取 `session.lock` 复检 `aborted`/`faulted`/`power`/`display_fb_matches_latched_l0()`/`SYNC busy` 并原子转移至 `pending` 或 `queued`。
2. **`STANDBY -> ON` 仅叠加层活跃判定**：
   - 将原 `active_latched_fb(d)` 拆分为两个正交谓词（`display_fb.c` / `display_core.c` / `display_internal.h`）：
     - `active_latched_l0(d)`（由 `display_fb_matches_latched_l0()` 调用）：仅检查 `d->layers[0]` 的 `{front, pending}` 是否有效，供 L0 `OS_CONFIG_CONFLICT` 几何/格式锁存检查；
     - `priv->scanout_running` / `disp_scanout_active_locked(d, priv)`：追踪硬件扫描输出是否已激活，供 `STANDBY -> ON`（`cur_power == OS_DISPLAY_POWER_STANDBY && cur_scanout`）快速恢复背光（即使仅开启了 Layer 1 而 L0 关闭也能无损恢复）。
3. **`ASYNC` 多层合并、丢帧计数与 ISR 晋升失败清理**：
   - 当 `d->pending_active == true` 时，`os_display_commit(..., ASYNC)` **严禁触碰硬件寄存器**，仅将本次批次中每个图层 `i` 写入 `d->layers[i].queued`，置 `d->queued_active = true`；若原 `layers[i].queued.op != OS_DISPLAY_SLOT_NONE`，饱和累加 `d->present_drops++`（被覆盖的旧表面立即退出 `queued`，若不在 `front`/`pending` 中立刻可 `fb_free`）；
   - `os_display_backend_on_reload_done()` 在 `session.lock` 下先完成 `pending -> front` 晋升与 `pending_active = false`，随后若 `d->queued_active` 为真，统计本次有效变更层数 `k`，**仅在 `k > 0u` 时**调用 `submit_layers(d->hw, d->submit_buf, k)`；若 `submit_layers` 返回失败，立即清空全部 `layers[i].pending`、保持 `d->pending_active = false` 并饱和累加 `d->tx_error_count++`。
4. **`power == OFF` 多层预装与 `set_power(ON)` 失败回滚（0 栈字节）**：
   - `power == OFF` 期间调用 `os_display_present()` 或 `os_display_commit()`，将各层目标配置登记在 `layers[i].queued`（若对 L1+ 提交 `surface == NULL`，直接清空 `layers[i].queued` 并重算 `queued_active`）；
   - `set_power(ON)`（持 `op_lock`）清空 `stage` 后将全部 `layers[i].queued` 快照到 `layers[i].stage`（**0 字节栈占用**），构造 `submit_buf[0..k-1]` 传给 `start_scanout()`；成功后晋升 `front`、清空 `queued`；若后续消隐帧等待被 `abort()` 或超时，调用 `abort_and_stop_scanout(d, OS_DEADLINE_IMMEDIATE, false, /*restore_from_stage=*/true)` 停扫全部图层并从 `stage` 无损恢复预装状态，退出 `op_lock` 前清零 `stage`。
5. **`set_power(OFF)` / `close(deadline)` / 总线故障全层排空**：
   - `abort_and_stop_scanout()` 先在 `session.lock` 下置 `power = OFF`、清空所有图层 `queued`、递增 `abort_seq` 并唤醒全部阻塞的 `reload_waiters` 与 `vsync_waiters`，再在 `session.lock` 之外（持 `op_lock`）调用 `stop_scanout(deadline)` 停扫全部硬件层，最后在 `session.lock` 下清零全部图层的 `front`/`pending`/`queued` 与 `pending_active`/`queued_active`。返回后立即 `os_display_fb_free()` 或卸载 `sdram_heap` 100% 安全。
6. **全局锁全序与与 `OS_FAMILY_GFX2D` 零开销协同**：
   - 唯一锁序：**`priv->op_lock`（线程互斥） → `os_dma_*` / `os_surface_clean_cpu_band()`（在 `session.lock` 之外、仍持 `priv->op_lock`） → `priv->session.lock`（spinlock_irqsave） → `st->lock`（后端 spinlock_irqsave）**；
   - `d->layers[i].stage` 严格仅在持有 `priv->op_lock` 期间访问；`d->submit_buf` 严格仅在持有 `priv->session.lock`（或 `start_scanout` 尚未开中断时的 `op_lock`）期间访问；`os_display_fb_in_use()` 在 `session.lock` 之外解析 `dma_addr`；
   - 应用通过 `OS_FAMILY_GFX2D`（DMA2D）直接渲染至 L1 `ARGB8888`/`ARGB4444` 表面（状态为 `HW_DIRTY`、`C == ∅`）后调用 `os_display_commit()` 时，`os_surface_clean_cpu_band()` 自动跳过（**0 字节 D-Cache Clean**）！

---

## 4. STM32H7 LTDC 双层后端（`stm32h7_ltdc.c`）与硅片级硬约束

### 4.1 ST 官方 `HAL_LTDC_*` 优先原则、全批原子性与仅有的 2 处最小局部补位

严格贯彻《架构美学铁律 §6》，全面采用已核验存在于 `modules/ST/soc/stm32/h7/hal/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_ltdc.h` 与 `Src/stm32h7xx_hal_ltdc.c` 的官方 ST HAL/LL API：

| 硬件操作 | 采用的官方 ST HAL / LL API（均已核验源码） | 客观不可避的最小局部补位与关键细节 |
| --- | --- | --- |
| 句柄复位与面板时序/`BCCR` | `__HAL_LTDC_RESET_HANDLE_STATE(&st->hltdc)` + `HAL_LTDC_Init(&st->hltdc)` | 无；必须校验返回 `!= HAL_OK` → `LTDC_RES(OS_IO_ERROR)` |
| LTDC 总开关与层开关 | `__HAL_LTDC_ENABLE` / `__HAL_LTDC_DISABLE`（总开关） | 遵循 RM0433 影子寄存器非 RMW 规则：`start_scanout()` / `stop_scanout()` 经 `ltdc_disable_all_layers_noreload()` 对 `LTDC_LAYER_1` 与 `LTDC_LAYER_2` 执行整寄存器 `WRITE_REG(LTDC_LAYER(&st->hltdc, hal_layer)->CR, 0u)`，单次非 RMW 写入原子清零 `LEN\|COLKEN\|CLUTEN`（禁用 RMW `_NoReload` 关层/关色键/关 CLUT 接口），清除一切冷/热重启残态；运行期逐层禁用（`layer->surface == NULL`）同样执行单次 `WRITE_REG(LTDC_LAYER(&st->hltdc, hal_layer)->CR, 0u)` |
| 行中断配置 | `HAL_LTDC_ProgramLineEvent(&st->hltdc, tm.aah + 1u)` | 校验 `!= HAL_OK` → `LTDC_RES(OS_IO_ERROR)` |
| 图层完整配置（窗口/格式/Alpha/DefaultColor/混合/基址/行长/行数） | 局部栈变量 `LTDC_LayerCfgTypeDef cfg`（**52 B**，严禁传 `&st->hltdc.LayerCfg[idx]` 规避自拷贝）+ `HAL_LTDC_ConfigLayer_NoReload(&st->hltdc, &cfg, hal_layer)`；`WindowX1 = dst.x + dst.width`、`WindowY1 = dst.y + dst.height` 为**开区间（不含 `- 1`）**（核验 `stm32h7xx_hal_ltdc.c:2136, 2142`） | **补位 #1（RM0433 影子寄存器非 RMW 写入：`LxCFBLR` 填充步长 & `LxCR` 控制位）**：经实查 `stm32h7xx_hal_ltdc.c:1881, 2189` 与 RM0433 硅片规则，`HAL_LTDC_ConfigLayer_NoReload()` 将 `CFBP` 固定写为 `ImageWidth * bpp`（无法表达 64 B 对齐填充步长，如 `width=200` → `stride=640 B`），且在其后、重载生效前严禁调用任何对 `CFBLR`/`CR` 做读-改-写的 `_NoReload` 接口（读取返回旧生效值而非新影子值，会擦除刚写入的 `LEN=1`/`CFBLL`）。因此 `ltdc_apply_layer_noreload()` 在 `HAL_LTDC_ConfigLayer_NoReload()` 之后：① 当 `fb->stride_bytes != active_bytes` 时，执行整寄存器非 RMW `WRITE_REG(LTDC_LAYER(&st->hltdc, hal_layer)->CFBLR, (((uint32_t)fb->stride_bytes << LTDC_LxCFBLR_CFBP_Pos) & LTDC_LxCFBLR_CFBP_Msk) \| ((cfbll << LTDC_LxCFBLR_CFBLL_Pos) & LTDC_LxCFBLR_CFBLL_Msk))`（`cfbll = active_bytes + 7u`）；② 最后执行整寄存器非 RMW `WRITE_REG(LTDC_LAYER(&st->hltdc, hal_layer)->CR, (uint32_t)LTDC_LxCR_LEN \| (layer->color_key_enable ? (uint32_t)LTDC_LxCR_COLKEN : 0u))`（同时写入 `LEN=1`、按需置位 `COLKEN` 并显式清零 `CLUTEN=0`）。 |
| 硬件色键（Color Keying） | `HAL_LTDC_ConfigColorKeying_NoReload(&st->hltdc, layer->color_key_rgb888 & 0x00FFFFFFu, hal_layer)`（`CKCR` 整寄存器赋值，无 RMW，校验 `!= HAL_OK` → `OS_IO_ERROR`） | `COLKEN` 使能/清零统一收口在上述补位 #1 的整寄存器 `WRITE_REG(...->CR, ...)` 中，零 RMW |
| 垂直消隐原子重载 | `__HAL_LTDC_CLEAR_FLAG(&st->hltdc, LTDC_FLAG_RR)` + `HAL_LTDC_Reload(&st->hltdc, LTDC_RELOAD_VERTICAL_BLANKING)` | 无（`HAL_LTDC_Reload` 自动使能 `LTDC_IT_RR` 并写 `SRCR`） |
| 停机/故障立即重载 | `__HAL_LTDC_RELOAD_IMMEDIATE_CONFIG(&st->hltdc)`（不重新使能 `LTDC_IT_RR`） | 无 |
| 中断标志读写、屏蔽与 ISR 退出屏障 | `__HAL_LTDC_GET_FLAG` / `__HAL_LTDC_GET_IT_SOURCE` / `__HAL_LTDC_CLEAR_FLAG` / `__HAL_LTDC_ENABLE_IT` / `__HAL_LTDC_DISABLE_IT`；`stm32h7_ltdc.c` ISR 不直接调用 `__DSB()`，Cortex-M7 AN321 退出中断 `__DSB()` 由共享 `stm32h7_irq_trampoline()`（`stm32h7_irq_provider.c:43`，与 [display-ltdc.md](display-ltdc.md) §5.4 一致）统一执行（排空 APB3 写缓冲防背靠背假重入） | 优雅停机条件判定 `(st->layer_enabled_mask != 0u) \|\| (st->pending_layer_mask != 0u) \|\| (READ_BIT(ltdc->SRCR, LTDC_SRCR_VBR) != 0u)`（覆盖“仅 L1 异步禁用后立刻 `set_power(OFF)`”场景，确保仍等待 VBR 排空！） |
| AXI 总线读优先级 | 无 ST HAL/LL 接口 | **补位 #2（GPV QoS）**：`GPV->AXI_INI6_READ_QOS = 0x0Fu`（RM0433 无 HAL/LL GPV 封装，双层防 Underrun 必设） |
| PLL3R 运行期分频校验与重配 | `pll3r_div == 0u` 时以 `LL_RCC_PLL3_IsReady()` / `LL_RCC_PLL3R_IsEnabled()` 校验就绪；非零时委托共享 `stm32h7_pll3r_reconfigure()`（`stm32h7_clock_query.c`）执行 PLL3 重配与 PLL3P/PLL3Q/外设核时钟复用器安全校验 | 无（消除裸读 `RCC->PLLCFGR`，与全局共享时钟守卫统一） |

> **全批原子性与 ISR 安全性证明**：
> 1. **两阶段全有或全无提交**：`stm32h7_ltdc_submit_layers()` 在 `spin_lock_irqsave(&st->lock)` 内先检查 `!st->stopping && st->scanning && st->clock_enabled`，然后**先调用 `ltdc_validate_batch()`（逐项执行 `ltdc_resolve_layer_hw()`）完整预校验所有 `layers[0..layer_count-1]`**（含 `layer->layer_index < st->cfg->max_layers` 与重复图层拦截），确认全批合法后再进入第二遍循环依次写影子寄存器，最后以 1 次 `HAL_LTDC_Reload(LTDC_RELOAD_VERTICAL_BLANKING)` 原子提交；任何 HAL 返回非 `HAL_OK` 均直接返回 `OS_IO_ERROR`（严禁在 `submit_layers()` 内同步重入 `os_display_backend_on_error()`，避免在已持 `priv->sync.session.lock` 时自死锁，故障由 `display_commit.c` 的 `latch_submit_io_fault_locked()` 或重载 ISR 统一锁存）。
> 2. **ISR 安全与实测耗时**：核查 `stm32h7xx_hal_ltdc.c:1555-2064`，所有 `HAL_LTDC_*_NoReload` 与 `HAL_LTDC_Reload` 均无阻塞、无 `HAL_Delay`/`HAL_GetTick`、无堆分配；本驱动不调用 `HAL_LTDC_IRQHandler`，所有对 `st->hltdc` 的访问严格由 `st->lock` 串行化，故 `st->hltdc.Lock` 进出恒为 `HAL_UNLOCKED`。单层 `ConfigLayer_NoReload` + 步长/色键约 12–16 次 APB3 写入，在 480 MHz CPU / 120 MHz APB3 下耗时 **`~1.5–3 µs`**（占 16.67 ms 帧周期的 `< 0.02%`），双层合计 `< 6 µs`，完全满足 ISR 低延迟要求。
> 3. **`layer_enabled_mask` / `pending_layer_mask` 延迟清位**：`submit_layers()` 更新 `st->pending_layer_mask = next_mask` 并将新启用层并入 `st->layer_enabled_mask |= next_mask`（禁用层保留旧位直至 `RRIF` 硬件重载完成才以 `st->pending_layer_mask` 覆盖）；`stop_scanout()` 统一以 `(st->layer_enabled_mask != 0u) || (st->pending_layer_mask != 0u) || (READ_BIT(ltdc->SRCR, LTDC_SRCR_VBR) != 0u)` 判定优雅 VBR 停扫，保证“仅 L1 异步禁用后紧接 `set_power(OFF)`”绝不会漏等 VBR 排空。
> 4. **RM0433 影子寄存器读-改-写硅片陷阱（真机实测闭环）**：STM32H7 LTDC 影子寄存器（`LTDC_LxCR`、`LTDC_LxCFBLR` 等）**写入落入影子区、读取返回当前已重载的生效区**。在调用 `HAL_LTDC_ConfigLayer_NoReload()` 后、重载生效前，严禁再调用对 `CR`/`CFBLR` 执行 RMW 的 `_NoReload` 接口（`HAL_LTDC_SetPitch_NoReload`、`HAL_LTDC_Enable/DisableColorKeying_NoReload`、`HAL_LTDC_DisableCLUT_NoReload` 或 `MODIFY_REG`），否则会读回旧生效态的 `LEN=0`/`CFBLL=0` 并彻底擦除刚写入影子的 `LEN=1`/`CFBLL`；`LTDC_LxCR` 与步长覆盖后的 `LTDC_LxCFBLR` 必须以整寄存器 `WRITE_REG()` 一次性无 RMW 写入（`HAL_LTDC_ConfigColorKeying_NoReload` 对 `CKCR` 为整寄存器赋值，安全可用）。

### 4.2 像素格式支持升级（新增原生 16-bit Alpha 格式 `ARGB1555` / `ARGB4444`）

对照 `<nuttx/typed/surface.h>` 与 `stm32h7xx_hal_ltdc.h:341-348`，扩展 `ltdc_map_pixel_format()` 与 `ltdc_supported_formats_for_width()`：

| `os_pixel_format` | Bpp | STM32H7 LTDC 硬件格式宏 | 含像素 Alpha？ | 叠加层推荐场景 |
| --- | :---: | --- | :---: | --- |
| `OS_PIXEL_FMT_RGB565` | 2 | `LTDC_PIXEL_FORMAT_RGB565` (`0x02`) | 否（HW 合成 `PA=0xFF`） | 低带宽主层 / 色键 HUD / 半透明矩形框 |
| `OS_PIXEL_FMT_RGB888` | 3 | `LTDC_PIXEL_FORMAT_RGB888` (`0x01`) | 否（HW 合成 `PA=0xFF`） | 24-bit 真彩主层 / 高品质不透明或淡入弹窗 |
| `OS_PIXEL_FMT_XRGB8888` | 4 | `LTDC_PIXEL_FORMAT_ARGB8888` (`0x00`) | 否（`X` 字节未定义） | 全屏主层或全屏叠加层（子窗口禁止，见 §4.3） |
| `OS_PIXEL_FMT_ARGB8888` | 4 | `LTDC_PIXEL_FORMAT_ARGB8888` (`0x00`) | **是（8-bit Alpha）** | 抗锯齿圆角、渐变阴影玻璃 HUD（320×160 仅 200 KB） |
| **`OS_PIXEL_FMT_ARGB1555`** *(新增)* | **2** | `LTDC_PIXEL_FORMAT_ARGB1555` (`0x03`) | **是（1-bit 镂空 Alpha）** | 图标/指针/OSD 叠加（比 ARGB8888 **省 50% 内存与带宽**！） |
| **`OS_PIXEL_FMT_ARGB4444`** *(新增)* | **2** | `LTDC_PIXEL_FORMAT_ARGB4444` (`0x04`) | **是（16 级平滑 Alpha）** | 搭配 24-bit `RGB888` 主层的零 Underrun 半透明 HUD（仅 100 KB！） |
| `A8` / `BGR888` / `XBGR8888` / `ABGR8888` | — | **不支持**（LTDC 无独立 `A8` 且无硬件 RB Swap） | — | `os_display_commit()` / `fb_alloc()` 确定性返回 `OS_UNSUPPORTED` |

### 4.3 STM32H7 LTDC 子窗口混合与色键硅片硬约束（RM0433 §33.4.3 & AN4861 §3.2.5）

**关键硅片物理事实**：在 STM32H7 LTDC 硬件混合器中，位于图层窗口 `[WHPCR, WVPCR]` **之外**的像素会输出 `LxDCCR`（默认颜色 + 默认 Alpha `Alpha0`）进入混合公式 $BC = BF_1 \cdot C + BF_2 \cdot C_s$：
- 若对子窗口叠加层错误设置 `BF1 = CA, BF2 = CA`，混合器会**忽略 `Alpha0 = 0`**，导致子窗口外整块屏幕被 `DCCR`（黑色）覆盖或变暗！
- 反之，设置 **`DCCR = 0x00000000`（`Alpha0 = 0`）+ `BF1 = PAxCA, BF2 = PAxCA`**：
  - 窗口外：`PA = Alpha0 = 0` → `BF1 = 0, BF2 = 1` → **下层 100% 无损透传**；
  - 窗口内：对无 Alpha 格式（`RGB565` / `RGB888`），LTDC 硬件自动生成 `PA = 0xFF`，从而 `PA × CA = 1.0 × opacity`，在窗口内精确实现常量不透明度渐变，窗口外仍 100% 透传！
- **子屏主层（Layer 0 且 `fb.width < panel_w || fb.height < panel_h`）**：Layer 0 固定使用 `BF1 = CA, BF2 = CA, CACR = 0xFF`（不透明覆盖 `BCCR`），其 `L1DCCR` 填为 `default_bg_rgb888`（或黑色 `0x000000`），使主层窗口外呈现稳定的面板消隐背景色而不出现未定义杂色。
- **色键（`COLKEN`）**：命中 `CKCR` 的像素被硬件置为 `(A=0, R=0, G=0, B=0)`，**必须使用 `PAxCA`** 才能让命中像素透明！对 `RGB565`，LTDC 比较前经高位复制（MSB replication）扩展至 24-bit `RGB888`（如品红像素 **`0xF81F`** → `R5=0x1F→0xFF, G6=0x00→0x00, B5=0x1F→0xFF` → 精确命中 `color_key_rgb888 = 0x00FF00FF`）。

据此得出 **STM32H7 LTDC 唯一精确无漏洞的硬件混合真值表**（在 `stm32h7_ltdc_validate_layer()` 线程态前置校验并由 `ltdc_apply_layer_noreload()` 严格执行）：

| 图层与条件 | 像素格式 | `blend` 模式 | `color_key_enable` | 硬件判定与寄存器映射 |
| --- | --- | --- | --- | --- |
| **Layer 0（主层）** | 任意支持格式 | 仅允许 `PIXEL_ALPHA (0)` | 仅允许 `false` | `BF1=CA, BF2=CA, CACR=0xFF, DCCR=default_bg_rgb888`（含 `XRGB8888` 永不黑屏） |
| **Layer 1（子窗口或全屏）** | `RGB565` / `RGB888` | `PIXEL_ALPHA` | `false` / `true` | **支持**：`BF1=PAxCA, BF2=PAxCA, CACR=0xFF, Alpha0=0` |
| **Layer 1（子窗口或全屏）** | `RGB565` / `RGB888` | `PIXEL_X_CONST` 或 `CONST` | `false` / `true` | **支持**：`BF1=PAxCA, BF2=PAxCA, CACR=opacity, Alpha0=0`（窗口内 `PA=0xFF` 精确等价常量 Alpha，窗口外 `Alpha0=0` 透传，命中色键 `PA=0` 透明！） |
| **Layer 1（子窗口或全屏）** | `ARGB8888` / `ARGB1555` / `ARGB4444` | `PIXEL_ALPHA` | `false` / `true` | **支持**：`BF1=PAxCA, BF2=PAxCA, CACR=0xFF, Alpha0=0` |
| **Layer 1（子窗口或全屏）** | `ARGB8888` / `ARGB1555` / `ARGB4444` | `PIXEL_X_CONST` | `false` / `true` | **支持**：`BF1=PAxCA, BF2=PAxCA, CACR=opacity, Alpha0=0` |
| **Layer 1（全屏 `w==W && h==H`）** | `XRGB8888` 或 `ARGB*` | `CONST_ALPHA`（或 `XRGB8888` + `PIXEL_ALPHA`/`PIXEL_X_CONST`） | `false` | **支持**：`BF1=CA, BF2=CA, CACR=(PIXEL_ALPHA ? 0xFF : opacity), Alpha0=0`（全屏无窗外像素！） |
| **Layer 1（子窗口 `w<W \|\| h<H`）** | `XRGB8888` | 任意 | 任意 | **诚实拒绝 `OS_UNSUPPORTED`**（硅片无 `XRGB` 硬件格式，无法同时窗口内忽略 `X` 字节且窗口外保留 `Alpha0=0`；请改用 `ARGB8888(A=0xFF)` 或 `RGB888`/`RGB565`） |
| **Layer 1（子窗口 `w<W \|\| h<H`）** | `ARGB*` | `CONST_ALPHA` | 任意 | **诚实拒绝 `OS_UNSUPPORTED`**（同上，无法同时忽略像素 `A` 且保留窗外 `Alpha0=0`） |
| **Layer 1（全屏）** | `XRGB8888` 或 `ARGB*` + `CONST_ALPHA` | 见左 | `true` | **诚实拒绝 `OS_UNSUPPORTED`**（色键依赖 `PAxCA`，与忽略像素 Alpha 互斥） |

### 4.4 STM32H743XI 双层 SDRAM 带宽与 LTDC 行 FIFO 缺口物理预算

参考平台：**STM32H743XIH6 Core Board V1.1** — `1024×600`（`WKS70WSV078-WCT`，`TotalW = 1344`, `TotalH = 635`），32-bit `IS42S32800J-7BLI` SDRAM @ `100 MHz`（保守持续读带宽 $B_{\text{bus}} = 260\,\text{MB/s}$，实测连续突发约 `~280 MB/s`；LTDC 总 FIFO 为 **`2 × 512 B = 1024 B`**，其中**每层独立 64 × 64-bit = `512 B`**，`AXI_INI6_READ_QOS = 15`）：
- **主线 `ics-stm32h743xi` 实测自动求解时钟（`Stm32H7Pll3Solver`：`M=8, N=213, R=13`）**：$f_{\text{PCLK}} = 51.202\,\text{MHz}$，$T_{\text{line}} = 26.249\,\mu\text{s}$，$f_{\text{refresh}} = 59.995\,\text{Hz}$（注：若手动配 `M=5, N=144, R=14` → `51.429 MHz` / `60.26 Hz`，行均带宽高约 `+0.44%`，下表括号中列出差异项）。

- **双层重叠加行持续带宽**（仅在叠加层垂直覆盖的 `dst.height` 行内发生，其余行 L1 带宽为 `0`）：
  $$B_{\text{line\_avg}} = \frac{W_0 \cdot \text{bpp}_0 + W_1 \cdot \text{bpp}_1}{T_{\text{line}}}$$
- **水平重叠窗内瞬时峰值与单层 512 B FIFO 缺口吸收校核**（重叠时长 $t_{\text{ov}} = W_1 / f_{\text{PCLK}}$）：
  $$B_{\text{overlap}} = f_{\text{PCLK}} \cdot (\text{bpp}_0 + \text{bpp}_1), \qquad \Delta_{\text{FIFO}} = \max\!\left(0,\; (B_{\text{overlap}} - B_{\text{bus}}) \cdot t_{\text{ov}}\right) < 512\,\text{B}$$

| 双层组合（`1024×600 @ 59.995 Hz`, `51.202 MHz` PCLK） | L1 内存 | 行均持续 $B_{\text{line\_avg}}$（占 260 MB/s） | 重叠瞬峰 $B_{\text{overlap}}$ | 512 B FIFO 缺口 $\Delta_{\text{FIFO}}$ | 工程结论 |
| --- | :---: | :---: | :---: | :---: | --- |
| **L0 `RGB565` (2B) + L1 关闭** | 0 B | 78.0 MB/s (30.0%) | 102.4 MB/s | 0 B | 单层基线（与现状等价） |
| **L0 `RGB888` (3B) + L1 关闭** | 0 B | 117.0 MB/s (45.0%) | 153.6 MB/s | 0 B | 默认主板单层基线（0 额外开销） |
| **L0 `RGB565` + L1 `320×160 ARGB8888` (4B)** | **200 KB** | **126.8 MB/s (48.8%)** *(51.43M: 127.3 / 49.0%)* | 307.2 MB/s (6.25 µs) | **295 B < 512 B** | **极稳 0 Underrun**（推荐 60 FPS ARGB8888 HUD 主力模式！） |
| **L0 `RGB565` + L1 `1024×600 ARGB4444` (2B)** | 1.17 MB | **156.0 MB/s (60.0%)** | **204.8 MB/s** | **0 B** | **极稳 0 Underrun**（全屏 16 级半透明叠加层！） |
| **L0 `RGB888` + L1 `320×160 ARGB4444` (2B)** | **100 KB** | **141.4 MB/s (54.4%)** | **256.0 MB/s** | **0 B** | **极稳 0 Underrun**（24-bit 主层 + 半透明 HUD 最优组合！） |
| **L0 `RGB888` + L1 `256×128 ARGB8888` (4B)** | **128 KB** | **156.0 MB/s (60.0%)** | 358.4 MB/s (5.00 µs) | **492 B < 512 B** | 32-bit SDRAM + QoS=15 下可行（紧贴 FIFO 上限，避免并发重 SDRAM DMA） |
| L0 `RGB888` + L1 `320×160 ARGB8888` (4B) | 200 KB | 165.8 MB/s (63.8%) *(51.43M: 166.5 / 64.1%)* | 358.4 MB/s (6.25 µs) | 615 B (> 512 B 保守) | 边际高危（依赖实测 ~280 MB/s 裕量，并发 DMA2D 易触发 `FUIF`） |
| L0 `RGB888` + L1 `1024×600 ARGB8888` (4B) | 2.34 MB | 273.1 MB/s (105.0%) | 358.4 MB/s (20.0 µs) | 1968 B >> 512 B | **物理不可行（必发 `FUIF` Underrun）** |

> **SDRAM 同 Bank 切行惩罚与片上 AXI SRAM 优化提示**：
> - 上表基于连续突发读估算 $B_{\text{bus}} = 260\,\text{MB/s}$。在真实 SDRAM 中，LTDC 双层交替读取 L0 与 L1 的 64 B 突发请求时，**若 L0 与 L1 帧缓冲恰好落在同一个 SDRAM 内部 Bank（4 Bank 结构）的不同行上**，每次跨层切换都会触发 `PRECHARGE + ACTIVATE`（约 4–5 个 SDCLK 周期开销），可能使双层重叠期有效带宽低于 260 MB/s；
> - 若重负载压测中观察到 `underrun_count > 0`，应用有两种零驱动改动的标准优化路径：① 保持 L0 与 L1 分处不同 SDRAM Bank，或 ② 将 100–200 KB 的小型 L1 HUD 通过 `os_dma_alloc_from_heap("axi_heap", ...)` + `os_display_fb_wrap()` 放入片上 512 KB `AXI_SRAM`（240 MHz AXI 独立带宽，与 FMC SDRAM 100% 并发零竞争！）。
>
> **Host `OSCFG_DISPLAY_BANDWIDTH` 守门策略**：因 Layer 1 默认关闭且运行期尺寸/格式完全由应用决定，`DisplayFamily.ValidateDisplayBandwidth()` 继续按主层带宽校验（`75%` 告警 / `90%` 阻断），绝不误将 `ics-stm32h743xi` 判为 `2×` 报错；若运行期超配发生瞬时拥堵，`LTDC_ER_IRQn` 帧级限流 `FUIF` 准确计入 `underrun_count` 与 `OS_DISPLAY_EV_UNDERRUN` 供诊断观测。

---

## 5. Host C# 设备树（DSL v3）与代码生成变更

### 5.1 `DisplayFamily.cs`（芯片无关族层）

- `DisplayFamily` 新增常量 `public const byte MaxLayersAbi = 32;`（与 C 侧 `OS_DISPLAY_MAX_LAYERS_ABI` 一一对应）；
- `IDisplayNode` 新增：`byte MaxLayers { get; }`；
- `DisplayNodeBase` 新增：`public virtual byte MaxLayers { get; init; } = 1;`；
- `DisplayNodeBase.Validate(ValidationContext ctx)` 增加两条编译期校验（`OSCFG_VALUE_RANGE`）：
  1. `MaxLayers is < 1 or > DisplayFamily.MaxLayersAbi` → 报错 `"Display '{Name}' MaxLayers ({MaxLayers}) must be within [1..{DisplayFamily.MaxLayersAbi}]."`；
  2. `!UsesHardwareScanout && MaxLayers > 1` → 报错 `"Non-scanout display '{Name}' does not support MaxLayers > 1 (got {MaxLayers})."`；
- `DisplayFamily.DescribeDevice()`：当 `disp.MaxLayers > 1` 时追加 `, {disp.MaxLayers} layers`（单层设备描述零变更）；
- **`os_display_family_config_t` 保持零改动**（`max_layers` 属控制器硬件真相，由后端 `HwConfig` 携带并发布至 `backend->info.max_layers`）。

### 5.2 `Ltdc.cs`、`stm32h7_ltdc.h` 与 `board.cs`

1. **`modules/ST/soc/stm32/h7/host/Ltdc.cs`**：
   - 新增常量 `public const byte HardwareMaxLayers = 2;`；
   - 覆写 `public override byte MaxLayers { get; init; } = HardwareMaxLayers;`（默认 `2`）；
   - `Ltdc.Validate(ctx)` 仅校验 `MaxLayers > HardwareMaxLayers` → `OSCFG_VALUE_RANGE`（`MaxLayers < 1` 已由 `base.Validate(ctx)` 统一报错，避免 `MaxLayers = 0` 时发出重复错误！）；
   - 静态 `LtdcDriverConfigSchema` 末尾追加 `new CField("max_layers", new CInt(HardwareMaxLayers, CIntKind.U8))`（使用 `static` 常量，非实例属性！）；实例 `HwConfig` 末尾追加 `new CField("max_layers", new CInt(MaxLayers, CIntKind.U8))`；
2. **`modules/ST/soc/stm32/h7/native/include/stm32h7_ltdc.h`**：
   - `struct stm32h7_ltdc_driver_config` 末尾追加 `uint8_t max_layers;`（利用结构体尾对齐 3 B 空洞，**`sizeof` 保持不变**！）；
   - `stm32h7_ltdc.c` 的 `validate_hw_config(cfg)` 强制核验 `cfg->max_layers >= 1u && cfg->max_layers <= MAX_LAYER`（Gate 6 不可信 DTB 防护），`stm32h7_ltdc_probe()` 据此发布 `info.max_layers = cfg->max_layers` 及 `OS_DISPLAY_CAP_OVERLAY | OS_DISPLAY_CAP_COLOR_KEY`；
3. **`modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs`**：
   - **0 行必须修改**（自动继承 `MaxLayers = 2`）；若某衍生板需封顶为单层，仅需一行声明：
     ```csharp
     new Ltdc("lcd0", H743.LTDC) { Panel = ..., Pins = ..., Backlight = ..., MaxLayers = 1 }
     ```
4. **CSConfig 配置项**：**0 个新增 `CONFIG_*` 宏**（严格遵守铁律 #6，全由 `board.dtb` `max_layers` 与启动期元数据推导）。

---

## 6. 结构体 `sizeof`、内存占用与栈帧预算审计

### 6.1 全量结构体尺寸对照表（ILP32 ARMv7-M vs LP64/LLP64 Host）

| 结构体 | 所在头文件 / 文件 | ILP32 (`arm-none-eabi`) | LP64 / LLP64 (`x86_64`) | 变化与说明 |
| --- | --- | :---: | :---: | --- |
| `os_display_layer_cfg` | `<nuttx/typed/display.h>` | **32 B** | **40 B** | 新增公开参数（零内部填充空洞） |
| `os_display_state` | `<nuttx/typed/display.h>` | **48 B** | **48 B** | 新增 `active_layers_mask` 填补对齐空洞（**+0 B** on ARMv7-M / x86_64；注：仅 4B `uint64_t` 对齐的 i386 SysV ABI 由 44 B 增至 48 B） |
| `os_display_layer_hw` | `<nuttx/typed/backend/display.h>` | **28 B** | **40 B** | 新增后端只读视图（零内部填充空洞） |
| `os_display_layer_slot` | `<nuttx/typed/backend/display_storage.h>` | **56 B** | **72 B** | 内部单槽快照（含 32/40 B `os_surface`） |
| `os_display_layer_state` | `<nuttx/typed/backend/display_storage.h>` | **224 B** | **288 B** | `front + pending + queued + stage`（按 `max_layers` 启动期分配；大小整除 `_Alignof(os_display_layer_hw)`） |
| `os_display_dev` | `<nuttx/typed/backend/display_storage.h>` | **~384 B** | **~448 B** | 移除 3 个内联槽改为 2 个指针，**`.bss` 净减 ~96 B** |
| `stm32h7_ltdc_driver_config` | `<arch/chip/stm32h7_ltdc.h>` | **40 B** | N/A | 追加 `uint8_t max_layers` 填入尾部空洞（**+0 B**） |
| `stm32h7_ltdc_state` | `stm32h7_ltdc.c` | **~272 B** (`<= 288 B`) | N/A | `bool layer_enabled` 改为 `uint8_t layer_enabled_mask`（**+0 B**，`opaque[288]` 零扩展） |
| `LTDC_LayerCfgTypeDef` | `stm32h7xx_hal_ltdc.h` | **52 B** | N/A | `ltdc_apply_layer_noreload` 局部聚合，远小于 128 B 栈红线 |

> **启动期元数据总分配**（每显示设备 1 次合并 `os_typed_zalloc`，热路径 0 分配）：单层 SPI LCD = **`252 B`**（ILP32），双层 STM32H7 LTDC = **`504 B`**（ILP32）。

### 6.2 关键函数栈帧预算（`cpp-no-large-stack-temporaries`）

| 函数 | 可达执行上下文 | 局部聚合最大尺寸 | 预计栈帧（`-Og` / `-O2`） | 验收红线 |
| --- | --- | :---: | :---: | :---: |
| `os_display_commit()` | 应用任务线程（NSH/HMI ≥ 4 KB 栈） | 标量 + 指针（无 `slot` 局部！） | ~96–144 B | `< 512 B` |
| `os_display_present()` | 应用任务线程 | `os_display_layer_cfg` (32 B) | ~64–96 B | `< 256 B` |
| `os_display_set_power()` | 应用任务线程 | 标量（预装快照走 `layers[i].stage`） | ~80–128 B | `< 512 B` |
| `ltdc_apply_layer_noreload()` | 线程态或 `LTDC_IRQn` ISR（持 `st->lock`） | `LTDC_LayerCfgTypeDef` (**52 B**) | ~96–128 B | `< 256 B` |
| `stm32h7_ltdc_submit_layers()` | 线程态或 `LTDC_IRQn` ISR | 标量 + 调用 `ltdc_apply_layer_noreload` | ~144–192 B | `< 384 B` |
| `stm32h7_ltdc_isr()` | `LTDC_IRQn` 硬件中断栈 | 标量 + `on_reload_done` → `submit_layers` | ~224–320 B | `< 512 B` |

> 固件构建完成后必须附 `-fstack-usage` `.su` 核查，确认全部新增/改动函数栈帧 `< 512 B`（远低于 `1024 B` 警戒线）。

---

## 7. 验证矩阵与正交工作包（`OVL-WP1..3`）

### 7.1 Host 自动化测试矩阵

#### A. Host Clang ASan 单元测试（`nuttx/drivers/typed/tests/test_display_family.c`，新增 13 项覆盖）
1. **单层拒收（`max_layers == 1`）**：验证 `info.caps` 不含 `OVERLAY`/`COLOR_KEY`，对 `layer_index = 1` 调用 `os_display_commit()` 返回 `OS_UNSUPPORTED`；验证 `max_layers == 0` 或 `max_layers > OS_DISPLAY_MAX_LAYERS_ABI`（33）在 `register_device()` 被拒返回 `OS_CONFIG_CONFLICT`；
2. **默认零开销启停**：`open` / `set_power(ON)` 仅启用 L0 时，`active_layers_mask == 0x1u`，L1 从未提交给后端；
3. **原子双层 `SYNC` 提交**：单次 `os_display_commit([L0, L1], 2, SYNC)` 仅触发 1 次 `submit_layers(count=2)`，重载完成后 `active_layers_mask == 0x3u`、`frame_count += 1`，且 L0/L1 两块表面均自动完成双行带 D-Cache Clean（`HW_DIRTY` 表面执行 0 B Clean）；
4. **仅更新 L1（移动/改尺寸/改格式/渐变 `opacity`/开闭色键）**：L0 保持连续扫描不动，L1 可跨帧切换 `ARGB8888 → ARGB4444 → RGB565` 且不触发 L0 锁存冲突；
5. **安全关闭 L1 与 `fb_in_use()` 防 UAF**：`ASYNC` 提交 `L1 = NULL` 后、重载完成前，`os_display_fb_in_use(disp, &ov_fb) == true`、`active_layers_mask == 0x3u` 且 `os_display_fb_free()` 返 `OS_BUSY`；重载完成后立即变 `false`、`active_layers_mask == 0x1u`、`fb_free()` 返 `OS_OK`；
6. **`ASYNC` 跨层合并与丢帧覆盖**：`pending_active == true` 期间依次 `ASYNC` 提交 L0、再提交 L1、再覆写 L1（`present_drops == 1`），被覆写的旧 L1 表面立刻 `fb_in_use == false`；重载完成 ISR 一次性将合并后的 `[L0, L1]` 以单次 `submit_layers(2)` 原子下发；
7. **双层共享同一表面保护与同批去重 D-Cache Clean**：
   - 同一 `os_surface *s` 同时挂 L0 和 L1，关闭 L1 后因 L0 仍持有，`fb_in_use` 仍为 `true`；
   - 同批 `[L0=s (dirty=[0..10)), L1=s (dirty=[50..60))]`（不相交脏矩形）及 `[L0=s (partial), L1=s (full)]` 场景下，验证 `os_surface_clean_cpu_band()` 对共享指针合并执行 **1 次完整 `C` 带 Clean**，绝不漏刷第二层区域；
8. **关机态预装双层与消隐失败回滚**：`power == OFF` 预装 L0 + L1，`set_power(ON)` 一次性传入 `start_scanout(count=2)`；模拟消隐等待超时后确认安全停扫且预装完整恢复；另验证仅预装/开启 L1 时 `STANDBY -> ON` 正确恢复背光；
9. **`power(OFF)` / `close(deadline)` / 总线故障全层排空**：L0+L1 同时活跃时执行 `set_power(OFF)`、`close()` 或注入总线错误，确认全部槽位清零、所有 L0/L1 缓冲均可安全 `fb_free()`；
10. **后端 `validate_layer()` 前置拦截与重注册防重入**：Mock 后端对子窗口 `XRGB8888` 返回 `OS_UNSUPPORTED`，确认 `ASYNC` 模式下同步报错、零 D-Cache 浪费、零 `queued` 污染；验证会话打开期间重复调用 `os_display_register_device()` 返回 `OS_BUSY`；
11. **参数负例全覆盖**：`layer_count == 0`、重复 `layer_index`、越界 `layer_index >= max_layers`、越界 `dst`、半零 `dst`、尺寸不匹配、L0 `surface == NULL`、L0 非零 `dst.x`、非直扫 `ASYNC`、非法 `dirty_rects`、越界 `color_key_rgb888`、`gfx2d_alloc` 表面越权提交；
12. **ISR 晋升失败清理**：Mock 后端在 ISR 晋升 `queued -> pending` 时让 `submit_layers` 返回失败，验证 `pending_active == false`、`layers[i].pending` 全部清空且 `tx_error_count == 1`；
13. **既有全部单层测试 100% 回归通过**（ASan + UBSan 零告警、零泄漏）。

#### B. Host C# CSConfig 校验测试（`DisplayFamilyChecks.cs` & `H743SocAndPll3Checks.cs`）
- `DisplayNodeBase.MaxLayers` 默认 `1`；非硬件直扫节点 `MaxLayers = 2` 触发 `OSCFG_VALUE_RANGE`；`MaxLayers = 0` 或 `MaxLayers = 33` 触发 `OSCFG_VALUE_RANGE`；
- `Ltdc.MaxLayers` 默认 `2`、`HwConfig` 正确编码 `max_layers = 2`；支持板级显式 `MaxLayers = 1`；`MaxLayers = 3` 触发单条 `OSCFG_VALUE_RANGE`，`MaxLayers = 0` 触发且仅触发 1 条 `OSCFG_VALUE_RANGE`（无重复报错）；
- 验证主板（`MaxLayers = 2`）与衍生板（`MaxLayers = 1`）共享完全一致的 `firmware-fingerprint`（Gate 1 单固件多板不变性！）。

### 7.2 真实硬件板测方案（STM32H743XIH6 Core Board V1.1 + 7" `WKS70WSV078-WCT`）

在 `apps/testing/typed_display_test/typed_display_test_main.c` 中新增 **`display_test overlay [frames] [async] [rgb888] [ckey]`**：
1. **默认模式（`RGB565` L0 + `320×160 ARGB8888` L1，200 KB HUD）**：
   - L0 渲染平滑滚动彩色条纹背景，L1 渲染带透明切角、半透明毛玻璃背景与实时进度条的 `320×160 ARGB8888` HUD；
   - 每帧以单次 `os_display_commit(g_disp, batch, 2u, mode, dl)` 原子推进 L0 滚动 + L1 平滑弹跳轨迹 + `opacity`（`64..255`）呼吸渐变；
   - 压测 180–600 帧（3–10 秒 @ 60 Hz），结束时运行期关闭 L1 并校验 `os_display_fb_in_use == false`、`active_layers_mask == 0x1u`、当场释放 L1 缓冲而 L0 不断扫；
   - 退出清理路径严格执行 `os_display_set_power(g_disp, OS_DISPLAY_POWER_OFF, dl)` → 释放全部 L0/L1 帧缓冲 → `os_display_close()` → `release_owned_sdram_heap()`（复用既有 `cmd_flip` 零泄漏清理纪律）；
   - **硬通过标准**：实测 **~60.0 FPS**、**`underrun == 0`**、**`tx_err == 0`**、**`drops == 0`（SYNC）**、肉眼无撕裂、HUD 窗口外 100% 清晰无黑边！
2. **`rgb888` 模式（默认 24-bit `RGB888` L0 + `320×160 ARGB4444` L1，100 KB HUD）**：验证 24-bit 主层叠加 16-bit 4-bit Alpha HUD 稳定 60 FPS、`underrun == 0`；
3. **`ckey` 模式（`RGB565` L1 写入 `0xF81F` 品红背景 + `color_key_enable = true, color_key_rgb888 = 0x00FF00FF`）**：验证 `RGB565` MSB 扩展色键与 `HAL_LTDC_ConfigColorKeying_NoReload` + 整寄存器 `WRITE_REG(LxCR, LTDC_LxCR_LEN | LTDC_LxCR_COLKEN)` 真机镂空叠加效果；
4. **`display_test info`**：确认输出 `Capabilities: HW_SCANOUT|VSYNC|DIRTY_RECT|BACKLIGHT|BL_DIMMING|OVERLAY|COLOR_KEY`、`Formats` 含 `ARGB1555|ARGB4444`、`max_layers=2` 及 `active_layers=0x...`。

### 7.3 正交工作包拆分（`OVL-WP1..3`，零文件重叠）

| 工作包 | 职责与严格文件边界 | 依赖 | 核心验收门槛 |
| --- | --- | --- | --- |
| **`OVL-WP1`**：内核显示多层框架 & Host 族模型 | `nuttx/include/nuttx/typed/display.h`<br>`nuttx/include/nuttx/typed/backend/display.h`<br>`nuttx/include/nuttx/typed/backend/display_storage.h`<br>`nuttx/drivers/typed/display/display_internal.h`<br>`nuttx/drivers/typed/display/display_{core,commit,fb}.c`<br>`nuttx/drivers/typed/tests/test_display_family.c`<br>`nuttx/tools/CSConfig/Hosts/NuttX/Families/DisplayFamily.cs`<br>`nuttx/tools/CSConfig/Tests/DisplayFamilyChecks.cs` | 无（Gate A 批准后启动） | Host Clang ASan `test_display_family`（既有 + 13 项新增）100% 全绿；`DisplayFamilyChecks.cs` 全绿；`sim:nsh` 零警告通过 |
| **`OVL-WP2`**：STM32H7 LTDC 双层 HAL 后端 & Host `Ltdc.cs` | `modules/ST/soc/stm32/h7/host/Ltdc.cs`<br>`modules/ST/soc/stm32/h7/native/include/stm32h7_ltdc.h`<br>`modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_ltdc.c`<br>`modules/ST/soc/stm32/h7/host/tools/H743SocAndPll3Checks.cs` | `OVL-WP1` 头文件契约锁定 | `H743SocAndPll3Checks.cs` 全绿；`ics-stm32h743xi` 与 `ics-stm32h723zg` 零警告编通；`-fstack-usage` 全部改动函数 `< 512 B`；零无故裸寄存器 |
| **`OVL-WP3`**：真板 `display_test overlay` 演示、文档/索引同步与实机验收 | `apps/testing/typed_display_test/typed_display_test_main.c`<br>`nuttx/Documentation/design/typed-driver-framework/designs/display-ltdc.md`（§4.1 状态指针同步）<br>`nuttx/Documentation/design/typed-driver-framework/API-INDEX.md`（同步公开新符号并通过 `check_typed_doc_symbols.py`） | `OVL-WP1` + `OVL-WP2` | `ics-stm32h743xi` 实机 `display_test overlay`（默认 / `async` / `rgb888` / `ckey`）60 FPS `underrun=0` / `tx_err=0`；全量主机测试 + `check_typed_doc_symbols.py` 全绿 + Gate B 双重独立代码美学复审 `>= 9.5/10 APPROVE` |
