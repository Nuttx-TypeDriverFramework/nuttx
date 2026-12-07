# 强类型硬件 JPEG 编解码外设族（`OS_FAMILY_JPEG`）与 STM32H743 `JPGDEC` + `MDMA` 设计规范

> **文档状态**：**DESIGN DRAFT v2（已闭环 Gate A Round 1 双重独立审计全部 8 项 P0、8 项 P1、7 项 P2、5 项 P3 意见，待双重独立复审签收）**  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-1..17 & ADR-005 全可缓存内存 + 内核全托管 DMA）、[designs/gfx2d.md](gfx2d.md)（`OS_FAMILY_GFX2D = 18u` 与零耦合共享像素表面 `<nuttx/typed/surface.h>`）、[designs/display-ltdc.md](display-ltdc.md)（`OS_FAMILY_DISPLAY = 17u`）、[designs/memory-manager.md](memory-manager.md)（双表正交 + 多域独立堆）  
> **锁定核心标识**：**`OS_FAMILY_JPEG = 19u`**、错误域 **`OS_DOMAIN_JPEG = 21u`**（`OS_FAMILY_INPUT = 20u` / `OS_DOMAIN_INPUT = 22u` 预留予并行 Input/Touch 规范，零冲突）、STM32H7 总线主控 **`STM32H7_MDMA_MASTER_ID = 5u`**（既有 `PartSelection.MdmaMasterId`）、启动层级 **`OS_INIT_LEVEL_BUS = 30u`**、逆序卸载秩 **`TeardownOrder = 46`**（追加于 `Gfx2dFamily = 45` 之后）  
> **核心原则**：**100% 复用共享 `<nuttx/typed/surface.h>` 与双行带自动写域缓存状态机（解码/编码与 `display` / `gfx2d` 零冗余 Cache 同步、绝对零交叉 `#ifdef` 耦合）、零 `void*` 强类型同步 C API、纯 C 无锁 ISR 安全 SOF0/SOF2/SOS/DQT/DHT/DRI/APP0/APP14 头探测、硬件 `JPGDEC`+`MDMA` 与整数定点 BT.601 MCU↔RGB 双缓冲 Ping-Pong 流水并行、全可缓存 AXI SRAM 零 Non-Cacheable MPU 专区（逐槽 `slot_skip_post_inv[2]` / `slot_cpu_dirty[2]` D-Cache 状态机与 `HAL_JPEG_Abort` 零中断风暴闭环）、100% ST 官方 `HAL_JPEG_*` + `HAL_MDMA_*`（零裸寄存器写入）、STM32H723 零开销编译期剔除**。

---

## 0. Gate A Round 1 → v2 审计闭环矩阵

| 审计编号 | 级别 | Round 1 发现根因 | v2 闭环落位 |
| --- | :---: | --- | --- |
| `A1-P0-1` | **P0** | `RGB→YCbCr` 未 `clamp_u8` 导致纯红/纯蓝 `256→0` 回绕；`G` 通道负有符号右移 UB；16/24/32-bpp 端序未显式规定 | §4.4：三通道均 `clamp_u8`，`Cb` 精确 `-11058/-21710` 系数（全灰精确 `128`），`G` 偏置 `+(256<<16)` 转无符号右移，强制字节级显式端序读写 |
| `A1-P0-2` | **P0** | `clip_to_dst=true` 解码更大图时 `copy_w - mcu_x*mcu_w` 无符号下溢导致 OOB 越界写 | §4.4：按整图 `img_mcu_cols/rows` 步进，先判 `if (px_x >= copy_w \|\| px_y >= copy_h) continue;`，入口 `uint32_t` 校验 `dst_x < dst->width && dst_y < dst->height` |
| `A1-P0-3` | **P0** | `os_jpeg_encode` 调 `map_cpu_ro()` 破坏与 `DIRECT_RGB`/`gfx2d` 的 `_map_state==RO` 语义对等、并发读 `wrap_ro()` 竞态、对裁剪 `MIXED` 过度失效 | §3.3 & §4.2：`MCU_YCBCR` 编码拒 `_map_state == RW`，获 `hw_owner` 后直调 `os_surface_sync_for_cpu_read(src, y0, y1, OS_DOMAIN_JPEG)` |
| `A1-P0-4` | **P0** | 后端黏滞 `cancel_req` 存在丢 abort / 毒化下一作业窗口；`abort_hw()` 调用归属不清 | §4.1 & §4.2：新增 `os_jpeg_backend_is_cancelled()` 读 `d->job_cancel_req`，`signal_abort()` 仅 post 信号量无黏滞态；`jpeg.c` 单一拥有幂等 `abort_hw()`，硬件停机后才解映射/释放 `hw_owner` |
| `A2-P0-1` | **P0** | 输出暂停期间 `EOCF` 触发导致 `JPEG_DMA_EndProcess` 重复交付 12 KB 槽且 ISR 误失效 CPU 持有槽 | §5.3 陷阱 1：引入 `int8_t active_out_slot`（暂停时置 `-1` 且 `ConfigOutputBuffer(NULL, 0)`），忽略 `OutDataLength == 0`，`stm32h7_jpeg_isr` 仅在 `active_out_slot >= 0` 时预失效 |
| `A2-P0-2` | **P0** | `JPEG_DMA_PollResidualData` 3 条次槽 CPU 写路径缺失效跳过标记导致 post-DMA Invalidate 抹除尾字节 | §5.3 陷阱 1：逐槽 `slot_skip_post_inv[2]` + `slot_cpu_dirty[2]` 状态机，凡 `ENDING_DMA` 交付恒双置位，槽回收/帧末/中止执行 `CLEAN_INVALIDATE` |
| `A2-P0-3` | **P0** | `HAL_JPEG_Abort()` 先清 `Context` 后关中断导致电平触发 `JPEG_IRQn` 无限中断风暴活锁 | §5.3 陷阱 2：`abort_hw()` 调用 `HAL_JPEG_Abort()` 前先关 `JPEG_IRQn`、屏蔽 `JPEG_IT_EOC\|HPD` 与双 MDMA 通道 IT + `__DSB()` |
| `A2-P0-4` | **P0** | `JPEG_IRQn` 与 `MDMA_IRQn` 不同抢占优先级互相抢占引发永久挂起或漏 Invalidate | §5.2 & §6.2：合并为单一 `NvicPriority`，`stm32h7_mdma_claim()` 强校共享 `MDMA_IRQn` 优先级一致（不等返 `OS_CONFIG_CONFLICT`） |
| `A1-P1-1` | **P1** | `jpeg_parse.c` 缺 `SOS` 完整校验、`Ns==components` 单扫描检查、16-bit DQT、`0xFF 0x00` 拒绝与 LP64 `size_t sos_offset` | §4.1 & §4.3：补全 `SOS`/`DQT`/`DHT`/`DRI`/`SOF` 全校验、单扫描交错强制检查、溢出安全 `seg_len <= src_len - pos`、`size_t sos_offset` |
| `A1-P1-2` | **P1** | `DIRECT_RGB` 缺 `sos_offset/chroma/inject_dht`、`src_align_bytes`、`CAP_SUBRECT_CLIP`、入参/排队后重检及 `master_id` 规则 | §3.2、§3.3 & §4.1：补全 `os_jpeg_decode_rgb_req`、`src_align_bytes`（保持 `24 B`）、`OS_JPEG_CAP_SUBRECT_CLIP`、精确 `OS_DOMAIN_JPEG` 校验与 `master_id` 契约 |
| `A1-P1-3` | **P1** | `backend/jpeg.h` 缺注册/复位 API、规范 MCU 字节序契约及 H743 `max_width/height` | §4.1、§4.4 & §5.1：补齐 `os_jpeg_register_device/family_reset`、MCU 平面 8×8 字节布局表及 H743 `65535×65535` + `uint64_t` 运算 |
| `A1-P1-4` | **P1** | 漏更 `Gfx2dFamilyChecks.cs:34`、误列 `lsdev_main.c`、错写 `H723.JPEG` C# 编译报错、`Resources.cs` 重复 `MDMAPeripheral` 及 `Jpeg.cs`/`JpegFamily.cs` 细节 | §6 & §8.3：全部对齐实仓；更正为 Host 加载期 `OSCFG_TOPOLOGY` 校验；移除 `Resources.cs:473-477` 存根；补全 `Part.MDMA` / `GetHashCode()` / `GetOrRebuild` / `storageBytes` / `Part.CacheLineBytes` |
| `A2-P1-1` | **P1** | `HAL_JPEG_Abort` 读旧 `ErrorCode` 误判故障、`HAL_MDMA_STATE_ABORT` 永久锁死句柄、启动半失败遗留运行通道 | §5.3 陷阱 2：`abort_hw()` 先清 `ErrorCode = NONE`，对非 `READY` MDMA 通道调 `HAL_MDMA_Init()` 复位；`Decode/Encode_DMA != HAL_OK` 必走 `abort_hw()` |
| `A2-P1-2` / `A1-P1-5` | **P1** | 编码尾零填充跨 4 KB 块边界裁切失败或误报 `OUTPUT_TOO_SMALL` | §5.3 陷阱 5：`uint8_t pad_overflow[3]` + `pad_overflow_len` 3 字节弹性尾窗，EOC 后跨 `(dst \|\| pad_overflow)` 末 ≤5 字节精确裁齐 `0xFF 0xD9` |
| `A2-P1-3` | **P1** | `up_irq_save()` 内缺重检状态；`HAL_JPEG_DeInit()` 后未在每次 `session_open()` 重新注册 6 回调 | §5.3 陷阱 3：`up_irq_save()` 内强制重检 `!done && !error && !cancelled && paused`；每次 `session_open()` 先 `HAL_JPEG_Init()` 再注册全部 6 回调 |
| `A1-P2-1..4`, `A2-P2-1..3`, `A1-P3-1..2`, `A2-P3-1..3` | **P2/P3** | MDMA 突发 `8BEATS`、删 `tail_buf[64]` 复用 `bs_buf[0]`、`InfoReadyCallback` 核对、故障 MDMA 脉冲复位、`probe` ISR/faulted 语义、`src_rect` 部分为零与 `*out_len=0`、`WRITE_DISCARD` 细分、`APP14` Adobe RGB、`os_jpeg` 边界关键字、去冗余 `resolve(CPU,WRITE)`、编码数据流、`812 B` 栈精确值 | 全部逐条并入 §3.2、§3.3、§4.3、§5.3、§5.4、§5.5、§7、§8.3 |

---

## 1. 产品定位、正交架构边界与第一性原理落位

### 1.1 职责边界：什么属于 / 什么绝不属于 `OS_FAMILY_JPEG`

遵循“高内聚、绝对正交、零兼容性包袱（Delete-First）”原则，`OS_FAMILY_JPEG` 严格定位于**硬件加速静态图像 / MJPEG 帧的 Baseline DCT JPEG 编解码（SOF0 单扫描交错解码 + 编码）及纯 C 无锁头解析**，与显示扫描输出、2D 光栅合成和容器封装彻底正交：

| 关注点 | 归属决策 | 架构理由 |
| --- | --- | --- |
| **JPEG 头探测（`os_jpeg_probe`）、硬件解码直出 `os_surface`（`os_jpeg_decode`）、`os_surface` 直编 JPEG（`os_jpeg_encode`）、多会话 FIFO 串行仲裁、跨任务/ISR `abort` 与超时恢复** | **属于 `OS_FAMILY_JPEG = 19u`** | 覆盖嵌入式硬件 JPEG 编解码器（STM32H7 `JPGDEC`、ESP32-P4 `JPEG`、NXP i.MX RT `JPEG`、Renesas `JCU`、Host Mock）的最小正交代数契约；支持有屏板直出 LCD 帧缓冲与无屏板离线图像编解码。 |
| **像素格式枚举、`os_rect`、`os_surface` 描述符与双行带自动写域缓存状态机** | **直接复用共享契约 `<nuttx/typed/surface.h>`** | `display`、`gfx2d`、`jpeg` 共享同一 32 B 值对象；解码写入 `display` SDRAM 帧缓冲后直接 `os_display_present()`，编码读取 `gfx2d` 渲染后的离屏表面前自动失效重叠 `HW_DIRTY` 行带，全程 0 强转、0 手工 Cache 标志、0 跨族 `#ifdef`。 |
| **2D 缩放 / 旋转 / Alpha 合成 / 屏扫描输出** | **不属于**（`OS_FAMILY_GFX2D = 18u` / `OS_FAMILY_DISPLAY = 17u`） | 绝不在 `stm32h7_jpeg.c` 中跨界操作 `DMA2D` 或 `LTDC` 寄存器，彻底杜绝与 UI 线程并发使用 `GFX2D` 时的总线/中断争用或死锁。 |
| **PNG / WebP / H.264 / AVI / MP4 容器解复用、文件系统读写与网络流拉取** | **不属于**（应用 / 媒体框架 / POSIX VFS） | 内核驱动聚焦确定性、零堆热路径、带截止时间的同步编解码原语；文件 I/O 由应用经标准 POSIX `open/read/write` 完成。 |
| **软件 Progressive（SOF2）或多扫描非交错回退解码器** | **不属于内核驱动** | 硬件不支持 Progressive（SOF2）或非交错多扫描时，`os_jpeg_probe()` 诚实上报 `hw_decodable = false`，`os_jpeg_decode()` 快速返回 `OS_UNSUPPORTED`（`OS_JPEG_ERR_PROGRESSIVE` / `OS_JPEG_ERR_UNSUPPORTED_SOF`），绝不将几十 KB 软件解码库塞入内核。 |

### 1.2 总体分层架构

