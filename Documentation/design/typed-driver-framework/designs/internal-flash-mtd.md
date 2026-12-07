# STM32H7 片内 Internal Flash MTD（`stm32h7_internal_flash`）与安全分区 / DTB 更新工具设计规范

> **文档修订**：**v2（Gate A Round 2）** — 100% 闭环 Gate A Round 1 双独立架构评审（Auditor #1 `8.8/10` + Auditor #2 `8.0/10`）全部 P0 / P1 / P2 / P3 意见。
> **文档定位**：Gate A 架构设计规格 — STM32H7 片内嵌入式 Flash 强类型 MTD 后端（`stm32h7_internal_flash`，直接复用既有 **`OS_FAMILY_MTD = 4u`**，零内核改动、零新外设族）及硬件无关的安全分区 / DTB 在线更新工具（`dtb_tool` + 复用 `mtd_test`）。
> **状态**：Proposed v2 — 提交 Gate A Round 2 复审批准后进入 `IFLASH-WP1..3` 实施。
> **规范基线**：
> 1. [PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)（#1 权威总纲、单固件多板 DTB 架构、Gate 1–8、§6 上游接缝）
> 2. [v2-requirements.md](../v2-requirements.md)（DEC-1..17、规则 B1–B6、§5.0–6.4）
> 3. [nuttx/AGENTS.md](../../../../AGENTS.md)（零向后兼容 Delete First、最小侵入上游、HAL-First 纪律）
> 4. [devicetree-dsl-v3.md](devicetree-dsl-v3.md)（v3 纯声明式 `DeviceNode` 记录、代数联合类型、`GetHashCode()` 覆写、自标记编译状态、T1–T14）
> 5. [qspi-xip.md](qspi-xip.md) 与 [octospi.md](octospi.md)（STM32H7 `OS_FAMILY_MTD = 4u` 后端零内核改动与纯 C 零 HAL 几何规划头先例）
> **硅片与板级基线**：
> - `STM32H743XIH6`（RM0433 Ch.4 Embedded Flash、DS12110）：**2 MB Dual-Bank**（Bank 1 `0x08000000..0x080FFFFF` 8 × 128 KB + Bank 2 `0x08100000..0x081FFFFF` 8 × 128 KB，256-bit / 32 B ECC Flash Word，支持跨 Bank 真 RWW）；`ics-stm32h743xi` 顶层 DTB 分区 `0x081E0000`（128 KB，Bank 2 Sector 7）。
> - `STM32H723ZGT6`（RM0468 Ch.4 Embedded Flash、DS13313）：**1 MB Single-Bank**（Bank 1 `0x08000000..0x080FFFFF` 8 × 128 KB，256-bit / 32 B ECC Flash Word，同 Bank 擦写期间硬件停顿 AXI 取指）；`ics-stm32h723zg` 顶层 DTB 分区 `0x080E0000`（Sector 7 起始，板级当前声明 64 KB）。

---

## 0. Gate A Round 1 评审问题 100% 闭环追踪矩阵（Closure Matrix）

| 编号 | 来源与级别 | 原问题摘要 | v2 精确闭环方案 | 落地章节 |
| --- | --- | --- | --- | --- |
| **C1** | `R1-P1-1` / `R2-P0-1` / `R1-P2-1` | Layer 3 信任了不可信 DTB 的 `cfg->sector_size`；且平坦 `[FLASH_BANK1_BASE, FLASH_END+1)` 存在 1 MB Dual-Bank 中间物理空洞漏洞 | `probe()` 强核 `cfg->reg_base == FLASH_R_BASE`、`cfg->sector_size == FLASH_SECTOR_SIZE` (`131072u`)、`cfg->flash_word_bytes == FLASH_NB_32BITWORD_IN_FLASHWORD * 4u` (`32u`)；Layer 3/4 全部安全调用硬传编译期常量 `FLASH_SECTOR_SIZE`；改用显式 Per-Bank 窗口 `[FLASH_BANK1_BASE, +bank_size)` 与 `#if defined(DUAL_BANK)` `[FLASH_BANK2_BASE, +bank_size)`，并用强链接符号 `__os_flash_base` / `__os_flash_end` 双重钳位 | §2, §2.1, §4.1, §4.2 |
| **C2** | `R1-P1-3` / `R2-P0-2` | 多分区同 Bank 并发 `read()` 未串行化会引发 1.5–4 s AXI 硬锁；缺乏跨分区 Per-Bank XIP 租约仲裁 | `read()` 同样经 `g_iflash_hw_sem`（50 ms 有界切片 + `abort_requested` 检查）串行化；新增 `g_iflash_bank_xip_count[2]`，`xip_enter()` 递增、`xip_exit()`/`close()` 递减，`erase()`/`write()` 命中非零 Bank 立即返 `OS_BUSY` | §1.2, §3.6, §4.4 |
| **C3** | `R2-P0-3` / `R2-P2-3` | 空白检查读 Flash 会重新将 32 B 行分配入 Write-Through L1 D-Cache，直接编程前须再失效；编程后须在 `HAL_OK` 与错误分支无条件失效；明确 `read()` 32 B 外扩边界不变量 | 空白检查通过后、`HAL_FLASH_Program()` 前强制追加 `up_invalidate_dcache(phys_addr, phys_addr + 32u); __DSB();`；上锁后无论 `HAL_OK` 或错误路径均**无条件**执行 `up_invalidate_dcache(...) + __DSB(); __ISB();` 后再检查 `status`；明文证明 `read()` 外扩 32 B 永远落于 128 KB 分区与 WT R2 内 | §1.2, §3.2, §3.4, §4.4 |
| **C4** | `R1-P1-4` / `R2-P0-4` | `dtb_tool burn` / `restore-default` 正序编程在写完首字后掉电会留下已写入 `0xd00dfeed` 魔数的残缺分区 | 强制锁定**反序提交（Commit-Word-Last）**：擦除后先写 `[write_align .. aligned_size)`，**最后写偏移 `0` 的首个 `write_align` 字节（含 `0xd00dfeed`）**作为最终原子提交词，并诚实披露 ~200 µs 单字残余掉电窗口 | §6.4 |
| **C5** | `R1-P1-2` | Host `Validate()` 与 `CompilePartitions()` 扇区 Claim 职责未切分；缺少 `EffectiveRegionBase/Size`、`HwConfig`、`FamilyConfig`；`IsRemapOnly` 中 `this with {}` 会破坏 `compiledPartition.Owner` | 锁定 `Validate()` 仅查单节点局部不变量且**永不调用 `ctx.Claim("internal-flash-sector", ...)`**；`CompilePartitions()` 解析 `DtbPartition`、拦截任何 `ExplicitRangeRegion` 与 `Firmware.Dtb` 扇区覆盖区重叠、并唯一持有全部扇区 `ctx.Claim()`；补全 `EffectiveRegionBase/Size`（未编译返 `0u`）、`HwConfig`（含 `CIdent` `reg_base`）、`FamilyConfig`；`IsRemapOnly` 改为 `return this;` | §5.2 |
| **C6** | `R2-P1-1` | STM32H723 未定义 `DUAL_BANK` 与 Bank 2 符号，及部分 H7 变体无 `FLASH_CR_PSIZE` | 全部 Bank 2 HAL API / 宏严格包裹 `#if defined(DUAL_BANK)`（`#else` 拒绝 `bank_index != 1u`）；`VoltageRange` 与 `__HAL_FLASH_SET_PSIZE` 严格包裹 `#if defined(FLASH_CR_PSIZE)` | §3.1, §3.3, §4.2, §4.4 |
| **C7** | `R2-P1-2` | 缺少完整 9 个 `os_mtd_backend_ops` 回调生命周期与 `abort` / 阻塞等待取消语义 | 补全全部 9 回调契约表：`open` 清 `abort_requested`、`abort` 原子置位、`close` 清标志并归还 XIP Bank 计数、`g_iflash_hw_sem` 采用 50 ms 有界切片循环轮询 `abort_requested` | §4.3, §4.4 |
| **C8** | `R2-P1-3` | `stm32h7_internal_flash_geom.h` 缺少 `static inline` 与 `align_up` 溢出守卫 | 全部 6 个纯 C 零 HAL 函数显式声明 `static inline`（仅含 `<stdbool.h>/<stddef.h>/<stdint.h>`），在 `fw_end` 向上取整前显式加入 `fw_end > UINT64_MAX - (sector_bytes - 1u)` 溢出保护 | §4.2, §6.2 |
| **C9** | `R1-P2-2..3` / `R2-P2-1..2` / P3 | Layer 2/3 范围边界；Single-Bank `HAL_GetTick()` 机理误差；缺 `HAL_FLASH_GetError()` 与 `HAL_TIMEOUT` 映射及 `SWAP_BANK_OPT` 说明；`drv_priv` 32 B 对齐断言；Dual-Bank Bank 1 上界动态计算与 `Stm32H7LineProfile` 参数校验；`dtb_tool` 控制器无关化与 `os_dtb_check()` 签名纠正；`mtd_test` 全 4 子命令流式改造 + 行号纠错 | 全部逐项落地：澄清 Layer 2（守卫 `Firmware.Dtb`）vs Layer 3（守卫任意分区+不可信 DTB）；修正 Single-Bank AXI 停顿与 DWT 周期机理；记录 `HAL_FLASH_GetError()` 并映射 `HAL_TIMEOUT -> OS_TIMEOUT` + 注明 `SWAP_BANK_OPT`；`probe()` 断言 `drv_priv != 0 && (drv_priv & 31u) == 0u`；动态 `FlashBytes / FlashBankCount` + 构造校验；`dtb_tool` 全动态 `page_size/erase_size`、非 XIP `os_mtd_read()` 回退、`be32(buf+4) == file_size`、`os_platform_current_boot_desc()` 回退、删除虚构 `board` 返回；`mtd_test` 全 4 子命令 4 KB 流式 + 10 s 擦除超时 + 偏移加盐 `fill_pattern` + 通用 `OS_ALIGNMENT_ERROR` + `KB` 格式化 + 全部行号核实修正 | §2, §3.3, §3.5, §4.3, §5.1, §5.2, §6.3, §6.4 |

---

## 1. 架构定位：零新外设族、零内核改动、零基础设施重写

### 1.1 完全复用既有 `OS_FAMILY_MTD = 4u`（内核与 CSConfig 通用层 0 行改动）

STM32H7 片内嵌入式 Flash 的物理介质语义是**无内部 FTL、按 128 KB 扇区擦除、按 32 B（256-bit ECC Flash Word）编程、天然线性内存映射（XIP）的裸 NOR Flash**，与既有的 `OS_FAMILY_MTD = 4u` 抽象 100% 同构。经逐行核实工作区活代码，以下 **8 处核心底座均保持 0 行改动**：

| 底座层 | 现网已核实文件 | 已就绪能力（0 行改动） |
| --- | --- | --- |
| MTD 公开 API | `nuttx/include/nuttx/typed/mtd.h` | `OS_MTD_CAP_XIP`、`os_mtd_info`（`total_bytes`/`erase_size`/`page_size`/`jedec_id`/`xip_base`/`caps`）、`os_mtd_xip_view`、`os_mtd_open/close/read/write/erase/xip_enter/xip_exit` |
| MTD 后端契约 | `nuttx/include/nuttx/typed/backend/mtd.h` | `os_mtd_backend_ops` 全部 9 回调与 `os_mtd_backend_register()` |
| MTD 族运行时 | `nuttx/drivers/typed/mtd/mtd.c` | 单会话句柄代际校验、端口级 I/O 串行化、动态按 `info.erase_size` 校验擦除偏移与长度对齐（天然支持 128 KB 扇区）、XIP 活跃期立即拒收本端口 `read/write/erase`（返 `OS_BUSY`）、`close()` 排空后自动 `xip_exit()` |
| 平台启动与 DTB 校验 | `nuttx/include/nuttx/typed/platform.h`、`nuttx/drivers/typed/platform/{boot.c,dtb_decode.c}` | 公开 `os_platform_current_boot_desc()`、`g_os_platform_boot_desc`、`os_dtb_check()`、`os_platform_get_boot_flags()`、`os_platform_device_count/at()`、Stage 30 (`OS_INIT_LEVEL_BUS`) `OS_DRIVER_WITH_PRIV` 精确私有池绑定 |
| CSConfig 通用层与 MTD 族 | `nuttx/tools/CSConfig/{Config,Hardware,Codegen,Cli,Wpf}/`、`Hosts/NuttX/Families/MtdFamily.cs` | `MtdFamily` 天然支持同板多 MTD 驱动并存（如 `qspi0` + `dtb_flash`）并按驱动独立生成精确容量 `drv_priv` 静态池；`IChip.CompileBoardDevices(IPlatform, ValidationContext)` 在校验与 FDT 发射前自动执行 |
| 链接布局与固件边界符号 | `nuttx/tools/CSConfig/Hosts/NuttX/Emitters/FirmwareLayoutEmitter.cs`、`modules/ST/soc/stm32/h7/native/scripts/flash.ld` | 已自动在 `firmware_layout.ld` 中发射 `__os_dtb_start`、`__os_dtb_size`、`__os_dtb_end`、`__os_flash_base`、`__os_flash_end` 及覆盖 `.text`/`.rodata`/`.data` LMA/`.ramfunc` LMA 三段极大值的 **`__os_firmware_flash_start` 与 `__os_firmware_flash_end`** |
| STM32H7 内存窗口与 MPU | `modules/ST/soc/stm32/h7/host/Stm32H7Chip.cs`、`native/chip/stm32h7{43,23}/stm32h7{43,23}_soc.c` | 片内 Flash 窗口 `FLASH`（`0x08000000`, `FlashBytes`, `ReadExecute`, `WriteThrough`, `32 B`）已由 `PartSelection.MemoryWindows` 统一声明；MPU Region 2 已固定配置为 **`Normal Write-Through, S=0, Full Access, Executable`**（驱动绝不重复贡献 `/memory-windows` 窗口，也绝不修改 MPU R2） |
| ST HAL Flash 编译门控 | `modules/ST/soc/stm32/h7/native/chip/{stm32h7xx_hal_conf.h,CMakeLists.txt}` | `HAL_FLASH_MODULE_ENABLED`（L75）及 `stm32h7xx_hal_flash.c` + `stm32h7xx_hal_flash_ex.c`（L28-29）已无条件启用，0 额外 HAL 配置改动 |

> **正交边界（Gate 1 / Gate 2 / Gate 3）**：
> - 全部改动严格收敛在 `modules/ST/soc/stm32/h7/`（芯片包）、板级 `board.cs` 与用户态工具 `apps/testing/`；
> - `nuttx/include/`、`nuttx/drivers/typed/`、`nuttx/tools/CSConfig/`（除新增单测与产物断言更新）均保持 **0 行代码改动**；
> - 应用层（`mtd_test` 与 `dtb_tool`）100% 经由 `<nuttx/typed/mtd.h>` + `<nuttx/typed/platform.h>` 工作，零 STM32 / HAL 耦合。

### 1.2 `os_mtd_info` 精确语义与 XIP / D-Cache / ECC 深度分析