```mermaid
flowchart TB
  subgraph App["应用与图形栈（100% 芯片无关，零 void*，零手工 Cache 标志）"]
    CApp["C 应用 / typed_jpeg_test / MJPEG 播放器\n(OS_ALIAS_JPEG -> os_jpeg_open -> probe / decode / encode)"]
    UI["LVGL / Avalonia / Skia\n(解码直入 os_display_fb / 截屏直编 JPEG)"]
  end

  subgraph Shared["零依赖共享像素表面契约 (<nuttx/typed/surface.h>, core/surface.c)"]
    SURF["os_surface (32 B 32-bit / 40 B 64-bit)\n双行带自动写域状态机: map_cpu / map_cpu_rect / sync_for_cpu_read / prepare_hw_write"]
  end

  subgraph Families["绝对正交的外设族（零相互 #include / #ifdef）"]
    DISP["OS_FAMILY_DISPLAY = 17u\n(LTDC 扫描输出)"]
    GFX["OS_FAMILY_GFX2D = 18u\n(DMA2D 2D 合成)"]
    JPEG["OS_FAMILY_JPEG = 19u (<nuttx/typed/jpeg.h>)\n• jpeg_parse.c: 纯 C 无锁 ISR 安全 SOF/SOS/DQT/DHT/DRI/APP 解析\n• jpeg_ycbcr.c: 跨 ISA 整数 BT.601 MCU <-> RGB 转换器\n• jpeg.c: 共享多会话 FIFO 仲裁 / 单一 abort_hw 所有权 / surface 域维护"]
  end

  subgraph Backends["异构 JPEG 后端（双模零 void* os_jpeg_backend_ops）"]
    H7["STM32H743 JPGDEC 驱动 (Stage 30, MCU_YCBCR 模式)\n100% HAL_JPEG_* + HAL_MDMA_* (零裸寄存器)\n共享 stm32h7_mdma (MDMA_IRQn=122) · DTB 32 KB AXI Ping-Pong\nMJPEG Annex K 自动补 DHT · H723 零开销剔除"]
    DIRECT["未来直出光栅 RGB 后端 (DIRECT_RGB 模式)\nESP32-P4 JPEG / Renesas JCU / NXP JPEG"]
    MOCK["Host Software Mock (Clang ASan 单元测试)\n同时覆盖 MCU_YCBCR 与 DIRECT_RGB 双路径"]
  end

  CApp --> JPEG
  UI --> JPEG
  UI --> DISP
  UI --> GFX
  JPEG --> SURF
  DISP --> SURF
  GFX --> SURF
  JPEG --> H7
  JPEG -.-> DIRECT
  JPEG -.-> MOCK
```

### 1.3 七条架构美学铁律与六条资源树/CSConfig 铁律落位核对

| 铁律 | 本设计中的强制落位措施 |
| --- | --- |
| **第一性原理 & 纯声明式真相** | `ics-stm32h743xi/board.cs` 仅需 **1 行** `new Jpeg("jpeg0", H743.JPEG)`；0 GPIO 引脚、无独立核时钟 MUX（固定直连 `HCLK3 = 240 MHz`，`hal_periph_clk = 0UL`）；`Part.MDMA.Channel0` / `Channel1`、`JPEG_IRQn = 121`、`MDMA_IRQn = 122`（单一共享 `NvicPriority`）、`STM32H7_MDMA_MASTER_ID = 5u` 及 `32 KB` AXI SRAM Ping-Pong 缓冲全部由芯片模型与 `Jpeg` 节点自动推导，支持按需覆盖 `InMdma` / `OutMdma`。 |
| **零防呆标志（Zero Footgun Flags）** | 拒绝任何 `NO_CACHE_SYNC` / `ALPHA_VALUE` 零初始化陷阱标志：① JPEG 不含 Alpha，写向含 Alpha 表面恒填不透明（`0xFF`/`1`/`0xF`）；② `os_jpeg_decode_opts` 与 `os_jpeg_encode_opts` 零初始化即安全默认（`dst_x=0, dst_y=0, clip=false`；`chroma=4:2:0, quality=85, full src_rect`）；③ `os_surface` 自动追踪 `CPU_DIRTY` / `HW_DIRTY` / `MIXED`。 |
| **绝对正交分层、零实现泄露** | `jpeg.c` 与 `display.c` / `gfx2d.c` **零相互依赖**；`boot.c`、`dtb_decode.c` 与 `NuttXFamilyRegistry.cs` **0 行改动**（通过 `family.cmake` 与 `IFamilyPackage` 反射自动发现）；公开头 `<nuttx/typed/jpeg.h>` 零 `void*`、零 STM32/MDMA/MCU 硬件细节；`nuttx/drivers/typed/CMakeLists.txt` 同步纳入 `CONFIG_OS_JPEG` 触发 `core/surface.c` 编译，无屏无 2D 板同样独立工作。 |
| **Delete-First & 零拷贝粘贴** | 单一 `jpeg_ycbcr.c` 在族层提供可移植整数 BT.601 MCU↔RGB 转换，芯片驱动不重复造像素格式转换轮子；`CommonJpeg` 路由定义于 `Stm32H7BaseRoutes.cs` 供全系列含 `JPGDEC` 型号复用；`Resources.cs` 旧空壳 `MDMAPeripheral` 直接删除并统一收敛；`H723` 不存在 `Device.JPEG`，编译期零代码生成。 |
| **优先官方 HAL，零裸寄存器** | `stm32h7_jpeg.c` **100% 使用 ST 官方 `HAL_JPEG_*`、`__HAL_JPEG_*`、`HAL_MDMA_*`、`__HAL_MDMA_*` 与既有加锁 `stm32h7_ll_bus_clock_control()`**，零手写 `WRITE_REG` / 裸位域操作；启用 `USE_HAL_JPEG_REGISTER_CALLBACKS = 1U`（仅在 `CONFIG_STM32H7_JPEG` 时生效），100% 多实例安全且无弱符号冲突。 |
| **架构优雅优先于极致省字节** | DTB `StorageRequest` 分配对称的 `2 × 12,288 B` MCU Ping-Pong + `2 × 4,096 B` Bitstream Ping-Pong（合计 `32 KB` AXI SRAM，单槽 `12 KB` 完整命中 16 KB L1 D-Cache），彻底消除跨块残缺 MCU 拼接与 DTCM/非对齐调用者缓冲陷阱；同时复用 `bs_buf[0]` 承担零拷贝尾块中转，使 `stm32h7_jpeg_state` 仅 `~540 B`（在 `640 B` 内留足 `~100 B` 裕量）。 |
| **资源树 & CSConfig 六条铁律** | ① 资源树只放物理事实（`JPGDEC_BASE`、`IRQ 121`、`AHB3`、MDMA 通道号、`StorageRequest` 缓冲）；② `drivers/typed/jpeg/CSConfig.cs` 与 `modules/ST/soc/stm32/h7/CSConfig.cs` 仅声明无提示符号（`OS_JPEG`、`STM32H7_JPEG`），零孤儿 `OS_CFG_*` 宏；③ 零 `static g_*[MAX_N]` 实例池（族层 `os_typed_registry` + `g_os_jpeg_devs[EXACT_N]`，底层 `OS_DRIVER_WITH_PRIV` + `g_os_jpeg_storage`）；④ 无限动态会话（低频 `open` 调 `os_typed_zalloc`），编解码热路径与 ISR **0 堆分配**；⑤ 零写死 `32u` 缓存行宽（核层调 `os_dma_cache_line_bytes()`，Host 侧调 `Part.CacheLineBytes` / `ChipCacheGeometry.MinDmaAlignBytes`）。 |

### 1.4 跨 SoC 可移植性证明矩阵

| 抽象概念 | STM32H743/747/750 `JPGDEC` | ESP32-P4 `JPEG` | NXP i.MX RT `JPEG` | Renesas RA8 / RZ `JCU` | Host Software Mock |
| --- | --- | --- | --- | --- | --- |
| 后端数据模式 | `OS_JPEG_BACKEND_MCU_YCBCR` | `OS_JPEG_BACKEND_DIRECT_RGB` | `OS_JPEG_BACKEND_DIRECT_RGB` | `OS_JPEG_BACKEND_DIRECT_RGB` | 双模均测（`MCU_YCBCR` + `DIRECT_RGB`） |
| 硬件总线搬运 | 2× `MDMA` 通道（AXI, `master_id=5`） | `AHB_DMA` / `AXI_DMA` | 内建 AXI 主控 | 内建 DMA 主控 | 内存直访 |
| 支持色度抽样 | `4:2:0` / `4:2:2` / `4:4:4` / `GRAY` | `4:2:0` / `4:2:2` / `4:4:4` / `GRAY` | `4:2:0` / `4:2:2` / `4:4:4` / `GRAY` | `4:2:0` / `4:2:2` / `4:4:4` | 全支持 |
| 子矩形 / 裁剪能力 | `OS_JPEG_CAP_SUBRECT_CLIP`（天然支持） | 按硬件裁剪能力上报 | 按硬件裁剪能力上报 | 按硬件裁剪能力上报 | 双路径均测 |
| `decode` 后 `dst` 写域 | **`CPU_DIRTY` / `MIXED`**（经 `map_cpu_rect` 或 `map_cpu(WRITE_DISCARD)`） | **`HW_DIRTY`**（经 `prepare_hw_write`） | **`HW_DIRTY`** | **`HW_DIRTY`** | 按模式验证两条域迁移 |
| `encode` 前 `src` 同步 | `os_surface_sync_for_cpu_read`（按行带精准失效重叠 `HW_DIRTY`） | `prepare_hw_read`（按行带清理重叠 `CPU_DIRTY`） | `prepare_hw_read` | `prepare_hw_read` | 按模式验证两条同步 |
| MJPEG 无 DHT 流 | 驱动在 `sos_offset` 自动注入 420 B Annex K DHT | 硬件或驱动按 `sos_offset` 注入 | 硬件默认 DHT | 驱动按 `sos_offset` 注入 | 测试注入路径 |

---

## 2. 关键架构决策深度权衡：YCbCr MCU ↔ RGB 与 MDMA 路由

### 2.1 YCbCr MCU ↔ RGB 转换方案对比（硅片实证）

STM32H743 `JPGDEC` 硬件核心（RM0433 §32.4.3）仅吐出/吞入 **YCbCr MCU 块**（`4:2:0` 384 B、`4:2:2` 256 B、`4:4:4` 192 B、`GRAY` 64 B），不直接读写光栅 RGB。针对 YCbCr MCU ↔ RGB 转换，对照实仓 `modules/ST/soc/stm32/h7/hal/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_dma2d.h:222-226,245,302-304` 与 RM0433 §16.3.6 实证对比如下：

| 评估维度 | 方案 A：族层自包含整数 BT.601 MCU↔RGB 转换器（与 `JPGDEC+MDMA` 双缓冲流水并行） | 方案 B：将 `stm32h7_jpeg.c` 耦合至 `DMA2D`（`DMA2D_INPUT_YCBCR` + `DMA2D_CSS_420/422`） |
| --- | --- | --- |
| **DMA2D 硅片实际能力核验** | 全支持：`4:2:0`、`4:2:2`、`4:4:4`、`GRAY`，全 9 种彩色 `os_pixel_format` | `stm32h7xx_hal_dma2d.h:245,302-304` 确有 `DMA2D_INPUT_YCBCR` + `DMA2D_NO_CSS/CSS_422/CSS_420`，但：① **完全不支持 `GRAY` 灰度**（`DMA2D_INPUT_L8` 为 CLUT 索引而非线性灰度）；② **完全不支持 RGB→YCbCr 编码**（DMA2D 输出 PFC 仅有 RGB 格式） |
| **非 16 对齐尺寸（如 7" 屏 `1024×600`，`600 % 16 == 8`）** | **原生像素级精确裁剪（解码）与边缘复制（编码）**，零越界写风险、零临时整帧缓冲 | RM0433 §16.3.6 强制 `DMA2D_INPUT_YCBCR` 的宽/高必须为 MCU 整数倍（`4:2:0` 须为 16 倍数），否则触发 `CEIF` 或向 `1024×600` 帧缓冲底部越界写出 8 行脏数据，仍须 CPU 回退或额外分配 `1024×608` 临时帧 |
| **正交性与多线程并发** | **100% 正交解耦**！LVGL/UI 线程可同时以 60 Hz 使用 `OS_FAMILY_GFX2D` (`DMA2D`) + `OS_FAMILY_DISPLAY` (`LTDC`)，与后台 JPEG 解码零锁竞争、零死锁风险；无 `GFX2D` 的单板独立运行 | **严重破坏正交性**：直操作 `DMA2D` 寄存器会直接撞毁 `stm32h7_dma2d.c` 正在执行的 UI 批处理；经 `OS_FAMILY_GFX2D` 借道则引入跨族硬依赖、优先级反转与复杂内部私有协议 |
| **1024×600 实算性能（H743 480 MHz Cortex-M7）** | 硬件 `JPGDEC+MDMA`（~5–6 ms）与 CPU 定点 LUT 转换（~8–9 ms，`4:2:0` 2×2 共享色度查表 ~5–7 cyc/px）**逐 12 KB 块并行重叠**，端到端解码 **~10–14 ms（45–60 MP/s，> 70 FPS）** | 解码理论 ~6–8 ms，但省下的 ~4 ms 以牺牲编码对称性、灰度支持、`1024×600` 边界安全与 `GFX2D` 正交并发为代价 |
| **可测试性** | `jpeg_ycbcr.c` 100% 跨 ISA 纯 C，在 Host Clang ASan 下对全 4 种抽样 × 9 种像素格式 × 非对齐尺寸做逐像素 PSNR 与越界回归测试 | 依赖真机 `DMA2D` 硅片，Host 无法验证实际转换正确性 |

**架构裁决**：**采纳方案 A**，并在后端接口层正交保留 `OS_JPEG_BACKEND_MCU_YCBCR` 与 `OS_JPEG_BACKEND_DIRECT_RGB` 双模式枚举。STM32H7 驱动作为纯 `MCU_YCBCR` 后端仅聚焦 `HAL_JPEG` + `HAL_MDMA` 数据流，零像素格式代码；未来具备原生光栅 RGB DMA 能力的芯片只需注册为 `DIRECT_RGB` 后端即可零开销直出 `HW_DIRTY` 表面。

### 2.2 `768 B` 魔数对齐与 `12 KB` L1 D-Cache 驻留设计

| 色度抽样 | MCU 像素块 | 每 MCU 字节数 | 每 `768 B` 整 MCU 数 | 每 `12,288 B`（`16 × 768 B`）整 MCU 数 | 是否 32 B Cache 行 / MDMA TLEN 整数倍 |
| --- | :---: | :---: | :---: | :---: | :---: |
| `OS_JPEG_CHROMA_420` | `16 × 16` | `384 B` | `2` | **`32`**（覆盖 512×16 像素） | 是（`12288 = 384 × 32`） |
| `OS_JPEG_CHROMA_422` | `16 × 8` | `256 B` | `3` | **`48`**（覆盖 768×8 像素） | 是（`12288 = 384 × 32`） |
| `OS_JPEG_CHROMA_444` | `8 × 8` | `192 B` | `4` | **`64`**（覆盖 512×8 像素） | 是（`12288 = 384 × 32`） |
| `OS_JPEG_CHROMA_GRAY` | `8 × 8` | `64 B` | `12` | **`192`**（覆盖 1536×8 像素） | 是（`12288 = 384 × 32`） |

$$\mathrm{lcm}(384,\; 256,\; 192,\; 64,\; 32) = 768\text{ B}$$

每槽 **`12,288 B`（`16 × 768 B` = 12 KB）** Ping-Pong 缓冲（2 槽共 24 KB）实现：① 每次满块回调严格为整数个完整 MCU（零跨槽拼接状态机）；② 12 KB 活动槽 + 3 KB 只读 LUT 完整命中 Cortex-M7 16 KB L1 D-Cache；③ Host 构建期静态校验 `McuBufBytes >= 768 && (McuBufBytes % 768) == 0 && McuBufBytes <= 64512`（严格小于 MDMA 64 KB `CBNDTR.BNDT` 上限）。