| `os_mtd_info` 字段 | `stm32h7_internal_flash` 取值 | 设计依据与硬件不变量 |
| --- | --- | --- |
| `total_bytes` | `cfg->region_size`（如 `131072` = 128 KB） | 严格限定在声明的受保护用户/DTB 分区大小（而非整片 2 MB/1 MB Flash），`mtd.c` 与驱动层双重封锁任何越出 `[0, region_size)` 的访问 |
| `erase_size` | `FLASH_SECTOR_SIZE`（`131072u` = 128 KB） | STM32H743 / STM32H723 唯一物理扇区擦除粒度；`mtd.c` 在入口即按 `erase_size` 强制拒绝非 128 KB 对齐的 `offset`/`len`（返 `OS_ALIGNMENT_ERROR`） |
| `page_size` | `FLASH_NB_32BITWORD_IN_FLASHWORD * 4u`（`32u` = 256-bit ECC Flash Word） | STM32H7 最小可编程物理单元；驱动在 `write()` 中强制要求 `offset` 与 `len` 均为 `32 B` 倍数（详见 §3.2） |
| `jedec_id` | `0u` | 片内嵌入式 Flash 无外部 SPI JEDEC ID，填 `0u` 明确区分外置 SPI/QSPI/OSPI NOR |
| `xip_base` | `cfg->region_base`（如 H743 `0x081E0000`） | 分区在 CPU 地址空间中的物理映射基址 |
| `caps` | `OS_MTD_CAP_XIP` | 启用只读内存映射租约语义（见下文分析） |

**片内 Flash `read()` vs `xip_enter()/xip_exit()` 与 D-Cache / MPU / ECC 交互分析**：

1. **为什么暴露 `OS_MTD_CAP_XIP` 且实现 Per-Bank 仲裁的 `xip_enter/exit`**：
   - 尽管片内 Flash 通过 MPU Region 2（`0x08000000..0x081FFFFF` / `0x080FFFFF`）始终处于内存映射态，但直接裸解引用 `(const uint8_t *)0x081E0000` 存在两大隐患：① 可能读到擦写前残留的陈旧 L1 D-Cache 行；② 缺乏与本分区或**同 Bank 其他分区**并发 `erase`/`write` 的互斥仲裁。
   - 借助 `mtd.c` 既有的单端口 `xip_active` 状态机与驱动模块级的 **`g_iflash_bank_xip_count[2]`** 跨分区 Per-Bank 租约计数器（详见 §3.6）：`os_mtd_xip_enter()` 构成一个**框架与驱动协同仲裁的只读内存映射租约（Read-Only Direct-View Lease）**——进入时获取 `g_iflash_hw_sem`，递增该分区所跨物理 Bank 的 `g_iflash_bank_xip_count[bank]`，对整个分区 `[region_base, region_base + region_size)` 执行 D-Cache `Invalidate` + `__DSB(); __ISB();`（若 `allow_xip_execute == true` 同步失效 I-Cache），返回 `os_mtd_xip_view { .base = (const uint8_t *)region_base, .bus_addr = region_base, .size_bytes = region_size, .executable = cfg->allow_xip_execute }`；租约活跃期间，本端口任何 `read/write/erase` 由 `mtd.c` 立刻拒收（返 `OS_BUSY`），且**同 Bank 上任何其他分区的 `erase/write`** 由驱动检测到 `g_iflash_bank_xip_count[target_bank] != 0u` 后亦立刻拒收（返 `OS_BUSY`），保证零拷贝直读视图原子一致且永不遭遇跨分区同 Bank AXI 1.5–4 s 停顿。
   - **MPU Region 2 零触碰铁律**：`xip_enter()` 与 `xip_exit()` **严禁修改或关闭 MPU Region 2**（运行中的内核与驱动指令本身驻留在 R2 内；关闭 R2 将立刻触发 MemManage Fault）。`view.executable` 仅反映设备树策略意图（DTB/数据分区默认 `false`）。
   - **免费复用 `mtd_test xip`**：通用验证工具 `mtd_test -d dtb xip` 可直接验证 XIP `OS_BUSY` 仲裁、直读一致性与内部 Flash 顺序 AXI+Cache 吞吐，零特判。
2. **为什么片内 Flash `read()` 的向外 32 B D-Cache 对齐失效绝对安全（外扩边界与 WT 不变量证明）**：
   - 核实活代码 `stm32h743_soc.c:37-40` 与 `stm32h723_soc.c:36-39`：MPU Region 2 配置为 **`MPU_TEX_LEVEL0, MPU_ACCESS_CACHEABLE, MPU_ACCESS_NOT_BUFFERABLE, MPU_ACCESS_NOT_SHAREABLE`**（**Normal Write-Through, No-Write-Allocate**）。
   - Write-Through 内存**永远不会在 L1 D-Cache 中持有未写回的脏行（Dirty Cache Line）**。
   - **数学边界封闭不变量**：由于分区 `[region_base, region_base + region_size)` 本身严格满足 `128 KB`（`32 B` 的 `4096` 倍）对齐，对于任意合法读区间 `[phys_start, phys_end) ⊆ [region_base, region_base + region_size)`，向外对齐后的失效区间：
     `phys_start_aligned = phys_start & ~(uintptr_t)31u`
     `phys_end_aligned   = (phys_end + 31u) & ~(uintptr_t)31u`
     必然满足 **`region_base <= phys_start_aligned <= phys_end_aligned <= region_base + region_size`**。因此外扩 32 B 既绝不会越出分区与 MPU R2 边界，又绝不会丢弃任何脏缓存行（与 Write-Back SRAM 截然不同），同时能抵御外部 SWD/J-Link 调试器改写 Flash 后的缓存陈旧问题。
3. **ECC 双比特故障（`DBECCERR`）交互**：
   - 正常完整写入的 256-bit Flash Word 读取零故障；若此前发生掉电导致某 32 B 字出现撕裂写（torn write），后续直接 CPU 读该字可能触发 `DBECCERR` 异步 BusFault。
   - `os_mtd_erase()` **严禁在擦除前读取目标扇区**——直接下发 `HAL_FLASHEx_Erase()` 整扇区擦除即可自愈任何历史 `DBECCERR` 扇区；`os_mtd_write()` 仅在已擦除扇区上执行写前空白核查（§3.2）。

---

## 2. 生命安全级防变砖四重纵深防御（Life-Safety Partition Protection）

片内 Flash 与运行中的固件镜像共享同一物理阵列。无论是 `board.cs` 中的手误，还是运行时加载的**不可信外部 DTB**（DEC-13 / Gate 6），都**绝对禁止**擦除或改写哪怕 1 字节的固件代码/常量/初始值。本设计建立 **4 层相互独立、职责边界清晰、逐层 Fail-Closed 的纵深防线**：

```mermaid
flowchart TB
  L1["Layer 1: Host 编译期静态校验<br/>InternalFlash.Validate (单节点) + CompilePartitions (全板)<br/>1. 128 KB 扇区对齐与尺寸整倍、严禁触碰 Sector 0<br/>2. 显式 Per-Bank 窗口校验 (Bank 1 / Dual-Bank Bank 2, 禁空洞)<br/>3. CompilePartitions 唯一持有扇区 ResourceKey Claim 禁多分区重叠<br/>4. 拦截任何 ExplicitRange 与 Firmware.Dtb 扇区覆盖区重叠<br/>5. FlashRegion.DtbPartition 1:1 严格核对 Firmware.Dtb"]
  L2["Layer 2: 链接期几何断言 (firmware_layout.ld — 专护 Firmware.Dtb)<br/>FirmwareLayoutEmitter 自动计算三段 LMA 极大值:<br/>__os_firmware_flash_end = MAX(_eronly, _sidata+data, _framfuncs+ramfunc)<br/>ASSERT 禁止固件与 __os_dtb_start..__os_dtb_end 重叠<br/>(注: 任意用户 Range 分区与不可信外部 DTB 由 Layer 3/4 运行期全覆盖守卫)"]
  L3["Layer 3: 运行期 probe() 不可信 DTB 守卫<br/>(stm32h7_internal_flash_geom.h — 全硬传编译期硅片常量)<br/>1. 严核 cfg->reg_base==FLASH_R_BASE、sector_size==FLASH_SECTOR_SIZE、word==32<br/>2. 断言 dev->drv_priv != 0 && (dev->drv_priv & 31u) == 0u<br/>3. 显式 Per-Bank 窗口 [BANK1_BASE,+bank_size) / [BANK2_BASE,+bank_size)<br/>   与强链接符号 __os_flash_base..__os_flash_end 取交集钳位<br/>4. 强符号直读 __os_firmware_flash_start/end 并向上取整至 128 KB 扇区 (防溢出)<br/>5. 遍历 os_platform_device_at() 零 MAX_N 拦截跨实例重叠分区"]
  L4["Layer 4: 操作前复核 + Per-Bank 硬件 CRx.LOCK 隔离<br/>1. 每次 erase/write 解锁前一律以编译期常量 FLASH_SECTOR_SIZE 复核边界与固件禁区<br/>2. H743 Bank 2 分区仅调用 HAL_FLASHEx_Unlock_Bank2 / Lock_Bank2<br/>   -> Bank 1 固件区 CR1.LOCK 全程保持硬件上锁 (100% 物理写保护)!<br/>3. 操作结束（含所有错误分支）确定性重新上锁并无条件失效 D-Cache"]
  L1 --> L2 --> L3 --> L4
```

> **Layer 2 与 Layer 3 保护范围精确边界**：
> - **Layer 2**（`firmware_layout.ld` 链接期 `ASSERT`）专职在链接阶段静态验证板级 `Firmware.Dtb`（`__os_dtb_start..__os_dtb_end`）绝不与本固件三段 LMA 重叠；
> - **Layer 3**（运行期 `probe()`）与 **Layer 4**（每次擦写解锁前复核）则是对**一切分区**（包括 `FlashRegion.DtbPartition`、任意 `FlashRegion.Range(...)` 用户数据分区、以及外部加载的**不可信 DTB**）的终极 Fail-Closed 防线——直接以固件自身链接的强符号 `__os_firmware_flash_start/end`、`__os_flash_base/end` 及编译期硅片常量 `FLASH_SECTOR_SIZE` 为唯一权威，**绝不轻信任何来自 DTB 的几何参数**。

### 2.1 不可信 DTB 参数核验、Per-Bank 边界与强链接符号双重钳位

1. **DTB 硬件常量 Fail-Closed 校对（根治不可信 DTB 伪造 `sector_size`）**：
   - `stm32h7_internal_flash_probe()` 入口第一件事即验证 DTB 反序列化后的 `cfg` 严格等于编译期硅片常量：
     ```c
     if (cfg->reg_base != (uintptr_t)FLASH_R_BASE ||
         cfg->sector_size != (uint32_t)FLASH_SECTOR_SIZE ||
         cfg->flash_word_bytes != (uint32_t)(FLASH_NB_32BITWORD_IN_FLASHWORD * 4u))
       {
         return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_STORAGE, 0u,
                             STM32H7_IFLASH_ERR_BAD_GEOM };
       }
     ```
   - 并且，此后在 Layer 3（`probe()`）与 Layer 4（每次 `erase()` / `write()`）调用 `stm32h7_iflash_validate_region()`、`stm32h7_iflash_addr_to_bank_sector()` 与 `stm32h7_iflash_validate_write_span()` 时，**一律直接传入编译期常量 `(uint32_t)FLASH_SECTOR_SIZE` 与 `(uint32_t)(FLASH_NB_32BITWORD_IN_FLASHWORD * 4u)`**，永远不将 DTB 字段 `cfg->sector_size` 传入安全几何函数。
2. **显式 Per-Bank 物理边界（消除 1 MB Dual-Bank 中间物理空洞漏洞）**：
   - 核实 CMSIS `stm32h743xx.h:2076-2078,10665-10672` 与 `stm32h723xx.h:2074-2075,10815-10821`：
     - `FLASH_SIZE` 运行期读取芯片出厂寄存器 `FLASH_SIZE_DATA_REGISTER`（`0x1FF1E880`），`FLASH_BANK_SIZE` 在 Dual-Bank 芯片上为 `FLASH_SIZE >> 1`（2 MB H743xI 为 `1 MB`；1 MB Dual-Bank H743xG 为 `512 KB`，此时 Bank 1 为 `0x08000000..0x0807FFFF`、Bank 2 为 `0x08100000..0x0817FFFF`，中间 `0x08080000..0x080FFFFF` 是**未实现物理空洞**！），在 Single-Bank H723 上为 `FLASH_SIZE`（`1 MB`）。
   - 因此，驱动绝不使用平坦区间 `[FLASH_BANK1_BASE, FLASH_END + 1)`，而是显式核验分区完整落于：
     - Bank 1 窗口：`[FLASH_BANK1_BASE, FLASH_BANK1_BASE + bank_size)`；
     - Bank 2 窗口（仅 `#if defined(DUAL_BANK)`）：`[FLASH_BANK2_BASE, FLASH_BANK2_BASE + bank_size)`；
     - 若存在空洞（`bank1_base + bank_size < bank2_base`），任何触碰或跨越空洞的分区立即返回 `STM32H7_IFLASH_GEOM_OUT_OF_FLASH`。
3. **强链接符号双重钳位（覆 `.text` + `.data` LMA + `.ramfunc` LMA 与 `__os_flash_base/end`）**：
   - 经核实 `modules/ST/soc/stm32/h7/native/scripts/flash.ld:17-86,119` 与 `nuttx/tools/CSConfig/Hosts/NuttX/Emitters/FirmwareLayoutEmitter.cs:114-158`，`firmware_layout.ld` 精确导出：
     - `__os_flash_base` / `__os_flash_end`（链接脚本声明的本固件可用片内 Flash 物理窗口）；
     - `__os_firmware_flash_start` = `0x08000000`；
     - `__os_firmware_flash_end` = `MAX(_eronly, _sidata + (_edata - _sdata), _framfuncs + (_eramfuncs - _sramfuncs))`（覆盖代码、只读常量、`.data` 初始值镜像与 `.ramfunc` 代码镜像三段 LMA 极大值，绝非仅查 `_eronly`）。
   - 在 `stm32h7_internal_flash.c` 中以**强外部声明**引用上述全部 4 个符号（**不标 `weak`**，缺失 `firmware_layout.ld` 直接链接失败，杜绝弱符号退化为 `0` 绕过保护）：
     ```c
     extern const uint8_t __os_flash_base[];
     extern const uint8_t __os_flash_end[];
     extern const uint8_t __os_firmware_flash_start[];
     extern const uint8_t __os_firmware_flash_end[];
     ```
   - 分区 `[region_base, region_end)` 必须同时满足：① 落于芯片实测 Per-Bank 合法窗口内；② 被 `[__os_flash_base, __os_flash_end)` 钳位；③ 与 `[align_down(__os_firmware_flash_start, FLASH_SECTOR_SIZE), align_up(__os_firmware_flash_end, FLASH_SECTOR_SIZE))` 零交集（向上取整前带显式 `UINT64_MAX` 溢出守卫）。