### 2.3 输入/输出码流接口权衡：平坦缓冲 + 内部 64 KB 自动分片

- **v1 采用平坦内存缓冲**（`const uint8_t *src, size_t src_len` / `uint8_t *dst, size_t dst_cap, size_t *out_len`）：
  - 彻底遵守 DEC-16（零 `void*` 回调上下文），避免回调函数重入内核或持锁调用 VFS 导致的死锁风险；
  - 覆盖 99% 嵌入式场景：Flash/XIP 常量图、从 `/mnt/sd0` 读入 SDRAM/AXI 的 `.jpg` 文件（`1024×600` Q85 仅 ~50–120 KB）、相机/网络 MJPEG 帧；
  - **突破 MDMA 64 KB 单块硬限**：`stm32h7xx_hal_mdma.h:829` 限定 `IS_MDMA_TRANSFER_LENGTH(SIZE) <= 65536`；`stm32h7_jpeg.c` 内部在 `GetDataCallback` 中按 `<= 65,504 B`（`2047 × 32 B`）自动连续分片，单张数 MB 的高分辨率 JPEG 位于 SDRAM 时一次调用无缝解码；
  - 若 Phase 2 确有极小 RAM 流式解码需求，可正交增加基于 `OS_CONTAINER_OF` 侵入式接口的 `os_jpeg_decode_stream()`，不破坏 v1 API。

---

## 3. 公开外设族契约（`<nuttx/typed/jpeg.h>`）

### 3.1 `types.h` 锁定常量增量

在 `nuttx/include/nuttx/typed/types.h` 中追加：
- `os_family_kind`: **`OS_FAMILY_JPEG = 19u`**（紧随 `OS_FAMILY_GFX2D = 18u`；`20u` 预留 `OS_FAMILY_INPUT`）
- `os_error_domain`: **`OS_DOMAIN_JPEG = 21u`**（紧随 `OS_DOMAIN_GFX2D = 20u`；`22u` 预留 `OS_DOMAIN_INPUT`）

### 3.2 完整 `<nuttx/typed/jpeg.h>` 草案（100% 跨 ISA、零 `void*`）

```c
#ifndef __INCLUDE_NUTTX_TYPED_JPEG_H
#define __INCLUDE_NUTTX_TYPED_JPEG_H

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

/* Value-typed generational session handle (4 B) */
typedef struct os_jpeg
{
  uint32_t v; /* (generation << 16) | session_id */
} os_jpeg;

_Static_assert(sizeof(os_jpeg) == 4u, "os_jpeg handle must be 4 bytes");
#define OS_JPEG_INVALID ((os_jpeg){ 0u })

typedef struct os_jpeg_alias
{
  const char *name;
  bool        optional;
} os_jpeg_alias;

/* Chroma subsampling (0 = safe zero-init default 4:2:0 for encode) */
typedef enum os_jpeg_chroma
{
  OS_JPEG_CHROMA_DEFAULT = 0u, /* Encode: 4:2:0; Probe: unknown / non-standard */
  OS_JPEG_CHROMA_420     = 1u, /* YCbCr 4:2:0 (2x2 luma per chroma) */
  OS_JPEG_CHROMA_422     = 2u, /* YCbCr 4:2:2 (2x1 luma per chroma) */
  OS_JPEG_CHROMA_444     = 3u, /* YCbCr 4:4:4 (1x1 luma per chroma) */
  OS_JPEG_CHROMA_GRAY    = 4u  /* Single-component grayscale (Y only) */
} os_jpeg_chroma;

/* Hardware / backend capability flags */
typedef enum os_jpeg_caps
{
  OS_JPEG_CAP_NONE            = 0u,
  OS_JPEG_CAP_DECODE          = 1u << 0,  /* Baseline DCT SOF0 single-scan decode */
  OS_JPEG_CAP_ENCODE          = 1u << 1,  /* Baseline DCT SOF0 encode */
  OS_JPEG_CAP_CHROMA_420      = 1u << 2,
  OS_JPEG_CAP_CHROMA_422      = 1u << 3,
  OS_JPEG_CAP_CHROMA_444      = 1u << 4,
  OS_JPEG_CAP_CHROMA_GRAY     = 1u << 5,
  OS_JPEG_CAP_PROGRESSIVE_DEC = 1u << 6,  /* SOF2 progressive decode */
  OS_JPEG_CAP_MJPEG_AUTO_DHT  = 1u << 7,  /* Auto-inject ISO Annex K DHT */
  OS_JPEG_CAP_RESTART_MARKERS = 1u << 8,  /* DRI / RST0..7 decode */
  OS_JPEG_CAP_DIRECT_RGB_DMA  = 1u << 9,  /* Hardware direct raster RGB DMA */
  OS_JPEG_CAP_SUBRECT_CLIP    = 1u << 10  /* Supports dst_x/dst_y offset & clip_to_dst */
} os_jpeg_caps;

/* Domain-specific diagnostic detail for OS_DOMAIN_JPEG */
typedef enum os_jpeg_error_detail
{
  OS_JPEG_ERR_NONE               = 0u,
  OS_JPEG_ERR_BAD_HEADER         = 1u,  /* Missing SOI or malformed marker/SOS */
  OS_JPEG_ERR_TRUNCATED          = 2u,  /* Premature EOF or missing MCUs */
  OS_JPEG_ERR_PROGRESSIVE        = 3u,  /* SOF2 progressive unsupported by HW */
  OS_JPEG_ERR_UNSUPPORTED_SOF    = 4u,  /* Lossless/arith/12-bit/multi-scan/16b-DQT/CMYK/RGB/4:1:1 */
  OS_JPEG_ERR_DIMENSION_EXCEEDED = 5u,  /* Exceeds hw max or destination/source bounds */
  OS_JPEG_ERR_FORMAT_UNSUPPORTED = 6u,  /* Unsupported os_pixel_format (e.g. A8) */
  OS_JPEG_ERR_SURFACE_READONLY   = 7u,  /* Decode dst is OS_SURFACE_READ_ONLY */
  OS_JPEG_ERR_SURFACE_MAPPED     = 8u,  /* Surface has incompatible CPU mapping */
  OS_JPEG_ERR_OUTPUT_TOO_SMALL   = 9u,  /* Encode dst_cap exhausted */
  OS_JPEG_ERR_INVALID_QUALITY    = 10u, /* Quality > 100 */
  OS_JPEG_ERR_DMA_ERROR          = 11u, /* Bus / DMA transfer error */
  OS_JPEG_ERR_HW_ERROR           = 12u, /* Codec core / table / header-mismatch error */
  OS_JPEG_ERR_ABORT_TIMEOUT      = 13u  /* Engine failed to quiesce; device faulted */
} os_jpeg_error_detail;

static inline os_jpeg_error_detail os_jpeg_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_JPEG
           ? (os_jpeg_error_detail)res.detail
           : OS_JPEG_ERR_NONE;
}

/* Parsed JPEG header metadata from os_jpeg_probe() (20 B) */
typedef struct os_jpeg_image_info
{
  os_jpeg_chroma chroma;           /* 4:2:0/4:2:2/4:4:4/GRAY, or 0 if non-standard */
  uint16_t       width;            /* SOF X pixels (1..65535) */
  uint16_t       height;           /* SOF Y lines  (1..65535) */
  uint16_t       restart_interval; /* DRI MCU interval (0 = disabled) */
  uint8_t        components;       /* SOF Nf (1=Gray, 3=YCbCr, 4=CMYK) */
  uint8_t        precision_bits;   /* SOF sample precision P (8 for baseline) */
  uint8_t        sof_marker;       /* Marker byte (0xC0=SOF0, 0xC2=SOF2, ...) */
  bool           progressive;      /* true for SOF2/SOF6/SOF10/SOF14 */
  bool           has_dht;          /* true if DHT (0xC4) seen before SOS */
  bool           has_dqt;          /* true if DQT (0xDB) seen before SOS */
  bool           has_jfif;         /* true if APP0 "JFIF\0" seen */
  bool           has_exif;         /* true if APP1 "Exif\0\0" seen */
  bool           hw_decodable;     /* true iff target device can decode this image */
} os_jpeg_image_info;

/* Zero-init safe decode options (pass NULL for defaults: (0,0), no clip) */
typedef struct os_jpeg_decode_opts
{
  uint16_t dst_x;       /* Destination X offset in dst surface (must be < dst->width) */
  uint16_t dst_y;       /* Destination Y offset in dst surface (must be < dst->height) */
  bool     clip_to_dst; /* false: require full fit; true: clip right/bottom to dst */
} os_jpeg_decode_opts;

/* Zero-init safe encode options (pass NULL for defaults: 4:2:0, Q=85, full src).
 * src_rect selects the full src surface ONLY when (x | y | width | height) == 0;
 * partial-zero rectangles (e.g. x=10, width=0) fail with OS_INVALID_ARGUMENT /
 * OS_JPEG_ERR_DIMENSION_EXCEEDED.
 */
typedef struct os_jpeg_encode_opts
{
  os_jpeg_chroma chroma;   /* 0 = OS_JPEG_CHROMA_DEFAULT -> 4:2:0 */
  os_rect        src_rect; /* All zeros = full src surface; else crop sub-rect */
  uint8_t        quality;  /* 0 = default (85); 1..100 valid; > 100 invalid */
} os_jpeg_encode_opts;

/* Immutable hardware capability snapshot (exact 24 B, zero padding) */
typedef struct os_jpeg_info
{
  uint32_t caps;                    /* Bitmask of os_jpeg_caps */
  uint32_t supported_pixel_formats; /* Bitmask of OS_PIXEL_FMT_BIT(...) */
  uint32_t clock_hz;                /* Live codec core clock in Hz */
  uint32_t mcu_buf_bytes;           /* Diagnostic telemetry: per-slot MCU staging (0 if direct RGB) */
  uint16_t max_width;               /* Max supported image width in pixels */
  uint16_t max_height;              /* Max supported image height in lines */
  uint16_t surface_align_bytes;     /* Effective base & stride alignment for writable surfaces */
  uint16_t src_align_bytes;         /* Minimum hardware alignment for DIRECT_RGB source surfaces (1 if CPU) */
} os_jpeg_info;

_Static_assert(sizeof(os_jpeg_info) == 24u, "os_jpeg_info must be 24 bytes");

/* Dynamic runtime counters and status snapshot (40 B) */
typedef struct os_jpeg_state
{
  uint64_t decode_count;
  uint64_t encode_count;
  uint64_t pixel_count;
  uint32_t error_count;
  uint32_t abort_count;
  uint32_t timeout_count;
  uint16_t open_sessions;
  bool     busy;
  bool     faulted;
} os_jpeg_state;

/* Shared multi-session lifecycle (open/close thread-only; abort ISR-safe) */
os_result os_jpeg_open(const os_jpeg_alias *alias, os_jpeg *out);
os_result os_jpeg_open_path(const char *path, os_jpeg *out);
os_result os_jpeg_open_device(const struct os_device_desc *dev, os_jpeg *out);
os_result os_jpeg_close(os_jpeg jpeg, os_deadline deadline);
os_result os_jpeg_abort(os_jpeg jpeg);

/* Capability & runtime telemetry snapshots (ISR-safe) */
os_result os_jpeg_get_info(os_jpeg jpeg, os_jpeg_info *out);
os_result os_jpeg_get_state(os_jpeg jpeg, os_jpeg_state *out);

/* Standalone writable surface alloc/wrap for headless/no-display boards
 * (release via os_surface_free(); never sets OS_SURFACE_DEVICE_MANAGED).
 * Rejects spec->width == 0, spec->height == 0, spec->format == 0, or any format
 * outside info.supported_pixel_formats (including OS_PIXEL_FMT_A8).
 */
os_result os_jpeg_surface_alloc(os_jpeg jpeg,
                                const os_surface_spec *spec,
                                os_dma_alloc_policy policy,
                                os_surface *out_surf);
os_result os_jpeg_surface_wrap(os_jpeg jpeg,
                               uint8_t *cpu_addr,
                               uint32_t size_bytes,
                               uint32_t stride_bytes,
                               const os_surface_spec *spec,
                               os_surface *out_surf);

/* Pure-C header parser: ISR-safe, zero hardware lock, succeeds even if the
 * device is currently faulted (snapshots d->info under priv->lock and parses
 * src[0..src_len) in < 128 B stack). Succeeds on valid progressive/unsupported
 * SOF headers with hw_decodable=false so callers can inspect dimensions cleanly.
 */
os_result os_jpeg_probe(os_jpeg jpeg,
                        const uint8_t *src,
                        size_t src_len,
                        os_jpeg_image_info *out_info);

/* Decode JPEG bitstream directly into writable os_surface *dst.
 * Automatically maintains dst's dual row-band coherency state:
 *   - MCU_YCBCR backends (STM32H7):
 *     * Full-frame overwrite with H != empty -> os_surface_map_cpu(WRITE_DISCARD)
 *       (skips redundant pre-invalidate; caller's subsequent partial
 *       os_display_present(dirty_rects) MUST cover the decoded frame or pass NULL).
 *     * Full-frame overwrite with H == empty, or any sub-rect -> os_surface_map_cpu_rect()
 *       (0 pre-invalidates when disjoint from H, keeps _cpu_band_croppable = false).
 *   - DIRECT_RGB backends: prepares dst via os_surface_prepare_hw_write() ->
 *     dst transitions to HW_DIRTY, zero CPU cache ops before os_display_present().
 * Alpha channels in ARGB8888/ABGR8888/XRGB8888/XBGR8888/ARGB1555/ARGB4444 are
 * unconditionally written opaque (0xFF / 1 / 0xF).
 */
os_result os_jpeg_decode(os_jpeg jpeg,
                         const uint8_t *src,
                         size_t src_len,
                         os_surface *dst,
                         const os_jpeg_decode_opts *opts,
                         os_deadline deadline);

/* Encode pixel surface os_surface *src into caller bitstream buffer dst[0..dst_cap).
 * Always stores 0 into *out_len on entry (when non-NULL) before validation.
 * NOTE: src is non-const os_surface * (matching os_surface_sync_for_cpu_read()
 * and os_gfx2d_cmd_blit.src) so the framework can lazily synchronize pending
 * HW_DIRTY or CPU_DIRTY row bands on [y0, y1). Rejects _map_state == RW with
 * OS_BUSY / OS_JPEG_ERR_SURFACE_MAPPED; permits _map_state == NONE or RO and
 * immutable OS_SURFACE_READ_ONLY surfaces (os_surface_wrap_ro()).
 * Always trims trailing hardware word-padding so dst[0..*out_len-1] ends cleanly
 * on the exact 0xFF 0xD9 EOI marker.
 */
os_result os_jpeg_encode(os_jpeg jpeg,
                         os_surface *src,
                         uint8_t *dst,
                         size_t dst_cap,
                         size_t *out_len,
                         const os_jpeg_encode_opts *opts,
                         os_deadline deadline);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_JPEG_H */
```

### 3.3 `os_surface` 校验、`master_id` 归属与双行带状态迁移表

#### 前置与排队后双阶段校验规则（所有表面错误统一归属 `OS_DOMAIN_JPEG` + 精确 `OS_JPEG_ERR_*`）
1. **入口预检（进入 FIFO 等待队列之前，无锁快速失败）**：
   - 校验表面描述符几何完整性（非空基址、`width > 0 && height > 0`、`bpp > 0`、`stride_bytes >= width * bpp`、`size_bytes >= stride_bytes * height`、非重叠规范 `C/H`），否则 `OS_INVALID_ARGUMENT`；
   - 校验 `OS_PIXEL_FMT_BIT(surf->format) & d->info.supported_pixel_formats`（拒绝 `OS_PIXEL_FMT_A8` 及未知格式 → `OS_UNSUPPORTED / OS_JPEG_ERR_FORMAT_UNSUPPORTED`）；
   - 解码 `dst`：若 `(dst->flags & OS_SURFACE_READ_ONLY) != 0` → `OS_PERMISSION_DENIED / OS_JPEG_ERR_SURFACE_READONLY`；若 `dst->_map_state != OS_SURFACE_MAP_STATE_NONE` → `OS_BUSY / OS_JPEG_ERR_SURFACE_MAPPED`；
   - 编码 `src`：若 `src->_map_state == OS_SURFACE_MAP_STATE_RW` → `OS_BUSY / OS_JPEG_ERR_SURFACE_MAPPED`（允许 `NONE` 与 `RO` 以及 `OS_SURFACE_READ_ONLY` 常量表面，与 `OS_FAMILY_GFX2D` 100% 语义对等）；
   - `DIRECT_RGB` 模式额外校验：目标/源表面基址与步长满足 `max(surface_align_bytes/src_align_bytes, os_pixel_format_natural_align(fmt))`，并通过 `os_dma_resolve_range(d->hw->dma_master_id, ...)` 解析物理/总线地址；若 `dst_x > 0 || dst_y > 0 || (clip_to_dst && (img_w > dst->width || img_h > dst->height))` 且 `(d->info.caps & OS_JPEG_CAP_SUBRECT_CLIP) == 0` → `OS_UNSUPPORTED / OS_JPEG_ERR_DIMENSION_EXCEEDED`。
2. **获取 `hw_owner` 后重检（消除 FIFO 排队窗口 TOCTOU）**：
   - 拿到硬件所有权后再次检查 `dst->_map_state != NONE`（解码）或 `src->_map_state == RW`（编码），违者直接释放 `hw_owner` 并返回 `OS_BUSY / OS_JPEG_ERR_SURFACE_MAPPED`。
3. **`os_jpeg_surface_alloc` / `os_jpeg_surface_wrap` 的 `master_id` 策略**：
   - `master_id = (d->hw->dma_master_id != 0u) ? d->hw->dma_master_id : OS_DMA_MASTER_CPU`（STM32H743 上 `dma_master_id = STM32H7_MDMA_MASTER_ID = 5u`，使分配的表面落在 `axi_heap` 或 `sdram_heap` 中，既被 CPU 与 MDMA 可达，也可直接交给 `GFX2D` / `LTDC`！）；
   - 同时 `MCU_YCBCR` 模式的 `os_jpeg_decode()` / `os_jpeg_encode()` 对调用者传入的任意已存在 `os_surface` **不强制要求其 `dma_master_id` 可达**（只要 CPU 可读写即可），因为 MDMA 仅操作 AXI SRAM 内部 Ping-Pong 缓冲。

#### 全场景 `os_surface` 写域状态迁移表

| 场景 | 后端模式 | `os_jpeg` 自动执行的表面门控 | 调用后表面写域 | 下一步衔接零冗余收益 |
| --- | --- | --- | --- | --- |
| `os_jpeg_decode` 全帧覆盖且 `H != ∅` | `MCU_YCBCR` (H743) | `os_surface_map_cpu(dst, WRITE_DISCARD)` → CPU 写像素 → `unmap_cpu` | `CPU_DIRTY [0, h)`（`croppable=T`，跳过无意义预 Invalidate） | 直传 `os_display_present(NULL)` 自动 Clean 一次 |
| `os_jpeg_decode` 全帧覆盖且 `H == ∅`，或任意子矩形 `(dst_x, dst_y, copy_w, copy_h)` | `MCU_YCBCR` (H743) | `os_surface_map_cpu_rect(dst, rect)` → CPU 写目标区域 → `unmap_cpu` | `CPU_DIRTY [dst_y, dst_y+copy_h)`（`croppable=F`，或与其余 DMA2D 行带保持 `MIXED`） | 不重叠行带 0 字节 Cache 同步；防止局部 `present` 漏 Clean |
| `os_jpeg_decode` 全帧或子矩形 | `DIRECT_RGB` (未来) | `os_surface_prepare_hw_write(dst, dst_y, dst_y+copy_h, OS_DOMAIN_JPEG)` + `os_dma_resolve_range` | `HW_DIRTY [dst_y, dst_y+copy_h)` | 直传 `os_display_present()` **0 µs / 0 B** Cache 同步 |
| `os_jpeg_encode` 读取经 DMA2D 绘制或 `MIXED` 的 `src`（含 `src_rect` 裁剪） | `MCU_YCBCR` (H743) | **`os_surface_sync_for_cpu_read(src, y0, y1, OS_DOMAIN_JPEG)`**（仅在 `[y0, y1)` 重叠 `H` 时失效 `H`，绝不碰 `_map_state`） | `CLEAN`（或保留原 `C` 与不重叠的 `H`） | **与 `DIRECT_RGB`/`gfx2d` 语义完全对等；多线程共享 `wrap_ro()` 零竞态；裁剪 `MIXED` 0 冗余失效** |
| `os_jpeg_encode` 读取 `src` | `DIRECT_RGB` (未来) | `os_surface_prepare_hw_read(src, y0, y1, OS_DOMAIN_JPEG)` + `os_dma_resolve_range` | `C` 重叠则 Clean 一次 | 硬件直读最新像素 |

---

## 4. 后端契约（`<nuttx/typed/backend/jpeg.h>`）与核心子模块设计

### 4.1 后端契约、注册/复位 API 与取消状态契约（零 `void*`）

```c
/* nuttx/include/nuttx/typed/backend/jpeg.h */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_JPEG_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_JPEG_H

#include <nuttx/typed/jpeg.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_jpeg_dev os_jpeg_dev;
typedef struct os_jpeg_backend os_jpeg_backend;

typedef struct os_jpeg_family_config_t
{
  uint32_t flags; /* Reserved (0); ISO C11 non-empty struct */
} os_jpeg_family_config_t;

typedef enum os_jpeg_backend_mode
{
  OS_JPEG_BACKEND_MCU_YCBCR  = 1u, /* Streams canonical planar YCbCr MCU blocks */
  OS_JPEG_BACKEND_DIRECT_RGB = 2u  /* DMAs directly to/from raster RGB os_surface */
} os_jpeg_backend_mode;

/* Intrusive zero-void* MCU strip consumer (decode) & producer (encode).
 * Canonical MCU byte layout (unsigned uint8_t [0..255] planar 8x8 blocks):
 *   - 4:2:0 (384 B/MCU): [Y0(TL), Y1(TR), Y2(BL), Y3(BR), Cb, Cr] (6 x 64 B)
 *   - 4:2:2 (256 B/MCU): [Y0(L),  Y1(R),  Cb,     Cr]             (4 x 64 B)
 *   - 4:4:4 (192 B/MCU): [Y,      Cb,     Cr]                     (3 x 64 B)
 *   - GRAY  ( 64 B/MCU): [Y]                                      (1 x 64 B)
 */
typedef struct os_jpeg_mcu_consumer
{
  /* Invoked in caller thread context (no spinlock held, IRQs enabled) with
   * cache-coherent YCbCr MCU blocks (exact multiple of MCU size).
   */
  os_result (*on_mcu_chunk)(struct os_jpeg_mcu_consumer *self,
                            const uint8_t *mcu_data,
                            uint32_t mcu_bytes);
} os_jpeg_mcu_consumer;

typedef struct os_jpeg_mcu_producer
{
  /* Invoked in caller thread context (no spinlock held, IRQs enabled) to fill
   * up to cap_bytes (exact multiple of 768 B) of YCbCr MCU blocks. Stores 0
   * into *out_bytes once all image MCUs have been produced.
   */
  os_result (*fill_mcu_chunk)(struct os_jpeg_mcu_producer *self,
                              uint8_t *mcu_buf,
                              uint32_t cap_bytes,
                              uint32_t *out_bytes);
} os_jpeg_mcu_producer;

typedef struct os_jpeg_decode_mcu_req
{
  const uint8_t *src;        /* Caller JPEG bitstream (any CPU-readable memory) */
  size_t         src_len;    /* Total JPEG bitstream length in bytes */
  size_t         sos_offset; /* Byte offset of 0xFF 0xDA SOS marker (LP64 safe) */
  os_jpeg_chroma chroma;     /* Validated from os_jpeg_probe() */
  uint16_t       width;
  uint16_t       height;
  bool           inject_dht; /* true when !info.has_dht && CAP_MJPEG_AUTO_DHT */
} os_jpeg_decode_mcu_req;

typedef struct os_jpeg_encode_mcu_req
{
  uint8_t       *dst;        /* Caller output buffer (any CPU-writable memory) */
  size_t         dst_cap;    /* Capacity of dst in bytes */
  os_jpeg_chroma chroma;     /* Resolved 4:2:0 / 4:2:2 / 4:4:4 / GRAY */
  uint16_t       width;      /* Encoded image width (1..info.max_width) */
  uint16_t       height;     /* Encoded image height (1..info.max_height) */
  uint8_t        quality;    /* 1..100 */
} os_jpeg_encode_mcu_req;

/* Pre-resolved raster requests for DIRECT_RGB hardware codecs */
typedef struct os_jpeg_decode_rgb_req
{
  const uint8_t  *src;
  size_t          src_len;
  size_t          sos_offset;
  uintptr_t       dst_bus_addr;
  uint32_t        dst_stride_bytes;
  os_pixel_format dst_format;
  os_jpeg_chroma  chroma;
  uint16_t        img_width;
  uint16_t        img_height;
  uint16_t        copy_width;
  uint16_t        copy_height;
  bool            inject_dht;
} os_jpeg_decode_rgb_req;

typedef struct os_jpeg_encode_rgb_req
{
  uintptr_t       src_bus_addr;
  uint32_t        src_stride_bytes;
  os_pixel_format src_format;
  uint8_t        *dst;
  size_t          dst_cap;
  os_jpeg_chroma  chroma;
  uint16_t        width;
  uint16_t        height;
  uint8_t         quality;
} os_jpeg_encode_rgb_req;

typedef struct os_jpeg_backend_ops
{
  /* Optional lifecycle hooks under lifecycle_lock (open_count 0->1 / 1->0) */
  os_result (*session_open)(os_jpeg_backend *backend);
  void      (*session_close)(os_jpeg_backend *backend);

  /* Mode-specific synchronous-with-deadline job executors (thread context,
   * serialized by family hw_owner FIFO queue; no spinlock held).
   * Backends poll os_jpeg_backend_is_cancelled(backend) for abort requests.
   */
  os_result (*decode_mcu)(os_jpeg_backend *backend,
                          const os_jpeg_decode_mcu_req *req,
                          os_jpeg_mcu_consumer *consumer,
                          os_deadline deadline);
  os_result (*encode_mcu)(os_jpeg_backend *backend,
                          const os_jpeg_encode_mcu_req *req,
                          os_jpeg_mcu_producer *producer,
                          size_t *out_len,
                          os_deadline deadline);
  os_result (*decode_rgb)(os_jpeg_backend *backend,
                          const os_jpeg_decode_rgb_req *req,
                          os_deadline deadline);
  os_result (*encode_rgb)(os_jpeg_backend *backend,
                          const os_jpeg_encode_rgb_req *req,
                          size_t *out_len,
                          os_deadline deadline);

  /* Optional ISR-safe wakeup hook invoked from os_jpeg_abort() under family
   * priv->lock: MUST NOT store sticky cancel state; only wakes any blocked
   * backend semaphore (< 5 us latency).
   */
  void      (*signal_abort)(os_jpeg_backend *backend);

  /* Required, idempotent, thread context ONLY, NO spinlock held, IRQs enabled:
   * unconditionally invoked by jpeg.c after any non-OS_OK job exit (cancel,
   * timeout, consumer error, HW/DMA error) or active reset. Must quiesce all
   * hardware/DMA activity before jpeg.c unmaps os_surface or releases hw_owner.
   * Return OS_TIMEOUT (detail OS_JPEG_ERR_ABORT_TIMEOUT) if engine fails to stop.
   */
  os_result (*abort_hw)(os_jpeg_backend *backend);
} os_jpeg_backend_ops;

struct os_jpeg_backend
{
  const os_jpeg_backend_ops *ops;
  os_jpeg_info               info;          /* Core clamps surface_align_bytes & src_align_bytes */
  os_jpeg_backend_mode       mode;
  uint8_t                    dma_master_id; /* Bus master ID (STM32H7 MDMA = 5u) */
  struct os_jpeg_dev        *owner;         /* Bound by os_jpeg_register_device() */
};

/* Registration invariants enforced by os_jpeg_register_device():
 *  - ops != NULL, ops->abort_hw != NULL, dma_master_id < 64u
 *  - info.max_width > 0 && info.max_height > 0
 *  - supported_pixel_formats != 0 && (supported_pixel_formats & OS_PIXEL_FMT_BIT(A8)) == 0
 *  - MCU_YCBCR: mcu_buf_bytes >= 768u && (mcu_buf_bytes % 768u) == 0u;
 *    (caps & CAP_DECODE) => ops->decode_mcu != NULL;
 *    (caps & CAP_ENCODE) => ops->encode_mcu != NULL;
 *    core forces CAP_SUBRECT_CLIP on and src_align_bytes = 1u.
 *  - DIRECT_RGB: (caps & CAP_DECODE) => ops->decode_rgb != NULL;
 *    (caps & CAP_ENCODE) => ops->encode_rgb != NULL;
 *    core forces CAP_DIRECT_RGB_DMA on; src_align_bytes >= 1u (power of two).
 *  - surface_align_bytes is clamped via os_surface_effective_align().
 */
os_result os_jpeg_register_device(const os_device_desc *dev,
                                  os_jpeg_backend *backend);
void      os_jpeg_family_reset(void);

/* Lock-safe / ISR-safe cancellation predicate reading family d->job_cancel_req */
bool      os_jpeg_backend_is_cancelled(const os_jpeg_backend *backend);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_JPEG_H */
```

### 4.2 锁序、零丢弃取消状态机与单一 `abort_hw()` 所有权