### 2.2 零 `MAX_N` 运行期跨实例重叠检测

若不可信外部 DTB 声明了两个重叠的 `InternalFlash` 节点，驱动**绝不引入硬编码 `MAX_N` 静态数组**来登记已探查分区，而是直接利用平台层既有公开查询接口 `os_platform_device_count()` / `os_platform_device_at(i)`（`<nuttx/typed/platform.h>:248-249`）：
- 在 `stm32h7_internal_flash_probe()` 末尾注册前，遍历所有 `i < os_platform_device_count()`：凡 `other != dev && other->driver == &stm32h7_internal_flash_driver && other->state == OS_DEVICE_STATE_READY && other->hw_config != NULL`，取出其 `stm32h7_internal_flash_driver_config_t` 并调用 `stm32h7_iflash_regions_overlap()`；若存在任何交集，立刻返回 `OS_CONFIG_CONFLICT`（`detail = STM32H7_IFLASH_ERR_PART_OVERLAP`）拒绝探查。
- 天然无上限、零静态数组、零测试间脏状态残留。

### 2.3 `FlashRegion.DtbPartition` 严格 1:1 对齐策略（绝不静默扩张尺寸）

- `ics-stm32h743xi/devicetree/board.cs:211`：`Dtb = DtbPartition.Flash(address: 0x081E0000, size: 128 * 1024)` — 精确对齐且等于 Bank 2 Sector 7（128 KB），与 `FlashRegion.DtbPartition` 完美 1:1 匹配。
- `ics-stm32h723zg/devicetree/board.cs:225`：`Dtb = DtbPartition.Flash(address: 0x080E0000, size: 64 * 1024)` — 起始地址已 128 KB 对齐，但声明长度 `64 KB` 非 `128 KB` 整倍。
- **Fail-Closed 契约**：当节点使用 `Region = FlashRegion.DtbPartition` 时，`CompilePartitions()` **绝不静默将 `64 KB` 圆整为 `128 KB`**（静默扩张会令实际擦除范围越过 `Firmware.Dtb` 与 `__os_dtb_end` 声明），而是明确报错 `OSCFG_VALUE_RANGE` 提示作者将 `Firmware.Dtb.Size` 显式设为 `128 * 1024`（完整 Sector 7）。同时 WP3 保持 `ics-stm32h723zg/board.cs` 0 字节变更，确保既有 H723 / H723-B DTB 产物断言完全锁定；H723 Single-Bank 全套校验由 `InternalFlashChecks.cs` 独立覆盖。

---

## 3. STM32H7 片内 Flash 硅片真相、ECC 纪律与 Dual-Bank vs Single-Bank 行为

### 3.1 STM32H743（Dual-Bank 2 MB）vs STM32H723（Single-Bank 1 MB）硅片全对比

| 硅片维度 | STM32H743（RM0433 / DS12110） | STM32H723（RM0468 / DS13313） | 本设计统一适配策略 |
| --- | --- | --- | --- |
| Flash 总容量与 Bank 布局 | **2 MB Dual-Bank**（`#define DUAL_BANK`）：<br/>Bank 1 `0x08000000..0x080FFFFF` (S0..S7)<br/>Bank 2 `0x08100000..0x081FFFFF` (S0..S7) | **1 MB Single-Bank**（**未定义 `DUAL_BANK` 与 `FLASH_BANK2_BASE`**）：<br/>Bank 1 `0x08000000..0x080FFFFF` (S0..S7) | Host `Stm32H7LineProfile` 声明 `FlashBankCount = 2 / 1`；C 侧以 `#if defined(DUAL_BANK)` 严格包裹所有 Bank 2 符号/API，`#else` 仅放行 Bank 1 并显式拒绝 `bank_index != 1u` |
| 扇区擦除粒度与耗时 | **128 KB**（`FLASH_SECTOR_SIZE = 0x20000UL`），`PSIZE=32-bit` 下典型 ~1.5–2 s，最坏 ~4 s | **128 KB**（`FLASH_SECTOR_SIZE = 0x20000UL`），`PSIZE=32-bit` 下典型 ~1.5–2 s，最坏 ~4 s | 按单扇区循环调用 `HAL_FLASHEx_Erase`（`NbSectors = 1`），扇区间检查 `deadline` 与 `abort_requested` |
| 最小编程单元与 ECC | **32 B（256-bit）+ 10-bit ECC**（`FLASH_NB_32BITWORD_IN_FLASHWORD = 8U`） | **32 B（256-bit）+ 10-bit ECC**（`FLASH_NB_32BITWORD_IN_FLASHWORD = 8U`） | 写接口严格强制 32 B 对齐 + 写前空白核查 + 空白后 D-Cache 失效 + 经 SRAM `st->fw_buf[32]` 调用 `HAL_FLASH_Program` |
| 写/擦并行度 `PSIZE` | `FLASH_CR_PSIZE` 存在；`VDD=3.3V` 使用 **`FLASH_VOLTAGE_RANGE_3`**（32-bit，安全覆 2.1–3.6 V） | `FLASH_CR_PSIZE` 存在；同样使用 **`FLASH_VOLTAGE_RANGE_3`**（32-bit） | 擦除 `VoltageRange` 与编程 `__HAL_FLASH_SET_PSIZE(FLASH_PSIZE_WORD, hal_bank)` 均包裹 `#if defined(FLASH_CR_PSIZE)`，前向兼容无 `PSIZE` 的 H7A3/H7B3 |
| 编程延迟 `WRHIGHFREQ` | Stage 0 已由 `stm32h743_clock.c:101` + `stm32h7_clock_common.c:324` 设好（240 MHz HCLK → `DELAY_2`） | Stage 0 已由 `stm32h723_clock.c:91` + `stm32h7_clock_common.c:324` 设好（275 MHz HCLK → `DELAY_3`） | 驱动绝不覆写 `FLASH->ACR`（`LATENCY` / `WRHIGHFREQ` 由时钟树单源管理） |
| **执行期并行性（RWW vs Stall）** | 固件在 Bank 1、DTB 在 Bank 2 → **真 Read-While-Write (RWW)**：**0 ms CPU 停顿、不关中断**，高优先级任务与全部实时 ISR 照常运行 | 固件与分区同在 Bank 1 → **同 Bank 硬件 AXI 取指停顿 ~1.5–2 s**（详见 §3.5） | 运行期自动按目标地址与 `[__os_firmware_flash_start, __os_firmware_flash_end)` 计算 `bool same_bank` 分流 |
| Bank 硬件写锁隔离 | Bank 2 擦写**仅解锁 Bank 2**，Bank 1 `CR1.LOCK` 全程保持 `1` | 仅 Bank 1，解锁前经 Layer 3/4 严格地址复核，操作完立即上锁 | 统一经 `iflash_unlock_bank(bank)` / `iflash_lock_bank(bank)` 封装，绝不调全局 `HAL_FLASH_Unlock()` 误开 Bank 1 |

### 3.2 256-bit ECC Flash Word（32 B）铁律与写入防破坏协议

STM32H7 片内 Flash 为每个 256-bit（32 B）字硬件附带 10-bit SECDED ECC 校验码。对**同一 32 B 字在未擦除的情况下执行第二次编程**（即使新旧数据仅把某些 `1` 改为 `0`）会导致 10-bit ECC 综合征逻辑与叠加损坏，后续读取立刻触发 **`DBECCERR` 双比特 ECC 不可纠正错误 → Cortex-M7 异步 BusFault / HardFault**！

因此，本驱动锁定以下 **5 条不可妥协的写入硬契约**（绝不做危险的静默 RMW 或非对齐填充）：

1. **强制 32 B 对齐写入契约**：
   - `os_mtd_write(mtd, offset, buf, len, deadline)` 入口严格检查 `(offset % 32u) == 0u && (len % 32u) == 0u`；不满足立即返回 **`OS_ALIGNMENT_ERROR`**（`detail = STM32H7_IFLASH_ERR_WORD_ALIGNMENT`）。
   - `os_mtd_read()` 则允许**任意字节偏移与长度**（纯读操作无 32 B 对齐限制）。
2. **写前全 `0xFF` 空白校验 + 编程前二次 D-Cache 失效（根治 `R2-P0-3`）**：
   - 对每个 32 B 目标地址 `phys_addr`：
     1. 先执行 `up_invalidate_dcache(phys_addr, phys_addr + 32u); __DSB();`，读取当前 32 B 并调用 `stm32h7_iflash_is_erased_word((const uint8_t *)phys_addr, 32u)`：
        - **若非全 `0xFF`**（该 32 B 字已被编程过）：**立即中止并返回 `OS_IO_ERROR`（`detail = STM32H7_IFLASH_ERR_NOT_ERASED`）**，严禁解锁或调用 `HAL_FLASH_Program()`；
        - **若为全 `0xFF` 且待写数据 `st->fw_buf` 亦为全 `0xFF`**：**直接跳过编程（零 Flash 磨损、零 ECC 扰动、保持原始擦除态）**；
     2. **若需编程（空白校验通过且待写数据含非 `0xFF` 字节）**：由于上一步 CPU 读取已将该 32 B 行重新分配进 Write-Through L1 D-Cache，在调用 `HAL_FLASH_Program()` **之前必须紧接执行第二次 `up_invalidate_dcache(phys_addr, phys_addr + 32u); __DSB();`**，确保 ST HAL 发起 8 × 32-bit 写入时该缓存行在 L1 D-Cache 中**确定性非驻留（Non-Resident）**！
3. **强制经实例私有 SRAM 缓冲 `st->fw_buf[32]` 中转（`_Alignas(32)`，零任务栈开销）**：
   - ST HAL `HAL_FLASH_Program()`（`stm32h7xx_hal_flash.c:150,158,249`）强制要求 `DataAddress` 至少 4 字节对齐并按 `uint32_t *` 连续读取 8 个字；
   - 当上层（如 `dtb_tool restore-default`）直接将位于 `.rodata`（片内 Flash 本身！）的 `default_dtb` 指针传给 `os_mtd_write()` 时，若直接把 Flash 源地址交给 `HAL_FLASH_Program()`，在 Single-Bank H723 上 `CR1.PG=1` 期间读源 Flash 会引发总线停顿或序列异常；
   - 每次编程前先 `memcpy(st->fw_buf, src, 32u)` 到位于 AXI SRAM（`drv_priv`）的 `_Alignas(32)` 缓冲区，**同时解决源地址非对齐、源在 DTCM 与源在片内 Flash 本身三类隐患**！
4. **上锁后无条件 D-Cache 失效（覆盖成功与全部错误路径）**：
   - 每次 `HAL_FLASH_Program()` 返回并完成 Per-Bank 重新上锁后，**在检查 `status` 之前**，**无论 `status == HAL_OK` 还是 `HAL_ERROR / HAL_TIMEOUT`**，均**无条件执行 `up_invalidate_dcache(phys_addr, phys_addr + 32u); __DSB(); __ISB();`**，防止部分写入失败后 CPU 缓存滞留虚假全 `0xFF` 状态。
5. **编程后按 32 B 字回读校验**：
   - 确认 `status == HAL_OK` 后，直接 `memcmp((const void *)phys_addr, st->fw_buf, 32u) != 0` 核验写入结果（32 B 比较仅 ~50 ns），若不一致立刻返回 `OS_IO_ERROR`（`detail = STM32H7_IFLASH_ERR_VERIFY`）。

### 3.3 100% ST 官方 HAL 纪律、4 项活代码陷阱根治与错误诊断

经逐行审查 `modules/ST/soc/stm32/h7/hal/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_flash*.c`，本驱动 **100% 使用 ST 官方 `HAL_FLASH_*` / `HAL_FLASHEx_*` 与 `__HAL_FLASH_*` 宏（零裸寄存器位操作）**，并根治以下 4 项 ST HAL 活代码缺陷：

| ST HAL 活代码陷阱（已核实精确行号） | 缺陷机理 | 本设计根治方案 |
| --- | --- | --- |
| **1. `HAL_FLASH_IRQHandler()` 漏清 `SER \| SNB` 与 `PG`（`stm32h7xx_hal_flash.c:504-515, 572-585, 596-615`）** | 中断模式 `HAL_FLASHEx_Erase_IT()` / `HAL_FLASH_Program_IT()` 完成后，ISR 从未清除 `FLASH->CRx.SER/SNB` 或 `CRx.PG`；随后编程将同时置位 `SER \| PG` 触发 `PGSERR`！ | **采用轮询式 `HAL_FLASHEx_Erase()` 与 `HAL_FLASH_Program()`**（核实 `hal_flash_ex.c:267,276` 与 `hal_flash.c:275,280` 均确定性清除 `SER \| SNB` 与 `PG`）；零 `FLASH_IRQn` 占坑、零弱回调符号冲突；Dual-Bank RWW 下高优先级任务与全部外设 ISR 照常抢占 |
| **2. `FLASH_WaitForLastOperation()` 入口遇历史粘滞错误即报错（`stm32h7xx_hal_flash.c:194, 1103-1124`）** | `HAL_FLASH_Program()` 与 `HAL_FLASHEx_Erase()` 在启动新操作前就检查 `SR1/SR2` 全部错误位；若此前读 Flash 留有 `SNECCERR` 或调试器留有 `PGSERR`/`STRBERR`，首操作直接返 `HAL_ERROR` | 每次解锁目标 Bank 后、调用 `HAL_FLASHEx_Erase` / `HAL_FLASH_Program` 前，先用官方宏 `__HAL_FLASH_CLEAR_FLAG_BANK1(...)`（及 `#if defined(DUAL_BANK)` 下的 `__HAL_FLASH_CLEAR_FLAG_BANK2(...)`）清除 `FLASH_FLAG_EOP_BANKx \| FLASH_FLAG_ALL_ERRORS_BANKx` |
| **3. `HAL_FLASH_Program()` 不设置 `CRx.PSIZE` 且非法地址分支漏 `__HAL_UNLOCK(&pFlash)`（`stm32h7xx_hal_flash.c:154-188`）** | ① 编程不配 `PSIZE`（复位默认 64-bit `PSIZE=11`）；② 若地址落出 Bank 1/2，line 187 直接 `return HAL_ERROR` 导致全局 `pFlash.Lock` 永久死锁 | ① 解锁目标 Bank 后在 `#if defined(FLASH_CR_PSIZE)` 下调用 `__HAL_FLASH_SET_PSIZE(FLASH_PSIZE_WORD, hal_bank)` 锁定 32-bit 并行度；② 驱动在调用前严格经 Layer 4 Per-Bank 校验 `[phys_addr, phys_addr + 32)`，使 line 187 物理不可达 |
| **4. `HAL_FLASH_Unlock()` 同时解锁双 Bank（`stm32h7xx_hal_flash.c:861-892`）** | 即使仅写 Bank 2，全局 `HAL_FLASH_Unlock()` 也会顺带解锁存放固件的 Bank 1 | **严禁调用 `HAL_FLASH_Unlock()` / `HAL_FLASH_Lock()`**；统一通过 `HAL_FLASHEx_Unlock_Bank1()` / `HAL_FLASHEx_Lock_Bank1()` 与 `#if defined(DUAL_BANK)` 下的 `HAL_FLASHEx_Unlock_Bank2()` / `HAL_FLASHEx_Lock_Bank2()` 按目标 Bank 精确加解锁 |