严格复刻 `OS_FAMILY_GFX2D` 的单调锁序（零死锁）：

```text
lifecycle_lock (os_typed_pi_lock)
  < hw_owner (FIFO waiter queue: multi-session serialization)
    < g_jpeg_registry.lock
      < priv->lock
        < backend->lock (STM32H7 st->lock / stm32h7_mdma lock)
```

1. **多会话并发与无锁探针**：
   - `os_jpeg_probe()`、`os_jpeg_get_info()`、`os_jpeg_get_state()` **不争抢 `hw_owner`**，全部 ISR 安全，且即使 `d->faulted == true` 仍可正常执行（允许诊断工具读取故障状态或探测文件头）；
   - `os_jpeg_decode()` / `os_jpeg_encode()` 完成入口校验后通过 FIFO 队列获取 `hw_owner`，随后重检表面 `_map_state` 与 `d->faulted`。
2. **彻底消灭丢 Abort / 毒化下一作业竞态（`A1-P0-4` 闭环）**：
   - 持有 `hw_owner` 后，在 `priv->lock` 内原子校验 `session->abort_seq == start_abort_seq` 并置 `d->job_active = true; d->job_cancel_req = false;`（若在排队/启动窗口内已发生 `abort`，直接返回 `OS_CANCELLED`）；
   - `os_jpeg_abort(h)`（ISR 安全）在 `priv->lock` 内递增 `session->abort_seq`：若该会话在 FIFO 排队中则立即移出并唤醒；若该会话正持有 `hw_owner` 且 `d->job_active == true`，置 `d->job_cancel_req = true` 并调用 `ops->signal_abort(d->hw)`（**后端不维护任何黏滞 `cancel_req` 布尔**，仅 `nxsem_post(&st->event_sem)` 唤醒线程）；
   - 后端在作业启动时通过 `os_typed_sem_drain(&st->event_sem)` 清空历史唤醒计数，并在每次等待前后直接查询 `os_jpeg_backend_is_cancelled(&st->backend)` —— 因此 `priv->lock` 释放与进入 `decode_*` 之间发生的任何 `abort` 必被立即感知，绝不丢失也不污染下一作业。
3. **单一规范 `abort_hw()` 所有权与 Faulted 自愈**：
   - 凡 `ops->decode_*` / `ops->encode_*` 返回任何非 `OS_OK` 结果（取消、超时、消费者错误、`OUTPUT_TOO_SMALL`、硬件/DMA 错误），`jpeg.c` **在释放 `priv->lock` 后的线程态、且严格早于解映射 `os_surface` 与释放 `hw_owner` 之前**，无条件调用幂等 `ops->abort_hw(d->hw)`；
   - 仅当 `ops->abort_hw()` 返回失败（`OS_JPEG_ERR_ABORT_TIMEOUT`）时，族层锁存 `d->faulted = true` 并返回 `OS_IO_ERROR / OS_JPEG_ERR_ABORT_TIMEOUT`；其余可恢复错误（如截断 JPEG、`OUTPUT_TOO_SMALL`、`OS_CANCELLED`、`OS_TIMEOUT`）经 `abort_hw()` 洁净复位后设备立即回到 `READY`，绝不误锁 `faulted`；
   - 一旦 `d->faulted == true`，拒绝新作业（`OS_IO_ERROR`），直至最后会话 `os_jpeg_close()`（`open_count 1->0`）触发 `session_close()` 内对 `JPGDEC`（以及已无活跃通道时的 `MDMA`）执行加锁 RCC 脉冲复位，彻底自愈。

### 4.3 纯 C JPEG 头解析器（`jpeg_parse.c`）全规则规范

- **输入不可信假设与防溢出边界**：全程使用 `size_t` 游标与 **`seg_len <= src_len - pos`**（绝不做 `pos + seg_len <= src_len` 溢出加法）；单帧栈占用 `< 128 B`，完全 ISR 安全。
- **逐段严格校验流水**：
  1. 校验 `src_len >= 4 && src[0] == 0xFF && src[1] == 0xD8`（SOI），否则 `OS_INVALID_ARGUMENT / OS_JPEG_ERR_BAD_HEADER`；
  2. 循环扫描 SOS 之前的所有标记：
     - 入口必须见 `0xFF`（拒绝非 `0xFF` 错位垃圾字节 → `BAD_HEADER`）；跳过连续 `0xFF` 填充字节；若到达末尾无标记字节 → `TRUNCATED`；
     - 拒绝 `0x00`（`0xFF 0x00` 字节填充仅允许出现在 SOS 熵编码流内）与重复 `0xD8`（SOI）→ `BAD_HEADER`；
     - `0xD0..0xD7`（RSTn）与 `0x01`（TEM）为无载荷 2 字节标记，直接跳过；`0xD9`（EOI）出现在 SOS 前 → `BAD_HEADER`；
     - 读取 2 字节大端 `seg_len`，要求 `seg_len >= 2 && seg_len <= src_len - pos`（长度不足 → `TRUNCATED`，`seg_len < 2` → `BAD_HEADER`）；
     - **`0xE0` (APP0)**：`seg_len >= 7` 且载荷前 5 字节为 `"JFIF\0"` → `has_jfif = true`；
     - **`0xE1` (APP1)**：`seg_len >= 8` 且载荷前 6 字节为 `"Exif\0\0"` → `has_exif = true`；
     - **`0xEE` (APP14)**：`seg_len >= 14` 且载荷前 5 字节为 `"Adobe"` 且 `transform == 0`（RGB/CMYK）→ 内部置 `adobe_rgb_or_cmyk = true`；
     - **`0xDB` (DQT)**：按多表循环解析直至精确耗尽 `seg_len - 2`：读 `Pq = (b >> 4), Tq = (b & 0xF)`，校验 `Pq <= 1 && Tq <= 3`，每表长度 `1 + (Pq == 0 ? 64 : 128)`，剩余不足或多余 → `BAD_HEADER`；记录 `has_dqt = true` 及 `has_16bit_dqt |= (Pq != 0)`；
     - **`0xC4` (DHT)**：按多表循环解析直至精确耗尽 `seg_len - 2`：读 `Tc = (b >> 4), Th = (b & 0xF)`，校验 `Tc <= 1 && Th <= 3`，校验 `17 <= rem`，累加 `sum = Σ Li[0..15] <= 256`，校验 `17 + sum <= rem`；记录 `has_dht = true`；
     - **`0xDD` (DRI)**：强制 `seg_len == 4`（否则 `BAD_HEADER`），读 16 位大端 `restart_interval`；
     - **`0xC0..0xCF`（除 `0xC4/0xC8/0xCC`）SOF**：
       - 拒绝重复 SOF → `BAD_HEADER`；
       - 要求 `seg_len >= 8`，读 `precision_bits = seg[2]`、`height = be16(seg[3..4])`、`width = be16(seg[5..6])`、`components = seg[7]`；
       - 校验 `width > 0 && height > 0 && components > 0 && seg_len == 8 + 3 * components`（显式拒绝 `height == 0` DNL 流 → `UNSUPPORTED_SOF` 或 `BAD_HEADER`）；
       - 校验各分量 `Hi in [1..4], Vi in [1..4], Tq <= 3` 且分量 ID 互异；若 3 分量 ID 恰好为 `'R'(0x52),'G'(0x47),'B'(0x42)` 则置 `rgb_component_ids = true`；
       - `sof_marker = marker`，`progressive = (marker == 0xC2 || marker == 0xC6 || marker == 0xCA || marker == 0xCE)`；
       - 色度抽样推导：`components==1 && (1,1)` → `GRAY`；`components==3 && (H1,V1)==(1,1) && (H2,V2)==(1,1)` 且 `(H0,V0)` 为 `(2,2)/(2,1)/(1,1)` → `420/422/444`；其余（`4:4:0`/`4:1:1`/CMYK）→ `chroma = 0`；
     - **`0xDA` (SOS)**：
       - 必须已解析 SOF（否则 `BAD_HEADER`）；
       - 记录 `size_t sos_offset = marker_pos`；
       - 校验 `seg_len >= 8`、`Ns = seg[2]`、`Ns >= 1 && Ns <= 4`、`seg_len == 6 + 2 * Ns`；
       - 校验 `pos + seg_len < src_len`（SOS 头部之后至少存在 1 字节熵编码数据，否则 `TRUNCATED`）；
       - 解析各扫描分量 `(Cs_j, Td_j, Ta_j)` 与谱选择 `Ss = seg[seg_len-3], Se = seg[seg_len-2], AhAl = seg[seg_len-1]`：校验 `Cs_j` 均存在于 SOF 且互异、`Td_j <= 3, Ta_j <= 3`；记录 `single_scan_baseline_ok = (Ns == components) && (Ss == 0) && (Se == 63) && (AhAl == 0) && all(Td_j <= 1 && Ta_j <= 1)`；停止扫描；
  3. **`hw_decodable` 精确判定**：
     `(caps & OS_JPEG_CAP_DECODE) != 0` && `sof_marker == 0xC0 || (progressive && (caps & CAP_PROGRESSIVE_DEC))` && `precision_bits == 8` && `has_dqt && !has_16bit_dqt` && `(has_dht || (caps & CAP_MJPEG_AUTO_DHT))` && `single_scan_baseline_ok` && `!adobe_rgb_or_cmyk && !rgb_component_ids` && `chroma != 0` 且对应 `CAP_CHROMA_*` 置位 && `width <= max_width && height <= max_height` && `(restart_interval == 0 || (caps & CAP_RESTART_MARKERS))`。
     （注：当 `os_jpeg_decode()` 遇到 `hw_decodable == false` 时，按优先级返回 `OS_UNSUPPORTED`：`progressive` → `OS_JPEG_ERR_PROGRESSIVE`，`width > max_width || height > max_height` → `OS_JPEG_ERR_DIMENSION_EXCEEDED`，其余 → `OS_JPEG_ERR_UNSUPPORTED_SOF`。）

### 4.4 跨 ISA 定点 BT.601 MCU ↔ RGB 转换引擎（`jpeg_ycbcr.c`）

#### 规范 MCU 平面字节布局（与 `STM32H7 JPGDEC` RM0433 §32.4.3 / ISO 10918-1 一致）
每个 8×8 分量块按行主序存储 64 个无符号 `uint8_t [0..255]` 采样（硬件内部自动完成 ±128 电平移位）：
- `OS_JPEG_CHROMA_420`（`16×16`，**384 B/MCU**）：`[Y0(左上 8×8), Y1(右上 8×8), Y2(左下 8×8), Y3(右下 8×8), Cb(8×8), Cr(8×8)]`
- `OS_JPEG_CHROMA_422`（`16×8`，**256 B/MCU**）：`[Y0(左 8×8), Y1(右 8×8), Cb(8×8), Cr(8×8)]`
- `OS_JPEG_CHROMA_444`（`8×8`，**192 B/MCU**）：`[Y(8×8), Cb(8×8), Cr(8×8)]`
- `OS_JPEG_CHROMA_GRAY`（`8×8`，**64 B/MCU**）：`[Y(8×8)]`

#### 零溢出、零负右移 UB、全灰精确 `128` 的 ITU-T T.871 定点算术
- 公共钳位函数（ARMv7E-M `-O2` 自动生成单周期 `USAT`，零 ISA `#ifdef`）：
  ```c
  static inline uint8_t clamp_u8(int32_t v)
  {
    return (v < 0) ? 0u : ((v > 255) ? 255u : (uint8_t)v);
  }
  ```
- **解码（YCbCr → RGB，`3 KB` Flash 只读查表，零负右移 UB）**：
  - `R = clamp_u8((int32_t)Y + (int32_t)k_cr_to_r[Cr])`
  - `G = clamp_u8((int32_t)Y + (int32_t)((uint32_t)(k_cb_to_g_q16[Cb] + k_cr_to_g_q16[Cr] + 32768 + (256 << 16)) >> 16) - 256)`
    *（证明：最小和 `-22554*127 - 46802*127 + 32768 + 16777216 = +8,001,772 > 0`，最大和 `+25,687,552 < 2^31`，永远严格非负，无符号右移 100% 符合 ISO C11 §6.5.7/5，误差 `<= 1 LSB`。）*
  - `B = clamp_u8((int32_t)Y + (int32_t)k_cb_to_b[Cb])`
- **编码（RGB → YCbCr，三通道全 `clamp_u8`，精确 ITU-T T.871 系数）**：
  - `Y  = clamp_u8((int32_t)((19595u * (uint32_t)R + 38470u * (uint32_t)G + 7471u * (uint32_t)B + 32768u) >> 16))`
  - `Cb = clamp_u8((int32_t)((uint32_t)(-11058 * (int32_t)R - 21710 * (int32_t)G + 32768 * (int32_t)B + 8421376) >> 16))`
  - `Cr = clamp_u8((int32_t)((uint32_t)( 32768 * (int32_t)R - 27439 * (int32_t)G -  5329 * (int32_t)B + 8421376) >> 16))`
    *（证明：`-11058 - 21710 + 32768 == 0` 且 `32768 - 27439 - 5329 == 0`，所有灰度 `R=G=B` 恒得精确 `Cb=Cr=128`；最小值 `+65,536 > 0` 零负右移 UB；纯红 `(255,0,0)` / 纯蓝 `(0,0,255)` 得 `16,777,216 >> 16 = 256` 经 `clamp_u8` 精确钳位至 `255`，绝不回绕为 `0`！）*
  - `4:2:0` 对 `2×2` 块执行 `(s00 + s01 + s10 + s11 + 2) >> 2`；`4:2:2` 对 `2×1` 执行 `(s0 + s1 + 1) >> 1`。
- **端序与非对齐步长安全像素存取（大端/小端全兼容）**：
  - 所有打包 16-bpp 格式（`RGB565`、`ARGB1555`、`ARGB4444`）严格按 `<nuttx/typed/surface.h>:13-25` 定义的**小端字节序**执行字节级读写（`p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);`）；
  - 24-bpp（`RGB888` `[B,G,R]`、`BGR888` `[R,G,B]`）与 32-bpp（`XRGB8888`/`ARGB8888` `[B,G,R,A]`、`XBGR8888`/`ABGR8888` `[R,G,B,A]`）统一按显式字节偏移读写，零非对齐强转、100% 大端与小端安全。