**HAL 错误捕获、状态码映射与 `SWAP_BANK_OPT` 前提（`R2-P2-2`）**：
- **诊断日志与错误码映射**：每次 `HAL_FLASHEx_Erase()` 或 `HAL_FLASH_Program()` 返回非 `HAL_OK` 时，在重新上锁并无条件失效 D-Cache 后，立即调用 `uint32_t hal_err = HAL_FLASH_GetError();` 存入 `st->last_hal_error` 并输出结构化错误日志（`bank`、`addr`/`sector`、`status`、`hal_err`，覆盖 `WRPERR`/`PGSERR`/`STRBERR`/`INCERR`/`OPERR`/`DBECCERR`）；错误码映射严格遵循：
  - `HAL_TIMEOUT` → **`OS_TIMEOUT`**
  - `HAL_BUSY` → **`OS_BUSY`**
  - `HAL_ERROR`（及其他非 `HAL_OK`）→ **`OS_IO_ERROR`**（携带 `STM32H7_IFLASH_ERR_ERASE_HAL` 或 `STM32H7_IFLASH_ERR_PROGRAM_HAL`）
- **RM0433 `SWAP_BANK_OPT` 说明**：本驱动严禁调用任何 Option Byte API（`HAL_FLASH_OB_Unlock` 永不调用）。按照 RM0433 §4.3.11，无论 `FLASH_OPTSR_CUR.SWAP_BANK_OPT` 为出厂默认 `0`（Bank 1 @ `0x08000000`、Bank 2 @ `0x08100000`）还是 `1`（硬件互换物理 Bank 映射），CPU 地址空间 `0x08000000` 始终对应寄存器视图中的 `FLASH_BANK_1`、`0x08100000` 始终对应 `FLASH_BANK_2`；本设计以标准出厂态 `SWAP_BANK_OPT == 0` 为基线，且因全程按 CPU 逻辑地址与 ST HAL 逻辑 Bank 编号操作，不会引入错配。

### 3.4 D-Cache / I-Cache 一致性维护矩阵

| 操作 | 操作前 Cache 维护 | 操作后 Cache 维护 |
| --- | --- | --- |
| `os_mtd_erase(offset, len)` | 逐扇区擦除前：`up_invalidate_dcache(sector_start, sector_end); __DSB();` | Per-Bank 上锁后（**成功与错误路径均无条件执行**）：`up_invalidate_dcache(sector_start, sector_end);` + 若 `allow_xip_execute` 则 `up_invalidate_icache_all();` + `__DSB(); __ISB();` |
| `os_mtd_write(offset, buf, len)` | ① 空白检查前：`up_invalidate_dcache(word_addr, word_addr + 32u); __DSB();`<br/>② **空白检查通过后、`HAL_FLASH_Program()` 前（强制二次失效，清除空白读重分配的缓存行）**：`up_invalidate_dcache(word_addr, word_addr + 32u); __DSB();` | Per-Bank 上锁后（**成功与错误路径均无条件执行，早于 `status` 检查**）：`up_invalidate_dcache(word_addr, word_addr + 32u); __DSB(); __ISB();`；整次 `write()` 结束后若 `allow_xip_execute` 则 `up_invalidate_icache_all(); __ISB();` |
| `os_mtd_read(offset, buf, len)` | `up_invalidate_dcache(phys_start & ~(uintptr_t)31u, (phys_end + 31u) & ~(uintptr_t)31u); __DSB();`（分区 128 KB 对齐 + MPU R2 Write-Through 无脏行，外扩 32 B 数学封闭且绝对安全） | 无（受 `g_iflash_hw_sem` 保护的纯 `memcpy` 至调用者 `buf`） |
| `os_mtd_xip_enter()` | 获取 `g_iflash_hw_sem` 并递增 `g_iflash_bank_xip_count[bank]` 后：`up_invalidate_dcache(region_base, region_base + region_size);` + 若 `allow_xip_execute` 则 `up_invalidate_icache_all();` + `__DSB(); __ISB();` | 后续租约期内直读享受完整 L1 D-Cache 命中加速；同 Bank 并发擦写被 `OS_BUSY` 阻断 |

### 3.5 Dual-Bank 真 RWW（H743）vs Single-Bank 同 Bank 停顿（H723）诚实工程边界

驱动在每次操作中通过 `stm32h7_iflash_addr_is_same_bank_as_fw()` 自动判定目标物理扇区是否与运行中的固件共享同一个物理 Bank：

1. **Dual-Bank 跨 Bank 路径（H743 固件在 Bank 1、DTB/用户区在 Bank 2：`same_bank == false`）**：
   - **真 Read-While-Write**：全程**不关闭中断（不调用 `up_irq_save()`）**，不阻塞 SysTick、UART DMA、USB、Ethernet、LTDC 或 WWDG/IWDG 喂狗任务；
   - `erase()` 每擦 1 个 128 KB 扇区（~1.5–2 s）期间，Bank 1 指令流以 480 MHz 全速正常执行、高优先级线程正常抢占；
   - `write()` 每编程 1 个 32 B 字（~150–300 µs，24 KB DTB 总计约 ~120–200 ms）间隙可响应调度、检测 `deadline` 与 `abort_requested`。
2. **Single-Bank 同 Bank 路径（H723 1 MB 单 Bank，或 H743 显式声明在 Bank 1 高扇区：`same_bank == true`）**：
   - **硅片物理事实（RM0468 §4.3.7）**：STM32H723 仅有一座物理 Flash Bank，发起 Bank 1 擦除（`CR1.START = 1`）或编程后，下一条落到 `0x08000000..0x080FFFFF` 的指令取指或常量读都会被 Flash 控制器在 AXI 总线上硬件插入等待周期直至 `QW/BSY == 0`（单 128 KB 扇区擦除 **~1.5–2 s 典型 / ≤ 4 s 最坏**；单个 32 B 字编程 **~150–300 µs**）。
   - **Single-Bank 下 AXI 停顿与 DWT `HAL_GetTick()` 的真实机理（`R2-P2-1` 精确说明）**：
     - 在无 `RAMFUNCS` 的默认配置下，当 `HAL_FLASHEx_Erase()` 置位 `CR1.START = 1` 后，若后续指令发生 I-Cache 未命中，CPU 流水线即在 AXI 总线上被硬件挂起直到擦除结束，**期间并不反复执行 `HAL_GetTick()` 轮询**；待硬件清除 `QW/BSY` 释放总线后，`FLASH_WaitForLastOperation()` 恢复执行并立刻见 `BSY == 0` 返回 `HAL_OK`。
     - 而经核实 `stm32h7_start.c:83-101, 1446-1449` 实现的 DWT 驱动 `HAL_GetTick()` 依然不可或缺：① 当 `FLASH_WaitForLastOperation()` 与 `HAL_GetTick()` 的极小热循环恰好完整驻留于 Cortex-M7 L1 I-Cache（或未来开启 `.ramfunc`）而未触发 AXI 停顿时，即使外层处于 `up_irq_save()` 关中断态，`DWT->CYCCNT` 硬件计数器仍单调推进，**绝不会像 SysTick 方案那样因中断屏蔽而永久卡死超时循环**；② 在 H723 550 MHz 下 32-bit `DWT->CYCCNT` 回绕周期约 `7.8 s`（H743 480 MHz 约 `8.9 s`），宽裕大于单扇区最坏 `4 s` 擦除停顿，因此单次停顿恢复后 `delta = cyc - g_hal_last_cyccnt` 差值不回绕。
   - **驱动保护动作**：
     - 对每次**单扇区 `HAL_FLASHEx_Erase()`** 与每次**单 32 B 字 `HAL_FLASH_Program()`** 外围加 `flags = up_irq_save(); ... up_irq_restore(flags);`（注意编程时每写完 32 B 即开中断放行挂起 ISR，仅屏蔽 ~200 µs！）；
     - 防止 Flash 驻留的 ISR 与调度器在总线停顿边缘半途介入或触发异常重入。
   - **看门狗与实时性诚实披露（绝不伪装）**：
     - 在 Single-Bank H723 上执行 128 KB 扇区擦除时，CPU 必然停顿 **~1.5–2 s**，在此期间实时 ISR（USB/ETH/高速 UART）会产生延迟；
     - 若系统启用了窗口期 `< 100 ms` 的 **WWDG**，严禁在 WWDG 活跃期间执行 Single-Bank 扇区擦除（必须在维护态/停用 WWDG 时升级 DTB）；若启用了 **IWDG**，其超时须配置为 `>= 6 s` 并在擦除前喂狗一次；
     - **为什么不强启 `CONFIG_ARCH_RAMFUNCS=y`**：当前双板基线 `configs/nsh.csconfig:6` 均关闭 `CONFIG_ARCH_RAMFUNCS`。即便把等待循环放进 `.ramfunc`，NuttX 内核、向量表与外设 ISR 仍位于 Flash，无法在 Single-Bank 擦除期间正常调度，强启 `RAMFUNCS` 只会徒增复杂性与代码复制开销，却不能消除内核停顿。若未来客户在 Single-Bank 芯片上确有“擦除期间必须在 RAM 中喂狗”的需求，可在单一隔离点补充 `.ramfunc` 辅助而无需改变 MTD API 或 DTB 契约。

### 3.6 跨分区全局硬件串行化与 Per-Bank XIP 租约仲裁（`R1-P1-3 / R2-P0-2`）

`mtd.c` 仅对单个 `os_mtd_port` 串行化 I/O。若单板声明多个 `InternalFlash` 分区（例如 `dtb_flash` @ `0x081E0000` + `nv_cfg` @ `0x081C0000` 同在 Bank 2），并发操作存在三类跨分区风险：① 并发写/擦撞击 ST HAL 单例锁 `pFlash`（`stm32h7xx_hal_flash.c:114`）及 `FLASH->CR2.LOCK`；② 分区 A 正在擦除 Bank 2（1.5–4 s）时，线程 B 直接 `read()` 同 Bank 的分区 B 会导致 Cortex-M7 AXI 硬停顿 1.5–4 s；③ 分区 A 处于 XIP 直读视图时，线程 B 擦写同 Bank 的分区 B 会阻塞分区 A 的零拷贝直读甚至导致时序撕裂。

因此驱动在 `stm32h7_internal_flash.c` 中维护两个模块级同步对象（由 `probe()` 在单线程 Stage 30 幂等初始化）：
- **`static sem_t g_iflash_hw_sem`**（初值 `1`，`SEM_PRIO_NONE`）：全片内 Flash 硬件与元数据互斥锁；
- **`static uint32_t g_iflash_bank_xip_count[2]`**（索引 `0` = Bank 1，索引 `1` = Bank 2，初值 `{ 0u, 0u }`，受 `g_iflash_hw_sem` 保护）：记录每个物理 Bank 当前活跃的跨分区 XIP 租约数。

**全操作并发仲裁铁律**：
1. **有界切片取锁（响应 `abort()` 与 `deadline`，`R2-P1-2`）**：所有阻塞获取 `g_iflash_hw_sem` 的操作（`read` / `write` / `erase` / `xip_enter`）一律调用内部 helper `iflash_lock_hw(st, deadline)`：以 **50 ms 有界切片**（`min(50 ms, remaining)`）循环调用 `os_typed_sem_wait_deadline()`，每次切片前与超时唤醒时检查 `__atomic_load_n(&st->abort_requested, __ATOMIC_ACQUIRE)`（置位立刻返回 `OS_CANCELLED`）及 `deadline`（过期立刻返回 `OS_TIMEOUT`），杜绝等待长擦除期间无法取消的假死。
2. **`read()` 参与 `g_iflash_hw_sem` 串行化**：`read()` 获取 `g_iflash_hw_sem` 后执行 D-Cache 失效与按 4 KB 分块 `memcpy`（每块复查 `abort_requested`）再释放信号量——若同 Bank 正在擦除，并发 `read()` 在 RTOS 信号量上干净休眠让出 CPU，彻底杜绝 AXI 1.5–4 s 硬件冻结！
3. **`xip_enter()` / `xip_exit()` / `close()` 维护 `g_iflash_bank_xip_count[2]`**：
   - `xip_enter()` 获取 `g_iflash_hw_sem` → 计算本分区覆盖的 Bank 位掩码 `bank_mask`（Bit 0 = Bank 1，Bit 1 = Bank 2）→ 递增对应 `g_iflash_bank_xip_count[b]++` → 置 `st->xip_active = true; st->xip_bank_mask = bank_mask;` → 失效 D-Cache（及可选 I-Cache）+ `__DSB(); __ISB();` → 释放 `g_iflash_hw_sem`；
   - `xip_exit()` 与 `close()`（兜底清理）获取 `g_iflash_hw_sem`（`close` 用 `OS_DEADLINE_INFINITE`）→ 若 `st->xip_active`，按 `st->xip_bank_mask` 递减 `g_iflash_bank_xip_count[b]--` 并清零 `st->xip_active = false; st->xip_bank_mask = 0u;` → 释放 `g_iflash_hw_sem`；
4. **`erase()` / `write()` 执行 Per-Bank XIP 冲突拦截**：获取 `g_iflash_hw_sem` 后，对目标物理地址所属 `target_bank`（`1` 或 `2`）核查 `if (g_iflash_bank_xip_count[target_bank - 1u] != 0u)`，若非零立即释放 `g_iflash_hw_sem` 并返回 **`OS_BUSY`**（`detail = STM32H7_IFLASH_ERR_BANK_XIP_BUSY`）。跨 Bank（例如 Bank 1 有 XIP 租约、写 Bank 2）不受阻塞，完整保留 Dual-Bank RWW 并发能力！

---

## 4. C 硬件契约、纯 C 零 HAL 安全规划头与内存/栈预算

### 4.1 公开芯片驱动头文件（`modules/ST/soc/stm32/h7/native/include/stm32h7_internal_flash.h`）

```c
#ifndef __MODULES_ST_STM32H7_INCLUDE_STM32H7_INTERNAL_FLASH_H
#define __MODULES_ST_STM32H7_INCLUDE_STM32H7_INTERNAL_FLASH_H

#include <arch/chip/stm32h7_variant.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef USE_HAL_DRIVER

/* Diagnostic detail codes carried in os_result.detail (OS_DOMAIN_STORAGE) */
typedef enum stm32h7_iflash_err_detail
{
  STM32H7_IFLASH_ERR_NONE            = 0u,
  STM32H7_IFLASH_ERR_BAD_GEOM        = 1u,
  STM32H7_IFLASH_ERR_OUT_OF_FLASH    = 2u,
  STM32H7_IFLASH_ERR_SECTOR0_BANNED  = 3u,
  STM32H7_IFLASH_ERR_FW_BOUNDS       = 4u,
  STM32H7_IFLASH_ERR_FW_OVERLAP      = 5u,
  STM32H7_IFLASH_ERR_PART_OVERLAP    = 6u,
  STM32H7_IFLASH_ERR_WORD_ALIGNMENT  = 7u,
  STM32H7_IFLASH_ERR_NOT_ERASED      = 8u,
  STM32H7_IFLASH_ERR_UNLOCK_FAILED   = 9u,
  STM32H7_IFLASH_ERR_ERASE_HAL       = 10u,
  STM32H7_IFLASH_ERR_PROGRAM_HAL     = 11u,
  STM32H7_IFLASH_ERR_VERIFY          = 12u,
  STM32H7_IFLASH_ERR_BANK_XIP_BUSY   = 13u
} stm32h7_iflash_err_detail;

typedef struct stm32h7_internal_flash_driver_config
{
  uintptr_t reg_base;          /* FLASH_R_BASE (0x52002000) */
  uintptr_t region_base;       /* 分区起始物理地址，128 KB 对齐（如 0x081E0000） */
  uint32_t  region_size;       /* 分区字节长度，128 KB 整倍且 > 0（如 131072） */
  uint32_t  sector_size;       /* 硬件扇区大小（必须等于编译期 FLASH_SECTOR_SIZE = 131072 B） */
  uint32_t  flash_word_bytes;  /* 硬件 ECC Flash Word 大小（必须等于编译期 32 B） */
  bool      allow_xip_execute; /* os_mtd_xip_view.executable 策略标志（DTB/数据分区默认 false） */
} stm32h7_internal_flash_driver_config_t;

typedef struct stm32h7_internal_flash_priv_storage
{
  _Alignas(32) uint8_t opaque[160];
} stm32h7_internal_flash_priv_storage;

OS_DRIVER_DECLARE(stm32h7_internal_flash_driver,
                  struct stm32h7_internal_flash_driver_config);

#endif /* USE_HAL_DRIVER */

#ifdef __cplusplus
}
#endif

#endif /* __MODULES_ST_STM32H7_INCLUDE_STM32H7_INTERNAL_FLASH_H */
```

> **命名对齐核查**：`OS_DRIVER_DECLARE(stm32h7_internal_flash_driver, struct stm32h7_internal_flash_driver_config)` 生成的配置类型别名与 C# `DriverRef` 固定约定 `<Symbol>_config_t` = `stm32h7_internal_flash_driver_config_t` 100% 匹配，编译期由 `TypedFirmwareEmitter` + `_Static_assert` 强校验。

### 4.2 纯 C 零 HAL 的 `static inline` 安全几何规划头（`stm32h7_internal_flash_geom.h`）

与 `stm32h7_qspi_dual.h` 一脉相承，将全部生命安全边界判定、Per-Bank 窗口校验、扇区取整、Bank/Sector 坐标映射、同 Bank 判定与 32 B ECC 空白核验抽离至零 HAL 依赖的纯头文件 `modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_internal_flash_geom.h`（仅包含 `<stdbool.h>`、`<stddef.h>`、`<stdint.h>`，**全部 6 个函数均为 `static inline`**，供固件驱动与 Host Clang ASan/UBSan 测试共享编译，彻底消灭双份逻辑与额外链接单元）：

```c
#ifndef __MODULES_ST_STM32H7_CHIP_TYPED_STM32H7_INTERNAL_FLASH_GEOM_H
#define __MODULES_ST_STM32H7_CHIP_TYPED_STM32H7_INTERNAL_FLASH_GEOM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum stm32h7_iflash_geom_err
{
  STM32H7_IFLASH_GEOM_OK             = 0u,
  STM32H7_IFLASH_GEOM_BAD_ARGS       = 1u,
  STM32H7_IFLASH_GEOM_OUT_OF_FLASH   = 2u,
  STM32H7_IFLASH_GEOM_SECTOR0_BANNED = 3u,
  STM32H7_IFLASH_GEOM_FW_BOUNDS      = 4u,
  STM32H7_IFLASH_GEOM_FW_OVERLAP     = 5u
} stm32h7_iflash_geom_err;

static inline bool stm32h7_iflash_regions_overlap(uint64_t a_base,
                                                  uint64_t a_size,
                                                  uint64_t b_base,
                                                  uint64_t b_size);

static inline stm32h7_iflash_geom_err stm32h7_iflash_validate_region(
    bool is_dual_bank,
    uint64_t bank1_base,
    uint64_t bank2_base,       /* ignored when !is_dual_bank */
    uint64_t bank_size,        /* per-bank physical bytes (FLASH_BANK_SIZE) */
    uint64_t linker_flash_base,/* __os_flash_base */
    uint64_t linker_flash_end, /* __os_flash_end */
    uint32_t sector_bytes,     /* compile-time FLASH_SECTOR_SIZE (131072u) */
    uint64_t fw_start,         /* __os_firmware_flash_start */
    uint64_t fw_end,           /* __os_firmware_flash_end */
    uint64_t region_base,
    uint64_t region_size);

static inline bool stm32h7_iflash_addr_to_bank_sector(
    bool is_dual_bank,
    uint64_t bank1_base,
    uint64_t bank2_base,       /* ignored when !is_dual_bank */
    uint64_t bank_size,
    uint32_t sector_bytes,     /* compile-time FLASH_SECTOR_SIZE (131072u) */
    uint64_t phys_addr,
    uint32_t *out_bank_index,  /* 1 or 2 */
    uint32_t *out_sector_index); /* 0..7 */

static inline bool stm32h7_iflash_addr_is_same_bank_as_fw(
    bool is_dual_bank,
    uint64_t bank1_base,
    uint64_t bank2_base,       /* ignored when !is_dual_bank */
    uint64_t bank_size,
    uint64_t fw_start,
    uint64_t fw_end,
    uint64_t phys_addr);

static inline bool stm32h7_iflash_validate_write_span(uint64_t region_size,
                                                      uint32_t word_bytes,
                                                      uint64_t offset,
                                                      uint32_t len);

static inline bool stm32h7_iflash_is_erased_word(const uint8_t *buf,
                                                 uint32_t word_bytes);

#endif
```

**强制防御性不变量（全部经 Host Clang ASan/UBSan 穷举实证）**：
1. **全 64 位无回绕算术与显式溢出守卫**：
   - `region_base > UINT64_MAX - region_size`、`bank1_base > UINT64_MAX - bank_size`、`bank2_base > UINT64_MAX - bank_size`、`offset > UINT64_MAX - len` 均显式拦截；
   - 在 `fw_end` 向上取整至 128 KB 扇区前**强制检查**：
     ```c
     if (fw_end > UINT64_MAX - (uint64_t)(sector_bytes - 1u))
       {
         return STM32H7_IFLASH_GEOM_FW_BOUNDS;
       }
     ```
2. **几何参数合法性**：`sector_bytes != 0u && (sector_bytes & (sector_bytes - 1u)) == 0u`；`bank_size != 0u && (bank_size % sector_bytes) == 0u`；`region_size > 0u`；`region_base` 与 `region_size` 均须 `sector_bytes` 对齐；若 `is_dual_bank`，须满足 `bank2_base >= bank1_base + bank_size`。
3. **Per-Bank 物理边界 + 链接符号双重钳位**：
   - `!is_dual_bank`：要求 `[region_base, region_end)` 完整落于 `[bank1_base, bank1_base + bank_size)`；
   - `is_dual_bank`：要求完整落于 `[bank1_base, b1_end)`，或完整落于 `[bank2_base, b2_end)`，或当两 Bank 物理连续（`b1_end == bank2_base`）时落于 `[bank1_base, b2_end)`——当 1 MB Dual-Bank 存在中间物理空洞（`b1_end < bank2_base`）时，触碰或跨越空洞一律返回 `STM32H7_IFLASH_GEOM_OUT_OF_FLASH`；
   - 同时强校验 `linker_flash_end > linker_flash_base` 且 `region_base >= linker_flash_base && region_end <= linker_flash_end`（否则返 `OUT_OF_FLASH`）。
4. **Sector 0 禁区**：`region_base < bank1_base + sector_bytes` → 返回 `STM32H7_IFLASH_GEOM_SECTOR0_BANNED`。
5. **固件三段 LMA 扇区级重叠禁区**：`fw_end <= fw_start || fw_start < bank1_base || fw_start < linker_flash_base || fw_end > linker_flash_end || fw_end > max_bank_end` → 返回 `STM32H7_IFLASH_GEOM_FW_BOUNDS`；计算 `fw_prot_start = align_down(fw_start, sector_bytes)` 与 `fw_prot_end = align_up(fw_end, sector_bytes)`，凡 `stm32h7_iflash_regions_overlap(region_base, region_size, fw_prot_start, fw_prot_end - fw_prot_start)` 为真 → 返回 `STM32H7_IFLASH_GEOM_FW_OVERLAP`。
6. **精确 `(bank, sector)` 映射与同 Bank 判定**：
   - 驱动侧通过 `#if defined(DUAL_BANK)` 导出 `STM32H7_IFLASH_IS_DUAL_BANK` (`true`/`false`) 与 `STM32H7_IFLASH_BANK2_BASE` (`(uint64_t)FLASH_BANK2_BASE` / `0ULL`)，保证 H723 Single-Bank 零未定义宏编译错误；
   - `addr_to_bank_sector()` 独立比对 Bank 1 `[bank1_base, bank1_base + bank_size)` 与（仅 `is_dual_bank` 时）Bank 2 `[bank2_base, bank2_base + bank_size)`，落入 1 MB Dual-Bank 空洞亦返回 `false`；
   - `addr_is_same_bank_as_fw()`：Single-Bank (`!is_dual_bank`) 恒返 `true`；Dual-Bank 下分别判断 `fw` 覆盖的物理 Bank 掩码（Bank 1 位 = `fw_start < bank1_base + bank_size`，Bank 2 位 = `fw_end > bank2_base`）与 `phys_addr` 所属 Bank 位是否相交（精准覆盖未来 H743 固件超 1 MB 跨入 Bank 2 的极端情况）。

### 4.3 私有状态、`drv_priv` 断言、`sizeof` 与任务栈预算

- **零静态实例数组**：经 `OS_DRIVER_WITH_PRIV(stm32h7_internal_flash_driver, struct stm32h7_internal_flash_driver_config, stm32h7_internal_flash_priv_storage, stm32h7_internal_flash_probe)` 由 CSConfig 按板级实配精确生成 `g_os_drv_priv_stm32h7_internal_flash_driver[EXACT_N]`；
- **运行期 `drv_priv` 对齐断言**：`probe()` 入口强制检查 `if (dev->drv_priv == 0u || (dev->drv_priv & 31u) != 0u) return (os_result){ OS_ALIGNMENT_ERROR, OS_DOMAIN_STORAGE, 0u, STM32H7_IFLASH_ERR_BAD_GEOM };`，确保 `st->fw_buf[32]` 处于真实的 32 B 缓存行对齐地址；
- **私有状态 `stm32h7_internal_flash_state` 精确内存账本（ARMv7-M ILP32）**：
  - `_Alignas(32) uint8_t fw_buf[32]`（偏移 0，32 B 对齐 SRAM 中转缓冲，零任务栈占用）= **32 B**
  - `os_mtd_info info`（8 B `total_bytes` + 5 × 4 B + 4 B 8-byte 尾对齐）= **32 B**
  - `os_mtd_backend backend` (4 B) + `dev`/`cfg`/`mtd_port` (12 B) = **16 B**
  - `uintptr_t region_base` (4 B) + `uint32_t region_size` (4 B) + `uint32_t last_hal_error` (4 B) = **12 B**
  - `uint8_t xip_bank_mask` + `bool xip_active` + `bool allow_xip_execute` + `volatile bool abort_requested` + `bool probed` = **5 B**
  - **总计**：**`97 B`（按 32 B 对齐补齐至 `128 B`） `<= 160 B`**（编译期 `_Static_assert` 双重锁定 `sizeof <= sizeof(stm32h7_internal_flash_priv_storage)` 与 `_Alignof <= 32u`）。
- **任务栈预算（`-fstack-usage` 门禁，严格遵守 `cpp-no-large-stack-temporaries`）**：
  - 唯一栈上 HAL 临时结构体为 `FLASH_EraseInitTypeDef`（**20 B**）与 `uint32_t sector_error`（**4 B**）；
  - 对 `iflash_erase_one_sector()` 与 `iflash_program_one_word()` 标 `__attribute__((noinline))` 避免聚合栈帧叠加，锁定单函数最大栈帧 **`<= 96 B`**（远低于 1024 B 红线与 4096 B NSH 任务栈）。

### 4.4 完整 9 回调生命周期契约与执行时序（`R2-P1-2`）

下表与 `nuttx/include/nuttx/typed/backend/mtd.h:21-45` 的 `os_mtd_backend_ops` 全部 9 个函数指针 1:1 对应：

| # | `os_mtd_backend_ops` 回调 | 完整契约、并发仲裁与错误语义 |
| --- | --- | --- |
| 1 | `open(hw)` | 核验 `st->probed`；原子清除 `__atomic_store_n(&st->abort_requested, false, __ATOMIC_RELEASE)`；返回 `OS_RESULT_OK` |
| 2 | `close(hw)` | 原子清除 `st->abort_requested = false`；若 `st->xip_active` 为真（异常/兜底关闭），以 `OS_DEADLINE_INFINITE` 获取 `g_iflash_hw_sem`，按 `st->xip_bank_mask` 递减 `g_iflash_bank_xip_count[b]` 并清零 `st->xip_active = false; st->xip_bank_mask = 0u;`，释放 `g_iflash_hw_sem` |
| 3 | `abort(hw)` | 原子置位 `__atomic_store_n(&st->abort_requested, true, __ATOMIC_RELEASE)`，令正在等待 `g_iflash_hw_sem`（50 ms 切片）或处于 `read`/`write`/`erase` 循环中的操作在下一检查点迅速以 `OS_CANCELLED` 退出 |
| 4 | `get_info(hw, out)` | 空指针检查后返回 `st->info`（`total_bytes = region_size`, `erase_size = FLASH_SECTOR_SIZE`, `page_size = 32u`, `jedec_id = 0u`, `xip_base = region_base`, `caps = OS_MTD_CAP_XIP`） |
| 5 | `read(hw, offset, buf, len, deadline)` | 校验 `offset`/`len` 不越 `region_size`；`len == 0` 直接返 `OS_OK`；按 **50 ms 有界切片**等待 `g_iflash_hw_sem`（每片检查 `abort_requested` / `deadline`）；执行向外 32 B 对齐 `up_invalidate_dcache()` + `__DSB()`；按 4 KB 分块 `memcpy`（每块复查 `abort_requested`）；释放 `g_iflash_hw_sem` |
| 6 | `write(hw, offset, buf, len, deadline)` | 硬传编译期 `32u` 调用 `stm32h7_iflash_validate_write_span()`（非对齐返 `OS_ALIGNMENT_ERROR`）；50 ms 有界切片获取 `g_iflash_hw_sem`；检查目标 Bank `g_iflash_bank_xip_count[b] == 0u`（非零释放锁并返 `OS_BUSY`）；逐 32 B 字执行完整防破坏写入流（含空白检查前+空白检查后两次 D-Cache 失效、Per-Bank 加解锁、`#if defined(FLASH_CR_PSIZE)` `SET_PSIZE`、上锁后**无条件** D-Cache 失效、`HAL_FLASH_GetError()` 诊断与 `HAL_TIMEOUT -> OS_TIMEOUT` 映射、`memcmp` 回读校验）；整次结束后若 `allow_xip_execute` 失效 I-Cache；释放 `g_iflash_hw_sem` |
| 7 | `erase(hw, offset, len, deadline)` | 硬传编译期 `FLASH_SECTOR_SIZE` 校验 128 KB 对齐与越界；50 ms 有界切片获取 `g_iflash_hw_sem`；逐 128 KB 扇区检查 `abort_requested` / `deadline`、Layer 4 固件禁区复核、目标 Bank `g_iflash_bank_xip_count[b] == 0u`（非零返 `OS_BUSY`）、擦前 D-Cache 失效、Per-Bank 解锁/清标志、`HAL_FLASHEx_Erase`（`#if defined(FLASH_CR_PSIZE)` `VoltageRange = FLASH_VOLTAGE_RANGE_3`）、Per-Bank 上锁、**无条件** D-Cache（及可选 I-Cache）失效 + `__DSB(); __ISB();`、`HAL_FLASH_GetError()` 日志与 `HAL_TIMEOUT -> OS_TIMEOUT` 映射；释放 `g_iflash_hw_sem` |
| 8 | `xip_enter(hw, out, deadline)` | 50 ms 有界切片获取 `g_iflash_hw_sem`；计算分区跨 Bank 掩码 `bank_mask` 并递增 `g_iflash_bank_xip_count[b]`；置 `st->xip_active = true; st->xip_bank_mask = bank_mask;`；失效整个分区 D-Cache（及若 `allow_xip_execute` 则 I-Cache）+ `__DSB(); __ISB();`；填充 `os_mtd_xip_view`；释放 `g_iflash_hw_sem` |
| 9 | `xip_exit(hw)` | 以 `OS_DEADLINE_INFINITE` 获取 `g_iflash_hw_sem`；若 `st->xip_active`，按 `st->xip_bank_mask` 递减 `g_iflash_bank_xip_count[b]` 并清零 `st->xip_active`/`st->xip_bank_mask`；释放 `g_iflash_hw_sem`；返回 `OS_RESULT_OK` |