- **非 16/8 对齐尺寸与 `clip_to_dst` 安全裁剪（`A1-P0-2` 闭环）**：
  - 入口先用 `uint32_t` 校验 `dst_x < dst->width && dst_y < dst->height`；若 `!clip_to_dst`，校验 `(uint32_t)dst_x + img_w <= dst->width && (uint32_t)dst_y + img_h <= dst->height`；否则计算 `copy_w = min(img_w, dst->width - dst_x)`、`copy_h = min(img_h, dst->height - dst_y)`；
  - MCU 消费者按**整图 MCU 网格** `img_mcu_cols = (img_w + mcu_w - 1) / mcu_w`、`img_mcu_rows = (img_h + mcu_h - 1) / mcu_h` 步进 `(mcu_x, mcu_y)`，并在写像素之前先判断：
    ```c
    uint32_t px_x = (uint32_t)mcu_x * mcu_w;
    uint32_t px_y = (uint32_t)mcu_y * mcu_h;
    if (px_x >= copy_w || px_y >= copy_h)
      {
        continue; /* 整块落于裁剪区域外，绝不发生无符号减法下溢 */
      }
    uint32_t w = (copy_w - px_x < mcu_w) ? (copy_w - px_x) : mcu_w;
    uint32_t h = (copy_h - px_y < mcu_h) ? (copy_h - px_y) : mcu_h;
    ```
  - 编码端采用**最近边界像素复制** `sx = min(x, enc_w - 1), sy = min(y, enc_h - 1)` 填满边界 MCU，避免黑边引入 DCT 振铃；总 MCU 字节数一律使用 `uint64_t` 计算防 `uint32_t` 溢出。

---

## 5. STM32H743 硬件驱动设计（`HAL_JPEG` + 共享 `MDMA` + 全可缓存一致性）

### 5.1 硅片物理实况核验（对照 live CMSIS / HAL / Chip 模型逐行核实）

| 物理参数 | STM32H743XI（RM0433 Rev V） | STM32H723ZG（RM0468） | 代码核实来源 |
| --- | --- | --- | --- |
| `JPGDEC` 寄存器基址与最大分辨率 | `0x52003000`（`JPGDEC_BASE`，D1 AHB3）；**`max_width = 65535u`, `max_height = 65535u`**（`CONFR1.YSIZE[15:0]`、`CONFR3.XSIZE[15:0]`、`CONFR2.NMCU[25:0]`） | **无此硬件外设** | `stm32h743xx.h:2111,2665`；`STM32H743.cs:32`；RM0433 §32.6.10 |
| `JPGDEC` 时钟门控与核时钟 | `LL_AHB3_GRP1_PERIPH_JPGDEC`（`0x00000020`），固定 `HCLK3 = 240 MHz` | — | `stm32h7xx_ll_bus.h:76` |
| `JPGDEC` 中断向量 | `JPEG_IRQn = 121` | — | `stm32h743xx.h:176` |
| `MDMA` 控制器与通道基址 | `MDMA_BASE = 0x52000000`，`MDMA_ChannelN = 0x52000040 + N*0x40`（`N=0..15`） | 存在，但不编入 JPEG | `stm32h743xx.h:2109,2378-2393` |
| `MDMA` 时钟门控与中断 | `LL_AHB3_GRP1_PERIPH_MDMA`（`0x00000001`），全 16 通道共享 `MDMA_IRQn = 122`（须与 `JPEG_IRQn` **等优先级**） | — | `stm32h7xx_ll_bus.h:72`；`stm32h743xx.h:177` |
| `MDMA` 请求路由 | 输入：`MDMA_REQUEST_JPEG_INFIFO_TH` (`0x11`)；输出：`MDMA_REQUEST_JPEG_OUTFIFO_TH` (`0x13`) | — | `stm32h7xx_hal_mdma.h:298,300` |
| `MDMA` 总线主控 ID 与可达窗口 | **`STM32H7_MDMA_MASTER_ID = 5u`**；可达 `FLASH` / `AXI_SRAM` / `D2_SRAM12` / `D2_SRAM3` / `D3_SRAM4` / `FMC SDRAM`；`ITCM`/`DTCM` 标记为 `CpuOnlyMask` | 同 `MasterId = 5u` | `Stm32H7Chip.cs:19,39-46,67-84`；`stm32h7_memory.c:36` |
| `MDMA` 单块最大传输长度 | `CBNDTR.BNDT` 17 位 = **`65,536 B`**（`BufferTransferLength = 32 B` 时最大整块 `65,504 B`） | — | `stm32h7xx_hal_mdma.h:829`；`stm32h7xx_hal_mdma.c:1765` |

### 5.2 轻量共享 `stm32h7_mdma` 通道分发器与优先级一致性门禁

在 `modules/ST/soc/stm32/h7/native/chip/typed/` 新增共享分发器 **`stm32h7_mdma.c`**（仅 ~160 行，仅在 `CONFIG_STM32H7_JPEG` 等实际 MDMA 消费者开启时编译）：

- `os_result stm32h7_mdma_claim(uint8_t ch, MDMA_HandleTypeDef *hmdma, stm32h7_mdma_pre_irq_fn pre_irq, uint8_t irq_prio)`：
  - 校验 `ch < 16`、`irq_prio in [8..15]` 与通道空闲；
  - 活跃通道数 `0 -> 1` 时记录 `g_mdma_irq_prio = irq_prio`，经加锁 `stm32h7_ll_bus_clock_control(STM32H7_LL_BUS_AHB3_GRP1, LL_AHB3_GRP1_PERIPH_MDMA, true, false)` 开时钟并经 `stm32h7_irq` 挂接使能 `MDMA_IRQn = 122`；
  - 后续通道声明若 `irq_prio != g_mdma_irq_prio`，**强制返回 `OS_CONFIG_CONFLICT`**（确保 `JPEG_IRQn` 与 `MDMA_IRQn` 绝不互相抢占！）；
- `void stm32h7_mdma_release(uint8_t ch, bool pulse_reset_if_last)`：
  - 注销通道；若活跃数 `1 -> 0`：先注销 `MDMA_IRQn`，若 `pulse_reset_if_last == true`（faulted 恢复路径）先调 `stm32h7_ll_bus_clock_control(..., LL_AHB3_GRP1_PERIPH_MDMA, true, true)` 脉冲复位，再关断 `MDMA` 时钟；
- `MDMA_IRQn` ISR：读取 `MDMA->GISR0`，对每个置位通道先调用可选 `pre_irq(hmdma)` 钩子，再调用官方 `HAL_MDMA_IRQHandler(hmdma)`，出口执行 `__DSB()`（ARM AN321 §4.2）。

**HAL 与 CMake 精确接线（头文件序 + 去重防重编）**：
- `modules/ST/soc/stm32/h7/native/chip/stm32h7xx_hal_conf.h`：
  ```c
  #ifdef CONFIG_STM32H7_JPEG
  #  define HAL_JPEG_MODULE_ENABLED
  #  ifndef HAL_MDMA_MODULE_ENABLED
  #    define HAL_MDMA_MODULE_ENABLED
  #  endif
  #  define USE_HAL_JPEG_REGISTER_CALLBACKS 1U
  #endif
  ```
  底部 `#ifdef CONFIG_STM32H7_JPEG` 先 `#include <stm32h7xx_hal_mdma.h>`（被 `JPEG_HandleTypeDef` 依赖）再 `#include <stm32h7xx_hal_jpeg.h>`；
- `modules/ST/soc/stm32/h7/native/chip/CMakeLists.txt`：
  - 将 `stm32h7xx_hal_mdma.c` 统一提取至 `if(CONFIG_TYPED_DRIVER_FRAMEWORK AND (CONFIG_STM32H7_OSPI_FLASH OR CONFIG_STM32H7_JPEG))` 单一守卫块；
  - 新增 `if(CONFIG_TYPED_DRIVER_FRAMEWORK AND CONFIG_STM32H7_JPEG)` 编译 `typed/stm32h7_mdma.c`、`typed/stm32h7_jpeg.c` 与 `Src/stm32h7xx_hal_jpeg.c`。

### 5.3 六大 `HAL_JPEG` + Cortex-M7 WBWA D-Cache 硅片陷阱与形式化闭环方案

#### 陷阱 1（P0-1 & P0-2 闭环）：`JPEG_DMA_EndProcess` 暂停重交与 `JPEG_DMA_PollResidualData` 逐槽 WBWA D-Cache 状态机
- **根因（`stm32h7xx_hal_jpeg.c:2106-2109, 3775-3927, 4052-4096`）**：
  1. 当消费者较慢导致 `DataReadyCallback` 调 `HAL_JPEG_Pause(OUTPUT)` 后若 `EOCF` 紧接着到达，未清空的 `pJpegOutBuffPtr/OutDataLength` 会触发 `JPEG_DMA_EndProcess:3801` 重复交付上一个 12 KB 槽；
  2. `JPEG_DMA_PollResidualData` 可能在 **4 条路径** 上由 CPU 直接写入残留 `DOR` 字节：① `MDMA_Abort_IT → JPEG_MDMAOutAbortCallback → EndProcess → PollResidualData`（同槽混合 MDMA 写 + CPU 写）；② `EndProcess:3804` 满槽切换后进入次槽写 CPU 字节；③ `PollResidualData:3894` 循环内满槽切换后进入次槽写 CPU 字节；④ 暂停状态下由线程 `HAL_JPEG_Resume(OUTPUT):2108` 同步调用 `PollResidualData` 写 CPU 字节。
- **100% 严密闭环设计（零 Non-Cacheable MPU 专区）**：
  - 维护显式活动输出槽索引 **`int8_t active_out_slot`**（`-1` = 已暂停 / 无 MDMA 输出缓冲在飞）与逐槽状态 **`bool slot_skip_post_inv[2]`**、**`bool slot_cpu_dirty[2]`**：
  1. **暂停清空不变式**：每当 `DataReadyCallback` 因另一槽仍忙而调用 `HAL_JPEG_Pause(hjpeg, JPEG_PAUSE_RESUME_OUTPUT)` 时，**必须同时调用 `HAL_JPEG_ConfigOutputBuffer(hjpeg, NULL, 0u)` 并置 `st->active_out_slot = -1`**；在 `DataReadyCallback` 入口遇 `OutDataLength == 0u`（`JPEG_DMA_EndProcess:3801` 遇 `0 == 0` 触发的空回调）时直接返回，绝不打断 `PAUSE_OUTPUT`，让残留 FIFO 数据安全留待线程随后 `ConfigOutputBuffer` + `HAL_JPEG_Resume(OUTPUT)` 取走。
  2. **入槽预洗不变式**：每次将空闲输出槽 `k` 提交给 `HAL_JPEG`（无论初始 `Start_DMA`、回调切换还是 `Resume(OUTPUT)`）之前：
     - 若 `slot_cpu_dirty[k] == true`：执行 `os_dma_sync_range(out_buf[k], slot_len, OS_DMA_SYNC_CLEAN_INVALIDATE)` 并清 `slot_cpu_dirty[k] = false`（根除上一帧残留 L1 脏行延迟 Eviction）；
     - 否则：执行 `os_dma_sync_range(out_buf[k], slot_len, OS_DMA_SYNC_INVALIDATE)`（确保零陈旧干净行）；
     - 置 `slot_skip_post_inv[k] = false`。
  3. **混合槽 MDMA→CPU 交接不变式**（因为 `JPEG_IRQn` 与 `MDMA_IRQn` 同优先级，二者互斥零抢占）：
     - 在 `stm32h7_mdma` `pre_irq(hmdma_out)` 中，若 `hmdma_out->State == HAL_MDMA_STATE_ABORT && __HAL_MDMA_GET_FLAG(hmdma_out, MDMA_FLAG_CTC) != 0U && st->active_out_slot >= 0`：立即对 `out_buf[active_out_slot]` 执行 `os_dma_sync_range(..., OS_DMA_SYNC_INVALIDATE)` 并置 `slot_skip_post_inv[active_out_slot] = true`；
     - 在 `stm32h7_jpeg_isr` 调 `HAL_JPEG_IRQHandler` 前，**仅当** `__HAL_JPEG_GET_FLAG(&st->hjpeg, JPEG_FLAG_EOCF) != 0UL && st->hmdma_out.State != HAL_MDMA_STATE_BUSY && st->active_out_slot >= 0` 时，执行同样的一次 `OS_DMA_SYNC_INVALIDATE` 并置 `slot_skip_post_inv[active_out_slot] = true`（精准覆盖 MDMA 刚完成 `out_buf` 且 `EOCF` 同时置高的竞态，且绝不误失效已暂停的 CPU 槽）。
  4. **`ENDING_DMA` 交付双置位不变式（覆盖全部 4 条路径）**：
     - 在 `DataReadyCallback` 中，凡 `(hjpeg->Context & JPEG_CONTEXT_ENDING_DMA) != 0UL`，对本次交付的槽 `k` **同时置 `slot_skip_post_inv[k] = true` 且 `slot_cpu_dirty[k] = true`**！
     - 消费者线程收到槽 `k` 后：若 `slot_skip_post_inv[k] == false`（纯 MDMA 满槽），执行标准 post-DMA `OS_DMA_SYNC_INVALIDATE` 再读；若 `slot_skip_post_inv[k] == true`，**跳过 post-DMA Invalidate**（完好保留 CPU 写入的残留字节），并在消费完归还槽 `k` / 帧结束 / `abort_hw()` 时，对 `slot_cpu_dirty[k] == true` 执行 `OS_DMA_SYNC_CLEAN_INVALIDATE` 清脏。

#### 陷阱 2（P0-3、P1-1、P2-3 闭环）：`HAL_JPEG_Abort()` 中断风暴活锁、旧 `ErrorCode` 误故障与 `HAL_MDMA_STATE_ABORT` 恢复
- **根因（`stm32h7xx_hal_jpeg.c:2199-2283, 2441-2466`；`stm32h7xx_hal_mdma.c:1147, 1225`）**：`HAL_JPEG_Abort()` 第 2206 行先清 `Context` 但第 2250 行才关 IT，期间电平触发的 `HPDF/EOCF` 会令 `HAL_JPEG_IRQHandler` 空转形成 100% CPU 无限中断风暴；且第 2268 行会因未清旧 `ErrorCode` 误返 `HAL_ERROR`；且若 `HAL_MDMA_Abort_IT()` 先行运行，`HAL_MDMA_Abort()` 见 `State == ABORT` 直接返回 `HAL_ERROR` 留下永久非 `READY` 句柄。
- **`stm32h7_jpeg_abort_hw()` 精确 9 步停机恢复序列**：
  1. `os_device_irq_disable(st->dev);`（屏蔽 `JPEG_IRQn = 121`）；
  2. `__HAL_JPEG_DISABLE_IT(&st->hjpeg, JPEG_IT_EOC | JPEG_IT_HPD);`；
  3. 对两条 JPEG MDMA 通道执行 `__HAL_MDMA_DISABLE_IT(&st->hmdma_in / out, MDMA_IT_TE | MDMA_IT_CTC | MDMA_IT_BT | MDMA_IT_BRT | MDMA_IT_BFTC);`（**严禁**关断共享 `MDMA_IRQn`！）；
  4. `__DSB();`；
  5. 清零旧错误码：`st->hjpeg.ErrorCode = HAL_JPEG_ERROR_NONE;`；
  6. 调用 `HAL_StatusTypeDef rc = HAL_JPEG_Abort(&st->hjpeg);`；
  7. 检查两条 MDMA 通道：凡 `HAL_MDMA_GetState(&st->hmdma_in/out) != HAL_MDMA_STATE_READY`，调用 `HAL_MDMA_Init()`（内部等待 `CCR.EN == 0` 并恢复 `HAL_MDMA_STATE_READY`）；仅当 `rc != HAL_OK` 或 `HAL_MDMA_Init() != HAL_OK`（硬件超时卡死）时置 `st->faulted = true` 并返回 `OS_TIMEOUT / OS_JPEG_ERR_ABORT_TIMEOUT`；
  8. 对所有 `slot_cpu_dirty[0..1] == true` 执行 `OS_DMA_SYNC_CLEAN_INVALIDATE`，重置 `active_out_slot = -1` 及双槽状态；
  9. 仅当恢复成功（`!st->faulted`）时，重新 `os_device_irq_enable(st->dev)`。