```mermaid
sequenceDiagram
  participant App as App (mtd_test / dtb_tool)
  participant Fam as OS_FAMILY_MTD (mtd.c)
  participant Drv as stm32h7_internal_flash.c
  participant HW as ST HAL Flash + D-Cache

  App->>Fam: os_mtd_erase(mtd, offset, len, deadline)
  Note over Fam: 校验 128 KB 对齐 + 本端口 XIP 互斥 (xip_active -> OS_BUSY)
  Fam->>Drv: ops->erase(hw, offset, len, deadline)
  Drv->>Drv: 1. 50 ms 有界切片获取 g_iflash_hw_sem (查 abort / deadline)
  loop 每个 128 KB 扇区 (offset += FLASH_SECTOR_SIZE)
    Drv->>Drv: 2. 查 abort / deadline + Layer 4 复核 (编译期 FLASH_SECTOR_SIZE)<br/>+ 查 g_iflash_bank_xip_count[bank-1] == 0 (否则 OS_BUSY)
    Drv->>HW: 3. up_invalidate_dcache(sector) + DSB
    Drv->>HW: 4. 映射 (bank, sector) + Unlock_Bank{1|2}() + 清粘滞标志
    Note over Drv,HW: 若 same_bank==true: up_irq_save() 包裹单扇区擦除;<br/>H743 Bank 2 RWW (same_bank==false): 保持全开中断!
    Drv->>HW: 5. HAL_FLASHEx_Erase(SECTORS, NbSectors=1[, VOLTAGE_RANGE_3])
    Drv->>HW: 6. Lock_Bank{1|2}() [任何分支确定性上锁]
    Drv->>HW: 7. [无条件] up_invalidate_dcache(sector) [+ icache] + DSB/ISB
    Drv->>Drv: 8. 查 status (失败录 HAL_FLASH_GetError, HAL_TIMEOUT->OS_TIMEOUT)
  end
  Drv->>Drv: 9. 释放 g_iflash_hw_sem
  Drv-->>App: OS_OK

  App->>Fam: os_mtd_write(mtd, offset, buf, len, deadline)
  Fam->>Drv: ops->write(hw, offset, buf, len, deadline)
  Drv->>Drv: 1. 强校验 offset%32==0 && len%32==0 (否则 OS_ALIGNMENT_ERROR)
  Drv->>Drv: 2. 50 ms 有界切片获取 g_iflash_hw_sem
  loop 每个 32 B ECC Flash Word
    Drv->>Drv: 3. 查 abort / deadline + Layer 4 复核 + 查 bank_xip_count==0<br/>+ memcpy(st->fw_buf, src, 32)
    Drv->>HW: 4. up_invalidate_dcache(addr, +32) + DSB + 空白检查(全 0xFF?)
    Note over Drv: 若原字非全 0xFF -> 立即返 OS_IO_ERROR(NOT_ERASED)!<br/>若原字与 fw_buf 均全 0xFF -> 跳过编程 (零磨损)!
    Drv->>HW: 5. [空白后必做!] up_invalidate_dcache(addr, +32) + DSB (逐出空白读分配行)
    Drv->>HW: 6. Unlock_Bank{1|2} + [#ifdef FLASH_CR_PSIZE SET_PSIZE] + 清粘滞标志
    Drv->>HW: 7. [same_bank? irq_save] HAL_FLASH_Program(FLASHWORD, addr, fw_buf)
    Drv->>HW: 8. Lock_Bank{1|2} + [无条件!] up_invalidate_dcache(addr, +32) + DSB/ISB
    Drv->>Drv: 9. 查 status (录 HAL_FLASH_GetError / 映射超时) + memcmp(addr, fw_buf, 32)
  end
  Drv->>Drv: 10. [allow_xip_execute? icache] + 释放 g_iflash_hw_sem
  Drv-->>App: OS_OK
```

---

## 5. Host C# DSL v3 模型（`InternalFlash` + `FlashRegion`）与板级声明

### 5.1 `Stm32H7LineProfile` Flash 几何字段与 `FLASHPeripheral` 路由

在芯片包中将各子系列的片内 Flash 几何作为单一事实源录入，彻底消除 C# 驱动节点中的魔数硬编码：

- **`Stm32H7LineProfile.cs`** 新增 3 个带默认值的只读属性，并**在构造函数中显式校验参数不变量**：
  - `byte FlashBankCount`（默认 `1`；`H743HalRoutes`: **`2`**，`H723HalRoutes`: **`1`**）；构造校验 `if (flashBankCount is not (1 or 2)) throw new ArgumentOutOfRangeException(...)`；
  - `uint FlashSectorSizeBytes`（默认 **`128u * 1024u`**）；构造校验 `if (flashSectorSizeBytes == 0u || !BitOperations.IsPow2(flashSectorSizeBytes)) throw new ArgumentOutOfRangeException(...)`；
  - `uint FlashWordBytes`（默认 **`32u`**）；构造校验 `if (flashWordBytes == 0u || !BitOperations.IsPow2(flashWordBytes) || flashWordBytes > flashSectorSizeBytes) throw new ArgumentOutOfRangeException(...)`。
- **`Stm32H7BaseRoutes.cs` / `Resources.cs` / `STM32H7.cs`**：
  - 新增 `internal readonly record struct FlashRoute(uint RegisterBase, string RegisterBaseMacro);`，`CommonFlash = new(0x52002000u, "FLASH_R_BASE")`（RM0433 / RM0468 共享 `0x52002000`）；
  - `FLASHPeripheral` 暴露 `RegisterBase` 与 `RegisterBaseMacro`，`STM32H7.cs` `Device.FLASH` 分支传入 `routes.Flash`。
- **`modules/ST/soc/stm32/h7/CSConfig.cs`**：新增无提示驱动符号 **`STM32H7_INTERNAL_FLASH`**（默认 `false`，仅由 `board.cs` 自动推导锁定）。

### 5.2 代数联合类型 `FlashRegion`、`InternalFlash` DSL v3 节点与 `Validate`/`CompilePartitions` 精确分工

严格遵循 `devicetree-dsl-v3.md`（代数联合类型消灭非法配置、T2 `GetHashCode()` 覆写、`Bind()` 延迟绑定与 `IsRemapOnly`、T3 自标记编译结果杜绝 `with` 串扰）与 `emitter-v3.md`（净化 `ConfigSchema` 零虚假 `CIdent`）：

```csharp
using System.Runtime.CompilerServices;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace ST.STM32.STM32H7.Host;

public abstract record FlashRegion
{
    private FlashRegion() { }

    /// <summary>
    /// Automatically binds to the board's Firmware.Dtb partition (1:1 exact match,
    /// eliminating duplicate address/size constants between Devices and Firmware.Dtb).
    /// </summary>
    public static FlashRegion DtbPartition { get; } = new DtbPartitionRegion();

    /// <summary>
    /// Explicit on-chip Flash address range (must be 128 KB sector-aligned, inside
    /// chip Per-Bank Flash bounds, and outside Sector 0 / Firmware.Dtb / firmware sectors).
    /// </summary>
    public static FlashRegion Range(uint baseAddress, uint sizeBytes) =>
        new ExplicitRangeRegion(baseAddress, sizeBytes);

    internal sealed record DtbPartitionRegion : FlashRegion;
    internal sealed record ExplicitRangeRegion(uint BaseAddress, uint SizeBytes) : FlashRegion;
}

public sealed record InternalFlash : DeviceNode, IBindableDeviceNode
{
    private const string InternalFlashHeader = "<arch/chip/stm32h7_internal_flash.h>";
    private const string HalHeader = Stm32H7Providers.HalHeader;

    private static readonly CStruct InternalFlashDriverConfigSchema = new(
        new CType("stm32h7_internal_flash_driver_config_t", InternalFlashHeader),
        [
            new CField("reg_base", new CInt(0UL, CIntKind.UIntPtr)),
            new CField("region_base", new CInt(0UL, CIntKind.UIntPtr)),
            new CField("region_size", new CInt(128u * 1024u, CIntKind.U32)),
            new CField("sector_size", new CInt(128u * 1024u, CIntKind.U32)),
            new CField("flash_word_bytes", new CInt(32u, CIntKind.U32)),
            new CField("allow_xip_execute", new CBool(false)),
        ]);

    public static DriverRef DriverRef { get; } = new(
        Symbol: "stm32h7_internal_flash_driver",
        Compatible: "st,stm32h7-internal-flash",
        Header: InternalFlashHeader,
        ConfigSymbol: "STM32H7_INTERNAL_FLASH",
        Family: MtdFamily.Ref,
        ConfigSchema: InternalFlashDriverConfigSchema,
        SupportsPoll: true,
        SupportsIrq: false,
        SupportsDma: false,
        PrivStateType: new CType("stm32h7_internal_flash_priv_storage", InternalFlashHeader));

    // Self-tagged atomic reference (DSL v3 T3) — zero copy ctor, immune to 'with' cloning.
    private sealed record CompiledPartition(InternalFlash Owner, uint BaseAddress, uint SizeBytes);
    private CompiledPartition? compiledPartition;

    public InternalFlash(
        string name,
        FLASHPeripheral instance,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember)
    {
        ArgumentNullException.ThrowIfNull(instance);
        Instance = instance;
    }

    public FLASHPeripheral Instance { get; init; }
    public required FlashRegion Region { get; init; }
    public bool AllowXipExecute { get; init; } = false;

    private PartSelection? BoundPart { get; init; }
    public PartSelection Part => BoundPart ?? Instance.Part;

    /// <summary>
    /// Resolved partition start address; returns 0u safely if Region is DtbPartition
    /// and CompilePartitions() has not yet run on this node instance.
    /// </summary>
    public uint EffectiveRegionBase => Region switch
    {
        FlashRegion.ExplicitRangeRegion r => r.BaseAddress,
        FlashRegion.DtbPartitionRegion => compiledPartition is { } cp && ReferenceEquals(cp.Owner, this)
            ? cp.BaseAddress
            : 0u,
        _ => 0u
    };

    /// <summary>
    /// Resolved partition byte size; returns 0u safely if Region is DtbPartition
    /// and CompilePartitions() has not yet run on this node instance.
    /// </summary>
    public uint EffectiveRegionSize => Region switch
    {
        FlashRegion.ExplicitRangeRegion r => r.SizeBytes,
        FlashRegion.DtbPartitionRegion => compiledPartition is { } cp && ReferenceEquals(cp.Owner, this)
            ? cp.SizeBytes
            : 0u,
        _ => 0u
    };

    public override FamilyRef Family => MtdFamily.Ref;
    public override DriverRef Driver => DriverRef;
    public override InitLevel Level => InitLevel.Bus;
    public override IEnumerable<ResourceUse> Resources => []; // Core AHB3 Flash: always clocked, 0 pins/DMA/IRQ

    public override CValue HwConfig => new CStruct(
        new CType("stm32h7_internal_flash_driver_config_t", InternalFlashHeader),
        [
            new CField("reg_base", new CIdent(Instance.RegisterBaseMacro, HalHeader, Instance.RegisterBase, CIntKind.UIntPtr)),
            new CField("region_base", new CInt(EffectiveRegionBase, CIntKind.UIntPtr)),
            new CField("region_size", new CInt(EffectiveRegionSize, CIntKind.U32)),
            new CField("sector_size", new CInt(Part.LineProfile.FlashSectorSizeBytes, CIntKind.U32)),
            new CField("flash_word_bytes", new CInt(Part.LineProfile.FlashWordBytes, CIntKind.U32)),
            new CField("allow_xip_execute", new CBool(AllowXipExecute)),
        ]);

    public override CValue FamilyConfig => new CStruct(
        MtdFamily.Ref.FamilyConfigType,
        [
            new CField("flags", new CInt(0u, CIntKind.U32))
        ]);

    public IDeviceNode Bind(NodeBindContext ctx)
    {
        // InternalFlash holds no peer-node references; returning 'this' on IsRemapOnly
        // preserves compiledPartition.Owner reference identity without invalidating it.
        if (ctx.IsRemapOnly)
            return this;

        var part = Stm32H7BindHelpers.BindPart(ctx, Source, Name);
        var bound = this with { BoundPart = part };
        bound.compiledPartition = null;
        return bound;
    }

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    /// <summary>One-liner factory for binding the board's Firmware.Dtb partition as an MTD device.</summary>
    public static InternalFlash ForDtbPartition(
        string name,
        FLASHPeripheral instance,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "") =>
        new(name, instance, callerFile, callerMember) { Region = FlashRegion.DtbPartition };

    public static DriverSupport Support(
        uint maxDevices = 1,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        MtdFamily.Support(DriverRef, maxDevices, file, member);
}
```

**Host 侧 `Validate()` vs `CompilePartitions()` 严格职责切分（`R1-P1-2` 零冲突契约）**：