- **配套守卫**：`HAL_JPEG_Decode_DMA()` / `HAL_JPEG_Encode_DMA()` 返回 `!= HAL_OK` 时（半启动失败可能遗留 `hmdma_out` 运行）立即返回错误并由 `jpeg.c` 统一调 `abort_hw()`；`session_close()` 见 `was_faulted` 时先对 `JPGDEC` 执行加锁 RCC 脉冲复位，再 `HAL_MDMA_DeInit()` 并传 `pulse_reset_if_last = true` 给 `stm32h7_mdma_release()`。

#### 陷阱 3（P1-3 闭环）：`HAL_JPEG_Resume()` 同步回调零自死锁、关中断重检与 6 回调每会话重注册
1. 绝不持 `st->lock` 调任何 `HAL_JPEG_*` 函数；线程在 `irqstate_t flags = up_irq_save()` 保护下**先重检** `!st->hw_done && !st->hw_error && !os_jpeg_backend_is_cancelled(&st->backend) && st->paused_flag`，仅全满足时才调 `HAL_JPEG_Config*Buffer` + `HAL_JPEG_Resume()`；即便 `Resume(OUTPUT)` 因 `ENDING_DMA` 同步触发 `PollResidualData → DataReadyCallback`，因 `st->lock` 未被持有故绝不自死锁；
2. 因 `session_close()` 调 `HAL_JPEG_DeInit()` 将 `hjpeg.State` 复位至 `RESET`，而 `HAL_JPEG_Init()` 会重置所有 6 个回调指针为弱默认函数（`stm32h7xx_hal_jpeg.c:517-528`），因此**每次 `session_open()` 必须先调 `HAL_JPEG_Init()` 再重新注册全部 6 个回调**（`InfoReady`、`GetData`、`DataReady`、`DecodeCplt`、`EncodeCplt`、`Error`）；
3. `InfoReadyCallback` 必须交叉核验硬件解析的 `ImageWidth`、`ImageHeight`、`ColorSpace` 与 `ChromaSubsampling` 与 `req` 完全一致（不一致则置 `hw_error = OS_IO_ERROR / OS_JPEG_ERR_HW_ERROR` 并唤醒线程中止），防止异常流导致 `jpeg_ycbcr.c` 失步。

#### 陷阱 4：`HAL_JPEG_Decode_DMA` 32 B 截断、`< 32 B` 尾块越界读、MJPEG 自动补 DHT 与截断流看门狗
- **零拷贝快速路径**（`os_dma_resolve_range(STM32H7_MDMA_MASTER_ID, (uintptr_t)src, src_len, OS_MEMORY_ACCESS_READ, &src_bus_addr) == OS_OK` && `(src_bus_addr & 3u) == 0` && `!req->inject_dht` && `src_len >= 32`）：
  - 直接执行一次 `os_dma_sync_range((uintptr_t)src, src_len, OS_DMA_SYNC_CLEAN)`（`dma_map.c:39-44` 对 Flash/WT/RO 窗口自动 0 开销 no-op，无需多余 `resolve(CPU, WRITE)` 预检）；
  - 使用解析后的 `src_bus_addr` 按 `min(65504u, rem & ~31u)` 零拷贝直喂 MDMA In；
  - 剩余 `tail = rem & 31u`（若 `> 0`）直接拷入**空闲的 32 B 对齐 `bs_buf[0]`**（零填充至 32 B、`CLEAN`），**无需单独的 `tail_buf[64]`**，彻底消灭 1..3 B 越界读与首块截断丢 `FF D9`！
- **通用安全中转路径**（DTCM/栈、非 4 B 对齐、`< 32 B` 或 `inject_dht == true` 需在 `req->sos_offset` 前插入 420 B ISO Annex K `DHT` 段）：经 `2 × 4,096 B` `bs_buf[0..1]` Ping-Pong 拷贝、`CLEAN` 喂给 MDMA In，尾块零填充至 32 B。
- **截断/损坏流 50 ms 排空看门狗**：输入全部喂完且 `GetDataCallback` 置 `InDataLength = 0` 后，记录 `in_eof_fed = true`，将剩余 `EOCF` 等待截止期收敛至 `min(user_deadline, now + 50 ms)`（240 MHz 下 64 B FIFO 排空 `< 50 µs`）；超时未收 `EOCF` 即由 `jpeg.c` 调 `abort_hw()` 并返回 `OS_IO_ERROR / OS_JPEG_ERR_TRUNCATED`（即便调用方传入 `OS_DEADLINE_INFINITE` 亦不挂死）；若 `EOCF` 到达但 `decoded_mcus < expected_mcus` 同样返回 `OS_IO_ERROR / OS_JPEG_ERR_TRUNCATED`。

#### 陷阱 5（P1-2 / A1-P1-5 闭环）：硬件编码 32-bit 尾零填充跨 4 KB 块边界精确裁切
- **根因**：`stm32h7xx_hal_jpeg.c:3887-3892` 按 4 B 写 `DOR`，可能产生 `0..3` 字节尾部 `0x00` 填充，且 `0xFF`、`0xD9` 与 `0x00` 可能跨越 `4,096 B` `bs_buf` 块边界。
- **闭环设计**：
  1. 维护 `uint8_t pad_overflow[3]` 与 `uint8_t pad_overflow_len = 0`；
  2. 每次输出块 `chunk_len` 到达时：若 `total_written + pad_overflow_len + chunk_len > dst_cap + 3u`，立即报错 `OS_NO_MEMORY / OS_JPEG_ERR_OUTPUT_TOO_SMALL`（由 `jpeg.c` 调 `abort_hw()`）；否则落在 `dst_cap` 以内的字节拷入 `dst`，超出 `dst_cap` 的至多 3 字节落入 `pad_overflow[0..2]`；
  3. 收到 `EncodeCpltCallback` 并排空全部输出槽后，跨逻辑尾序列 `(dst[0..total_written) || pad_overflow[0..pad_overflow_len))` 检视最后至多 5 字节：仅当紧跟 `0xFF 0xD9` 之后存在 `0..3` 个 `0x00` 时将其裁除；
  4. 裁切后校验 `pad_overflow_len == 0`（若仍 `> 0` 说明真实有效 JPEG 超出 `dst_cap`，返 `OS_NO_MEMORY / OS_JPEG_ERR_OUTPUT_TOO_SMALL`），写入精确 `*out_len = total_written`。

#### 陷阱 6：`HAL_JPEG_Init()` 2.2 KB 原厂栈帧审计
- 实核 `stm32h7xx_hal_jpeg.c:2597-2598,2763`：`JPEG_AC_HuffCodeTableTypeDef` 为 **`812 B`**（`uint8_t[162]` + 2 B 填充 + `uint32_t[162]`），叠加 `huffsize[257]`（`260 B`）+ `huffcode[257]`（`1,028 B`）与调用帧，峰值 **`~2.2 KB`**；自研代码全部单帧 `< 512 B`；首次打开 `os_jpeg` 会话的任务栈须 **`>= 4096 B`**（`typed_jpeg_test` 配 `6144 B`，WP3 以 `-fstack-usage` 实测核验）。

### 5.4 对称编码数据流总览（`P3-2`）

```text
os_surface *src (经 os_surface_sync_for_cpu_read 按 [y0,y1) 精准同步)
  → jpeg_ycbcr.c (CPU RGB→YCbCr MCU 转换 + 边缘像素复制，填 12,288 B mcu_buf[k])
  → os_dma_sync_range(mcu_buf[k], filled, CLEAN)
  → MDMA In (hmdma_in, INFIFO_TH, 32 B) → JPGDEC 硬件编码 (HCLK3 240 MHz)
  → MDMA Out (hmdma_out, OUTFIFO_TH, 32 B) → 4,096 B bs_buf[0..1] (逐槽 D-Cache 状态机)
  → 线程拷入 caller dst[0..dst_cap) (+ 3 B pad_overflow 弹性尾窗)
  → EncodeCpltCallback 跨块边界精确裁齐 0xFF 0xD9 尾零填充 → 写 *out_len
```

### 5.5 MDMA 通道硬件参数配置（100% 官方 `HAL_MDMA_Init`，严守 `burst_bytes <= 32 B`）

| 参数 | 输入通道（`hmdma_in`: Memory → `JPEG->DIR`） | 输出通道（`hmdma_out`: `JPEG->DOR` → Memory） |
| --- | --- | --- |
| `Request` | `MDMA_REQUEST_JPEG_INFIFO_TH` (`0x11`) | `MDMA_REQUEST_JPEG_OUTFIFO_TH` (`0x13`) |
| `TransferTriggerMode` | `MDMA_BUFFER_TRANSFER` | `MDMA_BUFFER_TRANSFER` |
| `Priority` | `MDMA_PRIORITY_HIGH` | `MDMA_PRIORITY_VERY_HIGH`（优先排空输出 FIFO 防反压） |
| `Endianness` | `MDMA_LITTLE_ENDIANNESS_PRESERVE` | `MDMA_LITTLE_ENDIANNESS_PRESERVE` |
| `SourceInc` / `DestinationInc` | `MDMA_SRC_INC_BYTE` / `MDMA_DEST_INC_DISABLE` | `MDMA_SRC_INC_DISABLE` / `MDMA_DEST_INC_BYTE` |
| `SourceDataSize` / `DestDataSize` | `MDMA_SRC_DATASIZE_BYTE` / `MDMA_DEST_DATASIZE_WORD` | `MDMA_SRC_DATASIZE_WORD` / `MDMA_DEST_DATASIZE_BYTE` |
| `DataAlignment` | `MDMA_DATAALIGN_PACKENABLE` | `MDMA_DATAALIGN_PACKENABLE` |
| `BufferTransferLength` | `32u`（与 `JPEG_FIFO_TH_SIZE = 8 words = 32 B` 匹配） | `32u` |
| `SourceBurst` / `DestBurst` | `MDMA_SOURCE_BURST_16BEATS` (`16 B`) / **`MDMA_DEST_BURST_8BEATS` (`8×4 = 32 B`)** | **`MDMA_SOURCE_BURST_8BEATS` (`8×4 = 32 B`)** / `MDMA_DEST_BURST_16BEATS` (`16 B`) |
| Handle 关联 | `__HAL_LINKDMA(&st->hjpeg, hdmain, st->hmdma_in)` | `__HAL_LINKDMA(&st->hjpeg, hdmaout, st->hmdma_out)` |

---

## 6. Host 设备树（DSL v3）、CSConfig 族包与容量推导

### 6.1 `JpegFamily.cs`（`nuttx/tools/CSConfig/Hosts/NuttX/Families/JpegFamily.cs`）

完全复用 `Gfx2dFamily.cs` + `UsbMscFamily.cs` 自动发现与 `StorageRequest` 范式，**`NuttXFamilyRegistry.cs` / `boot.c` / `dtb_decode.c` 0 行修改**：

- `FamilyKind = "jpeg"`，`ConfigSymbol = "OS_JPEG"`，`CFamilyEnumMacro = "OS_FAMILY_JPEG"`；
- `DevicesBudgetKey = "devices"`，**`StorageBytesBudgetKey = "storageBytes"`**（`DefaultStorageBytesPerDevice = 32_768u`），实现带 `uint cacheLineBytes` 参数的 `AggregateUsage` / `MergeCapacity` / `CheckSubset` / `BuildStoragePools` 重载（零硬编码 `32`，使用 `Math.Max(ChipCacheGeometry.MinDmaAlignBytes, cacheLineBytes)`）；
- `IsSessionParked => true`、`ResetFunction => "os_jpeg_family_reset"`、`TeardownOrder => 46`；
- `JpegNodeBase` 显式重写 `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);`（符合 `Record` 节点引用语义约定）；
- `BuildStoragePools()` 生成 `g_os_jpeg_devs[maxDevices]`（`IsDevicePool = true`）与 `g_os_jpeg_storage[storageBytes]`（`uint8_t`, `Family = OS_FAMILY_JPEG`, `MemoryDomain = null` → AXI SRAM `.bss`，按 `MainBoard + AlsoSupport + Capacity` 精确求和）。

### 6.2 STM32H7 芯片模型扩展与系列通用 DSL v3 `Jpeg` 节点

1. **`DmaPeripheral.cs` & `Resources.cs`（消除 `CS0101` 重复定义）**：
   - 删除 `Resources.cs:473-477` 的空壳 `MDMAPeripheral` 存根，在 `DmaPeripheral.cs` 中定义完整的 `MDMAPeripheral` 与 `ChipMdmaChannel`（暴露 `Channel0..Channel15`，携带 `Controller`、`Number`、`ChannelBase = 0x52000040 + N*0x40`、`ChannelBaseMacro = "MDMA_ChannelN_BASE"`、`MasterId = PartSelection.MdmaMasterId`、`IrqNumber = 122`、`IrqMacro = "MDMA_IRQn"`）；
   - `Resources.cs` 中扩展 `JPEGPeripheral`（`RegisterBase`, `RegisterBaseMacro`, `InterruptNumber`, `IrqMacro`, `DmaMasterId`, `BusGroupMacro/Val`, `BusPeriphMacro/Val`）；
2. **`Stm32H7BaseRoutes.cs` & `STM32H7.cs`**：
   - 新增 `CommonJpeg = new(0x52003000u, "JPGDEC_BASE", 121, "JPEG_IRQn", PartSelection.MdmaMasterId, "STM32H7_LL_BUS_AHB3_GRP1", 3UL, "LL_AHB3_GRP1_PERIPH_JPGDEC", 0x00000020UL)`；
   - `STM32H743.cs` 已有 `Device.JPEG`，实例化完整路由的 `JPEGPeripheral`；`STM32H723.cs` 无 `Device.JPEG`，在 H723 板文件中访问 `H723.JPEG` 时于 **Host 设备树加载/校验期**（`PartSelection.cs:105-107`）立即抛出 `OSCFG_TOPOLOGY: ... peripheral unavailable`（WP2 用 `ExpectOscfgError` 覆盖负例）；
3. **系列通用 `modules/ST/soc/stm32/h7/host/Jpeg.cs`**（绝不引用具体型号 `H743`）：
   - `DriverRef`：`Symbol = "stm32h7_jpeg_driver"`, `Compatible = "st,stm32h7-jpeg"`, `Header = "<arch/chip/stm32h7_jpeg.h>"`, `ConfigSymbol = "STM32H7_JPEG"`, `PrivStateType = stm32h7_jpeg_priv_storage`, `SupportedMasterMask = 1UL << 5`；
   - **`JpegDriverConfigSchema` 零伪外设 `CIdent`**（遵守 `ConstantAssertEmitter.cs:19-23`：Schema 中仅放 `CInt` 与 `CRefStorage`，真实 `JPGDEC_BASE` 等 `CIdent` 仅在 `HwConfig` 中针对实际声明的节点发出！）；
   - 属性：`public ChipMdmaChannel? InMdma { get; init; }`（默认 `Part.MDMA.Channel0`）、`public ChipMdmaChannel? OutMdma { get; init; }`（默认 `Part.MDMA.Channel1`）、单一 **`public byte NvicPriority { get; init; } = 11`**（同时赋予 `JPEG_IRQn = 121` 与 `MDMA_IRQn = 122`，从类型层面根除不等优先级抢占！）、`McuBufBytes = 12_288u`、`BsBufBytes = 4_096u`；
   - 显式重写 `GetHashCode() => RuntimeHelpers.GetHashCode(this)`，并通过 `StorageRequest.GetOrRebuild(...)` 按 `Part.CacheLineBytes` 缓存 4 条 `StorageRequest`（`mcu_buf0/1`、`bs_buf0/1`），保证 `CValueValidator` 与 `StorageLayoutBuilder` 引用相等查表命中；
   - `Validate()` 校验：`ReferenceEquals(Instance.Part, Part)`、`ReferenceEquals(effIn.Controller.Part, Part)`、`ReferenceEquals(effOut.Controller.Part, Part)`、`effIn.Number != effOut.Number`、资源冲突 `ResourceKey("jpeg", Instance.Name)` 与 `ResourceKey("mdma-channel", $"MDMA.CH{n}")`、`NvicPriority in [8..15]`、`McuBufBytes % 768 == 0 && 768 <= McuBufBytes <= 64512`、`BsBufBytes % 32 == 0 && 1024 <= BsBufBytes <= 65504`。

### 6.3 极简 DSL v3 单板声明（H743 仅 2 行，H723 零改动）

**`modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs`**：
```csharp
// Stage 30: On-chip hardware JPEG codec (MDMA Ch0/Ch1 & 32 KB AXI ping-pong auto-derived).
new Jpeg("jpeg0", H743.JPEG),
```
```csharp
Alias.Optional("jpeg", "jpeg0"),
```

**`modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs`**：**0 行改动**（`CONFIG_OS_JPEG=n`, `CONFIG_STM32H7_JPEG=n`, Flash/RAM 增量精确 **0 B**）。

---

## 7. 内存布局、`sizeof`、栈帧与 DTB 存储预算审计

### 7.1 核心结构体 `sizeof` 预算表

| 结构体 | 位置 | 32-bit (ARMv7-M) | 64-bit (Host x86_64) | 静态断言 |
| --- | --- | :---: | :---: | --- |
| `os_jpeg` | `typed/jpeg.h` | `4 B` | `4 B` | `_Static_assert(sizeof == 4u)` |
| `os_jpeg_decode_opts` | `typed/jpeg.h` | `6 B` | `6 B` | — |
| `os_jpeg_encode_opts` | `typed/jpeg.h` | `16 B` | `16 B` | — |
| `os_jpeg_image_info` | `typed/jpeg.h` | `20 B` | `20 B` | — |
| `os_jpeg_info` | `typed/jpeg.h` | **`24 B`**（含 `src_align_bytes`，0 填充） | **`24 B`** | `_Static_assert(sizeof == 24u)` |
| `os_jpeg_state` | `typed/jpeg.h` | `40 B` | `40 B` | — |
| `os_jpeg_dev` | `backend/jpeg_storage.h` | `~320 B` | `~368 B` | `sync_storage == 192 B`, 8 B 对齐 |
| `stm32h7_jpeg_priv_storage` | `arch/chip/stm32h7_jpeg.h` | **`640 B`**（`_Alignas(8)`；实占 `~540 B`，余量 `~100 B`） | N/A | `sizeof(stm32h7_jpeg_state) <= 640u` |

### 7.2 运行期 RAM / Flash / 栈预算

| 资源项 | 预算 | 归属与说明 |
| --- | --- | --- |
| **DTB `StorageRequest` 静态池（AXI SRAM）** | **`32,768 B`（32 KB）** / 实例 | `2 × 12,288 B` MCU Ping-Pong + `2 × 4,096 B` Bitstream Ping-Pong（兼零拷贝尾块复用 `bs_buf[0]`），32 B 对齐；`g_os_jpeg_storage`；H723 = **0 B** |
| **驱动与族对象池（`.bss`）** | **`~960 B`** / 实例 | `g_os_jpeg_devs[1]` (`320 B`) + `g_os_drv_priv_stm32h7_jpeg_driver[1]` (`640 B`) |
| **共享 MDMA 分发器表（`.bss`）** | **`144 B`** | 16 槽指针 + 钩子 + 优先级锁存 + spinlock（仅 `CONFIG_STM32H7_JPEG` 开启时编译） |
| **Flash 只读常量表** | **`~3.5 KB`** | `3 KB` BT.601 解码 LUT + `420 B` ISO Annex K DHT 表 |
| **编解码热路径与 ISR 堆分配** | **`0 B`** | 仅 `os_jpeg_open()` 低频控制面分配 `~40 B` `os_jpeg_session` |
| **自研函数单帧栈预算** | **`< 512 B`** | 零栈大数组 / 聚合临时；`os_jpeg_probe()` `< 128 B`（ISR 安全） |
| **ST 原厂 `HAL_JPEG_Init()` 栈峰值** | **`~2.2 KB`** | `JPEG_AC_HuffCodeTableTypeDef` (`812 B`) + `huffsize[257]` (`260 B`) + `huffcode[257]` (`1,028 B`) + 帧；首次打开任务栈须 **`>= 4096 B`**（WP3 `.su` 复核） |

---

## 8. 端到端验证方案与 Disjoint 工作包（`JPEG-WP1..4`）

### 8.1 Host Clang ASan 单元测试（`nuttx/drivers/typed/tests/test_jpeg_family.c`）

1. **纯 C 头解析全矩阵**：合法 `SOF0`（`4:2:0` / `4:2:2` / `4:4:4` / `GRAY`）、`JFIF APP0`、`EXIF APP1`、`DRI`、无 `DHT` MJPEG 帧、`SOF2` Progressive（`probe` 成功 `hw_decodable=false`，`decode` 返 `OS_UNSUPPORTED / PROGRESSIVE`）、非交错多扫描 `SOF0`（`Ns != components`）、16-bit `DQT`（`Pq == 1`）、Adobe `APP14` RGB、`DNL` (`height == 0`)、pre-SOS `0xFF 0x00`、重复 `SOI`/`SOF`、截断 `SOS`、越界长度（ASan 0 越界）；验证 `os_jpeg_probe()` 在 `faulted == true` 下仍成功；
2. **BT.601 MCU ↔ RGB 精度、钳位与裁剪**：纯红 `(255,0,0)` / 纯蓝 `(0,0,255)` / 纯绿 / 全灰阶精确 `Cb=Cr=128`（严防 `256→0` 回绕）；全 4 抽样 × 全 9 彩色格式往返；`OS_PIXEL_FMT_A8` 拒绝；非 16 对齐尺寸（`1×1`、`17×9`、`1024×600`）与**大图裁剪至小表面**（如 `64×48` 裁剪解码至 `24×20` 表面 + ASan 哨兵字节防下溢 OOB 写）；`dst_x >= dst->width`、`src_rect` 部分为零拒绝、`*out_len = 0` 入口清零；跨 4 KB 块边界的编码尾 `0xFF 0xD9 00 [00 [00]]` 裁切；
3. **`os_surface` 双行带自动一致性**：
   - `MCU_YCBCR` Mock：`H != ∅` 全帧覆盖走 `WRITE_DISCARD`、`H == ∅` 全帧覆盖走 `map_cpu_rect`（保持 `croppable=F`）、子矩形保留 `MIXED`；`encode` 调 `os_surface_sync_for_cpu_read`（允许 `_map_state == RO` 与共享 `OS_SURFACE_READ_ONLY`、仅失效重叠裁剪行带、拒 `_map_state == RW`）；
   - `DIRECT_RGB` Mock：`decode` 转 `HW_DIRTY`、`encode` 清重叠 `CPU_DIRTY`、`!CAP_SUBRECT_CLIP` 拒子矩形/裁剪；
   - 排队窗口后 `_map_state` 变更重检；
4. **并发、无损取消与故障自愈**：多会话 FIFO 串行化、排队中与运行中 `os_jpeg_abort()` 零丢弃/零毒化下一作业、单调 `abort_hw()` 在解映射前执行、`abort_hw()` 超时锁存 `faulted` 并在最后 `close` 后经 `session_close` 恢复。

### 8.2 STM32H743XI 真机测试应用（`apps/testing/typed_jpeg_test/`，`jpeg_test`，栈 `6144 B`）

| 子命令 | 测试内容与硬性验收指标 |
| --- | --- |
| `jpeg_test info` | 打开 `OS_ALIAS_JPEG`，打印能力位、`clock_hz`（240 MHz）、`max_width/height`（65535×65535）、`mcu_buf_bytes`（12288）、`src_align_bytes` 及运行统计 |
| `jpeg_test roundtrip` | 生成含纯红/纯蓝/纯绿/灰阶彩条与棋盘格测试图，在 `RGB565` / `RGB888` / `ARGB8888` × `Q50 / Q85 / Q95` × `4:2:0 / 4:2:2 / 4:4:4 / GRAY` + 非 16 对齐 **`1024×600`** + 裁剪编码 + 跨 4 KB 边界 `dst_cap` 下硬编→`os_jpeg_probe`→硬解，校验精确尺寸、精确 `0xFF 0xD9` 结尾且 **Q85 PSNR ≥ 32 dB（4:2:0）/ ≥ 36 dB（4:4:4/GRAY）** |
| `jpeg_test bench` | 连续 20 帧 `1024×600` 硬编与硬解计时，汇报单帧 `ms` 与吞吐量 `MP/s`（目标：解码 `<= 20 ms` / `>= 30 MP/s`） |
| `jpeg_test demo` | 分配 `OS_ALIAS_DISPLAY` SDRAM 帧缓冲，将 `1024×600` 图像直接 `os_jpeg_decode()` 到显示表面并 `os_display_present()` 上屏至 7" IPS LCD（零手工 Cache 调用，无撕裂无花屏），同时并发跑 `GFX2D` 叠加验证零争用 |
| `jpeg_test file <path.jpg>` | 从 `/mnt/sd0/<path.jpg>` 经 POSIX `read()` 读入 SDRAM → `os_jpeg_probe()` 打印头信息 → `os_jpeg_decode()`（自动 `clip_to_dst=true` 兼容超分辨率照片）直显 7" LCD |

### 8.3 正交无重叠工作包分解（`JPEG-WP1..4`）

| 工作包 | 独占文件范围 | 依赖 | 硬门禁验收标准 |
| --- | --- | :---: | --- |
| **JPEG-WP1**：核心族运行时、解析器、BT.601 转换器与 Host 单测 | `nuttx/include/nuttx/typed/types.h`、`jpeg.h`、`backend/jpeg.h`、`backend/jpeg_storage.h`；`nuttx/drivers/typed/jpeg/{jpeg.c, jpeg_parse.c, jpeg_ycbcr.c, jpeg_internal.h, family.cmake, CSConfig.cs, Kconfig}`；`nuttx/drivers/typed/{CMakeLists.txt, CSConfig.cs, Kconfig}`；`nuttx/drivers/typed/tests/{test_jpeg_family.c, CMakeLists.txt}` | 无 | Host Clang `-Wall -Wextra -Werror -fsanitize=address` 全套单测（含新增 `typed_jpeg_family`）100% PASS |
| **JPEG-WP2**：CSConfig Host `JpegFamily` 与 STM32H7 芯片/DSL v3 模型 | `nuttx/tools/CSConfig/Hosts/NuttX/Families/JpegFamily.cs`；`nuttx/tools/CSConfig/Tests/{BlockFamilyChecks.cs, Gfx2dFamilyChecks.cs, JpegFamilyChecks.cs, check_architecture_boundaries.py}`；`modules/ST/soc/stm32/h7/devicetree/STM32H7/{DmaPeripheral.cs, Resources.cs, STM32H7.cs}`；`modules/ST/soc/stm32/h7/host/{Stm32H7BaseRoutes.cs, Jpeg.cs}`；`modules/ST/soc/stm32/h7/CSConfig.cs` | WP1 | `BlockFamilyChecks` + `Gfx2dFamilyChecks` + `JpegFamilyChecks` + `check_architecture_boundaries.py` 全绿；`H723.JPEG` 触发 Host `OSCFG_TOPOLOGY` 校验报错；MDMA 通道冲突报 `OSCFG_RESOURCE_CONFLICT` |
| **JPEG-WP3**：STM32H743 硬件 `JPGDEC` + 共享 `MDMA` 驱动与 H743 板级接线 | `modules/ST/soc/stm32/h7/native/include/{stm32h7_mdma.h, stm32h7_jpeg.h}`；`modules/ST/soc/stm32/h7/native/chip/{stm32h7xx_hal_conf.h, CMakeLists.txt}`；`modules/ST/soc/stm32/h7/native/chip/typed/{stm32h7_mdma.c, stm32h7_jpeg.c}`；`modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs` | WP1, WP2 | `ics-stm32h743xi` 零警告编出 ELF/DTB（`.su` 复核自研帧 `< 512 B`、`sizeof(stm32h7_jpeg_state) <= 640u`）；`ics-stm32h723zg` 零警告编出且 `CONFIG_OS_JPEG=n`（0 B 增量） |
| **JPEG-WP4**：`jpeg_test` 应用、API 文档同步与真板实测 | `apps/testing/typed_jpeg_test/{CMakeLists.txt, CSConfig.cs, Kconfig, typed_jpeg_test_main.c}`；`modules/ICS/boards/ics-stm32h743xi/configs/nsh.csconfig`；运行 `nuttx/tools/generate_typed_api_index.py`（更新 `API-INDEX.md`）与 `nuttx/tools/check_typed_doc_symbols.py` | WP3 | H743XI 实板 `info`/`roundtrip`/`bench`/`demo`/`file` 全通，Q85 PSNR 达标，7" LCD 画面清晰无花屏，`check_typed_doc_symbols.py` 全绿，门禁 B 独立评审 `>= 9.5/10 APPROVE` |