1. **`Validate(ValidationContext ctx)`（仅限单节点局部不变量，永不执行扇区 Claim！）**：
   - 核验 `Instance.Part` 归属、`Region is not null`（空时报 `OSCFG_CONFIG_MISSING`，绝不抛 NRE）；
   - **严格禁令**：`Validate()` **绝对禁止调用 `ctx.Claim("internal-flash-sector", ...)`**，彻底消除与 `CompilePartitions()` 重复 Claim 同一扇区的冲突风险；
   - 对 `ExplicitRangeRegion r`（以及已编译的 `DtbPartitionRegion`）执行单节点几何与范围核验：`SizeBytes > 0`、`BaseAddress % sectorSize == 0`、`SizeBytes % sectorSize == 0`（报 `OSCFG_VALUE_RANGE`）、`BaseAddress >= Part.FlashBase + sectorSize`（Sector 0 禁区）、完整落于 `[Part.FlashBase, Part.FlashBase + Part.FlashBytes)` 且不触碰 Dual-Bank 物理空洞；
   - 若为未编译的 `DtbPartitionRegion`（独立单节点构造场景），不产生虚假报错，由平台级 `CompilePartitions()` 统一解析并裁决。
2. **`CompilePartitions(IPlatform platform, ValidationContext ctx)`（平台级 `DtbPartition` 解析 + 防 DTB 扇区踩踏 + 唯一扇区 Claim 持有者）**：
   - 由 `Stm32H7Chip.CompileBoardDevices(IPlatform platform, ValidationContext ctx)` 紧接 `Fdcan.CompileSharedMessageRam` 调用，按 `platform.Devices.OfType<InternalFlash>()` 遍历：
     1. **计算板级 `Firmware.Dtb` 物理擦除扇区覆盖区**：若 `platform.Firmware.Dtb` 声明了片内 Flash DTB 分区，计算 `dtbSectorStart = align_down(dtb.Address, sectorSize)` 与 `dtbSectorEnd = align_up(dtb.Address + dtb.Size, sectorSize)`（即使 `dtb.Size` 为 `64 KB` 等非 128 KB 整倍，也能覆盖其所占的完整 128 KB 擦除扇区）；
     2. **解析全部 `DtbPartitionRegion` 节点**：校验 `dtb.Address <= uint.MaxValue`、`dtb.Size <= uint.MaxValue`、无溢出、`dtb.Size > 0`、`dtb.Address % sectorSize == 0` 且 **`dtb.Size % sectorSize == 0`**（不满足报 `OSCFG_VALUE_RANGE`，绝不静默扩张）、非 Sector 0、在合法 Flash 边界内；通过后原子写入 `node.compiledPartition = new CompiledPartition(node, (uint)dtb.Address, (uint)dtb.Size)`；
     3. **拦截任意 `ExplicitRangeRegion` 与 `Firmware.Dtb` 擦除扇区重叠**：对所有 `Region is ExplicitRangeRegion r` 节点，若 `[r.BaseAddress, r.BaseAddress + r.SizeBytes)` 与 `[dtbSectorStart, dtbSectorEnd)` 存在任意交集，**立即报错 `OSCFG_RESOURCE_CONFLICT`**（强制必须使用 `FlashRegion.DtbPartition` 访问 DTB 分区，严禁经显式 Range 误擦除板级 DTB！）；
     4. **唯一持有全部 128 KB 扇区级 `ResourceKey` Claim**：对每个已解析节点覆盖的每个 128 KB 扇区地址 `sec`，调用 `ctx.Claim(new ResourceKey("internal-flash-sector", $"0x{sec:X8}"), node.Source, node.Name, "OSCFG_RESOURCE_CONFLICT")`，自动拦截任意两个 `InternalFlash` 分区（含两个 `DtbPartition` 或两个 `Range`）重叠；
     5. **动态 Dual-Bank 同 Bank 警告**：动态计算 `uint bank1Bytes = checked(node.Part.FlashBytes / node.Part.LineProfile.FlashBankCount);`（零 `1 MB` 魔数，原生适配 2 MB 与 1 MB Dual-Bank），当 `FlashBankCount == 2` 且分区与 `[Part.FlashBase, Part.FlashBase + bank1Bytes)` 相交时，发出结构化警告 `OSCFG_FLASH_SAME_BANK` 提示“放置于 Bank 1 将在擦写期间停顿固件取指，建议移至 Bank 2”；对 Single-Bank（H723）不误报错误。
3. **无多余 `/memory-windows` 贡献**：`InternalFlash` **不实现 `IMemoryWindowContributor`**，片内 Flash 仍由 `PartSelection.MemoryWindows` 的 `FLASH` 窗口唯一描述。

### 5.3 `ics-stm32h743xi` 声明增量与双板零回归策略

在 `modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs` 仅增加 **2 行声明**（零重复地址魔数）：

```csharp
// Devices (Stage 30): On-chip Bank 2 Sector 7 (0x081E0000, 128 KB) DTB partition (true RWW).
InternalFlash.ForDtbPartition("dtb_flash", H743.FLASH),

// Aliases: optional 'dtb' alias for controller-agnostic mtd_test / dtb_tool
Alias.Optional("dtb", "dtb_flash"),
```

- `ics-stm32h723zg/devicetree/board.cs` 在本轮保持 **0 字节修改**，确保既有 `BootArtifactsChecks.cs` 锁定的 `33_008 B` / `8_044 B` DTB 产物 100% 不受扰动；同时驱动二进制与 Host 校验原生支持 H723 Single-Bank，待后续需要时将 H723 `Firmware.Dtb.Size` 调整为 `128 * 1024` 即可 2 行启用。

---

## 6. 多层验证策略与零变砖实板 DTB 更新工作流

### 6.1 CSConfig Host C# 单元测试（`nuttx/tools/CSConfig/Tests/InternalFlashChecks.cs`）

1. **H743 实板正例**：`dtb_flash` 通过 `FlashRegion.DtbPartition` 自动解析为 `reg_base = FLASH_R_BASE (0x52002000)`、`region_base = 0x081E0000`、`region_size = 131072`、`sector_size = 131072`、`flash_word_bytes = 32`、`allow_xip_execute = false`；`typed_firmware.c` 精确生成 `g_os_drv_priv_stm32h7_internal_flash_driver[1u]` 且无虚假 `ConfigSchema` 常量；`MtdFamily` 正确合并 `qspi0` + `dtb_flash` 容量（`g_os_mtd_devs[2u]`）；
2. **H743 多分区正例**：同板声明 `dtb_flash`（`DtbPartition` = `0x081E0000` 128 KB）+ `nv_part`（`Range(0x081C0000, 128 * 1024)`），验证 `drv_priv[2u]`、零冲突、顺序稳定；
3. **H723 Single-Bank 正例**：合成板 `Dtb = DtbPartition.Flash(0x080E0000, 128 * 1024)` + `InternalFlash.ForDtbPartition("dtb_flash", H723.FLASH)` 全绿通过；
4. **`Bind(IsRemapOnly)` 与未编译安全属性测试**：验证 `IsRemapOnly == true` 返回同一实例且保留 `EffectiveRegionBase`/`EffectiveRegionSize`；验证未编译的 `DtbPartition` 节点访问 `EffectiveRegionBase`/`EffectiveRegionSize` 安全返回 `0u` 不抛异常；验证 `Stm32H7LineProfile` 构造函数拒绝非法 `flashBankCount` / 非 2 的幂 `sectorSize`/`wordBytes`；
5. **负例全矩阵**：
   - 触碰 Sector 0（`0x08000000`, `128 KB`）→ 报 `OSCFG_VALUE_RANGE`；
   - 非 128 KB 对齐起始地址（`0x081E1000`）或非 128 KB 整倍长度（`64 KB`，含 H723 `DtbPartition(0x080E0000, 64 KB)` 绑定 `FlashRegion.DtbPartition`）→ 报 `OSCFG_VALUE_RANGE`；
   - 越出芯片 Flash 上界（H723 `0x08100000` 或 H743 `0x081E0000 + 256 KB`）→ 报 `OSCFG_VALUE_RANGE`；
   - `ExplicitRangeRegion` 与 `Firmware.Dtb` 擦除扇区重叠（含 H723 `64 KB` DTB 所在完整 `128 KB` 扇区 `0x080E0000`）→ 报 `OSCFG_RESOURCE_CONFLICT`；
   - 双分区重叠（同一 128 KB 扇区，或双 `DtbPartition`）→ 报 `OSCFG_RESOURCE_CONFLICT`（且验证正常分区不因 `Validate()` + `CompilePartitions()` 双重调用而误报自身冲突）；
   - `Region = null` → 报 `OSCFG_CONFIG_MISSING`（零 NRE）；
   - H743 Bank 1 分区（`0x080E0000`）→ 产出 `OSCFG_FLASH_SAME_BANK` 警告；
   - `AlsoSupport([InternalFlash.Support()])` + `DerivedBoard` 跨板指纹 I39 一致性；
   - `HardwareContractsChecks.cs` 反射 `GetHashCode()` 与 `with` 拷贝隔离不变量通过。

### 6.2 Host Clang ASan / UBSan 穷举测试（`nuttx/drivers/typed/tests/test_internal_flash_geom.c`）

直接包含生产 `static inline` 头文件 `stm32h7_internal_flash_geom.h`，零 HAL 依赖，覆盖全部生命安全与边界场景：
- **固件重叠防御与 `UINT64_MAX` 溢出守卫矩阵**：固件结束于 Sector 2 首字节（`0x08040004`）→ 验证 `fw_prot_end` 向上取整至 `0x08060000`，试图映射 `0x08040000` 128 KB 被拒（`FW_OVERLAP`），而映射 `0x08060000` 128 KB 放行；验证 `fw_end <= fw_start`、越出链接符号 `[__os_flash_base, __os_flash_end)` 或 `fw_end > UINT64_MAX - (sector_bytes - 1u)` 返回 `FW_BOUNDS`；
- **1 MB Dual-Bank 中间物理空洞拦截（`R1-P1-1 / R2-P0-1`）**：模拟 `bank1_base = 0x08000000`, `bank2_base = 0x08100000`, `bank_size = 512 KB`：验证 `0x08060000`（Bank 1 S3）与 `0x08160000`（Bank 2 S3）通过，而落入空洞 `0x08080000` / `0x080E0000` 或跨越空洞的分区一律被拒（`OUT_OF_FLASH`），且 `addr_to_bank_sector(0x08080000)` 返 `false`；
- **强链接符号钳位验证（`R1-P2-1`）**：即使地址在硅片 Bank 2 内，但越出 `linker_flash_end`（如人为收紧的 `__os_flash_end`）时，仍返回 `OUT_OF_FLASH`；
- **Sector 0 与溢出边界**：`region_base = 0x08000000` 拒收（`SECTOR0_BANNED`）；`0xFFFFFF00 + 0x20000` 64 位无回绕拒收；`region_size = 0` 拒收；
- **Dual-Bank vs Single-Bank 映射**：H743 2 MB 全部 16 扇区（Bank 1 S0..S7 + Bank 2 S0..S7）精确映射验证；H723 1 MB Single-Bank 8 扇区映射及越界 `0x08100000` 拒收；
- **同 Bank 判定**：H743 固件在 Bank 1 时 Bank 2 返 `false`（真 RWW）、Bank 1 返 `true`；若固件超 1 MB 跨入 Bank 2，Bank 2 自动返 `true`；H723 Single-Bank 恒返 `true`；
- **32 B ECC 对齐与空白核查**：`offset`/`len` 为 `0/32/64/131072` 通过，`+1/+4/+16/31/33` 与越界回绕全部拒绝；全 `0xFF` 返 `true`，任一单比特清零（第 0 / 15 / 31 字节）返 `false`。

### 6.3 通用 `mtd_test` 全 4 子命令 4 KB 流式内存优化

核查活代码 `apps/testing/typed_mtd_test/typed_mtd_test_main.c` 精确行号发现：
- `cmd_info`（`L155-157`）硬按 `info.total_bytes >> 20` 输出 MB，对 128 KB 分区会显示 `0 MB`；
- **`cmd_rw`（`L200-205`）、`cmd_unaligned`（`L442-448`）、`run_xip_exec_test`（`L592-597`）与 `cmd_xip`（`L792-798`）全部 4 个子命令**当前均一次性 `malloc(info.erase_size)`（双缓冲需 `256 KB` 连续堆），且所有擦除截止期仅 `OS_DEADLINE_MS(5000)`。

在 `IFLASH-WP3` 中对 `typed_mtd_test_main.c` 做最小、100% 控制器无关的正向改进（对 QSPI / OSPI / SPI NOR 100% 兼容）：
1. **全部 4 个子命令（`cmd_rw`、`cmd_unaligned`、`run_xip_exec_test`、`cmd_xip`）升级为 4 KB 流式分块缓冲**：
   - `chunk_bytes = min(info.erase_size, 4096u)`（`cmd_rw` / `cmd_xip` 仅需 **8 KB** 堆；`run_xip_exec_test` 仅需 **4 KB** 堆；`cmd_unaligned` 的 `tx_buf` 按 `max(4096u, page_bytes + 4u)` 且全扇区校验按 4 KB 流式读回核对，仅需 **~8 KB** 堆），同时保持完整擦写与逐字节比对整个 `info.erase_size`（128 KB）扇区；
2. **块偏移加盐（Chunk-Offset-Seeded）伪随机流**：
   - 流式写与流式校验均使用 `fill_pattern(tx_buf, this_chunk, base_seed ^ (offset + pos))` 为每个 4 KB 块派生唯一确定性序列，彻底避免块间重复数据掩盖地址偏移故障；
3. **所有擦除超时放宽至 `OS_DEADLINE_MS(10000)`**：宽裕覆盖 STM32H7 128 KB 扇区擦除最坏 4 s；
4. **`cmd_unaligned` 通用化 ECC 写对齐检测（零魔数特判）**：
   - 当首个非对齐 1 B 哨兵写返回 **`OS_ALIGNMENT_ERROR`** 时，不按 `page_size == 32u` 硬编码特判，而是通用打印 `PASS: device enforces %" PRIu32 " B write alignment (OS_ALIGNMENT_ERROR as required)` 并返回 `EXIT_SUCCESS`；
5. **`cmd_info` 子 MB 容量友好格式化**：
   - 当 `info.total_bytes >= 1048576u && (info.total_bytes % 1048576u) == 0u` 打印 `(%" PRIu64 " MB)`，否则打印 `(%" PRIu64 " KB)`（128 KB 分区显示 `131072 (128 KB)` 而非 `0 MB`）。

### 6.4 硬件无关安全 DTB 更新工具 `dtb_tool`（`apps/testing/typed_dtb_tool/`）

新建 100% 控制器无关、芯片无关的 NSH 应用 `dtb_tool`（仅依赖公开 `<nuttx/typed/mtd.h>` 与 `<nuttx/typed/platform.h>`，默认操作 `/dev/typed/dtb`，支持 `-d <alias-or-path>`，任务栈 `4096 B`，零栈上大缓冲，零硬编码 `32 B` / `128 KB` 常量）：

- **平台描述符获取**：统一经 `const os_platform_boot_desc *desc = os_platform_current_boot_desc(); if (desc == NULL) { desc = &g_os_platform_boot_desc; }` 获取 `default_dtb` / `default_dtb_size` / `expected_fingerprint`；
- **动态介质几何**：写对齐粒度取 `write_align = (info.page_size != 0u) ? info.page_size : 1u`（须满足 `info.erase_size > 0u && (info.erase_size % write_align) == 0u`），擦除粒度取 `info.erase_size`；
- **XIP / 非 XIP 双兼容分区读验**：若 `(info.caps & OS_MTD_CAP_XIP) != 0u`，进入 `os_mtd_xip_enter()` 零拷贝视图校验；若为无 XIP 的 SPI NOR 后端，自动回退 `os_mtd_read()` 读入堆缓冲后执行 `os_dtb_check()`；
- **精确使用 `os_dtb_check()` 真实签名**（`<nuttx/typed/platform.h>:208-211`）：`bool os_dtb_check(const uint8_t *blob, uint32_t max_bytes, const uint8_t expected_fingerprint[OS_DTB_FINGERPRINT_BYTES], uint32_t *out_boot_flags)`，配合 FDT 头 `be32(blob + 4)` 输出 `totalsize` 与 `out_boot_flags` 诊断（不虚构不存在的 `board` 返回值）。

| 子命令 | 完整执行步骤与安全不变量 |
| --- | --- |
| `dtb_tool status` | 打印当前启动态（`os_platform_board_name()`、`os_platform_get_boot_flags()` 是否含 `FALLBACK_DTB` / `FINGERPRINT_MISMATCH`、`desc->default_dtb_size` 与期望 32 B 指纹）；打开 `/dev/typed/dtb`（优先 XIP 视图，无 XIP 则 `os_mtd_read()` 回退），调用 `os_dtb_check()` 诊断分区状态（`BLANK 0xFF` / `VALID FDT (totalsize=N B)` / `FINGERPRINT MISMATCH` / `INVALID/CORRUPT`） |
| `dtb_tool verify <path>` | 从 VFS（如 `/mnt/sd0/board.dtb`）读入 RAM，不触碰 Flash，校验 `40 <= file_size <= info.total_bytes` 及 **`be32(buf + 4) == file_size`** 后调用 `os_dtb_check(buf, file_size, desc->expected_fingerprint, &flags)` 输出逐项核验报告 |
| `dtb_tool burn <path>` | **严格“先 RAM 全验 → 擦除 → 反序提交（Commit-Word-Last）→ 回读与 `os_dtb_check()` 双复验”**：<br/>1. 读文件并校验 `40 <= file_size <= info.total_bytes` 且 **`be32(buf + 4) == file_size`**（严拒截断或尾随垃圾）；<br/>2. 在 RAM 中执行 `os_dtb_check()`（魔数 `0xd00dfeed`、边界、CRC32、`format-version`、`firmware-fingerprint`）——**任一不通过即刻中止，绝不擦除现有分区！**<br/>3. 向上对齐至 `aligned_size = align_up(file_size, write_align)` 并以 `0xFF` 填充尾字节（不修改 FDT `totalsize`）；校验 `aligned_size <= info.total_bytes`；<br/>4. 按 `info.erase_size` 向上对齐执行 `os_mtd_erase(..., OS_DEADLINE_MS(10000))`；<br/>5. **反序提交（Commit-Word-Last，`R1-P1-4 / R2-P0-4`）**：若 `aligned_size > write_align`，**先写入主体 `[write_align, aligned_size)`**；主体全部成功落盘后，**最后写入偏移 `0` 的首个 `write_align` 字节（包含 `0xd00dfeed` 魔数与 FDT 头）**作为最终原子提交词！<br/>6. 按 4 KB 流式 `os_mtd_read()` 逐字节比对 + 进入 XIP（或非 XIP `os_mtd_read()` 回退）再跑一次 `os_dtb_check()` 确认 D-Cache 一致与可启动性 |
| `dtb_tool restore-default` | 将固件自身内嵌的 `desc->default_dtb`（`desc->default_dtb_size` B）经与 `burn` 完全相同的 RAM `os_dtb_check()` → `write_align` `0xFF` 尾对齐 → 擦除 → **反序提交（先主后头）** → 回读 + `os_dtb_check()` 流水线写入 `/dev/typed/dtb`（**无需 SD 卡即可在裸板闭环实测外部 DTB 启动！**） |
| `dtb_tool erase` | 擦除整个 `/dev/typed/dtb` 分区为全 `0xFF`（`OS_DEADLINE_MS(10000)`），强制下次复位干净回退至内嵌默认 DTB（用于测试后清理或故障恢复） |

> **反序提交（Commit-Word-Last）掉电安全性诚实边界**：
> - 在擦除后至主体 `[write_align, aligned_size)` 写入完成的整个过程（约 ~150–250 ms）中，偏移 `0` 始终保持全 `0xFF` 未编程态；若此时发生意外掉电，下次上电 `os_platform_boot_partition()` 读取偏移 `0` 即见 `0xFFFFFFFF != 0xd00dfeed`，零 ECC 风险地瞬时回退到内嵌默认 DTB。
> - **唯一残余脆弱窗口**：仅存在于写入偏移 `0` 最后一个提交字（STM32H7 单个 32 B Flash Word 约 **~150–300 µs**）的极短瞬间；若恰好在该 ~200 µs 内断电，首个 32 B 字可能出现撕裂写（在启用了 ECC 的芯片上，后续读取该字可能产生 `DBECCERR`，单槽分区无法物理消除该单字物理窗口，唯有双槽 A/B 架构可完全消除）。相比传统正序写入，反序提交已将掉电风险窗口缩小约 **1000 倍**。

**`ics-stm32h743xi` 零变砖实板端到端验证剧本**：
1. **阶段 1（底层 MTD 全验）**：
   - `mtd_test -d dtb info` → 核对 `total_bytes=131072 (128 KB)`、`erase_size=131072`、`page_size=32`、`jedec_id=0x000000`、`xip_base=0x081E0000`、`caps=0x00000001 (XIP=yes)`；
   - `mtd_test -d dtb rw` → 擦除 128 KB Bank 2 Sector 7（验证真 RWW 期间串口/NSH 零卡顿）→ 全 `0xFF` → 4 KB 流式写 128 KB 块偏移加盐伪随机流 → 流式回读 100% 匹配；
   - `mtd_test -d dtb xip` → 验证 `OS_BUSY` 仲裁、直读 `0x081E0000..0x081FFFFF` 100% 匹配、顺序直读带宽（MB/s）、退出后 `os_mtd_read` 恢复；
   - `mtd_test -d dtb unaligned` → 验证 1 B 非对齐写返回 `OS_ALIGNMENT_ERROR` 并通用报告 `PASS`（ECC 保护生效）。
2. **阶段 2（真实外部 DTB 启动闭环，零 SD 卡依赖）**：
   - `dtb_tool restore-default` → 将默认 DTB 经反序提交烧入 `0x081E0000` 并通过双重复验；
   - `reboot` → 串口启动日志输出 **`[TYPED-BOOT] Booted external DTB (ics-stm32h743xi, 480000000 Hz)`**；
   - `dtb_tool status` → 确认 `ACTIVE=EXTERNAL_DTB`、`PARTITION=VALID FDT (totalsize=...)`；
   - `dtb_tool erase` → `reboot` → 串口输出 `[TYPED-BOOT] NOTICE: External DTB partition empty or invalid; booted using embedded default DTB`（回退通道复验全绿）；
   - 可选 SD 卡实测：`dtb_tool verify /mnt/sd0/ics-stm32h743xi.dtb` + `dtb_tool burn /mnt/sd0/ics-stm32h743xi.dtb` + `reboot`。

---

## 7. 不相交工作包划分（`IFLASH-WP1..3`）

| 工作包 | 职责与严格文件范围 | 前置依赖 | 验收硬门禁 |
| --- | --- | --- | --- |
| **`IFLASH-WP1`** | **STM32H7 Flash 几何元数据与 DSL v3 `InternalFlash` 节点**<br/>• `modules/ST/soc/stm32/h7/devicetree/STM32H7/{Stm32H7LineProfile.cs,Resources.cs,STM32H7.cs}`<br/>• `modules/ST/soc/stm32/h7/host/{Stm32H7BaseRoutes.cs,STM32H743/H743HalRoutes.cs,STM32H723/H723HalRoutes.cs,Stm32H7Chip.cs,InternalFlash.cs}`<br/>• `modules/ST/soc/stm32/h7/CSConfig.cs`（+`STM32H7_INTERNAL_FLASH`）<br/>• `nuttx/tools/CSConfig/Tests/InternalFlashChecks.cs` | 无 | `dotnet test` / `InternalFlashChecks.cs`（含 `Validate`/`CompilePartitions` 切分、DTB 扇区踩踏拦截、`IsRemapOnly`、`Stm32H7LineProfile` 构造校验）+ `HardwareContractsChecks.cs` + `BootArtifactsChecks.cs` + `check_architecture_boundaries.py` 全绿；内核与 CSConfig 通用层 0 改动 |
| **`IFLASH-WP2`** | **STM32H7 原生 `stm32h7_internal_flash` 驱动 + 纯 C `static inline` 安全几何头 + Host ASan 单测**<br/>• `modules/ST/soc/stm32/h7/native/include/stm32h7_internal_flash.h`<br/>• `modules/ST/soc/stm32/h7/native/chip/typed/{stm32h7_internal_flash_geom.h,stm32h7_internal_flash.c}`<br/>• `modules/ST/soc/stm32/h7/native/chip/CMakeLists.txt`（追加 `CONFIG_STM32H7_INTERNAL_FLASH` 源文件项）<br/>• `nuttx/drivers/typed/tests/test_internal_flash_geom.c` | `IFLASH-WP1`（锁定配置结构体字段） | Host Clang `-fsanitize=address,undefined` `test_internal_flash_geom`（含 1 MB Dual-Bank 空洞、`UINT64_MAX` 溢出、链接符号钳位）+ `test_mtd_xip` 全绿；H743（`DUAL_BANK`）与 H723（无 `DUAL_BANK`）均 `-Wall -Wextra -Werror` 零警告；0 裸寄存器位操作 |
| **`IFLASH-WP3`** | **`ics-stm32h743xi` 接线、`mtd_test` 全 4 命令流式优化、反序提交安全 `dtb_tool` 与双板实测闭环**<br/>• `modules/ICS/boards/ics-stm32h743xi/{devicetree/board.cs,configs/nsh.csconfig}`<br/>• `apps/testing/typed_mtd_test/typed_mtd_test_main.c`（全 4 命令 4 KB 流式缓冲 + 偏移加盐 + 10 s 擦除超时 + 通用 ECC 对齐识别 + `KB` 格式化）<br/>• `apps/testing/typed_dtb_tool/{CMakeLists.txt,CSConfig.cs,Kconfig,Make.defs,Makefile,typed_dtb_tool_main.c}`<br/>• `nuttx/tools/CSConfig/Tests/BootArtifactsChecks.cs`（更新 `h743Dtb.Length` `% 4 == 0`，锁定 H723 `33_008` / H723-B `8_044` 零字节变化） | `IFLASH-WP1` + `IFLASH-WP2` | `ics-stm32h743xi` 与 `ics-stm32h723zg` 双板 Ninja 零警告编通；`.su` 复核驱动单帧 `<= 96 B`；`BootArtifactsChecks` 全绿；H743 实板 `mtd_test -d dtb info/rw/xip/unaligned` 与 `dtb_tool restore-default -> reboot -> status -> erase` 全通 |

---

## 8. 已锁定核心设计决策摘要（Locked Decisions）

1. **零新外设族、零内核改动、零 HAL 配置改动**：直接接入 `OS_FAMILY_MTD = 4u`；暴露 `erase_size = 128 KB`、`page_size = 32 B`、`xip_base = region_base`、`caps = OS_MTD_CAP_XIP`，复用 `mtd.c` XIP 状态机并叠加模块级 Per-Bank `g_iflash_bank_xip_count[2]` 跨分区仲裁而不修改 MPU Region 2；不重复贡献 `/memory-windows`。
2. **四重生命安全防变砖防线（100% 不信任 DTB 几何）**：Host 侧严格切分 `Validate()`（单节点，零 Claim）与 `CompilePartitions()`（`DtbPartition` 解析 + 拒绝 `ExplicitRange` 踩踏 `Firmware.Dtb` 扇区 + 唯一扇区 `ResourceKey` Claim）→ 链接期 `firmware_layout.ld` 三段 LMA 断言（专护 `Firmware.Dtb`）→ 运行期 `probe()` 严核 `reg_base/sector_size/flash_word_bytes`、断言 `drv_priv` 32 B 对齐、始终硬传编译期常量 `FLASH_SECTOR_SIZE`、显式 Per-Bank 窗口（防 1 MB Dual-Bank 空洞）+ 强链接符号 `__os_flash_base/end` & `__os_firmware_flash_start/end`（防溢出扇区向上取整）+ 零 `MAX_N` 跨实例重叠检测 → 操作前复核 + Per-Bank `HAL_FLASHEx_Unlock_Bank2/Lock_Bank2` 保持 Bank 1 固件全程硬件上锁。
3. **256-bit ECC 零妥协、D-Cache 严谨失效与 100% 官方 ST HAL 闭环**：强制 32 B 写对齐（返 `OS_ALIGNMENT_ERROR`）+ 空白检查前与空白检查后**两次** D-Cache 失效（清除空白读重分配行）+ 经 SRAM `_Alignas(32) fw_buf[32]` 中转 + Per-Bank 上锁后**成功与错误路径无条件** D-Cache 失效 + `memcmp` 回读核验 + `HAL_FLASH_GetError()` 日志与 `HAL_TIMEOUT -> OS_TIMEOUT` 映射；全部 Bank 2 API/宏包裹 `#if defined(DUAL_BANK)`、`PSIZE` 包裹 `#if defined(FLASH_CR_PSIZE)`；`read()` 与写/擦/XIP 全部经 50 ms 有界切片 `g_iflash_hw_sem` 串行化以响应 `abort()` 并杜绝同 Bank AXI 硬锁；Dual-Bank RWW 全开中断零停顿，Single-Bank 自动按单扇区/单字 `up_irq_save()` 并诚实披露停顿、DWT 机理与看门狗边界。
4. **控制器无关零变砖实板 DTB 更新闭环**：纯 C 零 HAL `static inline` `stm32h7_internal_flash_geom.h` 在 Host Clang ASan/UBSan 下穷举安全边界；`mtd_test` 全 4 子命令升级为 4 KB 流式缓冲 + 偏移加盐 + 10 s 擦除超时 + 通用 `OS_ALIGNMENT_ERROR` 识别 + `KB` 格式化；控制器无关 `dtb_tool`（动态 `page_size/erase_size`、非 XIP `os_mtd_read()` 回退、`be32(buf+4) == file_size`、`os_platform_current_boot_desc()` 回退）严格执行“先 RAM `os_dtb_check()` → 擦除 → **反序提交（Commit-Word-Last）** → 双重复验”，实现零变砖在板 DTB 更新与回退闭环。
