# 生成代码与 Host 发射器 v3 架构重构设计规格（v2 — Gate A Round 2）

> **文档定位**：Workflow B — Host 代码/DTB 发射器体系（`CSConfig.Hardware` / `CSConfig.Codegen` / `CSConfig.NuttX`）与全部生成产物的权威第一性原理重构设计规格。
> **修订版本**：**v2（Gate A Round 2）** — 针对 Round 1 双独立架构师复审（`78de3f31`: **`8.9 / 10`**, 0 P0 / 5 P1 / 5 P2 / 3 P3；`a9d27ea0`: **`8.9 / 10`**, 0 P0 / 2 P1 / 4 P2 / 6 P3）全部发现完成 **100% 外科手术式闭环**（零推翻重来，零新增 P0/P1）。
> **状态**：Proposed — 待 **Gate A Round 2** 独立美学与架构审计（硬门禁：**0 P0、0 P1 且综合评分 ≥ 9.5 / 10 `APPROVE`**）批准后，**严格在 Stage 1（`devicetree-dsl-v3.md`）提交并验签通过之后**进入实施。
> **源审计基线**：独立审计员 `78de3f31`（总体 **`7.1 / 10` `REQUEST_CHANGES`** — 生成产物优雅度 `7.1` / 生成产物正交性 `7.8` / 发射器架构质量 `6.4`；**0 P0、4 P1、12 P2、8 P3**，共 24 项发现，本文 **100% 逐项闭环**）。
> **规范基线**：
> 1. [产品与系统架构总纲（PRODUCT-ARCHITECTURE.md）](../PRODUCT-ARCHITECTURE.md)
> 2. [v2 重构需求规格（v2-requirements.md）](../v2-requirements.md)（DEC-1/6/7/8/9/10/13/14/16、规则 B1–B6、§5.0–5.8、§6.1–6.4、Gate 1–8）
> 3. [NuttX 设备树与驱动开发约定（nuttx/AGENTS.md）](../../../../AGENTS.md)
> 4. [第一性原理架构美学铁律（uncompromising-architectural-elegance）](file:///C:/Users/Administrator/.agents/skills/uncompromising-architectural-elegance/SKILL.md)
> **工程铁律**：**零向后兼容，先删除（Delete First）**；100% 跨 ISA 中立（`ARM` / `AArch64` / `RISC-V` / `PowerPC` / `x86`、ILP32 & LP64、大/小端）；`check_architecture_boundaries.py` 0 违规；全仓 0 `#include "../..."`；最小化侵入上游 Apache NuttX（`sched/`、`fs/`、`mm/`、`net/`、`libs/`、公共 `arch/` **0 行改动**）。

### Round 1 → v2 闭环追踪矩阵（`78de3f31` 13/13 + `a9d27ea0` 12/12 = 100%）

| 复审发现 ID | 级别 | 合并议题摘要 | v2 对应章节 | 精确修复 |
| :--- | :---: | :--- | :---: | :--- |
| `A1-P1-1`, `A1-P1-2`, `A2-P1-2` | **P1** | `IChip.LinkerFlashEndSymbol` 默认 `"_eronly"` 使情形 B 不可达；`__os_firmware_flash_start` 顺序与 `!hasFlash` 分支；`DEFINED(__os_firmware_flash_end)` 重叠校验恒真绕过 | §3.1, §5.7, §7.5, §8, §9, §10.1 | `PlatformContracts.cs:60` 改为 `string? LinkerFlashEndSymbol => null;`（同步 `HardwareContractsChecks.cs:141`），删除 `Stm32H7Chip.cs:58` 冗余覆写；将 `PROVIDE(__os_firmware_flash_start = ...)` 提前至 `__os_ro_end` 之前并保留 `!hasFlash` (`0x00000000` / `0x0000000000000000`) 且无 Flash 分区时不做非空/重叠 `ASSERT`；改用 `PROVIDE(__os_has_ro_end = ...)` + `ASSERT(__os_firmware_flash_end > __os_firmware_flash_start, ...)`（已在 `arm-none-eabi-ld` 实测 7 组正/负例） |
| `A1-P1-3`, `A2-P1-1` | **P1** | `OS_ARRAY_LEN` 过早 `#undef`；`g_os_drivers[]` `.hw_field_count` 超 120 列（139 列）；`g_os_providers[]` 单行超 120 列（172 列） | §1.3A/B, §5.2, §5.3, §7.1 | `#define OS_ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))` 移至 §3 横幅之前并保持至 **EOF**（§10 之后 `#undef`）；`OS_FIELD*` / `OS_FK_*` / `OS_FCHK` / `OS_NOT_FP_OR_BOOL` 仍在 §3 末 `#undef`；`families`/`drivers`/`providers` 统一用 `(uint16_t)OS_ARRAY_LEN(...)`（`.hw_field_count` 最大 **139 → 88 列**），`boot_desc` 用 `(uint32_t)OS_ARRAY_LEN(...)`；`g_os_providers[]` 保持清晰多行指定初始化器（最大 **75 列**）并同步 §1.3B 精确行数 |
| `A1-P1-4` | **P1** | `g_os_memory_windows` 排序未与 DTB `/memory-windows` 同步，触发 `boot.c:1404–1415` 位置比较 `memory_windows_equal()` 误判 | §3.1, §3.7, §9, §10.1 | `PlatformDtbWriter.cs:135` 对 `/memory-windows` 施加完全一致的 `(CpuBase, DmaBase, Size, Name)` 排序（`EMIT-WP1`，0 DTB 字节数变化） |
| `A1-P1-5` | **P1** | `Stm32H7Chip.ValidateDerivedDevices` 缺 `PLL3Q` / 手动 `Pll3R` 同分频校验与 `IStm32H7ClockConsumer` 回调 | §4.3 | Step B 显式补齐：(a) `Plan.UsbSource == UsbClockSource.Pll3Q` 或显式 `manualPll3R != 0` 时强制 `derivedR == mainR` 并报 `OSCFG_CLOCK_CONFLICT`（含 `PLL3Q` / `OS_CONFIG_CONFLICT`，保全 `H743SocAndPll3Checks.cs:604–676` 测试 15a/15b/15d）；(b) 遍历 `derivedDevices.OfType<IStm32H7ClockConsumer>()` 调用 `ValidateFirmwareClock(fwClock, ctx)` |
| `A1-P2-1` | **P2** | 删 `os_usb_*_hw_config` 后需同步重建 `API-INDEX.md`（清理 12 处旧引用） | §9, §10.1 | 在 §9 与 `EMIT-WP2`/`EMIT-WP6` 增加运行 `generate_typed_api_index.py` 更新 `API-INDEX.md` |
| `A1-P2-2`, `A2-P2-2`, `A2-P3-5` | **P2/P3** | `if(EXISTS derived_constants_check.c)` 存在 0→1 漏重配；需嵌套于 `if(TARGET arch)`；说明 1→0 清理 | §4.2 | 在 `if` 外无条件使用 `file(GLOB _derived_check_files CONFIGURE_DEPENDS "${_generated}/derived_constants_check.c")`，在 `if(TARGET arch)` 内条件接入 `target_sources(arch PRIVATE ...)`；明文记录 `ArtifactStaging.PublishDirectory` 在 1→0 切换时自动清理过期文件 |
| `A1-P2-3`, `A2-P2-1`, `A2-P2-3`, `A2-P3-3` | **P2/P3** | `OS_FK_{UINTPTR,REF_STORAGE,PTR_OR_NULL}` 误放行浮点/`bool`/结构体；`offset`/`size` 缺 `UINT16_MAX` 守卫；`OS_FK_{U32,I32}` 枚举宽度说明；`OS_FIELD_ARRAY` 空子字段回退；`st`/`et`/`ct` 非 `const` 约束 | §5.2 | 引入 `OS_NOT_FP_OR_BOOL` + `sizeof(!(x))` / `sizeof(*(x))` / `sizeof(&*(x))`（零 `void *`，`PTR_OR_NULL` 兼容前向声明不完整指针）；`OS_FIELD_RAW` 增加 `offsetof/sizeof <= UINT16_MAX` 检查；已在 GCC 13.3.1 & Clang 22.1.8 双编译器正/负例全量通过；补齐 `U32`/`I32` 1/2/4 B 枚举说明、`OS_FIELD_ARRAY` 空子字段回退与非 `const` 非限定类型约束 |
| `A1-P2-4` | **P2** | `CSourceWriter.InvariantHandler` 空插值 `w.Line($"")` 输出尾随缩进空格且存在整数装箱 | §3.3.B | 增加延迟写入标志 `bool wroteIndent`（首个非空片段时才写缩进）及 `AppendFormatted(string?)` / `ReadOnlySpan<char>` / `ISpanFormattable` 栈缓冲路径 |
| `A1-P2-5` | **P2** | `FirmwareArtifactBundle.Context` 使用 `= null!` 且混入 `record` 相等性；`1×` 统计口径需透明 | §1.3A, §3.5 | 改为 `public sealed class FirmwareArtifactBundle` + `internal` 构造函数强制校验非空 `Context`（零 `= null!`、无误导性 `record` 值相等）；注明 `1×` 针对 `NuttXFirmwareGenerator.Generate`（`BoardProfiles.ComputeCacheKey` 未缓存时独立求值） |
| `A2-P2-4` | **P2** | 漏列 4 处现网测试/驱动改点及 `usb_net.c:1584` 参数别名类型 | §6.2, §9, §10.1 | 补全 `BlockFamilyChecks.cs:1980–1991`（Clang 链接 `default_dtb.c`）、`UsbCompilerChecks.cs:76`、`BootArtifactsChecks.cs:133–136`、`test_usb_net_ncm.c:452`，并注明 `usb_net.c:1584` 参数为 `OS_DRIVER_DECLARE` 派生的 `const os_usb_net_driver_config_t *` |
| `A1-P3-1..3`, `A2-P3-1,2,4,6` | **P3** | ① `Emitters/Firmware/` 子发射器计数措辞；② §7.1 `os_uart_family_config_t` 示例字段名；③ §5.8 歧义措辞；④ `OS_ONCHIP_HEAPS_ATTR` 非 GNU 兼容；⑤ `g_os_onchip_heaps` 前置 `extern`；⑥ `dtb_decode.c:2637` 地址回绕守卫 | §1.1, §1.3C, §3.6, §5.3, §5.8, §6.3, §7.1 | ① 统一措辞为 **4 个节子发射器 + 2 个独立文件发射器 + 2 个辅助类 = 8 个文件**；② 修正 §7.1 为真实 `rx_ring`、`delimiter`、`max_packet_bytes`；③ 删除 `"或仅更新 2 处测试！"`；④ `OS_ONCHIP_HEAPS_ATTR` 改为 `#if __GNUC__ && !__clang__` / `#elif __clang__` / 空 `#else`；⑤ 补 `extern const os_generated_onchip_heap_table g_os_onchip_heaps;`；⑥ `dtb_decode.c:2637` 增加 `(uintptr_t)matched_drv->priv_pool > UINTPTR_MAX - poff` 守卫 |

*(注：两位复审者均明确确认同意 P3 `#22b` 与 `#24` 保留决议、`dtb/board.*` 与 `NUTTX_HARDWARE_ID_*` 删除、精确 DTB 字节数 `17,656` / `31,096` / `8,044`、`check_architecture_boundaries.py` 洁净度、大端 PowerPC FDT、14 个静态数组审计、`OS_DRIVER_NO_CONFIG` 及 `default_dtb.c` `_Alignas(8u)`。)*

---

## 1. 执行摘要、两阶段执行契约与核心收益

### 1.1 源审计评分基线与目标

| 维度 | `78de3f31` 审计基线 | v3 目标 | 关键拉升杠杆 |
| :--- | :---: | :---: | :--- |
| **生成产物优雅度 (Generated Code Elegance)** | **7.1 / 10** | **≥ 9.6 / 10** | 拆分 `default_dtb.c`（16 B/行）；`OS_FIELD*` 宏压缩解码表（消除 761 / 1,246 行冗余 `NULL`/`0u`）；10 段分节横幅 + 6 层 `#include` 分组；消除 **1,475 / 2,599** 行尾随空白与 `,  \`；全产物 **0 行 > 120 列**；`firmware_layout.ld` 折行对齐；`hardware.cmake` 35 行 → 19 行 |
| **生成产物正交性 (Generated Code Orthogonality)** | **7.8 / 10** | **≥ 9.6 / 10** | 根除 I39 衍生板 `CIdent` 泄露（独立 `derived_constants_check.c` + 对齐 `BuildFirmwareObjects` 至 `main.Devices`）；净化全仓 `ConfigSchema` 虚假外设常量；删除 4 个软件 USB 类驱动虚拟 `reserved` 结构体；`firmware_layout.ld` 跨 ISA `DEFINED(...)` 守卫；`os_driver_entry.priv_pool` 统一为 `uint8_t *`；`g_os_resource_pool` 防 `[0u]` |
| **发射器架构质量 (Emitter Architecture)** | **6.4 / 10** | **≥ 9.5 / 10** | 彻底拆解 `EmitterHelpers.cs`（2,074 LOC → 7 个无环正交类，零转发壳）；拆解 `TypedFirmwareEmitter.Emit`（682 LOC → 协调器 + `Emitters/Firmware/` 8 文件：4 节子发射器 + 2 独立文件发射器 + 2 辅助类）；引入强制 `InvariantCulture` 的 `CSourceWriter`；消灭 3× 十六进制 / 3× `CInt` 范围 / 2× `IsValidIdentifier` 重复；统一 `FirmwareFingerprintEmitter` v2 帧并删除 `FingerprintCapTag`；`FirmwareArtifactBundle` 单次计算 |
| **综合评分 (Overall)** | **7.1 / 10** | **≥ 9.5 / 10 (`APPROVE`)** | **0 P0、0 P1、0 遗留技术债** |

### 1.2 两阶段严格执行顺序契约（Stage 1 → Stage 2）

本重构与 Workflow A（[devicetree-dsl-v3.md](devicetree-dsl-v3.md)）严格解耦、串行执行，避免“DSL 语法改动”与“发射器/产物格式改动”叠加导致回归定位模糊：

```mermaid
flowchart LR
  BASE["Pre-DSL 锁定基线<br/>pre_dsl_dtb_hashes.txt<br/>H743: 17,703 B / H723: 31,191 B<br/>H723-B: 8,044 B"]
  S1["Stage 1（先执行，已独立规格）<br/>designs/devicetree-dsl-v3.md<br/>• 0 C/H 改动<br/>• 100% SHA-256 逐字节一致<br/>• 引入单源 CollectFirmwareAliases(main)<br/>• Stm32H7ClockPlan partial 替代 Adapter"]
  S2["Stage 2（本规格，Stage 1 提交后执行）<br/>designs/emitter-v3.md<br/>• 发射器模块化重构<br/>• 产物拆分与可读性重塑<br/>• 指纹帧 v2 + 删 USB dummy reserved<br/>• DTB 4B totalsize 对齐"]
  DONE["全绿验收 + Gate B ≥ 9.5/10<br/>锁定新 v3 产物基线"]

  BASE --> S1 -->|"验签 5/5 SHA-256 = 0 byte diff<br/>并提交 commit"| S2 --> DONE
```

**Stage 1 → Stage 2 显式衔接点**：
1. **别名收集单源**：Stage 1 将 `EmitterHelpers.CollectFirmwareAliases(mainPlatform)` 统一为规则 B4 的唯一真相源并删除旧衍生板重叠合并逻辑。Stage 2 的 `AliasCollector.CollectFirmwareAliases(mainPlatform)` **完整继承**该逻辑与 `FirmwareAliasSpec` 输出（仅迁移归属类，不改变别名语义）。
2. **时钟对象类名**：Stage 1 已删除 `Stm32H7ClockPlanAdapter.cs`，改为 `partial Stm32H7ClockPlan`（`host/Stm32H7ClockPlan.Host.cs`）。本文涉及时钟求解的改动（§4.3）直接落在 `Stm32H7ClockPlan.Host.cs` 与 `Stm32H7Chip.cs`（并同时标注重构前基线行号以便溯源）。
3. **USB 功能节点类**：Stage 1 已将 4 个 USB 功能节点重命名为 `UsbSerial` / `UsbBulk` / `UsbMsc` / `UsbNet` 懒存储 `sealed record`。本文 §6.2 在其上直接移除 `DriverConfigStructType` / `DriverConfigValue`，将 `BuiltInDriver.ConfigSchema` 置为 `null`、`HwConfig` 改为 `CNull.Value`。
4. **主机侧缓存键**：Stage 1 已将 `BoardProfiles.cs:2151` 的 `"CSConfig.HardwareProfile.v2"` 递增为 `"v3"`；Stage 2 再递增为 **`"CSConfig.HardwareProfile.v4"`**（`BoardTreeLoader` 其余 4 键无需额外变动，除非 `Stm32H7` host 程序集签名变更则同步递增 `SocHost` `v7 → v8`）。

**Stage 2 产物变更边界（哪些变、为何变、哪些语义严格不变）**：

| 产物文件 | 字节是否变化 | 变更原因（均属刻意架构升级） | 运行期语义是否不变 |
| :--- | :---: | :--- | :---: |
| `generated/typed/typed_firmware.c` | **变** | 拆出 `g_os_default_dtb`、引入 `OS_FIELD*` / `OS_ARRAY_LEN` 宏、分节横幅、6 层 `#include`、移除衍生板 `CIdent` 与虚假 `ConfigSchema` 断言、删除 4 个 USB `reserved` 解码表、`(uint8_t *)` `priv_pool`、单行别名表与多行 `≤ 75` 列 Provider 表、零尾随空白 | **100% 不变** |
| `generated/typed/default_dtb.c` | **新增** | 独立编译单元承载 `_Alignas(8u) const uint8_t g_os_default_dtb[Nu]`（16 B/行、零尾随空白），解耦大数组与元数据表的阅读与增量编译 | **100% 不变** |
| `generated/typed/derived_constants_check.c` | **条件新增** | 仅当 `DerivedBoards` 引入主板未断言的数值 `CIdent` 时生成（H743 不生成；H723 生成 6 条 SPI4 断言）；零 ELF 符号/体积 | **100% 不变** |
| `generated/typed/devices.h` | **微变** | include guard `__GENERATED_TYPED_DEVICES_H` → `GENERATED_TYPED_DEVICES_H`（消除 ISO C11 §7.1.3 保留双下划线标识符，P3 #23） | **100% 不变** |
| `generated/typed/firmware_fingerprint.h` | **变** | 指纹帧升级 v2（统一长度前缀、删 `FingerprintCapTag`）、删未使用 `#include <stdint.h>`、`,  \` → `, \`、include guard 去掉 `__` | **100% 不变**（固件与同期 DTB 指纹严格一致） |
| `generated/typed/firmware_layout.ld` | **变** | 277 列折行至 ≤ 103 列、顶层 `=` 对齐第 17 列 / `PROVIDE` `=` 对齐第 35 列、跨 ISA `DEFINED(...)` 守卫与非恒真缺失符号 `ASSERT` | **100% 不变**（ARM/RV/x86/PPC 均更安全） |
| `generated/typed/firmware_memory.ld` | **0 字节不变** | 基线已达 9.2/10，无缺陷 | **100% 不变** |
| `generated/typed/onchip_heap_spec.json` | **0 字节不变** *(仅防 `+` 转义)* | 启用 `UnsafeRelaxedJsonEscaping`；当前 H743/H723 窗口/板名不含 `+`，故现有内容逐字节不变 | **100% 不变** |
| `csconfig/hardware.cmake` | **变** | 删除 15 个零消费者 `NUTTX_HARDWARE_ID_*` 与空壳 `NUTTX_HARDWARE_BOARD_HEADER`；指纹值更新为 v2 | **100% 不变**（6 个 CMake 消费者变量全保留） |
| `*.dtb` / `*-dtb.hex` | **变** *(有精确字节公式)* | ① v2 `firmware-fingerprint` 与重算 `crc32`；② 4 个软件 USB 类驱动 `hw-config { reserved = <0>; }` → 空属性 `hw-config;`（每设备 **-24 B** `dt_struct`，`dt_strings` `-9 + 10 = +1 B`）；③ `DtbWriter.Finish()` `totalsize` 向上 4 字节对齐（§6.4）。**其余全部节点、phandle、属性名与标量/数组编码 100% 不变** | **100% 不变**（USB 类驱动本就 `(void)hw_cfg;`） |
| `dtb/board.dtb` / `dtb/board-dtb.hex` | **删除** | 零消费者冗余第 3 副本（保留 `dtb/<board>.dtb` 与 `csconfig/generated/typed/board.dtb`） | **100% 不变** |

### 1.3 精确 Before vs After 量化指标表（实测基线 vs 精确仿真）

> 基线数据于 `2026-12-06` 直接校验自 `build-h743/`（`ics-stm32h743xi`，16 设备，0 衍生板）与 `build/`（`ics-stm32h723zg`，34 设备 + 衍生板 `ics-stm32h723zg-b`，5 设备）。

#### A. 全产物文件级对照

| 生成产物 | H743 Before<br/>(Bytes / Lines) | H743 After<br/>(Bytes / Lines) | H723 Before<br/>(Bytes / Lines) | H723 After<br/>(Bytes / Lines) | Max Line<br/>Before → After | `>120` 行<br/>Before → After | 尾随空白行<br/>Before → After |
| :--- | ---: | ---: | ---: | ---: | :---: | :---: | :---: |
| `generated/typed/typed_firmware.c` | 231,047 B / 4,415 | **~49,900 B / ~1,163** *(−78.4% / −73.7%)* | 390,397 B / 7,303 | **~75,600 B / ~1,716** *(−80.6% / −76.5%)* | 206 / 218 → **≤ 119** | 44 / 73 → **0 / 0** | **1,475 / 2,599** → **0 / 0** |
| `generated/typed/default_dtb.c` | — *(内联)* | **~125,900 B / 1,112** *(16 B/行)* | — *(内联)* | **~221,600 B / 1,952** *(16 B/行)* | — → **113 / 113** | — → **0 / 0** | — → **0 / 0** |
| `generated/typed/derived_constants_check.c` | — | **不生成** *(0 衍生板)* | — | **~980 B / ~19** *(6 条 SPI4 断言)* | — → **≤ 116** | — → **0** | — → **0** |
| `generated/typed/devices.h` | 1,788 B / 53 | 1,782 B / 53 | 3,373 B / 89 | 3,367 B / 89 | 53 → **53** | 0 → **0** | 0 → **0** |
| `generated/typed/firmware_fingerprint.h` | 733 B / 20 | **702 B / 18** | 733 B / 20 | **702 B / 18** | 102 → **102** | 0 → **0** | 0 → **0** *(且 `,  \` → `, \`)* |
| `generated/typed/firmware_layout.ld` | 979 B / 17 | **1,709 B / 31** | 979 B / 17 | **1,709 B / 31** | **277** → **103** | **1** → **0** | 0 → **0** |
| `generated/typed/firmware_memory.ld` | 556 B / 12 | 556 B / 12 | 484 B / 11 | 484 B / 11 | 72 → **72** | 0 → **0** | 0 → **0** |
| `generated/typed/onchip_heap_spec.json` | 1,753 B / 87 | 1,753 B / 87 | 2,021 B / 97 | 2,021 B / 97 | 71 → **71** | 0 → **0** | 0 → **0** |
| `csconfig/hardware.cmake` | 1,723 B / 35 | **~980 B / 19** *(−43% / −45.7%)* | 1,731 B / 35 | **~988 B / 19** *(−43% / −45.7%)* | 102 → **102** | 0 → **0** | 0 → **0** |
| `generated/typed/board.dtb` | 17,703 B *(%4=3)* | **17,656 B** *(%4=0, −47 B)* | 31,191 B *(%4=3)* | **31,096 B** *(%4=0, −95 B)* | bin | — | — |
| `generated/typed/ics-stm32h723zg-b.dtb` | — | — | 8,044 B *(%4=0)* | **8,044 B** *(%4=0, 0 B)* | bin | — | — |
| `dtb/board.{dtb,hex}` 冗余副本 | 17,703 + 48,718 B | **已删除 (−66,421 B)** | 31,191 + 85,810 B | **已删除 (−117,001 B)** | — | — | — |
| 单次 `NuttXFirmwareGenerator.Generate` 指纹 SHA-256 计算次数\* | **4×** | **1×** *(−75%)* | **4×** | **1×** *(−75%)* | — | — | — |
| 单次 `NuttXFirmwareGenerator.Generate` DTB + Intel HEX 生成次数 | **2×** / 板 | **1×** / 板 *(−50%)* | **2×** / 板 | **1×** / 板 *(−50%)* | — | — | — |

*\*注：`1×` 指 `NuttXFirmwareGenerator.Generate` 内部产物生成路径（通过 `FirmwareArtifactBundle` 单次计算）；若外部调用 `BoardProfiles.ComputeCacheKey` 且未命中/未共享缓存，会独立计算一次缓存摘要（见 §3.5）。*

#### B. `typed_firmware.c` 逐节精确行数对照（诚实核算）

> **说明**：审计报告 `78de3f31` 在概要中给出了 “~900 lines / ~35 KB” 的粗估。按真实 `build-h743/` 与 `build/` 逐节精确加总：即便 `default_dtb` 与 `os_dtb_field_desc` 完全清空，16 设备 H743 其余结构体表本身已有 **853 行**，34 设备 H723 已有 **1,291 行**。在**不牺牲 `g_os_families[]` / `g_os_drivers[]` / `g_os_memory_windows[]` 多行指定初始化器可读性**（且保证 0 行 > 120 列）的前提下，精确结果如下：

| `typed_firmware.c` 节 | H743 Before | H743 After | H723 Before | H723 After | 变化说明 |
| :--- | ---: | ---: | ---: | ---: | :--- |
| 文件头 + `#include`（6 层分组） | 65 | 70 | 89 | 94 | +5 个分层空行（62 / 86 唯一头不变或略减） |
| 1. ABI `_Static_assert` | 6 | 8 | 6 | 8 | +2 行分节横幅 |
| 2. 常量 `_Static_assert` | 95 | **94** | 147 | **143** | H743 删 3 条虚假 `ConfigSchema` 常量（`I2C3_BASE`、`SDMMC2_BASE`、`USB1_OTG_HS_PERIPH_BASE`）；H723 迁出 5 条衍生 `SPI4` + 删 1 条 `SPI4_BASE`（+2 行横幅） |
| 3. `os_dtb_field_desc` 解码表 | **2,082** | **361** | **3,408** | **554** | 10 行/字段 → 1 行 `OS_FIELD*` 宏（含前置 `OS_ARRAY_LEN` 与 ~60 行加固宏定义及 `#undef`；删 2 / 4 个 USB `reserved` 表；H723 仅 2 条超 120 列折为 2 行） |
| 4. 静态 RAM 与族存储池 | 78 | 80 | 132 | 134 | `g_os_resource_pool` 独立守卫；`_Alignas(8u)`；+2 行横幅 |
| 5. 外设族表 `g_os_families[]` | 157 | 156 | 262 | 261 | 删 2 行文件中部 `extern os_console_transport_ops` + 1 空行；+2 行横幅；`(uint16_t)OS_ARRAY_LEN(...)` |
| 6. 内存窗口与片上堆占位表 | 114 | **112** | 114 | **112** | `OS_ONCHIP_HEAPS_ATTR`（5 行）迁入 `dma.h`；前置 `extern`（+1 行）；`.entries` 指定初始化器；+2 行横幅 |
| 7. 驱动私有池、驱动表与 Provider 表 | 150 | **152** | 248 | **250** | `g_os_providers[]` 保持清晰多行指定初始化器（max **75 列**，避免 172 列单行 / 124 列双行超宽）；`drivers`/`providers` 用 `(uint16_t)OS_ARRAY_LEN(...)`（max **88 列**）；`priv_pool` 用 `(uint8_t *)` / `NULL`；+2 行横幅 |
| 8. 公开别名对象与绑定表 | 103 | **36** | 208 | **66** | `g_os_aliases[]` 收敛为紧凑单行（max 92 列，88 → 19 / 178 → 34 行） |
| 9. SoC 编译期常量对象 | 59 | 61 | 59 | 61 | `g_stm32h7_clock_config` + `g_stm32h7_early_uart_config`；+2 行横幅 |
| 10. 默认 DTB 数组 → `extern` + 根 `boot_desc` | **1,506** | **33** | **2,630** | **33** | `g_os_default_dtb[]`（1,480 / 2,604 行）迁入 `default_dtb.c`；留 `extern` + `g_os_platform_boot_desc`（`(uint32_t)OS_ARRAY_LEN(...)`）+ 文件末 `#undef OS_ARRAY_LEN`（+2 行） |
| **合计 (`typed_firmware.c`)** | **4,415** | **1,163** *(−73.7%)* | **7,303** | **1,716** *(−76.5%)* | **全部节精确加总吻合** |

*(注：若在 `3. Decode Tables` 仅发射当前板实际使用到的 `OS_FK_*` 宏，还可再减 ~10–14 行；但为保持文件头宏模板对所有板子稳定一致，采用固定紧凑宏块。)*

#### C. Host 发射器代码规模对照

| 模块 / 文件 | Before LOC | After LOC | 变化 |
| :--- | ---: | ---: | :--- |
| `Hardware/CValueValidation.cs` | — | ~85 | 新增单源 `TryValidateIntRange` + `IsValidIdentifier` |
| `Codegen/CSourceWriter.cs` | — | ~130 | 新增 `InvariantCulture` + LF + 120 列折行器 |
| `Codegen/CValueEmitter.cs` | 322 | ~255 | 删重复范围校验；统一 `AppendHexByteRows`；空 `CBytes` → `NULL` |
| `Codegen/IncludeCollector.cs` | 176 | ~200 | 新增通用 `Func<string, int>? tierClassifier` 分层输出；空 `CBytes` 补 `<stddef.h>` |
| `Hosts/NuttX/Emitters/EmitterHelpers.cs` | **2,074** | **0 (已删除)** | 拆为 7 个无环正交类（合计 ~1,860 LOC，净删 ~214 行重复） |
| `Hosts/NuttX/Emitters/TypedFirmwareEmitter.cs` | **847** *(Emit=682)* | **~140** | 拆为协调器 + `Emitters/Firmware/` 下 **8 个文件**（4 个节子发射器 + 2 个独立文件发射器 + 2 个辅助类，合计 ~940 LOC） |
| `Hosts/NuttX/Emitters/FirmwareFingerprintEmitter.cs` | 452 | ~340 | 删 6 个临时 `*_v1` 分支、`FingerprintCapTag` 分支与重复 hex 循环 |
| `Hosts/NuttX/Emitters/FirmwareLayoutEmitter.cs` | 162 | ~180 | 跨 ISA `DEFINED(...)` 守卫 + 折行 + `=` 对齐 |
| `Hosts/NuttX/PlatformArtifacts.cs` | 104 | ~115 | `FirmwareArtifactBundle` 单次计算 + 删 `dtb/board.{dtb,hex}` 冗余写入 |
| `Hosts/NuttX/NuttXFirmwareGenerator.cs` | 126 | ~115 | 复用 `FirmwareArtifactBundle`；删 15 个 `NUTTX_HARDWARE_ID_*`；`BinaryPrimitives` |
| 单一类最大行数 | **2,074** (`EmitterHelpers`) | **≤ 530** (`SchemaExtractor`) | **−74.4%** |

---

## 2. 设计公理、工具链基线与预先消灭的陷阱

### 2.1 已核实工具链与守卫基线

- **.NET SDK**：`10.0.301`（`TargetFramework = net10.0`，`Nullable = enable`，`ImplicitUsings = enable`）。`CSConfig.Codegen.csproj` / `CSConfig.NuttX.csproj` 均采用 SDK 隐式 `*.cs` 收集（无需手工维护 `<Compile Include>`）。
- **ARM 交叉编译器**：`arm-none-eabi-gcc 13.3.1 20240614`（编译参数 `-std=c11 -Wall -Wextra -Werror`）。
- **Host ASan 编译器**：`clang 22.1.8`（26 个 Host C 单元测试）。
- **架构边界守卫**：`nuttx/tools/CSConfig/Tests/check_architecture_boundaries.py` 强制：
  - 依赖 DAG：`CSConfig.Config` ← `CSConfig.Hardware` ← `CSConfig.Codegen` ← `CSConfig.NuttX`（`Config` 不依赖 `Hardware`/`Codegen`；`Codegen` 不依赖 `Config`）。
  - 通用程序集（`Config` / `AuthorCompiler` / `Hardware` / `Codegen` / `Hosting` / `Cli` / `Wpf`）的**原始源码（含注释）与编译后 PE/CLR `#Strings` / `#US` / `#Blob` / Resources** 严禁出现 `nuttx`、`os_device_desc`、`kconfig`、`stm32`、`armv7m`、`os_uart`、`os_spi`、`os_mtd`、`os_block`、`os_sdmmc`、`os_usb`、`sdmmc`、`apps/`、`CONFIG_` 等 23 个禁用词。
  - **关键设计约束**：`CValueValidation`（位于 `Hardware/`）、`CSourceWriter`（位于 `Codegen/`）与 `IncludeCollector` 分层扩展（位于 `Codegen/`）**绝不能出现任何上述禁用词**（连注释里也不能写 `NuttX` 或 `stm32`！分层分类器委托由 `Hosts/NuttX/` 传入）。
- **头文件包含铁律**：所有 C/H 文件与生成物严禁 `#include "../..."`。
- **上游 NuttX 零侵入**：`sched/`、`fs/`、`mm/`、`net/`、`libs/`、公共 `arch/` **0 行改动**。

### 2.2 预先消灭的 10 个编译期 / 跨 ISA / FDT 陷阱（`ET1..ET10`）

| 编号 | 陷阱 | 若疏忽的后果 | 本规格根治方案（已实测验证） |
| :--- | :--- | :--- | :--- |
| **ET1** | **STM32H7 驱动 `instance` 字段是 MMIO 指针而非 `uintptr_t`**（`USART_TypeDef *`、`SPI_TypeDef *`、`ADC_TypeDef *` 等 11 个驱动头） | 若对 `OS_DTB_FIELD_UINTPTR` 写 `_Generic(x, uintptr_t: ...)`，11 个驱动全部编译失败 | `OS_FK_UINTPTR(x)` 使用 `OS_NOT_FP_OR_BOOL(x) && sizeof(!(x)) > 0u && sizeof(x) == sizeof(uintptr_t)` 守卫，同时接受 `uintptr_t` 与任意 MMIO 外设指针，并在编译期拦截浮点、`bool`、结构体及 LP64 `uint32_t` |
| **ET2** | **C `enum` 字段映射为 `U32`/`I32`**（`os_gpio_direction`、`os_uart_parity`、`IRQn_Type`、`stm32h7_ll_bus_group` 等） | ISO C11 `_Generic` 对 `enum` 依赖实现定义底层类型，`-fshort-enums` 下可为 1/2/4 字节 | `OS_FK_U32`/`I32` 采用 `_Generic((x), bool: 0, default: 1) && sizeof((x) ^ (x)) > 0u && (sizeof(x) == 1u \|\| 2u \|\| 4u)`：既兼容全部 C `enum`、`-fshort-enums` 与 Windows MSVC-ABI 有符号枚举（匹配 `dtb_decode.c:1353–1395`），又在编译期拦截 `bool`、浮点、指针与结构体 |
| **ET3** | **ILP32 / LP64 `_Generic` 重复类型冲突** | 在 32 位 ARM 下 `size_t`/`uintptr_t` 同为 `unsigned int`（与 `uint32_t` 同型）；在 LP64 下同为 `unsigned long`（与 `uint64_t` 同型）；放入同一 `_Generic` 触发 C11 约束错误 | 每个标量 kind 各自使用独立的单分支 `_Generic` 宏（`OS_FK_SIZE` 只含 `size_t:`，`OS_FK_U64` 只含 `uint64_t:`），永不共处同一关联列表 |
| **ET4** | **`REF_STORAGE` 指向多种强类型缓冲**（`uint8_t *`、`uint16_t *ring_buf`、`os_can_frame *rx_ring_buf`） | `_Generic(x, uint8_t *: ...)` 导致 `adc_stream` 与 `fdcan` 编译失败 | `OS_FK_REF_STORAGE(x)` 校验 `OS_NOT_FP_OR_BOOL(x) && sizeof(*(x)) > 0u && sizeof(x) == sizeof(const uint8_t *)`（要求完整元素指针）；`OS_FK_PTR_OR_NULL(x)` 改用 `sizeof(&*(x)) == sizeof(const uint8_t *)` 兼顾前向声明不完整指针，双双拦截整数/浮点/`bool`/结构体且全文件 0 裸 `void *` |
| **ET5** | **ISO C11 静态初始化器不允许 `const uint32_t` 变量** | 若 `default_dtb.c` 导出 `const uint32_t g_os_default_dtb_size`，在 `g_os_platform_boot_desc` 中写 `.default_dtb_size = g_os_default_dtb_size` 违反 ISO C11 §6.6p7 报错 | `typed_firmware.c` 声明定长 `extern const uint8_t g_os_default_dtb[17656u];` 并写 `.default_dtb_size = (uint32_t)sizeof(g_os_default_dtb)`（合法 ICE，且 LTO `-Wlto-type-mismatch` 自动校验跨 TU 长度一致） |
| **ET6** | **GCC 13.3.1 不支持 C23 `#embed`** | `arm-none-eabi-gcc 13.3.1` 在 `-std=c11` 下 `#embed` 直接报错（GCC 15 才支持） | 使用标准 ISO C11 独立编译单元 `default_dtb.c`，100% 兼容 GCC 13、Clang 22 及所有目标架构 |
| **ET7** | **衍生板 LTDC PLL3 联合求解破坏 I39**（`H743SocAndPll3Checks.cs:227–320`） | 若直接把 `TypedFirmwareEmitter` 改为 `main.Devices` 而 `BoardProfiles.cs:1835` 仍用 `allFirmwareDevices` 联合改写 `mainVco3`，`board.dtb` 的 `pll3r_div` 与 `g_stm32h7_clock_config` 会静默错位！ | §4.3 明确将固件 `VCO3` 与 UART `mux_flags` 严格锁定于 `main.Devices`；衍生板在固定 `mainVco3` 上独立求解 `pll3r_div ∈ [1..128]`（已数学验算 H743 `1024×600` + `480×272` 共享 `665.625 MHz` VCO3：`R=13` 与 `R=74`） |
| **ET8** | **FDT `hw-config` 节点转空属性的字符串表净差** | 误以为删除 `"reserved\0"` 直接净省 `-9 B` 字符串表 | 当前 `hw-config` 是子节点名（内联在 `dt_struct`），不在 `dt_strings` 中；改为 `hw-config;` 空属性后，`dt_strings` `-9 B ("reserved\0") + 10 B ("hw-config\0") = +1 B`，`dt_struct` 每设备 **-24 B**（`36 → 12 B`） |
| **ET9** | **`.entries = { { 0u } }` 触发 `-Wmissing-field-initializers`** | `-Wextra -Werror` 下位置零初始化单字段告警 | 使用 C11 指定初始化器 `.entries = { [0] = { .cpu_base = 0u } }`，已在 GCC 13.3.1 & Clang 22.1.8 `-std=c11 -Wall -Wextra -Werror -Wpedantic -Wmissing-field-initializers` 下实测 `rc=0` 零警告 |
| **ET10** | **`CInt` 区域性敏感插值 & `BitConverter` 主机端序** | 非英文系统区域下 `$"..."` 可能输出异常数字格式；大端 Host 上 `BitConverter.GetBytes` 产生不同缓存摘要 | `CSourceWriter` 通过 `[InterpolatedStringHandler]` 强制 `CultureInfo.InvariantCulture`；`NuttXFirmwareGenerator.cs:55,60` 与 `BoardProfiles.cs:2160,2213` 改用 `BinaryPrimitives.WriteInt32LittleEndian` |

---

## 3. 发射器与通用代码生成层新架构（关闭 P1 #2, #3, #4 & P2 #7, #15, #16）

### 3.1 目标文件 / 类树与 LOC 预算

```text
nuttx/tools/CSConfig/
├── Hardware/
│   ├── CValueValidation.cs                 [新增 ~85 LOC]  TryValidateIntRange / IsValidIdentifier / NormalizeIntKind
│   ├── DtbWriter.cs                        [微改 ~190 LOC] Finish() totalsize 4B 对齐 (P3 #22)
│   ├── PlatformContracts.cs                [微改]          LinkerFlashEndSymbol => null; 新增 ValidateDerivedDevices 默认空方法
│   └── PlatformDtbWriter.cs                [微改 ~830 LOC] 调用 CValueValidation；L135 /memory-windows 同步 (CpuBase, DmaBase, Size, Name) 排序
├── Codegen/
│   ├── CSourceWriter.cs                    [新增 ~130 LOC] InvariantCulture 插值处理器、LF、缩进、分节横幅、120 列宏折行
│   ├── CValueEmitter.cs                    [重构 ~255 LOC] 调用 CValueValidation；新增统一 AppendHexByteRows；空 CBytes -> NULL
│   └── IncludeCollector.cs                 [扩展 ~200 LOC] FormatDirectives(Func<string, int>? tierClassifier = null)；空 CBytes 加 <stddef.h>
└── Hosts/NuttX/
    ├── BoardProfiles.cs                    [微改]          更新原 EmitterHelpers 调用；删 FingerprintCapTag；缓存键 v3->v4；BinaryPrimitives；§4.3 时钟两步校验
    ├── BoardTreeLoader.cs                  [微改]          EmitterHelpers.FormatExceptionDiagnostic -> DiagnosticFormatter
    ├── NuttXFirmwareGenerator.cs           [重构 ~115 LOC] 单次 BuildBundle；删 15 个 NUTTX_HARDWARE_ID_* & BOARD_HEADER；BinaryPrimitives
    ├── PlatformArtifacts.cs                [重构 ~115 LOC] FirmwareArtifactBundle；写 default_dtb.c + 条件写 derived_constants_check.c；删 dtb/board.{dtb,hex}
    └── Emitters/
        ├── EmitterHelpers.cs               [删除 -2,074 LOC] Delete First，零转发壳！
        ├── DiagnosticFormatter.cs          [新增 ~145 LOC] SourceRef 与 OSCFG_* 异常规范化
        ├── AliasCollector.cs               [新增 ~155 LOC] FirmwareAliasSpec、CollectFirmwareAliases (继承 Stage 1)、符号清洗
        ├── FlashLayoutValidator.cs         [新增 ~110 LOC] TryGetFlashBounds、TryParseUInt64、ValidateDtbPartition
        ├── SchemaExtractor.cs              [新增 ~530 LOC] StructSchema、FieldSchemaEntry、MergeSchemas、衍生板 schema 校验
        ├── CValueValidator.cs              [新增 ~160 LOC] ValidateCValue（复用 CValueValidation.TryValidateIntRange）
        ├── StorageLayoutBuilder.cs         [新增 ~280 LOC] FirmwareStorageLayout、域预算校验、池布局、DTB 设备排序
        ├── ArenaBudgetEstimator.cs         [新增 ~480 LOC] Device/Resource/ConfigArena 容量与最坏对齐布局估算
        ├── DevicesHeaderEmitter.cs         [微改 ~60 LOC]  使用 AliasCollector + CSourceWriter；guard 去掉 __
        ├── FirmwareFingerprintEmitter.cs   [重构 ~340 LOC] v2 统一帧；删 FingerprintCapTag；复用 AppendHexByteRows；删 <stdint.h>；EmitHeader(ReadOnlySpan<byte>)
        ├── FirmwareLayoutEmitter.cs        [重构 ~180 LOC] 跨 ISA DEFINED(...) 守卫 + 折行 + '=' 第 17 列对齐；复用 CSourceWriter
        ├── NuttXDtbEmitter.cs              [微改 ~42 LOC]  使用 FlashLayoutValidator
        ├── OnChipHeapSpecEmitter.cs        [微改 ~128 LOC] UnsafeRelaxedJsonEscaping；使用 FlashLayoutValidator.TryParseUInt64
        ├── TypedFirmwareEmitter.cs         [重构 ~140 LOC] 协调器：Emit(HardwareProfile, uint mainDtbSize) & internal Emit(FirmwareEmitContext)
        └── Firmware/
            ├── FirmwareEmitContext.cs      [新增 ~110 LOC] 单次预计算不可变上下文（schemas/capacities/layout/aliases/fwObjects/numericIdents）
            ├── NuttXIncludeTiers.cs        [新增 ~40 LOC]  6 层头文件分类委托（保持 Codegen 零 NuttX 关键字）
            ├── ConstantAssertEmitter.cs    [新增 ~105 LOC] CollectNumericCIdents + ABI/常量 _Static_assert 共享发射
            ├── DerivedConstantsCheckEmitter.cs [新增 ~65 LOC] 条件发射 derived_constants_check.c（I39 零泄露）
            ├── DecodeTableEmitter.cs       [新增 ~180 LOC] OS_FIELD* / OS_FK_* 宏块 + 自底向上 os_dtb_field_desc 表 + #undef
            ├── StaticPoolEmitter.cs        [新增 ~140 LOC] 设备/资源/Arena/族池/存储池/驱动私有池发射
            ├── RegistryTableEmitter.cs     [新增 ~200 LOC] families/memory_windows/onchip_heaps/drivers/providers/aliases/soc_objects/boot_desc
            └── DefaultDtbEmitter.cs        [新增 ~45 LOC]  独立发射 default_dtb.c（16 B/行，零尾随空白）
```

> **命名空间约定**：`Hosts/NuttX/Emitters/` 下既有公开类型（`TypedFirmwareEmitter`、`DevicesHeaderEmitter`、`FirmwareFingerprintEmitter`、`FirmwareLayoutEmitter`、`NuttXDtbEmitter`、`OnChipHeapSpecEmitter`、`DefaultDtbEmitter`、`DerivedConstantsCheckEmitter`）继续保持 `namespace CSConfig.NuttX;`，避免无谓更改调用方 `using`；内部辅助类（`DiagnosticFormatter`、`AliasCollector` 等 7 类及 `Firmware/` 下子发射器）为 `internal static class` / `internal sealed class`，位于 `namespace CSConfig.NuttX;`。

### 3.2 `CSConfig.Hardware.CValueValidation`（关闭 P1 #4 — 范围校验 3→1 & 标识符校验 2→1）

新建 `nuttx/tools/CSConfig/Hardware/CValueValidation.cs`（严格位于 `CSConfig.Hardware`，零禁用词）：

```csharp
namespace CSConfig.Hardware;

public static class CValueValidation
{
    public static bool IsValidIdentifier(string? identifier)
    {
        if (string.IsNullOrEmpty(identifier))
            return false;
        if (!(char.IsAsciiLetter(identifier[0]) || identifier[0] == '_'))
            return false;
        for (int i = 1; i < identifier.Length; i++)
        {
            if (!(char.IsAsciiLetterOrDigit(identifier[i]) || identifier[i] == '_'))
                return false;
        }
        return true;
    }

    public static bool TryValidateIntRange(ulong value, CIntKind kind, out string? error)
    {
        error = kind switch
        {
            CIntKind.U8 when value > byte.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value {value} exceeds U8 range [0, {byte.MaxValue}]."),
            CIntKind.U16 when value > ushort.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value {value} exceeds U16 range [0, {ushort.MaxValue}]."),
            CIntKind.U32 when value > uint.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value {value} exceeds U32 range [0, {uint.MaxValue}]."),
            CIntKind.Hex32 when value > uint.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value 0x{value:x} exceeds Hex32 range."),
            CIntKind.I8 when unchecked((long)value) is < sbyte.MinValue or > sbyte.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value {unchecked((long)value)} exceeds I8 range [{sbyte.MinValue}, {sbyte.MaxValue}]."),
            CIntKind.I16 when unchecked((long)value) is < short.MinValue or > short.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value {unchecked((long)value)} exceeds I16 range [{short.MinValue}, {short.MaxValue}]."),
            CIntKind.I32 when unchecked((long)value) is < int.MinValue or > int.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value {unchecked((long)value)} exceeds I32 range [{int.MinValue}, {int.MaxValue}]."),
            CIntKind.U8 or CIntKind.U16 or CIntKind.U32 or CIntKind.Hex32
                or CIntKind.I8 or CIntKind.I16 or CIntKind.I32
                or CIntKind.U64 or CIntKind.I64 or CIntKind.Size
                or CIntKind.UIntPtr or CIntKind.Hex64 => null,
            _ => string.Create(CultureInfo.InvariantCulture, $"Unsupported CIntKind '{kind}'.")
        };
        return error is null;
    }

    public static CIntKind NormalizeIntKind(CIntKind kind) => kind switch
    {
        CIntKind.Hex32 => CIntKind.U32,
        CIntKind.Hex64 => CIntKind.U64,
        _ => kind
    };
}
```

- **Delete First**：
  - 删除 `PlatformDtbWriter.cs:811–861` (`ValidateCIntRange`) 与 `L876–888` (`IsValidCIdentifier`)，直接调用 `CValueValidation`。
  - 删除 `EmitterHelpers.cs:1083–1135` (`ValidateCIntRange`) 与 `L1209–1214` (`NormalizeIntKind`)，`CValueValidator` 与 `SchemaExtractor` 直接调用 `CValueValidation`。
  - `CValueEmitter.FormatInt`（`L109–187`）先调用 `CValueValidation.TryValidateIntRange`，失败则抛 `InvalidDataException(error)`（注意 `error` 需使用 `CultureInfo.InvariantCulture` 构造！）。
  - 删除 `CValueEmitter.IsValidIdentifier`（`L95–107`），将全仓 11 处调用点（`BoardProfiles.cs:660,820,970,1844`、`AliasCollector`、`SchemaExtractor`、`CValueValidator`、`FirmwareLayoutEmitter.cs:92`、`TypedFirmwareEmitter.cs:76`、`FamilyDmaValidation.cs:81`）统一切换至 `CValueValidation.IsValidIdentifier`（零转发壳）。

### 3.3 `CSourceWriter`、统一 `AppendHexByteRows` 与 `IncludeCollector` 分层（关闭 P1 #3, #4 & P2 #13 & P3 #21）

#### A. 统一十六进制字节行发射器（`CValueEmitter.AppendHexByteRows`）

替代 `CValueEmitter.cs:200–211`、`TypedFirmwareEmitter.cs:641–652`、`FirmwareFingerprintEmitter.cs:436–447` 三份拷贝（每份都在行尾错误追加 `", "` 导致 **1,475 / 2,599** 行尾随空格与 `,  \`）：

```csharp
public static void AppendHexByteRows(
    StringBuilder sb,
    ReadOnlySpan<byte> data,
    int bytesPerLine = 16,
    string indent = "  ",
    string lineSuffix = "")
{
    ArgumentNullException.ThrowIfNull(sb);
    if (bytesPerLine <= 0)
        throw new ArgumentOutOfRangeException(nameof(bytesPerLine));

    for (int i = 0; i < data.Length; i += bytesPerLine)
    {
        sb.Append(indent);
        int end = Math.Min(data.Length, i + bytesPerLine);
        for (int j = i; j < end; j++)
        {
            if (j > i)
                sb.Append(", ");
            sb.Append(string.Create(CultureInfo.InvariantCulture, $"0x{data[j]:x2}u"));
        }
        if (end < data.Length)
            sb.Append(',');          // 严格无尾随空格！
        if (lineSuffix.Length > 0)
            sb.Append(lineSuffix);   // 如 " \\" -> 输出 ", \"（单空格！）
        sb.Append('\n');
    }
}
```

- `CValueEmitter.EmitStaticByteArray`：`bytesPerLine = 16`（最大列宽 `2 + 16×7 - 1 = 113 ≤ 120`，且每行首字节按 `0x10` 边界对齐，便于对照 hex dump）。
- `DefaultDtbEmitter.Emit`：`bytesPerLine = 16, indent = "  ", lineSuffix = ""`（`0` 尾随空白）。
- `FirmwareFingerprintEmitter.EmitHeader`：`bytesPerLine = 8, indent = "    ", lineSuffix = " \\"`（行尾输出 `0xa3u, \`，单空格续行，最大列宽 61）。
- **空 `CBytes` 修复（P3 #21）**：`CValueEmitter.cs:220` 从 `"{ .data = 0, .len = 0u }"` 改为 **`"{ .data = NULL, .len = 0u }"`**；同步在 `IncludeCollector.cs:72–74` 中对 `CBytes b when b.Data.Length == 0` 追加 `Add("<stddef.h>")`。

#### B. `CSConfig.Codegen.CSourceWriter`

```csharp
namespace CSConfig.Codegen;

public sealed class CSourceWriter
{
    public const int DefaultMaxLineLength = 120;
    private readonly StringBuilder sb = new();
    private int indentLevel;

    public void Line() => sb.Append('\n');
    public void Line(string text) { AppendIndentIfNonEmpty(text); sb.Append(text); sb.Append('\n'); }
    public void Line([InterpolatedStringHandlerArgument("")] ref InvariantHandler text)
    {
        sb.Append('\n');
    }
    public void Raw(string text) => sb.Append(text); // 保留多行块（如 CValueEmitter 输出）
    public void SectionBanner(int number, string title)
    {
        sb.Append(string.Create(CultureInfo.InvariantCulture,
            $"/* === {number}. {title} === */\n\n"));
    }
    public void PushIndent() => indentLevel++;
    public void PopIndent() => indentLevel = Math.Max(0, indentLevel - 1);
    public void WriteMacroCallWrapped(string macro, IReadOnlyList<string> args, string suffix = ",", int maxCols = DefaultMaxLineLength);
    public void AppendHexBytes(ReadOnlySpan<byte> data, int bytesPerLine = 16, string lineSuffix = "");
    public override string ToString() => sb.ToString();

    [InterpolatedStringHandler]
    public ref struct InvariantHandler
    {
        private readonly StringBuilder sb;
        private readonly int indentSpaces;
        private bool wroteIndent;

        public InvariantHandler(int literalLength, int formattedCount, CSourceWriter writer)
        {
            sb = writer.sb;
            indentSpaces = writer.indentLevel * 2;
            wroteIndent = false;
        }

        private void EnsureIndent()
        {
            if (!wroteIndent && indentSpaces > 0)
            {
                sb.Append(' ', indentSpaces);
                wroteIndent = true;
            }
        }

        public void AppendLiteral(string s)
        {
            if (s.Length == 0)
                return;
            EnsureIndent();
            sb.Append(s);
        }

        public void AppendFormatted(string? value)
        {
            if (string.IsNullOrEmpty(value))
                return;
            EnsureIndent();
            sb.Append(value);
        }

        public void AppendFormatted(ReadOnlySpan<char> value)
        {
            if (value.IsEmpty)
                return;
            EnsureIndent();
            sb.Append(value);
        }

        public void AppendFormatted<T>(T value, string? format = null)
        {
            if (value is ISpanFormattable sf)
            {
                Span<char> buf = stackalloc char[64];
                if (sf.TryFormat(buf, out int written, format, CultureInfo.InvariantCulture))
                {
                    if (written > 0)
                    {
                        EnsureIndent();
                        sb.Append(buf[..written]);
                    }
                    return;
                }
            }

            string? text = value is IFormattable f
                ? f.ToString(format, CultureInfo.InvariantCulture)
                : value?.ToString();
            if (!string.IsNullOrEmpty(text))
            {
                EnsureIndent();
                sb.Append(text);
            }
        }
    }
}
```

- **编译期防呆、零尾随缩进与零装箱**：所有 `w.Line($"...")` 调用均自动绑定 `InvariantHandler`（`CultureInfo.InvariantCulture`），**杜绝**区域性敏感数字格式化与 `\r\n` 混入；`wroteIndent` 延迟至首个非空片段写入，确保 `w.Line($"")` 或 `w.Line($"{empty}")` 在任意缩进层级下均输出 **0 空格空行**；`string?` / `ReadOnlySpan<char>` / `ISpanFormattable`（`stackalloc char[64]`，.NET 10 JIT 约束去虚化）避免整数装箱与临时 `string` 分配。
- **`WriteMacroCallWrapped`**：先尝试单行 `{indent}{macro}({arg0}, {arg1}, ...){suffix}`；若长度 `> maxCols`（默认 `120`），按参数边界折行并对齐至 `{indent}{macro}(` 左括号后一列（或 `indent + 15` 固定续行缩进，若左括号过深则退回 `indent + 4` 空格确保续行仍 `≤ 120`）。

#### C. `IncludeCollector` 通用分层排序（零 NuttX 关键字）

`IncludeCollector.cs:161` 新增可选重载（保留无参 `FormatDirectives()` 等价于单层排序，不破坏 `CodegenChecks.cs`）：

```csharp
public string FormatDirectives(Func<string, int>? tierClassifier)
```

- 当 `tierClassifier != null` 时，将全部已收集头文件按 `(tierClassifier(header), isQuoted ? 1 : 0, header Ordinal)` 排序，相邻不同 tier 之间插入**恰好 1 个空行**。
- `Hosts/NuttX/Emitters/Firmware/NuttXIncludeTiers.cs` 提供 6 层分类函数（Tier 0..5）：
  - **Tier 0 — C 标准库**：`<stdbool.h>`、`<stddef.h>`、`<stdint.h>`、`<string.h>`、`<limits.h>`、`<inttypes.h>` 等无 `/` 的标准尖括号头（按白名单集合判断，避免把 `<stm32h7xx_hal.h>` 误归为 C stdlib！）。
  - **Tier 1 — 生成头**：`<generated/...>`。
  - **Tier 2 — 框架公开头**：`<nuttx/typed/*.h>`（不含 `/backend/`）。
  - **Tier 3 — 框架后端与存储头**：`<nuttx/typed/backend/...>`。
  - **Tier 4 — 芯片 / 器件驱动头**：`<arch/...>` 及含 `/` 的外部器件头（如 `<w25qxx/...>`、`<yt8512h/...>`）。
  - **Tier 5 — 厂商 HAL / LL 及本地引号头**：其余无 `/` 尖括号头（如 `<stm32h7xx_hal*.h>`、`<stm32h7xx_ll_*.h>`）及 `"..."` 头。

### 3.4 `EmitterHelpers.cs`（2,074 LOC）拆解为 7 个无环正交类（关闭 P1 #2）

```mermaid
flowchart TB
  HW["CSConfig.Hardware<br/>(CValueValidation, PlatformDtbWriter, Contracts)"]
  DF["DiagnosticFormatter<br/>~145 LOC"]
  FL["FlashLayoutValidator<br/>~110 LOC"]
  CV["CValueValidator<br/>~160 LOC"]
  AC["AliasCollector<br/>~155 LOC"]
  SE["SchemaExtractor<br/>~530 LOC"]
  SL["StorageLayoutBuilder<br/>~280 LOC"]
  AB["ArenaBudgetEstimator<br/>~480 LOC"]

  DF --> HW
  FL --> HW
  CV --> HW
  AC --> HW
  SE --> HW
  SL --> HW
  SL --> DF
  AB --> HW
  AB --> SE
  AB --> SL
```

*严格无环 DAG：任意两类之间无双向依赖，单向拓扑深度 ≤ 3。*

**原 `EmitterHelpers.cs` 全部 29 个公开/内部成员精确归属表**：

| 目标类 | 承接的原行号区间 | 承接的公开/内部类型与方法 | 全仓调用方 |
| :--- | :--- | :--- | :--- |
| `DiagnosticFormatter` | L58–190 | `NormalizeSourceRef`, `StripOscfgPrefix`, `NormalizeDiagnosticCategory`, `NormalizeDiagnosticException`, `FormatExceptionDiagnostic` | `BoardProfiles`, `BoardTreeLoader`, `UsbCompositeCompiler`, `StorageLayoutBuilder` |
| `AliasCollector` | L17–24, L68–70, L192–332 | `FirmwareAliasSpec`, `CollectFirmwareAliases` *(Stage 1 单源)*, `IsValidAliasName`, `ToSnakeIdentifier`, `SanitizeSymbolFragment`, `IsSupportedFamilyName` | `BoardProfiles`, `DevicesHeaderEmitter`, `FirmwareFingerprintEmitter`, `TypedFirmwareEmitter`, `FirmwareLayoutEmitter`, `NuttXFirmwareGenerator` |
| `FlashLayoutValidator` | L333–426 | `TryGetFlashBounds`, `TryParseUInt64`, `ValidateDtbPartition` | `BoardProfiles`, `FirmwareLayoutEmitter`, `NuttXDtbEmitter`, `OnChipHeapSpecEmitter` |
| `SchemaExtractor` | L25–54, L427–938 | `StructSchema`, `FieldSchemaEntry`, `FieldSchemaKind`, `BuildFirmwareDriverSchemas`, `BuildFirmwareFamilySchemas`, `BuildFirmwareProviderSchemas`, `ValidateDerivedConfigAgainstSchema`, `MergeSchemas` | `BoardProfiles`, `FirmwareEmitContext`, `FirmwareFingerprintEmitter`, `ArenaBudgetEstimator`, `DecodeTableEmitter` |
| `CValueValidator` | L939–1082 | `ValidateCValue` *(原 L1083–1135 `ValidateCIntRange` 删除，改调 `CValueValidation`)* | `BoardProfiles` |
| `StorageLayoutBuilder` | L12–16, L1136–1285, L1928–2074 | `FirmwareStorageLayout`, `ValidateBoardDomainBudgets`, `BuildFirmwareStorageLayout`, `ResolveDefaultRamWindow`, `ResolvePoolMasterMask`, `OrderDevicesForDtb`, `CollectDeviceCRefStoragesInDtbOrder`, `AppendMergedNamedDomainPools` | `BoardProfiles`, `FamilyDmaValidation`, `FirmwareEmitContext`, `FirmwareFingerprintEmitter`, `ArenaBudgetEstimator`, 9 个 `Families/*.cs` |
| `ArenaBudgetEstimator` | L1286–1927 | `ComputeFirmwareDeviceCapacity`, `ComputeFirmwareResourceCapacity`, `ComputeFirmwareConfigArenaBytes`, `EstimatePlatformConfigArenaBytes` | `BoardProfiles`, `FirmwareEmitContext`, `FirmwareFingerprintEmitter` |

### 3.5 `FirmwareEmitContext` 与 `FirmwareArtifactBundle` 单次计算管线（关闭 P2 #15）

**现状缺陷**：单次 `NuttXFirmwareGenerator.Generate` 中：
1. `FormatHardwareCmake` 调用 `FirmwareFingerprintEmitter.ComputeHex(profile)`（第 **1** 次 SHA-256 + schema/arena/layout 推导）；
2. `PlatformArtifacts.Write` 调用 `ComputeBytes(profile)`（第 **2** 次）并 `EmitDtb`/`EmitHex`（第 **1** 次）；
3. `Write` 内部调用 `FirmwareFingerprintEmitter.EmitHeader(profile)`（第 **3** 次）；
4. `PlatformArtifacts.WriteDtbBundle` 再次调用 `ComputeBytes(profile)`（第 **4** 次）并再次 `EmitDtb`/`EmitHex`（第 **2** 次）！

**v3 唯一单次计算管线**：

```csharp
internal sealed class FirmwareEmitContext
{
    public required HardwareProfile Profile { get; init; }
    public required IPlatform Main { get; init; }
    public required IReadOnlyList<CObjectDecl> FirmwareObjects { get; init; } // 严格 main.Devices!
    public required IReadOnlyDictionary<DriverRef, StructSchema?> DriverSchemas { get; init; }
    public required IReadOnlyDictionary<FamilyRef, StructSchema?> FamilySchemas { get; init; }
    public required IReadOnlyDictionary<string, StructSchema?> ProviderSchemas { get; init; }
    public required uint DeviceCapacity { get; init; }
    public required uint ResourceCapacity { get; init; }
    public required uint ConfigArenaBytes { get; init; }
    public required FirmwareStorageLayout StorageLayout { get; init; }
    public required IReadOnlyList<FirmwareAliasSpec> Aliases { get; init; }
    public required IReadOnlyList<DriverRef> SortedDrivers { get; init; }
    public required IReadOnlyList<FamilyRef> OrderedFamilies { get; init; }    // (GetInitOrder, Name)
    public required IReadOnlyList<IProviderNode> SortedProviders { get; init; }
    public required IReadOnlyList<MemoryWindow> OrderedMemoryWindows { get; init; }
    public static FirmwareEmitContext Create(HardwareProfile profile);
}

public sealed record DerivedDtbArtifact(string FileStem, byte[] DtbBytes, string IntelHex);

public sealed class FirmwareArtifactBundle
{
    public HardwareProfile Profile { get; }
    public byte[] Fingerprint { get; }
    public string FingerprintHex { get; }
    public byte[] MainDtb { get; }
    public string MainHex { get; }
    public IReadOnlyList<DerivedDtbArtifact> Derived { get; }
    internal FirmwareEmitContext Context { get; }

    internal FirmwareArtifactBundle(
        HardwareProfile profile,
        byte[] fingerprint,
        string fingerprintHex,
        byte[] mainDtb,
        string mainHex,
        IReadOnlyList<DerivedDtbArtifact> derived,
        FirmwareEmitContext context)
    {
        ArgumentNullException.ThrowIfNull(profile);
        ArgumentNullException.ThrowIfNull(fingerprint);
        ArgumentNullException.ThrowIfNull(fingerprintHex);
        ArgumentNullException.ThrowIfNull(mainDtb);
        ArgumentNullException.ThrowIfNull(mainHex);
        ArgumentNullException.ThrowIfNull(derived);
        ArgumentNullException.ThrowIfNull(context);
        Profile = profile;
        Fingerprint = fingerprint;
        FingerprintHex = fingerprintHex;
        MainDtb = mainDtb;
        MainHex = mainHex;
        Derived = derived;
        Context = context;
    }
}
```

- **不可变与零 `null!` 契约**：`FirmwareArtifactBundle` 采用 `public sealed class` + `internal` 构造函数强制传入非空 `FirmwareEmitContext`，彻底消除 `= null!` 悬空风险，同时避免 C# `record` 将 `Context`（以及易产生误导的 `byte[]` 引用比较）自动合成进值相等语义。
- `PlatformArtifacts.BuildBundle(profile)` **一次**构造 `FirmwareEmitContext`，**一次**计算 `Fingerprint`（`FirmwareFingerprintEmitter.ComputeBytes(ctx)`），**一次**生成 `MainDtb`/`MainHex` 与每个 `DerivedDtbArtifact`。
- `NuttXFirmwareGenerator.Generate` 调一次 `BuildBundle(profile)`，复用 `bundle` 依次写出 `hardware.cmake`、`generated/typed/` 与可选 `dtb/`（注：`1×` 指标针对 `NuttXFirmwareGenerator.Generate`；若外层构建流程独立调用 `BoardProfiles.ComputeCacheKey` 且未复用缓存，则会单独求值一次指纹）。
- `FirmwareFingerprintEmitter.EmitHeader(ReadOnlySpan<byte> fingerprint)` 直接渲染预计算字节（保留 `EmitHeader(HardwareProfile)` 便捷入口给单测，但 `PlatformArtifacts.Write` 只调 `ReadOnlySpan<byte>` 重载）。

**磁盘 DTB/HEX 副本审计与处置**：

| 磁盘路径 | 消费者核实结果 | 处置 |
| :--- | :--- | :--- |
| `build/dtb/<board>.dtb` & `-dtb.hex` + `<derived>.{dtb,hex}` | `v2-requirements.md` §5.8 规范烧录目录；`test_workspace.py:41–44`、`test_selected_board.py:415` | **保留**（面向用户的烧录目录） |
| `build/dtb/board.dtb` & `board-dtb.hex` (`PlatformArtifacts.cs:80–84`) | **全仓 0 代码/CMake/测试消费者**（仅 `devicetree-dsl-v3.md` 旧基线表提及一次） | **立即删除**（删 `PlatformArtifacts.cs:80–84`；H743 省 66.4 KB、H723 省 117.0 KB） |
| `build/csconfig/generated/typed/board.dtb` & `*-dtb.hex` | `nuttx_module_native.cmake:313` + 10 个 C#/Python 测试套件 50+ 断言；`PlatformArtifacts.Write` 独立调用（无 `--dtb-out`）的唯一发布目录 | **保留**（工作区权威暂存目录，且不再重复编码） |

### 3.6 `TypedFirmwareEmitter` 拆解与死参数删除（关闭 P1 #3 & P2 #7）

- **删除死参数 `expectedFingerprint`**（原 `TypedFirmwareEmitter.cs:14, 22` 验证长度 32 后彻底丢弃）。
- 由于 `g_os_default_dtb` 字节数组已拆至 `DefaultDtbEmitter.Emit(ReadOnlySpan<byte> mainDtb)`，`TypedFirmwareEmitter` 甚至不再需要接收 DTB 字节内容：
  ```csharp
  public static string Emit(HardwareProfile profile, uint mainDtbSize);
  internal static string Emit(FirmwareEmitContext ctx, uint mainDtbSize);
  ```
  - 若 `mainDtbSize == 0u`，抛出与原 `L20` 一致的 `OSCFG_CONFIG_MISSING: Default DTB must not be empty.`。
- `TypedFirmwareEmitter.Emit`（≤ 140 行）仅负责组装 `IncludeCollector`（使用 `NuttXIncludeTiers.Classify`）并按固定顺序调用 `Emitters/Firmware/` 下的 **4 个节子发射器**（`ConstantAssertEmitter`、`DecodeTableEmitter`、`StaticPoolEmitter`、`RegistryTableEmitter`）输出 10 个带编号横幅的段落；同目录下的 **2 个独立文件发射器**（`DefaultDtbEmitter`、`DerivedConstantsCheckEmitter`）由 `PlatformArtifacts` 独立调用，外加 **2 个辅助类**（`FirmwareEmitContext`、`NuttXIncludeTiers`），合计 **8 个文件**。

### 3.7 显式确定性排序、JSON 转义与端序安全（关闭 P2 #16 部分）

1. **全集合显式排序**（全部收敛在 `FirmwareEmitContext.Create` 中，杜绝依赖调用方顺序）：
   - `SortedDrivers`：`.OrderBy(d => d.Compatible, StringComparer.Ordinal).ThenBy(d => d.Symbol, StringComparer.Ordinal)`（与 `FirmwareFingerprintEmitter.cs:220–223` 一致）。
   - `OrderedFamilies`：`.Where(f => !NoneFamily.IsNoneFamily(f)).OrderBy(f => NuttXFamilyRegistry.GetInitOrder(f.Name)).ThenBy(f => f.Name, StringComparer.Ordinal)` — **`g_os_fields_fam_*`、`g_os_*_devs` 与 `g_os_families[]` 三者统一使用同一顺序**（消除原 `g_os_fields_fam_*` 字母序 vs `g_os_families[]` `GetInitOrder` 的割裂）。
   - `SortedProviders`：`.OrderBy(p => p.Symbol, StringComparer.Ordinal)`。
   - `OrderedMemoryWindows`：`.OrderBy(w => w.CpuBase).ThenBy(w => w.DmaBase).ThenBy(w => w.Size).ThenBy(w => w.Name, StringComparer.Ordinal)`（与 `FirmwareFingerprintEmitter.cs:175–180` 一致）。**同步要求（`EMIT-WP1`）**：`PlatformDtbWriter.cs:135` 写出 `/memory-windows/item-<i>` 前必须施加**完全一致**的 `(CpuBase, DmaBase, Size, Name)` 排序（0 DTB 字节数变化；经全仓 grep 核实 0 个 C# 测试依赖旧声明位置顺序），确保 `nuttx/drivers/typed/platform/boot.c:1404–1415` 中按索引位置逐项比对的 `memory_windows_equal()` 在每次主板启动时精确匹配，不触发虚假 MPU 重编程！
   - `FirmwareObjects`：`.OrderBy(o => o.Symbol, StringComparer.Ordinal)`。
   - `GlobalStoragePools`：由 `StorageLayoutBuilder` 保持 `(GetInitOrder, Symbol Ordinal)` 确定性顺序。
   - `Aliases`：由 `AliasCollector.CollectFirmwareAliases` 按 `AliasName` Ordinal 排序。
2. **`OnChipHeapSpecEmitter.cs:26`**：补加 `Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping`（与 `FdtDecoder.cs:52, 72` 对齐，防止 `TFBGA240+25` 等含 `+` 标识符被转义为 `\u002B`）。
3. **端序无关摘要序列化**：`NuttXFirmwareGenerator.cs:55, 60` 与 `BoardProfiles.cs:2160, 2213` 将 `BitConverter.GetBytes(int)` 全部替换为 `BinaryPrimitives.WriteInt32LittleEndian(buf, value)`（4 字节 `stackalloc byte[4]`），消除大端主机差异。

---

## 4. I39 衍生板零泄露与 `ConfigSchema` 净化（关闭 P1 #1 & P2 #6）

### 4.1 根除 `typed_firmware.c` 中的衍生板 `CIdent` 泄露

**实证问题**：`ics-stm32h723zg` 主板**不含 `spi4`**（仅衍生板 `ics-stm32h723zg-b` 挂载 `spi4` + `flash0`），但因 `TypedFirmwareEmitter.cs:111–122` 遍历 `profile.DerivedBoards` 调用 `CollectNumericCIdents`，导致 `build/csconfig/generated/typed/typed_firmware.c` 泄露了 5 条衍生板断言：
- `L128`: `DMA_REQUEST_SPI4_RX`
- `L129`: `DMA_REQUEST_SPI4_TX`
- `L167`: `LL_APB2_GRP1_PERIPH_SPI4`
- `L205`: `RCC_PERIPHCLK_SPI4`
- `L214`: `SPI4_IRQn`
*(另有 `L213`: `SPI4_BASE` 来自 `Stm32H7SpiNode.cs:22` 的虚假 `ConfigSchema` 原型，见 §4.4！)*

**根治**：
- 从 `TypedFirmwareEmitter` 中**彻底删除** `foreach (var derived in profile.DerivedBoards)` 循环。
- `typed_firmware.c` 的头文件集合、数值 `CIdent` 集合、静态池、表项与 SoC 常量对象 **100% 仅由 `profile.MainPlatform`（含 `MainBoard.Firmware`）决定**。
- 删除 `TypedFirmwareCompileChecks.cs:76–80` 的 `StripCompileTimeChecks` 绕行 hack，升级为严格文本相等断言：
  ```csharp
  Assert(irqMainOnlyFwC == dmaSupFwC, "I39: typed_firmware.c must be byte-for-byte invariant to DerivedBoards.");
  Assert(realMainOnlyFwC == realWithDerivedFwC, "I39: real H723 typed_firmware.c must be byte-for-byte invariant to board_b.cs.");
  ```

### 4.2 独立 `derived_constants_check.c`（保留衍生板编译期常量校验，零 ELF 体积）

为确保衍生板若写错 CMSIS/HAL 常量数值（如错误的 `SPI4_IRQn` 或 `DMA_REQUEST_SPI4_RX`）**依然在构建期由 C 编译器捕获**，新增 `DerivedConstantsCheckEmitter`：

- **生成条件**：收集全部 `profile.DerivedBoards`（按 `BoardName` Ordinal 排序）的数值 `CIdent`，剔除已在 `mainPlatform` 收集集合 `ctx.MainNumericIdents` 中存在的条目。
  - 若差集**为空**（例如 H743 无衍生板，或衍生板未引入新 `CIdent`）：**不生成** `derived_constants_check.c`（`Emit(...)` 返回 `null`）。
  - 若差集**非空**（例如 H723 + `board_b.cs` 引入 `SPI4_BASE`、`SPI4_IRQn`、`DMA_REQUEST_SPI4_RX`、`DMA_REQUEST_SPI4_TX`、`LL_APB2_GRP1_PERIPH_SPI4`、`RCC_PERIPHCLK_SPI4` 共 6 条）：生成 `generated/typed/derived_constants_check.c`（纯 `#include` + `_Static_assert`，已在 GCC 13.3.1 & Clang 22.1.8 `-std=c11 -Wall -Wextra -Werror -Wpedantic` 实测 `rc=0` 零警告，目标文件 `.text`/`.rodata`/`.data`/`.bss` 均为 **0 字节**）。
- **冲突检查**：若同一 `CIdent` 在主板与衍生板之间（或两个衍生板之间）出现不同数值/类型，`ConstantAssertEmitter.CollectNumericCIdents` 直接抛 `InvalidDataException("OSCFG_CONFIG_MISSING: Conflicting numeric values for CIdent ...")`。
- **CMake 集成（`nuttx/cmake/nuttx_module_native.cmake`）**：
  ```cmake
  # 无条件置于 if 外，确保 0 -> 1（新增衍生板常量）与 1 -> 0（移除衍生板）均自动触发 CMake 重配
  file(GLOB _derived_check_files CONFIGURE_DEPENDS
    "${_generated}/derived_constants_check.c")

  if(TARGET arch)
    target_sources(arch PRIVATE "${_typed_firmware}" "${_default_dtb_c}")
    set_source_files_properties(
      "${_typed_firmware}" "${_default_dtb_c}"
      TARGET_DIRECTORY arch
      PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
    if(_derived_check_files)
      target_sources(arch PRIVATE ${_derived_check_files})
      set_source_files_properties(
        ${_derived_check_files}
        TARGET_DIRECTORY arch
        PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
    endif()
  endif()
  ```
  - **1 → 0 过期文件自动清理**：`PlatformArtifacts.Write` 通过 `ArtifactStaging.PublishDirectory` 原子镜像发布 `generated/typed/`；当衍生板被移除（或不再引入新 `CIdent`）使 `DerivedConstantsCheckEmitter.Emit(...)` 返回 `null` 时，`PublishDirectory` 自动删除旧的 `derived_constants_check.c`，随后 `file(GLOB ... CONFIGURE_DEPENDS)` 感知目录变化并重新配置构建图，杜绝陈旧断言残留。
  - 当新增/修改衍生板时，仅 `derived_constants_check.c` 重新编译，**`typed_firmware.o` 与 `default_dtb.o` 的内容哈希与时间戳完全不动**（`nuttx` 固件二进制代码与只读数据段逐字节不变！）。
- **`TypedFirmwareCompileChecks.cs` 集成**：`CompileWithArmGcc` 同时编译 `typed_firmware.c`、`default_dtb.c`，并在 `derived_constants_check.c` 存在时编译它；原 L82–94 对 `DMA_REQUEST_USART1_RX/TX` 与 `SPI4_*` 的断言迁移为校验 **`derived_constants_check.c` 包含且 `typed_firmware.c` 绝不包含**！

### 4.3 对齐 `BuildFirmwareObjects` 至 `main.Devices` 与时钟严格 I39 契约

**现状不一致**：
- `FirmwareFingerprintEmitter.cs:163` 仅传 `mainPlatform.Devices`；
- `TypedFirmwareEmitter.cs:26–29` 传 `allFirmwareDevices`（`main + derived`）；
- `BoardProfiles.cs:1828–1835` 也传 `allFirmwareDevices`，触发 `Stm32H7ClockPlan.BuildFirmwareObjectAndApply(allFirmwareDevices)` 联合改写 `main` 与 `derived` 的 PLL3 `VCO3`！

**v3 严格 I39 两步契约**（对齐 `v2-requirements.md` §5.2「衍生板不得修改主板时钟方案 `Clock`」）：
1. **Step A（固件时钟冻结 — 仅输入 `mainPlatform.Devices`）**：
   - `IChip.BuildFirmwareObjects(mainPlatform, mainPlatform.Devices)`（由 `BoardProfiles.cs:1835`、`FirmwareEmitContext.Create`、`FirmwareFingerprintEmitter` **三处完全一致地**传入 `mainPlatform.Devices`）。
   - `Stm32H7ClockPlan` 仅依据 `Plan` 与 `mainPlatform.Devices` 求解固件唯一的 `mux_flags` 与 `mainVco3`（`pll3_m`, `pll3_n`, `pll3_r`），并应用到主板 `IStm32H7Pll3PixelClockConsumer`。
2. **Step B（衍生板兼容校验与从属分频求解 — 只读主板 `g_stm32h7_clock_config`）**：
   - 在 `IClockPlan` / `IChip` 新增默认空实现校验方法（保持通用契约无芯片类型泄露）：
     ```csharp
     void ValidateDerivedDevices(
         IPlatform mainPlatform,
         IReadOnlyList<IDeviceNode> derivedDevices,
         ValidationContext ctx) { }
     ```
   - `Stm32H7Chip.ValidateDerivedDevices`（在 `BoardProfiles.cs` 对每个 `derived` 调用）：
     - **UART 时钟复用**：对比 `mainPlatform.Devices` 的有效 `(usart16910Mux, usart234578Mux, lpuart1Mux)`；若衍生板 UART 请求不同源（即使主板该组无 UART，默认 `Pclk1/Pclk2`），报 `OSCFG_CLOCK_CONFLICT` 并提示在主板 `Clock` 上显式声明 `Usart*Source`。
     - **LTDC PLL3 像素时钟**：读取主板已锁定的固定 `VCO3`（来自 Step A 求解结果或 `Plan` 显式 `Pll3M/Pll3N`），为衍生板面板在固定 `VCO3` 上搜索最优整数分频 `pll3r_div ∈ [1..128]` 满足 `[PclkMinHz, PclkMaxHz]`，并执行共享分频硬约束：
       - **USB `PLL3Q` / 手动 `Pll3R` 统一分频检查**：当 `Plan.UsbSource == UsbClockSource.Pll3Q` 或主板显式声明 `manualPll3R != 0` 时（运行期禁止重启 PLL3 切换 `DIVR3`），强制要求 `derivedR == mainR`（若主板无 LTDC 但 `manualPll3R != 0`，要求 `derivedR == manualPll3R`）；一旦失配，立即发出含 `OSCFG_CLOCK_CONFLICT`、`PLL3Q` 与 `OS_CONFIG_CONFLICT` 关键字的诊断（**100% 保持 `H743SocAndPll3Checks.cs:604–676` 用例 15a / 15b / 15d 全绿**！）。
       - 校验通过后调用 `derivedConsumer.ApplySolvedPll3(r, actualHz)`；若无合法整数分频，报 `OSCFG_CLOCK_CONFLICT` 提示在主板 `Clock` 上显式指定共享 `Pll3M`/`Pll3N`。
     - **通用衍生板时钟消费者回调**：执行 `foreach (var c in derivedDevices.OfType<IStm32H7ClockConsumer>()) c.ValidateFirmwareClock(fwClock, ctx);`（`fwClock` 为 Step A 冻结的主板固件时钟对象），确保所有衍生板外设的内核时钟频率/源合法性均按只读主板时钟完成校验。
     - **实时数学验算（`H743SocAndPll3Checks.cs:227–320`）**：
       - 主板 `WKS70`（`1024×600`，typ `51.2 MHz`，`[40.8, 67.2] MHz`，HSE `25 MHz`）：`M=8, N=213` → `VCO3 = 665,625,000 Hz`，`R = 13` → `51,201,923 Hz`（误差 `+0.004%`）。
       - 衍生板 `Panel480x272`（`480×272`，typ `9.0 MHz`，`[5.0, 12.0] MHz`）：在**同一** `665,625,000 Hz` `VCO3` 下，`R = round(665.625 / 9.0) = 74` → **`8,994,932 Hz`**（误差 `−0.056%`，`∈ [5.0, 12.0] MHz`），完全通过 `Check(Math.Abs(mainVcoEst - derivedVcoEst) <= max(R))`，且主板 `g_stm32h7_clock_config` **零变化**！
     - **`AlsoSupport` 无主板 LTDC 场景**：`Stm32H7AlsoSupportClockRegistry.Validate` 已校验 `AlsoSupport` 驱动所需时钟源；若主板 `Clock` 未显式设 `Pll3M/Pll3N` 且主板无 `Ltdc`，则 `ValidateDerivedDevices` 报 `OSCFG_CLOCK_CONFLICT` 引导在主板 `Clock` 设定 `Pll3M`/`Pll3N`。
   - **纯 `Stm32H7Pll3Solver.TrySolve([p1, p2, p3])` 多面板离线求解器**（`H743SocAndPll3Checks.cs:190–222`）完整保留，供工具链/主板作者计算共享 `Pll3M/Pll3N`。

### 4.4 全仓 `ConfigSchema` 虚假外设原型常量完整净化表（关闭 P2 #6）

对 `modules/` 与 `nuttx/tools/CSConfig/Hosts/NuttX/` 全部 `ConfigSchema` 逐行审计后，将所有**具体外设实例 / IRQ / 厂商 HAL 宏占位 `CIdent`** 替换为 `new CInt(0, CIntKind.<Kind>)`（仅作字段类型/宽度描述，彻底消除小封装 SKU 因 CMSIS 缺少 `I2C3_BASE` / `SDMMC2_BASE` / `SPI4_BASE` 等宏而编译失败的隐患）：

| 文件（基线行号，Stage 1 同文件） | 字段 | 原虚假 `CIdent` | 替换为 |
| :--- | :--- | :--- | :--- |
| `modules/ST/soc/stm32/h7/host/Stm32H7AdcNode.cs:639` | `instance` | `ADC3_BASE` | `new CInt(0UL, CIntKind.UIntPtr)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7AdcNode.cs:642` | `irqn` | `ADC3_IRQn` | `new CInt(0UL, CIntKind.I32)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7AdcNode.cs:987` | `instance` | `ADC1_BASE` | `new CInt(0UL, CIntKind.UIntPtr)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7AdcNode.cs:992` | `extsel` | `ADC_EXTERNALTRIG_T6_TRGO` | `new CInt(0UL, CIntKind.Hex32)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7AdcNode.cs:995` | `irqn` | `ADC_IRQn` | `new CInt(0UL, CIntKind.I32)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7Dma2dNode.cs:21` | `instance` | `DMA2D_BASE` | `new CInt(0UL, CIntKind.UIntPtr)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7EthNode.cs:20` | `instance` | `ETH_BASE` | `new CInt(0UL, CIntKind.UIntPtr)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7FdcanNode.cs:29` | `instance` | `FDCAN1_BASE` | `new CInt(0UL, CIntKind.UIntPtr)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7FdcanNode.cs:35–37` | `frame_format`, `tx_fifo_queue_mode`, `elmt_size_code` | `FDCAN_FRAME_FD_BRS`, `FDCAN_TX_FIFO_OPERATION`, `FDCAN_DATA_BYTES_64` | `new CInt(0UL, CIntKind.Hex32)` / `CIntKind.U32` |
| `modules/ST/soc/stm32/h7/host/Stm32H7I2cNode.cs:22` | `instance` | `I2C3_BASE` *(H743 泄露实证)* | `new CInt(0UL, CIntKind.UIntPtr)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7LtdcNode.cs:146` | `instance` | `LTDC_BASE` | `new CInt(0UL, CIntKind.UIntPtr)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7OspiFlashNode.cs:40–41,49,57` | `reg_base`, `xip_base`, `mpu_region`, `irqn` | `OCTOSPI1_R_BASE`, `OCTOSPI1_BASE`, `MPU_REGION_NUMBER12`, `OCTOSPI1_IRQn` | `new CInt(0UL, CIntKind.UIntPtr / U8 / I32)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7SdmmcNode.cs:23` | `instance` | `SDMMC2_BASE` *(H743 泄露实证)* | `new CInt(0UL, CIntKind.UIntPtr)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7SpiNode.cs:22` | `instance` | `SPI4_BASE` *(H723 泄露实证)* | `new CInt(0UL, CIntKind.UIntPtr)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7TimNode.cs:31` | `instance` | `TIM3_BASE` | `new CInt(0UL, CIntKind.UIntPtr)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7UartNode.cs:28` | `instance` | `USART1_BASE` | `new CInt(0UL, CIntKind.UIntPtr)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7UsbDevNode.cs:20,29–30` | `instance`, `phy_itface`, `speed` | `USB1_OTG_HS_PERIPH_BASE` *(H743 泄露实证)*, `USB_OTG_EMBEDDED_PHY`, `USBD_FS_SPEED` | `new CInt(0UL, CIntKind.UIntPtr / U8)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7Providers.cs:53–54,58` | `controller_base`, `stream_base`, `priority` | `DMA1_BASE`, `DMA1_Stream0_BASE`, `DMA_PRIORITY_LOW` | `new CInt(0UL, CIntKind.UIntPtr / Hex32)` |
| `modules/ST/soc/stm32/h7/host/Stm32H7Providers.cs:67–69` | `bus_group`, `ll_bus_periph`, `hal_periph_clk` | `STM32H7_LL_BUS_APB2_GRP1`, `LL_APB2_GRP1_PERIPH_USART1`, `RCC_PERIPHCLK_USART1` | `new CInt(0UL, CIntKind.U32 / Hex32 / Hex64)` |

- **保留项**：`Families/*.cs` 中 `FamilyRef.ConfigSchema` 里的内核框架公开枚举常量（如 `OS_ADC_INPUT_SINGLE_ENDED`、`OS_GPIO_DIR_INPUT`、`OS_TRANSPORT_IRQ`、`OS_PWM_POLARITY_ACTIVE_HIGH`、`OS_CAN_MODE_NORMAL`）以及 `Stm32H7*` 里的 `OS_SDMMC_*` / `OS_PIXEL_FMT_*` / `OS_CACHE_POLICY_*` **属于芯片无关框架头文件常量**（只要该族编入固件就必然存在），保留其 `_Static_assert` 校验可覆盖 `AlsoSupport` 预留族。所有真实设备实例使用的 `*_BASE` / `*_IRQn` / `LL_*` / `RCC_*` / `DMA_*` 常量仍分别在 `typed_firmware.c`（主板）与 `derived_constants_check.c`（衍生板）中被 100% 校验！
- **片外器件审计**：`W25qxxNode.cs:11–19` 与 `Yt8512hNode.cs` 的 `ConfigSchema` 均已不含任何 `*_BASE` / `*_IRQn` 占位 `CIdent`。

---

## 5. 生成产物格式、宏系统与可读性重塑（关闭 P2 #5, #8, #9, #10, #13, #14 & P3 #17–#20, #23）

### 5.1 拆分 `default_dtb.c` 与 CMake 精确集成（关闭 P2 #5）

**方案选型对比**：

| 方案 | 可读性 | 增量编译 | 工具链兼容性 | 结论 |
| :--- | :---: | :---: | :--- | :---: |
| 保留内联 `typed_firmware.c` | 差（占 56%–58% 字节） | 差（改波特率重编整份 7,303 行） | C11 | 淘汰 |
| C23 `#embed "board.dtb"` | 优 | 优 | **失败**：`arm-none-eabi-gcc 13.3.1` `-std=c11` 不支持（需 GCC 15） | 淘汰 |
| **独立 `default_dtb.c`（16 B/行）** | **优**（`typed_firmware.c` 纯净可读） | **优**（同长度参数变更仅重编 `default_dtb.c`） | **100% ISO C11**（GCC 13 / Clang 22 / 全 ISA） | **采用** |

**`default_dtb.c` 精确格式**（`DefaultDtbEmitter.cs`）：
- 仅 `#include <stdint.h>`（零额外头文件依赖，编译毫秒级）。
- 导出 `_Alignas(8u) const uint8_t g_os_default_dtb[<len>u] = { ... };`（每行 16 字节，最大 113 列，行尾逗号无尾随空格）。
- 为兼容 Clang `-Wmissing-variable-declarations`，前置 `extern const uint8_t g_os_default_dtb[<len>u];`。
- `typed_firmware.c` 第 10 节前置对应 `extern const uint8_t g_os_default_dtb[<len>u];`，`g_os_platform_boot_desc` 保持 `.default_dtb = g_os_default_dtb,` 与 `.default_dtb_size = (uint32_t)sizeof(g_os_default_dtb),`（合法 C11 ICE + LTO 类型尺寸交叉检查）。

**CMake 集成（`nuttx/cmake/nuttx_module_native.cmake:308–349`）**：
- 新增 `set(_default_dtb_c "${_generated}/default_dtb.c")`。
- 加入 `_required` 存在性校验循环与 `CMAKE_CONFIGURE_DEPENDS`。
- `target_sources(arch PRIVATE "${_typed_firmware}" "${_default_dtb_c}")`，两者均加 `COMPILE_OPTIONS "-Wall;-Wextra;-Werror"`。
- **链接归档提取证明**：`nuttx` 已设 `-Wl,-u,g_os_platform_boot_desc`（`L356`），`typed_firmware.o` 对 `g_os_default_dtb` 持有强未定义符号引用，GNU `ld` / `lld` 自动从 `libarch.a` 拉取 `default_dtb.o`，**无需新增 `-Wl,-u`**。
- **`sim` 构建影响**：`sim` 的 `csconfig-inputs.json` 中 `board.module` 为 `null`（`CMakeLists.txt:41,46`），不进入 `nuttx_module_native.cmake` 强类型固件块，**0 影响**。
- **便携工程（`nuttx_module_sdk.cmake`）**：复用同一 `nuttx_module_native.cmake`，自动生效，**0 改动**。

### 5.2 文件局部 `OS_ARRAY_LEN` + `OS_FIELD*` + `OS_FK_*` 加固宏族（关闭 P2 #5 & #14）

`OS_ARRAY_LEN` 定义在 `typed_firmware.c` 第 3 节横幅之前，**生命周期保持至文件末尾（§10 之后 `#undef OS_ARRAY_LEN`）**，供第 3 节解码表以及第 5/7/10 节的 `g_os_families[]`、`g_os_drivers[]`、`g_os_providers[]`、`g_os_platform_boot_desc` 全文复用；其余 `OS_FIELD*` / `OS_FK_*` / `OS_FCHK` / `OS_NOT_FP_OR_BOOL` 仅在第 3 节内有效，并在第 3 节末尾全部 `#undef` 清理干净（**零裸 `void *`**；已于 **GCC 13.3.1** `-mcpu=cortex-m7 -mthumb` 与 **Clang 22.1.8** 双编译器下通过 `-std=c11 -Wall -Wextra -Werror -Wpedantic -Wmissing-field-initializers` 全量正例 `rc = 0` 与全部 10 项负例编译拒收验证！）：

```c
/* File-local array length helper (#undef'd at EOF after Section 10). */
#define OS_ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

/* === 3. DTB Decode Tables === */

#define OS_FCHK(cond)         (0u * (unsigned)sizeof(char[(cond) ? 1 : -1]))
#define OS_NOT_FP_OR_BOOL(x)  _Generic((x), float: 0, double: 0, long double: 0, bool: 0, default: 1)

#define OS_FK_U8(x)           _Generic((x), uint8_t: OS_DTB_FIELD_U8)
#define OS_FK_I8(x)           _Generic((x), int8_t: OS_DTB_FIELD_I8)
#define OS_FK_U16(x)          _Generic((x), uint16_t: OS_DTB_FIELD_U16)
#define OS_FK_I16(x)          _Generic((x), int16_t: OS_DTB_FIELD_I16)
#define OS_FK_U32(x)          ((os_dtb_field_kind)(OS_DTB_FIELD_U32 + OS_FCHK( \
  _Generic((x), bool: 0, default: 1) && sizeof((x) ^ (x)) > 0u && \
  (sizeof(x) == 1u || sizeof(x) == 2u || sizeof(x) == 4u))))
#define OS_FK_I32(x)          ((os_dtb_field_kind)(OS_DTB_FIELD_I32 + OS_FCHK( \
  _Generic((x), bool: 0, default: 1) && sizeof((x) ^ (x)) > 0u && \
  (sizeof(x) == 1u || sizeof(x) == 2u || sizeof(x) == 4u))))
#define OS_FK_U64(x)          _Generic((x), uint64_t: OS_DTB_FIELD_U64)
#define OS_FK_I64(x)          _Generic((x), int64_t: OS_DTB_FIELD_I64)
#define OS_FK_BOOL(x)         _Generic((x), bool: OS_DTB_FIELD_BOOL)
#define OS_FK_SIZE(x)         _Generic((x), size_t: OS_DTB_FIELD_SIZE)
#define OS_FK_UINTPTR(x)      ((os_dtb_field_kind)(OS_DTB_FIELD_UINTPTR + OS_FCHK( \
  OS_NOT_FP_OR_BOOL(x) && sizeof(!(x)) > 0u && sizeof(x) == sizeof(uintptr_t))))
#define OS_FK_STR(x)          _Generic((x), const char *: OS_DTB_FIELD_STR, \
  char *: OS_DTB_FIELD_STR)
#define OS_FK_REF_NODE(x)     _Generic((x), const os_device_desc *: OS_DTB_FIELD_REF_NODE, \
  os_device_desc *: OS_DTB_FIELD_REF_NODE)
#define OS_FK_REF_PROVIDER(x) _Generic((x), const os_provider *: OS_DTB_FIELD_REF_PROVIDER, \
  os_provider *: OS_DTB_FIELD_REF_PROVIDER)
#define OS_FK_REF_STORAGE(x)  ((os_dtb_field_kind)(OS_DTB_FIELD_REF_STORAGE + OS_FCHK( \
  OS_NOT_FP_OR_BOOL(x) && sizeof(*(x)) > 0u && sizeof(x) == sizeof(const uint8_t *))))
#define OS_FK_PTR_OR_NULL(x)  ((os_dtb_field_kind)(OS_DTB_FIELD_PTR_OR_NULL + OS_FCHK( \
  OS_NOT_FP_OR_BOOL(x) && sizeof(&*(x)) == sizeof(const uint8_t *) && \
  sizeof(x) == sizeof(const uint8_t *))))

#define OS_FIELD_RAW(T, f, k, sub, subc, esz, maxc) \
  { \
    .name = #f, .kind = (k), \
    .offset = (uint16_t)(offsetof(T, f) + OS_FCHK(offsetof(T, f) <= UINT16_MAX)), \
    .size = (uint16_t)(sizeof(((T *)0)->f) + OS_FCHK(sizeof(((T *)0)->f) <= UINT16_MAX)), \
    .subfields = (sub), .subfield_count = (subc), \
    .elem_size = (esz), .max_count = (maxc) \
  }
#define OS_FIELD(T, f, K) \
  OS_FIELD_RAW(T, f, OS_FK_##K(((T *)0)->f), NULL, 0u, 0u, 0u)
#define OS_FIELD_BYTES(T, f, maxc) \
  OS_FIELD_RAW(T, f, _Generic((((T *)0)->f), os_dtb_bytes: OS_DTB_FIELD_BYTES), \
               NULL, 0u, 0u, (maxc))
#define OS_FIELD_STRUCT(T, f, st, tbl) \
  OS_FIELD_RAW(T, f, _Generic((((T *)0)->f), \
    st: OS_DTB_FIELD_STRUCT, \
    const st *: OS_DTB_FIELD_PTR_OR_NULL, \
    st *: OS_DTB_FIELD_PTR_OR_NULL), \
    (tbl), (uint16_t)OS_ARRAY_LEN(tbl), (uint16_t)sizeof(st), 0u)
#define OS_FIELD_ARRAY(T, f, et, tbl, maxc) \
  OS_FIELD_RAW(T, f, _Generic((((T *)0)->f), \
    const et *: OS_DTB_FIELD_ARRAY, \
    et *: OS_DTB_FIELD_ARRAY), \
    (tbl), (uint16_t)OS_ARRAY_LEN(tbl), (uint16_t)sizeof(et), (maxc))
#define OS_FIELD_SARRAY(T, f, ct, K, maxc) \
  OS_FIELD_RAW(T, f, _Generic((((T *)0)->f), \
    const ct *: OS_DTB_FIELD_ARRAY_##K, \
    ct *: OS_DTB_FIELD_ARRAY_##K), \
    NULL, 0u, (uint16_t)sizeof(ct), (maxc))
```

- **指针 / 宽度守卫语义说明**：
  - `OS_FK_UINTPTR`：`OS_NOT_FP_OR_BOOL(x)` 拒绝 `float` / `double` / `long double` / `bool`，`sizeof(!(x)) > 0u` 要求标量（拒绝结构体/联合体），同时接受 `uintptr_t` 与 MMIO 寄存器指针（如 `USART_TypeDef *`）。
  - `OS_FK_REF_STORAGE`：`sizeof(*(x)) > 0u` 要求指向**完整元素类型**的指针（拒绝整数 `uintptr_t`、浮点、`bool`、结构体），匹配 `uint8_t *` / `uint16_t *` / `os_can_frame *` 等强类型存储池指针。
  - `OS_FK_PTR_OR_NULL`：采用 `sizeof(&*(x)) == sizeof(const uint8_t *)`（ISO C11 §6.5.3.2p3 允许对指向**不完整前向声明类型**的指针如 `const struct fwd *` 施加 `&*`），同时拒绝 `uintptr_t`、`uint32_t`、浮点、`bool` 与结构体（注：若罕见字段为与指针等宽的定长数组如 ILP32 `uint8_t f[4]`，数组语义归 `OS_FIELD_BYTES`/`OS_FIELD_ARRAY` 且 `SchemaExtractor` 不会为其发射 `PTR_OR_NULL`）。
  - `OS_FIELD_RAW`：在缩窄强转 `(uint16_t)` 前通过 `OS_FCHK(offsetof(T, f) <= UINT16_MAX)` 与 `OS_FCHK(sizeof(((T *)0)->f) <= UINT16_MAX)` 防止大结构体静默截断（`UINT16_MAX` 来自 Tier 0 必选头 `<stdint.h>`）。
- **空子字段回退**：当**嵌套结构体**（`NestedStruct.Fields.Count == 0`）**或结构体数组元素**（`ArrayElementStruct.Fields.Count == 0`）无任何子字段（`sub_tbl == NULL`）时，`DecodeTableEmitter` 统一回退到 `OS_FIELD_RAW(T, f, ..., NULL, 0u, (uint16_t)sizeof(st_or_et), maxc)`，避免对 `NULL` 调用 `OS_ARRAY_LEN`。
- **非 `const` 非限定类型约束**：传给 `OS_FIELD_STRUCT(..., st, ...)`、`OS_FIELD_ARRAY(..., et, ...)` 与 `OS_FIELD_SARRAY(..., ct, ...)` 的类型实参 `st` / `et` / `ct` 必须是**无 `const` 限定的基础类型名**（否则 `const st *` 与 `st *` 会产生重复的 `_Generic` 关联类型错误；`SchemaExtractor` 产出的 `StructType` / 标量 C 类型天然无 `const` 前缀）。
- **`OS_FK_U32` / `OS_FK_I32` 枚举宽度设计说明**：`OS_FK_U32` 与 `OS_FK_I32` **刻意**接受 `1 / 2 / 4` 字节的整数或枚举类型（而严格拒绝 `bool`、浮点、指针与 `8` 字节整数），以同时兼容 ARM/RISC-V `-fshort-enums`（1 B / 2 B 枚举）与 Windows MSVC-ABI 有符号 4 B 枚举；若需 1 B / 2 B 精确整型校验，请使用 `U8` / `I8` / `U16` / `I16`。
- 注意：全部字段宏行通过 `CSourceWriter.WriteMacroCallWrapped` 发出；H743 **0 条**折行，H723 仅 **2 条**（`stm32h7_adc_{ch,stream}_driver_config_t::channels`）自动折为 2 行，**全文件最大行宽 ≤ 119 列**！
- **测试断言说明**：`TypedFirmwareCompileChecks.cs:97–103` 原检查 `.name = "cd_pin"` 需同步更新为匹配 `OS_FIELD(stm32h7_sdmmc_driver_config_t, cd_pin, U32)`（同样精确覆盖字段名与缺失字段负例！）。
- **Gate 4 负例增强（双编译器实测结果）**：在 `arm-none-eabi-gcc 13.3.1` 与 `clang 22.1.8`（`-std=c11 -Wall -Wextra -Werror -Wpedantic -Wmissing-field-initializers`）上预验证：全部 16 种标量/指针 + `BYTES` + 值/指针 `STRUCT` + `ARRAY` + `SARRAY` + MMIO 指针 + 前向声明不完整 `const struct fwd *` + `signed`/`unsigned` 枚举均 **`rc = 0`、0 警告**；10 组负例（`UINTPTR←float/double/struct`、`REF_STORAGE←uintptr_t/double`、`PTR_OR_NULL←int`、`U32←bool/float/ptr`、`offset > UINT16_MAX`）在双编译器上 **10/10 编译拒收**！

### 5.3 分节横幅、零文件中部 `extern` / `#define` 与紧凑表项（关闭 P2 #13）

1. **10 个标准分节横幅**：
   - `/* === 1. Framework ABI Assertions === */`
   - `/* === 2. Constant Value Assertions === */`
   - `/* === 3. DTB Decode Tables === */`
   - `/* === 4. Static RAM & Family Storage Pools === */`
   - `/* === 5. Peripheral Family Registry === */`
   - `/* === 6. Memory Windows & Post-Link On-Chip Heap Table === */`
   - `/* === 7. Driver Private Pools, Driver & Provider Registries === */`
   - `/* === 8. Public Alias Objects & Binding Table === */`
   - `/* === 9. Compiled SoC Firmware Objects === */`
   - `/* === 10. Root Platform Boot Descriptor === */`
2. **删除文件中部 `extern const os_console_transport_ops ...;`**（原 `TypedFirmwareEmitter.cs:405–419`）：
   - 已核实 `g_os_uart_console_ops` 已在 `<nuttx/typed/backend/uart.h:102>` 声明，`g_os_usb_serial_console_ops` 已在 `<nuttx/typed/backend/usb_dev.h:147>` 声明，且两者均已被对应族的 `StorageHeader` / `IncludeCollector` 包含！
   - 为未来新增控制台族保留零耦合扩展点：在 `IFamilyPackage` 新增可选默认属性 `string? ConsoleOpsHeader => null;`，非空时由 `TypedFirmwareEmitter` 加入 `IncludeCollector`。
3. **迁移 `OS_ONCHIP_HEAPS_ATTR` 至 `<nuttx/typed/dma.h>`**（紧邻 `os_onchip_heap_table_header` `L131–149`，并经 `<nuttx/typed/platform.h:4>` 自动导出，兼容 GCC / Clang / MSVC 及非 GNU 编译器）：
   ```c
   #if defined(__GNUC__) && !defined(__clang__)
   #  define OS_ONCHIP_HEAPS_ATTR __attribute__((used, externally_visible))
   #elif defined(__clang__)
   #  define OS_ONCHIP_HEAPS_ATTR __attribute__((used))
   #else
   #  define OS_ONCHIP_HEAPS_ATTR /* empty */
   #endif
   ```
   `typed_firmware.c` 中彻底删除 5 行 `#if defined(__GNUC__) ... #define OS_ONCHIP_HEAPS_ATTR ... #endif`！同时在 `g_os_onchip_heaps` 定义正上方发出前置声明 `extern const os_generated_onchip_heap_table g_os_onchip_heaps;`（与 Clang `-Wmissing-variable-declarations` 对称洁净）。
4. **指定初始化器替换位置魔数**：`g_os_onchip_heaps.entries` 由 `{ { 0u, 0u, 0u, 0u, 0u, { 0 } } }` 改为 **`{ [0] = { .cpu_base = 0u } }`**（ISO C11 §6.7.9p21 零填充所有其余成员与槽位，彻底解耦 `os_onchip_heap_entry` 字段个数）。
5. **全文 `OS_ARRAY_LEN` 复用与 `≤ 120` 列注册表格式**：
   - `g_os_families[]`、`g_os_drivers[]`、`g_os_providers[]` 统一使用 **`(uint16_t)OS_ARRAY_LEN(...)`**（将最长 `.hw_field_count` 从 **139 列**降至 **88 列**，一次性消除 H743 全部 10 处 / H723 全部 16 处注册表 `> 120` 列超宽！）；`g_os_platform_boot_desc` 统一使用 **`(uint32_t)OS_ARRAY_LEN(...)`**（最长 **69 列**）。
   - `g_os_aliases[]`：紧凑单行 `  { .alias = "debug", .family = OS_FAMILY_UART, .optional = false, .target = NULL },`（H743 & H723 最长 92 列）。
   - `g_os_providers[]`：保持与 `g_os_families[]` / `g_os_drivers[]` 一致的**清晰多行指定初始化器**（4 字段、6 行/项，最长 **75 列** — 避免 172 列单行或 `122–124` 列双行超宽）：
     ```c
       {
         .symbol = "stm32h7_gpio",
         .provider = &stm32h7_gpio.base,
         .cfg_fields = g_os_fields_prov_stm32h7_gpio,
         .cfg_field_count = (uint16_t)OS_ARRAY_LEN(g_os_fields_prov_stm32h7_gpio)
       },
     ```

### 5.4 全量发射 C 数组 ISO C11 `[0u]` 零长度数组审计表（关闭 P2 #8）

| # | 数组符号 | 原守卫 | 状态 / 修复 |
| :---: | :--- | :--- | :--- |
| 1 | `g_os_device_descs[deviceCapacity]` | `if (deviceCapacity > 0u)` | 正常 |
| 2 | `g_os_resource_pool[resourceCapacity]` | **错误地嵌套在 `if (deviceCapacity > 0u)` 内！** (`L344–348`) | **BUG 修复**：拆为独立 `if (resourceCapacity > 0u)` |
| 3 | `g_os_config_arena[configArenaBytes]` | `if (configArenaBytes > 0u)` | 正常 |
| 4 | 族池 `{pool.Symbol}[{pool.Count}u]` | 依赖族包不返回 `Count == 0` | **加固**：`StaticPoolEmitter` 显式断言 `pool.Count > 0u`（否则抛 `InvalidDataException`） |
| 5 | `g_os_storage_pools[]` | `if (storagePools.Count > 0)` | 正常 |
| 6 | `g_os_families[]` | `if (emittedFamilies.Length > 0)` | 正常 |
| 7 | `g_os_memory_windows[]` | `if (main.MemoryWindows.Count > 0)` | 正常 |
| 8 | `os_generated_onchip_heap_table.entries[cap]` | `Math.Max(8, onchipRwCount * 2)` ≥ 8 | 正常 |
| 9 | `g_os_drv_priv_{sym}[cap]` | `if (cap > 0u)` | 正常 |
| 10 | `g_os_drivers[]` | `if (SortedDrivers.Count > 0)` | 正常 |
| 11 | `g_os_providers[]` | `if (SortedProviders.Count > 0)` | 正常 |
| 12 | `g_os_aliases[]` | `if (Aliases.Count > 0)` | 正常 |
| 13 | `g_os_fields_*[]` | `if (schema.Fields.Count == 0) return "NULL";` | 正常 |
| 14 | `g_os_default_dtb[len]` | `if (mainDtb.IsEmpty) throw` | 正常 |

### 5.5 常量断言文案、位掩码十六进制、`_Alignas(8u)` 与符号清洗（关闭 P3 #19, #20）

- **断言文案（P3 #19a）**：`ConstantAssertEmitter` 统一输出 **`"Constant mismatch: {name}"`**（替代误导性的 `"HAL constant mismatch: {name}"`，同步涵盖 `OS_*` 框架枚举与厂商 HAL 宏）。
- **位掩码十六进制（P3 #19b）**：在 `modules/ST/soc/stm32/h7/host/` 中将以下明确为位掩码/寄存器编码的 `CIdent` 的 `NumericKind` 由 `U32`/`U64` 改为 `Hex32`/`Hex64`：
  - `ll_bus_periph`（`LL_AHB*_GRP1_PERIPH_*` / `LL_APB*_GRP*_PERIPH_*` — 全部 12 处 `Stm32H7*Node.cs`）：`CIntKind.U32` → `CIntKind.Hex32`（例如 `134217728u` → **`0x08000000u`**）；
  - `hal_periph_clk`（`RCC_PERIPHCLK_*` — 全部 9 处 `Stm32H7*Node.cs`）：`CIntKind.U64` → `CIntKind.Hex64`（例如 `536870912ULL` → **`0x0000000020000000ULL`**）；
  - `Stm32H7Providers.cs:213` `priority`（`DMA_PRIORITY_*`）：`CIntKind.U32` → `CIntKind.Hex32`（`65536u` → **`0x00010000u`**）；
  - `Stm32H7UartNode.cs:156` `tx_pin_mask`（`GPIO_PIN_*`）：`CIntKind.U32` → `CIntKind.Hex32`（`512u` → **`0x00000200u`**）；
  - `Stm32H7FdcanNode.cs:307–310` `frame_format`（`FDCAN_FRAME_*`）：`CIntKind.U32` → `CIntKind.Hex32`（`768u` → **`0x00000300u`**）；
  - `Stm32H7AdcNode.cs` `extsel`（`ADC_EXTERNALTRIG_*`）：`CIntKind.U32` → `CIntKind.Hex32`（`1440u` → **`0x000005a0u`**）。
  - **DTB / Schema 零影响证明**：`PlatformDtbWriter.cs:604–607, 710–711` 对 `Hex32` 与 `U32` 均写 4 B 大端、对 `Hex64` 与 `U64` 均写 8 B 大端；`CValueValidation.NormalizeIntKind` 将 `Hex32→U32`、`Hex64→U64`，**零 DTB 字节差异**！
  - *(注：小枚举/序号如 `DMA_REQUEST_USART1_RX = 41u`、`USART1_IRQn = 37`、`OS_GPIO_DIR_OUTPUT = 1u` 保持十进制，语义最自然。)*
- **`_Alignas` 后缀与符号清洗（P3 #20）**：
  - `g_os_config_arena` 与 `g_os_default_dtb` 统一输出 **`_Alignas(8u)`**（与 `_Alignas(32u)` / `_Alignas(64u)` 一致）。
  - 驱动私有池符号改为 **`g_os_drv_priv_{AliasCollector.SanitizeSymbolFragment(drv.Symbol)}`**（与 `g_os_fields_drv_*` 一致）。

### 5.6 `firmware_fingerprint.h` 与 `devices.h` 洁癖化（关闭 P3 #17, #23）

- 删除 `FirmwareFingerprintEmitter.cs:428` 未使用的 `#include <stdint.h>`（文件仅含带 `u` 后缀的无符号整数宏与字符串字面量）。
- 续行 `,  \` → `, \`（复用 `CValueEmitter.AppendHexByteRows(..., bytesPerLine: 8, indent: "    ", lineSuffix: " \\")`）。
- Include guards 遵循 ISO C11 §7.1.3（不以双下划线 `__` 开头；已 grep 确认全仓仅此两处 emitter 引用，0 个测试硬编码 `__GENERATED_TYPED_`）：
  - `devices.h`：`GENERATED_TYPED_DEVICES_H`
  - `firmware_fingerprint.h`：`GENERATED_TYPED_FIRMWARE_FINGERPRINT_H`

### 5.7 `firmware_layout.ld` 跨 ISA 守卫、非恒真 `ASSERT` 与折行对齐（关闭 P2 #9 & P3 #18）

- **使默认跨 ISA 回退（情形 B）真正可达**：
  - 将 `IChip.LinkerFlashEndSymbol`（`nuttx/tools/CSConfig/Hardware/PlatformContracts.cs:60`）由 `string LinkerFlashEndSymbol => "_eronly";` 改为 **`string? LinkerFlashEndSymbol => null;`**（同步更新 `HardwareContractsChecks.cs:141` 断言为 `is null`）。
  - 删除 `modules/ST/soc/stm32/h7/host/Stm32H7Chip.cs:58` 上冗余的 `public string LinkerFlashEndSymbol => "_eronly";` 覆写，使 STM32H7 与所有未显式覆写的芯片自然走情形 B（`_eronly || _etext || etext`），而显式覆写 `"_etext"` 的 RISC-V 芯片继续走情形 A（绝不输出 `_eronly`，`BoardProfileChecks.cs:633–634` 同步 `MAX(_etext,` → `DEFINED(_etext)` 后保持全绿）。
- **对齐 `=` 列（P3 #18）**：顶层符号按 15 字符左对齐（`=` 统一落在第 17 列），`PROVIDE(...)` 符号块按 25 字符左对齐（`=` 统一落在第 35 列）：
  ```ld
  __os_dtb_start  = 0x081e0000;
  __os_dtb_size   = 0x00020000;
  __os_dtb_end    = 0x08200000;
  __os_flash_base = 0x08000000;
  __os_flash_end  = 0x08200000;
  ```
- **符号定义顺序、`!hasFlash` 分支与非恒真 `ASSERT`（P2 #9）**：
  - **关键顺序**：`PROVIDE(__os_firmware_flash_start = <hasFlash ? "__os_flash_base" : zeroHex>);` **必须先于** `__os_ro_end` 与所有 `ASSERT(...)` 发出，完整保留现网 `FirmwareLayoutEmitter.cs:115–119` 的 `!hasFlash`（`0x00000000` / 64 位 `0x0000000000000000`）分支。
  - **根除恒真绕过**：原 v1 在 `PROVIDE(__os_firmware_flash_end = ...)` 同脚本内写 `DEFINED(__os_firmware_flash_end)` 会被 GNU `ld` 恒判为真（从而放过缺失全部 RO 结束符号的链接脚本）。v2 改用 `PROVIDE(__os_has_ro_end = ...)` 门控默认 `__os_firmware_flash_end`：若未定义任何 RO 符号，则默认 `__os_firmware_flash_end` 退化为 `__os_firmware_flash_start`（即使存在 `.data`/`.ramfunc` LMA 也不会放行！）；若板级脚本自定义了非空 `__os_firmware_flash_end > __os_firmware_flash_start`，`PROVIDE` 保留用户符号并放行，且随后的重叠 `ASSERT` 仍严格校验用户自定义值！
  - **情形 A** — 芯片**显式声明** `chip.LinkerFlashEndSymbol`（如 RISC-V `"_etext"`，经 `CValueValidation.IsValidIdentifier` 校验）：
    ```ld
    PROVIDE(__os_firmware_flash_start = __os_flash_base);
    PROVIDE(__os_has_ro_end           = DEFINED(_etext));
    PROVIDE(__os_ro_end               = DEFINED(_etext) ? _etext : __os_firmware_flash_start);
    PROVIDE(__os_data_lma_end         = (DEFINED(_sidata) && DEFINED(_edata) && DEFINED(_sdata))
                                      ? (_sidata + (_edata - _sdata)) : __os_ro_end);
    PROVIDE(__os_ramfunc_lma_end      = (DEFINED(_framfuncs) && DEFINED(_eramfuncs) && DEFINED(_sramfuncs))
                                      ? (_framfuncs + (_eramfuncs - _sramfuncs)) : __os_ro_end);
    PROVIDE(__os_firmware_flash_end   =
      __os_has_ro_end
        ? MAX(__os_ro_end, MAX(__os_data_lma_end, __os_ramfunc_lma_end))
        : __os_firmware_flash_start);

    ASSERT(__os_firmware_flash_end > __os_firmware_flash_start,
           "Linker script must define _etext or non-empty __os_firmware_flash_end");
    ```
  - **情形 B** — 芯片**未显式声明** `chip.LinkerFlashEndSymbol`（默认 `null` / 空白，STM32H7 及 ARM / x86 / PowerPC 通用回退）：
    ```ld
    PROVIDE(__os_firmware_flash_start = __os_flash_base);
    PROVIDE(__os_has_ro_end           = DEFINED(_eronly) || DEFINED(_etext) || DEFINED(etext));
    PROVIDE(__os_ro_end               = DEFINED(_eronly) ? _eronly :
                                       (DEFINED(_etext) ? _etext :
                                       (DEFINED(etext) ? etext : __os_firmware_flash_start)));
    PROVIDE(__os_data_lma_end         = (DEFINED(_sidata) && DEFINED(_edata) && DEFINED(_sdata))
                                      ? (_sidata + (_edata - _sdata)) : __os_ro_end);
    PROVIDE(__os_ramfunc_lma_end      = (DEFINED(_framfuncs) && DEFINED(_eramfuncs) && DEFINED(_sramfuncs))
                                      ? (_framfuncs + (_eramfuncs - _sramfuncs)) : __os_ro_end);
    PROVIDE(__os_firmware_flash_end   =
      __os_has_ro_end
        ? MAX(__os_ro_end, MAX(__os_data_lma_end, __os_ramfunc_lma_end))
        : __os_firmware_flash_start);

    ASSERT(__os_firmware_flash_end > __os_firmware_flash_start,
           "Linker script must define _eronly, _etext, etext, or non-empty __os_firmware_flash_end");
    ```
  - **`hasFlash == false`（无片上 Flash 分区）**：顶层仅发出 `__os_dtb_{start,size,end}`（`=` 仍对齐第 17 列），发出 `PROVIDE(__os_firmware_flash_start = <zeroHex>);`（`0x00000000` 或 `0x0000000000000000`）与上述 `PROVIDE(...)` 符号块，并仅发出 `ASSERT(__os_dtb_size > 0, ...)` 与 `ASSERT(__os_dtb_end > __os_dtb_start, ...)` — **不发出**非空 Flash 镜像 `ASSERT(__os_firmware_flash_end > __os_firmware_flash_start, ...)`、`__os_flash_{base,end}` 边界 `ASSERT` 及 Flash 重叠 `ASSERT`，避免无 Flash 分区平台误报。
  - **`arm-none-eabi-ld` 实测预验证（7/7 通过）**：`eronly_pass` (`rc=0`)、`eronly_overlap` (`rc=1`, 报 `overlaps DTB partition`)、`etext_only_pass` (`rc=0`)、`missing_all_ro_FAIL` (`rc=1`, 报 `must define _eronly, _etext, etext, or non-empty __os_firmware_flash_end`)、`custom_fw_end_pass` (`rc=0`)、`custom_fw_end_overlap` (`rc=1`, 报 `overlaps DTB partition`)、`custom_empty` (`__os_firmware_flash_end == __os_flash_base`, `rc=1`, 报 `must define ...`)。最大行宽 **103 列**（远低于 120 列上限）。
  - **64 位地址安全**：与 `EmitMemory`（`L60–65`）对齐，当 `dtbStart/dtbEnd/flashBase/flashEnd > uint.MaxValue` 时输出 `0x{v:x16}`（`zeroHex = "0x0000000000000000"`），否则输出 `0x{v:x8}`（`zeroHex = "0x00000000"`），支持 AArch64 / RV64 / x86_64 高位地址空间。

### 5.8 `hardware.cmake` 瘦身与消费者全仓审计（关闭 P2 #10）

全仓（`CMakeLists.txt`、`nuttx/`、`modules/`、`apps/`）扫描全部 `NUTTX_HARDWARE_*` 变量结果：

| 类别 | 变量名 | 消费者 | 处置 |
| :--- | :--- | :--- | :--- |
| **活跃构建消费（6）** | `NUTTX_HARDWARE_BOARD`, `NUTTX_HARDWARE_ARCH`, `NUTTX_HARDWARE_CHIP_ID`, `NUTTX_HARDWARE_NUTTX_PART`, `NUTTX_HARDWARE_SOC_DEFINES`, `NUTTX_HARDWARE_LINKER_ENTRY_SYMBOL` | `nuttx_module_preconfig.cmake:151–153,169`、`nuttx_module_native.cmake:19–20,148`、`stm32h7{23,43}/CMakeLists.txt:1` | **保留** |
| **规范元数据 / 测试断言（12）** | `NUTTX_HARDWARE_PART`, `NUTTX_HARDWARE_PACKAGE`, `NUTTX_HARDWARE_CPU`, `NUTTX_HARDWARE_ARCH_FAMILY`, `NUTTX_HARDWARE_ISA`, `NUTTX_HARDWARE_CPU_FLAGS`, `NUTTX_HARDWARE_LINKER_SCRIPT`, `NUTTX_HARDWARE_FLASH_BYTES`, `NUTTX_HARDWARE_FINGERPRINT`, `NUTTX_HARDWARE_DTB_ADDRESS`, `NUTTX_HARDWARE_DTB_SIZE`, `NUTTX_HARDWARE_DERIVED_BOARDS` | `v2-requirements.md` §5.5 + `test_selected_board.py:130–139, 282–286` + 外部烧录/诊断工具 | **保留** |
| **死空壳（1）** | `NUTTX_HARDWARE_BOARD_HEADER`（恒为 `[=[]=]`，`BoardProfileChecks.cs:58` 断言 v2 必须为空！） | 仅 `test_selected_board.py:138, 285` 断言 `""` | **删除**（Delete First：同步删除 `HardwareProfile.BoardHeaderFile` 死属性 `BoardProfiles.cs:1269,1326,2154` 并更新 `BoardProfileChecks.cs:58` 与 `test_selected_board.py:138, 285`） |
| **零消费者重复 / 勘误泄露（15）** | `NUTTX_HARDWARE_ID_*`（含 9 个与上方完全重复项 + `NUTTX_HARDWARE_ID_SUPPORTS_AXI_SRAM_WORKAROUND [=[False]=]`） | **0 消费者**（全仓仅 `NuttXFirmwareGenerator.cs:121` 自身） | **全部删除** |

结果：`hardware.cmake` 从 **35 行 → 19 行**（1 行注释 + 18 行 `set(...)`），零重复、零 C# `False` 大小写泄露、零 SoC 勘误开关泄露。

---

## 6. 固件指纹帧统一、无配置软件驱动与 DTB 契约（关闭 P2 #11, #12, #16 & P3 #22, #24）

### 6.1 `FirmwareFingerprintEmitter` v2 统一无歧义帧（关闭 P2 #12）

- **域名标签升级**：`DomainTag = "CSConfig.NuttX.FirmwareFingerprint.v2"`（干净断代，零兼容包袱；严格在 Stage 2 执行）。
- **彻底删除 `IFamilyPackage.FingerprintCapTag`**：删除 `IFamilyPackage.cs:67`、全部 **18** 个 `*Family.cs` 中的属性实现、`BoardProfiles.cs:2172` 分支与 `Gfx2dFamilyChecks.cs:20` 断言。
- **修复缺失 `AppendU32(count)` 并消灭 6 个临时 `*_v1` 标签**：
  - 每个可选字段一律使用 **无条件 `AppendBool(present)`**（而非条件性插入 `"priv_state_v1"` / `"alias_compat_v1"`）；
  - 每个集合字段一律使用 **无条件 `AppendU32(count)`**（空集合写 `0u`，而非条件性省略或插入 `"manual_heap_windows_v1"` / `"fw_pools_v1"` / `"driver_capacity_v1"` / `"driver_priv_caps_v1"` / `"extra_cfg_syms"`）；
  - 每个字符串一律 `AppendU32(utf8.Length) + utf8`；
  - 由结构归纳法保证：**任意两个不同固件契约的字节流互不为前缀，100% 单射无碰撞**！
- **全部 14 个散列集合确定性排序审计表**：

| # | 散列段 | 长度前缀 | 显式排序键（`Ordinal`） | 修复点 |
| :---: | :--- | :---: | :--- | :--- |
| 1 | `chip.Identity` | `AppendU32` | `kv.Key` | 保持 |
| 2 | `main.MemoryWindows` | `AppendU32` | `(CpuBase, DmaBase, Size, Name)` | 保持 |
| 3 | `Firmware.ManualHeapWindows` | `AppendU32` | `w.Trim()` 去重排序 | 删 `"manual_heap_windows_v1"` |
| 4 | `main.Providers` | `AppendU32` | `p.Symbol` | 保持 |
| 5 | `main.IncludedDrivers` | `AppendU32` | `(Compatible, Symbol)` | `PrivStateType` 改无条件 `AppendBool` + `(Name, Header)` |
| 6 | `main.IncludedFamilies` | `AppendU32` | `f.Name` | 保持 |
| 7 | `NuttXFamilyRegistry.All` 容量 | `AppendU32(pkgCount)` + 每族 `AppendU32(cap.Length)` | 族按 `pkg.Family.Name`，键按 `kv.Key` | **删 `FingerprintCapTag`；修复缺失 `AppendU32(count)`！** |
| 8 | `extraFirmwareSymbols` | `AppendU32` | `sym` 去重排序 | **新增显式 `.Distinct().OrderBy(Ordinal)`！** |
| 9 | 固件静态池预算 | 固定 3×`u32` | `(deviceCap, resCap, arenaBytes)` | 删 `"fw_pools_v1"` |
| 10 | `StorageLayout.GlobalStoragePools` | `AppendU32` | `(GetInitOrder, Symbol)` | 显式校验有序 |
| 11 | `Firmware.AlsoSupport`（及 3 个子集） | 全部 `AppendU32` | `(Compatible, Symbol)`；子集按 `Key` / `x` / `(int)m` | 保持 |
| 12 | `Firmware.DriverCapacity` | `AppendU32` | `(Driver.Symbol, Driver.Compatible)` | 删 `"driver_capacity_v1"`，空写 `0u` |
| 13 | 有效 `priv_pool_cap` | `AppendU32` | `(Symbol, Compatible)` | 删 `"driver_priv_caps_v1"`，空写 `0u` |
| 14 | `Aliases`（`AliasCollector`） | `AppendU32` | `AliasName` | `Compatible` 改无条件 `AppendBool` + `AppendStr` |

- 同步更新 `BoardProfiles.cs:2151` 缓存键 `"CSConfig.HardwareProfile.v3"` → **`"CSConfig.HardwareProfile.v4"`**，并将 `BoardProfiles.cs:2169–2182` 统一为 `cap:{pkg.Family.Name}:{k}={v}`（删除 `FingerprintCapTag` 分支）。

### 6.2 删除 4 个软件 USB 类驱动的虚拟 `reserved` 硬件配置（关闭 P2 #11）

**端到端链路核实**：
1. `nuttx/include/nuttx/typed/driver.h` 新增一对一等宏（紧接 `OS_DRIVER_DECLARE` / `OS_DRIVER`，+16 行）：
   ```c
   #define OS_DRIVER_DECLARE_NO_CONFIG(sym) \
     extern const os_driver sym

   #define OS_DRIVER_NO_CONFIG(sym, probe_fn) \
     static os_result _os_drv_probe_##sym(const struct os_device_desc *dev, \
                                          const uint8_t *raw_cfg) \
     { \
       (void)raw_cfg; \
       return probe_fn(dev); \
     } \
     const os_driver sym = \
     { \
       .name = #sym, \
       .probe = _os_drv_probe_##sym, \
       .hw_config_size = 0u, \
       .hw_config_align = 0u, \
       .priv_size = 0u, \
       .priv_align = 0u \
     }
   ```
2. 4 个存储头文件（`nuttx/include/nuttx/typed/backend/usb_{serial,net,msc,bulk}_storage.h`）：删除 `typedef struct os_usb_*_hw_config { uint8_t reserved; }`，将 `OS_DRIVER_DECLARE(os_usb_*_driver, os_usb_*_hw_config)` 改为 `OS_DRIVER_DECLARE_NO_CONFIG(os_usb_*_driver)`。
3. 4 个 C 驱动源文件（`nuttx/drivers/typed/usb/usb_{serial,net,msc,bulk}.c`）：`probe` 签名去掉未使用的 `hw_cfg` 参数与 `(void)hw_cfg;`（注：`usb_net.c:1584` 参数类型为 `OS_DRIVER_DECLARE` 自动派生的 `const os_usb_net_driver_config_t *hw_cfg`，其余 3 个为 `const os_usb_*_hw_config *hw_cfg`），`OS_DRIVER(...)` 改为 `OS_DRIVER_NO_CONFIG(os_usb_*_driver, usb_*_probe)`。
4. 4 个 C# 族文件（`UsbSerialFamily.cs`、`UsbNetFamily.cs`、`UsbMscFamily.cs`、`UsbBulkFamily.cs`）：删除 `DriverConfigStructType` 与 `DriverConfigValue`，设 `BuiltInDriver(..., ConfigSchema: null)` 与 `HwConfig => CNull.Value`。
5. 运行期核实（**`dtb_decode.c` 0 行改动！**）：
   - `SchemaExtractor.MergeSchemas([CNull.Value])`（原 `EmitterHelpers.cs:668`）→ 返回 `null`；
   - `SchemaExtractor.ValidateDerivedConfigAgainstSchema(null, CNull.Value, ...)`（原 `L484–492`）→ 直接返回 OK；
   - `TypedFirmwareEmitter` 发射 `.hw_fields = NULL, .hw_field_count = 0u`（彻底消除 H743 的 2 张 / H723 的 4 张无用 `g_os_fields_drv_os_usb_*` 解码表）；
   - `PlatformDtbWriter.EmitNamedCValue("hw-config", CNull.Value)`（`L615–616`）→ 写空属性 `hw-config;`；
   - `dtb_decode.c:2045–2050`：`cfg_size == 0u && has_prop && plen == 0u` → `*out_cfg = NULL` 并返回 `OS_RESULT_OK`（零 `config_arena` 消耗）；
   - `boot.c:1082`：`dev->driver->probe(dev, NULL)` → 调 `usb_*_probe(dev)`。
6. 受影响的 3 个 Host C 测试：
   - `test_console_transport.c:1289–1298`（`OS_DRIVER_NO_CONFIG` 包装函数）
   - `test_usb_net_ncm.c:368, 452`（删 `static os_usb_net_driver_config_t g_usb_net_hw_cfg;` 并把 `L452` `g_devs[1].hw_config = (uint8_t *)&g_usb_net_hw_cfg;` 改为 `NULL`）
   - `test_usb_serial_bulk.c:683–701`（`OS_DRIVER_NO_CONFIG` 包装函数）

### 6.3 `os_driver_entry.priv_pool` 指针类型对齐（关闭 P2 #16 部分）

- `nuttx/include/nuttx/typed/platform.h:121`：`uintptr_t priv_pool;` → **`uint8_t *priv_pool;`**（与 `os_family_entry.dev_pool` `L96` 的 `uint8_t *` 完全对称，严格满足 ISO C11 §6.5p7 字节别名规则与指针来源安全性）。
- `nuttx/drivers/typed/platform/dtb_decode.c:2608–2639`：
  - `matched_drv->priv_pool == 0u` → `matched_drv->priv_pool == NULL`；
  - `((uintptr_t)matched_drv->priv_pool % (uintptr_t)palign) != 0u`；
  - 增加对抗性指针地址回绕守卫（`dtb_decode.c:2637` 指针加法前）：`if ((uintptr_t)matched_drv->priv_pool > UINTPTR_MAX - poff) { return fail_decode(ctx, OS_NO_MEMORY, "driver priv_pool address wrap"); }`；
  - `uint8_t *pptr = matched_drv->priv_pool + poff; memset(pptr, 0, psize); dev->drv_priv = (uintptr_t)pptr;`。
- `RegistryTableEmitter`：有私有池时发射 `.priv_pool = (uint8_t *)g_os_drv_priv_{sanitized},`，无私有池时发射 `.priv_pool = NULL,`。
- **为何保留 `os_device_desc.drv_priv` 为 `uintptr_t`（`platform.h:155`）**：15+ 个树外芯片/器件 C 驱动在 `probe` 中读取 `dev->drv_priv` 并强转为具体 `*_priv_storage *`；保留 `drv_priv` 使全部树外 C 驱动保持 **0 行改动**，同时让 `typed_firmware.c` 中相邻两张注册表（`g_os_families[]` 与 `g_os_drivers[]`）实现 100% 指针表示一致。
- **C 测试同步**：`test_dtb_robustness.c`（1 个函数 `test_drv_priv_pool_and_dynamic_caps`）与 `test_spi_family.c:963` 将 `(uintptr_t)pool` 改为 `(uint8_t *)pool`；其余 14 个含位置初始化器 `{ ..., NULL, 0u, 0u, 0u, 0u }` 的 C 测试文件顺手将第 5 项 `0u` 改为 `NULL` 以保持代码洁癖（注：ISO C11 中 `0u` 也是合法空指针常量，不会报错）。

### 6.4 DTB 二进制负载变更证明与 P3 #22 / #24 处置决议

#### A. `DtbWriter.Finish()` 4 字节 `totalsize` 对齐（P3 #22a）

`nuttx/tools/CSConfig/Hardware/DtbWriter.cs:146`：
```csharp
var total = checked((stringsOffset + stringSize + 3u) & ~3u);
```
- `size_dt_strings` 保持精确 `stringSize`（不篡改字符串块逻辑长度），末尾填充 `0..3` 个 `0x00` 字节使 `totalsize % 4 == 0`（对齐 `dtc` 与 Devicetree Spec §5.2 惯例）。
- **解码器兼容性已核实**：
  - `nuttx/drivers/typed/platform/dtb_decode.c:375`：`(uint64_t)off_strings + (uint64_t)size_strings > (uint64_t)fdt_size`（允许尾部填充，且 CRC32 覆盖全 `totalsize` 含填充字节，篡改填充字节仍被拒绝！）；
  - `nuttx/tools/CSConfig/Hardware/FdtDecoder.cs:158`：`(ulong)offDtStrings + sizeDtStrings > totalSize`（同样允许！）。

#### B. 精确逐字节 DTB 体积公式

每个软件 USB 类驱动将 `hw-config { reserved = <0>; }` 改为 `hw-config;`：
- 旧 `hw-config` 子节点：`FDT_BEGIN_NODE(4)` + `"hw-config\0"(10) + pad(2)` + `FDT_PROP "reserved"(4+4+4+4)` + `FDT_END_NODE(4)` = **`36 B`**；
- 新 `hw-config;` 空属性：`FDT_PROP(4) + len=0(4) + nameoff(4)` = **`12 B`**；
- 每设备 `dt_struct` 净差：**`−24 B`**；
- `dt_strings` 净差：全仓已核实仅 USB 类驱动使用 `"reserved"`（H743 2 处、H723 4 处），删 `"reserved\0"` (`−9 B`) + 首次加入 `"hw-config\0"` (`+10 B`) = **`+1 B`**。

| DTB 产物 | 原体积 | `dt_struct` 净差 | `dt_strings` 净差 | 对齐前 | 4B 填充 | **新精确体积** |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| `h743/board.dtb` *(2 USB 类)* | `17,703 B` *(mod 4 = 3)* | `−48 B` | `+1 B` | `17,656 B` | `0 B` | **`17,656 B`** *(−47 B, mod 4 = 0)* |
| `h723/board.dtb` *(4 USB 类)* | `31,191 B` *(mod 4 = 3)* | `−96 B` | `+1 B` | `31,096 B` | `0 B` | **`31,096 B`** *(−95 B, mod 4 = 0)* |
| `ics-stm32h723zg-b.dtb` *(0 USB 类)* | `8,044 B` *(mod 4 = 0)* | `0 B` | `0 B` | `8,044 B` | `0 B` | **`8,044 B`** *(0 B, mod 4 = 0)* |

*(同步更新 `BootArtifactsChecks.cs:431` 精确断言 `31_191` → **`31_096`**；`L433` `8_044` 保持不变！)*

#### C. P3 #22b 与 P3 #24 显式架构处置决议（拒绝为抠字节牺牲清晰度）

依据 `uncompromising-architectural-elegance` 铁律第 6 条（架构清晰与诊断可读优先于抠几百字节）：

| 审计项 | 实测字节 | 决议 | 理由 |
| :--- | ---: | :---: | :--- |
| **#22b** kebab-case 框架属性 vs snake_case C 字段名（`cpu-base` / `cpu_base`） | ~24 B | **刻意保留（文档化不变量）** | 框架节点遵循 Devicetree Spec kebab-case；`hw-config` / `family-config` 与 C 结构体成员名逐字一致（`#f`），使 `dtb_decode.c` 零动态 `-`↔`_` 字符串改写 |
| **#24a** `driver-symbol` 属性 | 540 B (H743) / 1,148 B (H723) | **刻意保留** | `dtb_decode.c:2585–2593` 在运行期主动交叉核验（防误配 `compatible` 纵深防御）；`CodegenChecks.cs:459` 与 `HardwareContractsChecks.cs:417` 已锁定契约；`fdtdump`/`decode-dtb` 直接可读 |
| **#24b** `resource-kind` 属性 | 68 B | **刻意保留** | 仅 4 个 Provider 共 68 B，让 `decode-dtb` / `fdtdump` 无需查 C 枚举表即可直读 `"clock"` / `"pin"` / `"irq"` / `"dma"` |
| **#24c** `os_*_alias.optional` 与 `os_alias_entry.optional` | 14 B (H743) / 29 B (H723) | **刻意保留** | `os_*_alias.optional` 属于 12 个公开头（`include/nuttx/typed/*.h`）与 16 个族驱动共 25 处 `os_platform_resolve_alias(alias->name, alias->optional, ...)` 的稳定调用契约；为省 29 B `.rodata` 修改 28 个公开头/驱动违背最小影响面原则 *(注：后续若大改公开别名 ABI，可考虑由 `os_platform_resolve_alias` 单源查 `g_os_aliases[].optional`)* |

---

## 7. 真实 Before vs After 生成产物对比示例

### 7.1 `typed_firmware.c`（节选自 `ics-stm32h743xi` 实测输出）

**Before**（扁平 62 行 `#include` 墙 + 误导性文案 + 十进制位掩码 + 虚假 `I2C3_BASE` + 10 行/字段 + 204 列 `_Generic` + 文件中部 `extern`/`#define` + 1,480 行带尾随空格 DTB 数组）：
```c
/* Generated by CSConfig. Do not edit. */
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <arch/chip/stm32h7_dma.h>
...
#include <generated/typed/devices.h>
...
#include <stdint.h>
#include <stm32h7xx_hal.h>
...
_Static_assert((uint64_t)(DMA_PRIORITY_MEDIUM) == (uint64_t)(65536u), "HAL constant mismatch: DMA_PRIORITY_MEDIUM");
_Static_assert((uint64_t)(I2C3_BASE) == (uint64_t)(0x40005c00u), "HAL constant mismatch: I2C3_BASE");
_Static_assert((uint64_t)(OS_GPIO_DIR_INPUT) == (uint64_t)(0u), "HAL constant mismatch: OS_GPIO_DIR_INPUT");
...
static const os_dtb_field_desc g_os_fields_drv_stm32h7_dma2d_driver[] =
{
  {
    .name = "instance",
    .kind = OS_DTB_FIELD_UINTPTR,
    .offset = (uint16_t)offsetof(stm32h7_dma2d_driver_config_t, instance),
    .size = (uint16_t)sizeof(((stm32h7_dma2d_driver_config_t *)0)->instance),
    .subfields = NULL,
    .subfield_count = 0u,
    .elem_size = 0u,
    .max_count = 0u
  },
  ...
};
...
extern const os_console_transport_ops g_os_uart_console_ops;
...
#if defined(__GNUC__) && !defined(__clang__)
#  define OS_ONCHIP_HEAPS_ATTR __attribute__((used, externally_visible))
#else
#  define OS_ONCHIP_HEAPS_ATTR __attribute__((used))
#endif
...
  .entries = { { 0u, 0u, 0u, 0u, 0u, { 0 } } }
...
_Alignas(8) static const uint8_t g_os_default_dtb[17703u] =
{
  0xd0u, 0x0du, 0xfeu, 0xedu, ... 0x38u, 
  /* ^^^ 1,475 lines with trailing space! */
};
```

**After**（6 层 `#include` + 10 段横幅 + 十六进制位掩码 + 零虚假/衍生常量 + 1 行/字段带编译期类型检查 + 零文件中部 `extern`/`#define` + 紧凑单行别名/Provider 表 + `extern g_os_default_dtb`）：
```c
/* Generated by CSConfig. Do not edit. */
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <generated/typed/devices.h>
#include <generated/typed/firmware_fingerprint.h>

#include <nuttx/typed/block.h>
...
#include <nuttx/typed/usb_serial.h>

#include <nuttx/typed/backend/block.h>
...
#include <nuttx/typed/backend/usb_serial_storage.h>

#include <arch/chip/stm32h7_dma.h>
...
#include <arch/chip/stm32h7_variant.h>

#include <stm32h7xx_hal.h>
#include <stm32h7xx_hal_pwr_ex.h>
#include <stm32h7xx_hal_rcc.h>
#include <stm32h7xx_ll_bus.h>
#include <stm32h7xx_ll_usb.h>

/* === 1. Framework ABI Assertions === */

_Static_assert(OS_DTB_FORMAT_VERSION == 2u, "DTB format version mismatch");
_Static_assert((uint32_t)OS_RESOURCE_CLOCK == 0u, "OS_RESOURCE_CLOCK mismatch");
_Static_assert((uint32_t)OS_RESOURCE_PIN == 1u, "OS_RESOURCE_PIN mismatch");
_Static_assert((uint32_t)OS_RESOURCE_IRQ == 2u, "OS_RESOURCE_IRQ mismatch");
_Static_assert((uint32_t)OS_RESOURCE_DMA == 3u, "OS_RESOURCE_DMA mismatch");

/* === 2. Constant Value Assertions === */

_Static_assert((uint64_t)(DMA_PRIORITY_MEDIUM) == (uint64_t)(0x00010000u), "Constant mismatch: DMA_PRIORITY_MEDIUM");
_Static_assert((uint64_t)(GPIO_PIN_9) == (uint64_t)(0x00000200u), "Constant mismatch: GPIO_PIN_9");
_Static_assert((uint64_t)(LL_AHB1_GRP1_PERIPH_USB2OTGHS) == (uint64_t)(0x08000000u),
               "Constant mismatch: LL_AHB1_GRP1_PERIPH_USB2OTGHS");
_Static_assert((uint64_t)(OS_GPIO_DIR_INPUT) == (uint64_t)(0u), "Constant mismatch: OS_GPIO_DIR_INPUT");
/* (I2C3_BASE / SDMMC2_BASE / USB1_OTG_HS_PERIPH_BASE 已彻底消除!) */

/* File-local array length helper (#undef'd at EOF after Section 10). */
#define OS_ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

/* === 3. DTB Decode Tables === */
/* (OS_FCHK / OS_NOT_FP_OR_BOOL / OS_FK_* / OS_FIELD* 加固宏定义见 §5.2) */

static const os_dtb_field_desc g_os_fields_drv_stm32h7_dma2d_driver[] =
{
  OS_FIELD(stm32h7_dma2d_driver_config_t, instance, UINTPTR),
  OS_FIELD(stm32h7_dma2d_driver_config_t, dma_master_id, U32),
  OS_FIELD(stm32h7_dma2d_driver_config_t, dead_time_cycles, U8)
};

static const os_dtb_field_desc g_os_fields_fam_uart[] =
{
  OS_FIELD_STRUCT(os_uart_family_config_t, initial_line, os_uart_line, g_os_fields_type_os_uart_line),
  OS_FIELD(os_uart_family_config_t, rx_ring, REF_STORAGE),
  OS_FIELD(os_uart_family_config_t, rx_ring_bytes, U32),
  OS_FIELD(os_uart_family_config_t, rx_mode, U32),
  OS_FIELD(os_uart_family_config_t, delimiter, U32),
  OS_FIELD(os_uart_family_config_t, max_packet_bytes, U32),
  OS_FIELD_STRUCT(os_uart_family_config_t, dma, os_family_dma_caps, g_os_fields_type_os_family_dma_caps)
};
/* (OS_FIELD* / OS_FK_* / OS_FCHK / OS_NOT_FP_OR_BOOL 在本节末尾 #undef；OS_ARRAY_LEN 保留至 EOF) */

/* === 6. Memory Windows & Post-Link On-Chip Heap Table === */
...
extern const os_generated_onchip_heap_table g_os_onchip_heaps;
const os_generated_onchip_heap_table g_os_onchip_heaps OS_ONCHIP_HEAPS_ATTR =
{
  .hdr =
  {
    .magic = OS_ONCHIP_HEAP_TABLE_MAGIC,
    .version = OS_ONCHIP_HEAP_TABLE_VERSION,
    .crc32 = 0u,
    .capacity = 8u,
    .count = 0u,
    .reserved = 0u
  },
  .entries = { [0] = { .cpu_base = 0u } }
};

/* === 7. Driver Private Pools, Driver & Provider Registries === */
...
  {
    .compatible = "st,stm32h7-ospi-flash",
    .driver = &stm32h7_ospi_flash_driver,
    .hw_fields = g_os_fields_drv_stm32h7_ospi_flash_driver,
    .hw_field_count = (uint16_t)OS_ARRAY_LEN(g_os_fields_drv_stm32h7_ospi_flash_driver),
    .priv_pool = (uint8_t *)g_os_drv_priv_stm32h7_ospi_flash_driver,
    .priv_pool_cap = 1u,
    .priv_stride = (uint32_t)sizeof(stm32h7_ospi_flash_driver_priv_t)
  },
  {
    .compatible = "typed,usb-cdc-acm",
    .driver = &os_usb_serial_driver,
    .hw_fields = NULL,
    .hw_field_count = 0u,
    .priv_pool = NULL,
    .priv_pool_cap = 0u,
    .priv_stride = 0u
  },
...
static const os_provider_entry g_os_providers[] =
{
  {
    .symbol = "stm32h7_gpio",
    .provider = &stm32h7_gpio.base,
    .cfg_fields = g_os_fields_prov_stm32h7_gpio,
    .cfg_field_count = (uint16_t)OS_ARRAY_LEN(g_os_fields_prov_stm32h7_gpio)
  },
  ...
};

/* === 8. Public Alias Objects & Binding Table === */
...
static os_alias_entry g_os_aliases[] =
{
  { .alias = "debug", .family = OS_FAMILY_UART, .optional = false, .target = NULL },
  { .alias = "display", .family = OS_FAMILY_DISPLAY, .optional = true, .target = NULL }
};

/* === 10. Root Platform Boot Descriptor === */

extern const uint8_t g_os_default_dtb[17656u];

const os_platform_boot_desc g_os_platform_boot_desc =
{
  ...
  .memory_window_count = (uint32_t)OS_ARRAY_LEN(g_os_memory_windows),
  .default_dtb = g_os_default_dtb,
  .default_dtb_size = (uint32_t)sizeof(g_os_default_dtb),
  .expected_fingerprint = OS_FIRMWARE_FINGERPRINT_INIT
};

#undef OS_ARRAY_LEN
```

*(注：§2 中若单条 `_Static_assert` 超过 120 列，如 `LL_AHB1_GRP1_PERIPH_USB2OTGHS`，`ConstantAssertEmitter` 自动在逗号处折行，确保全文件 **0 行 > 120 列**！)*

### 7.2 `default_dtb.c`（新增独立编译单元）

```c
/* Generated by CSConfig. Do not edit. */

#include <stdint.h>

extern const uint8_t g_os_default_dtb[17656u];

_Alignas(8u) const uint8_t g_os_default_dtb[17656u] =
{
  0xd0u, 0x0du, 0xfeu, 0xedu, 0x00u, 0x00u, 0x44u, 0xf8u, 0x00u, 0x00u, 0x00u, 0x38u, 0x00u, 0x00u, 0x3cu, 0x14u,
  ...
  0x6du, 0x61u, 0x78u, 0x5fu, 0x62u, 0x79u, 0x74u, 0x65u, 0x73u, 0x00u
};
```

### 7.3 `derived_constants_check.c`（仅 H723 等含额外衍生常量的工程生成）

```c
/* Generated by CSConfig. Do not edit.
 * Compile-time constant verification for derived board DTBs (zero runtime footprint).
 */

#include <stdint.h>

#include <stm32h7xx_hal.h>
#include <stm32h7xx_ll_bus.h>

_Static_assert((uint64_t)(DMA_REQUEST_SPI4_RX) == (uint64_t)(83u), "Constant mismatch: DMA_REQUEST_SPI4_RX");
_Static_assert((uint64_t)(DMA_REQUEST_SPI4_TX) == (uint64_t)(84u), "Constant mismatch: DMA_REQUEST_SPI4_TX");
_Static_assert((uint64_t)(LL_APB2_GRP1_PERIPH_SPI4) == (uint64_t)(0x00002000u),
               "Constant mismatch: LL_APB2_GRP1_PERIPH_SPI4");
_Static_assert((uint64_t)(RCC_PERIPHCLK_SPI4) == (uint64_t)(0x0000000000002000ULL),
               "Constant mismatch: RCC_PERIPHCLK_SPI4");
_Static_assert((uint64_t)(SPI4_BASE) == (uint64_t)(0x40013400u), "Constant mismatch: SPI4_BASE");
_Static_assert((int64_t)(SPI4_IRQn) == (int64_t)(84), "Constant mismatch: SPI4_IRQn");
```

### 7.4 `firmware_fingerprint.h`（Before vs After）

**Before**（20 行，含未使用 `<stdint.h>`、`__` 保留宏、`,  \` 双空格）：
```c
/* Generated by CSConfig. Do not edit. */
#ifndef __GENERATED_TYPED_FIRMWARE_FINGERPRINT_H
#define __GENERATED_TYPED_FIRMWARE_FINGERPRINT_H

#include <stdint.h>

#ifndef OS_DTB_FORMAT_VERSION
#  define OS_DTB_FORMAT_VERSION 2u
#endif
#define OS_FIRMWARE_FINGERPRINT_BYTES 32u
#define OS_FIRMWARE_FINGERPRINT_HEX "3fb6fef07b8640a3..."
#define OS_FIRMWARE_FINGERPRINT_INIT \
  { \
    0x3fu, 0xb6u, 0xfeu, 0xf0u, 0x7bu, 0x86u, 0x40u, 0xa3u,  \
    ...
```

**After**（18 行，零无用头、ISO C11 合法 guard、单空格 `, \`）：
```c
/* Generated by CSConfig. Do not edit. */
#ifndef GENERATED_TYPED_FIRMWARE_FINGERPRINT_H
#define GENERATED_TYPED_FIRMWARE_FINGERPRINT_H

#ifndef OS_DTB_FORMAT_VERSION
#  define OS_DTB_FORMAT_VERSION 2u
#endif
#define OS_FIRMWARE_FINGERPRINT_BYTES 32u
#define OS_FIRMWARE_FINGERPRINT_HEX "<64-char-v2-sha256>"
#define OS_FIRMWARE_FINGERPRINT_INIT \
  { \
    0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, \
    0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, \
    0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, \
    0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu, 0xXXu \
  }

#endif /* GENERATED_TYPED_FIRMWARE_FINGERPRINT_H */
```

### 7.5 `firmware_layout.ld`（Before vs After）

**Before**（17 行，第 10 行 **277 列**、未守卫 `_eronly`、`=` 未对齐）：
```ld
__os_dtb_start = 0x081e0000;
__os_dtb_size  = 0x00020000;
__os_dtb_end   = 0x08200000;
__os_flash_base = 0x08000000;
__os_flash_end  = 0x08200000;

PROVIDE(__os_firmware_flash_start = __os_flash_base);
PROVIDE(__os_firmware_flash_end   = MAX(_eronly, MAX((DEFINED(_sidata) && DEFINED(_edata) && DEFINED(_sdata)) ? (_sidata + (_edata - _sdata)) : _eronly, (DEFINED(_framfuncs) && DEFINED(_eramfuncs) && DEFINED(_sramfuncs)) ? (_framfuncs + (_eramfuncs - _sramfuncs)) : _eronly)));
```

**After**（31 行、1,709 B，最大 **103 列**、顶层 `=` 第 17 列 / `PROVIDE` `=` 第 35 列对齐、非恒真 `ASSERT`、全 ISA 安全）：
```ld
/* Generated by CSConfig. Do not edit. */

__os_dtb_start  = 0x081e0000;
__os_dtb_size   = 0x00020000;
__os_dtb_end    = 0x08200000;
__os_flash_base = 0x08000000;
__os_flash_end  = 0x08200000;

PROVIDE(__os_firmware_flash_start = __os_flash_base);
PROVIDE(__os_has_ro_end           = DEFINED(_eronly) || DEFINED(_etext) || DEFINED(etext));
PROVIDE(__os_ro_end               = DEFINED(_eronly) ? _eronly :
                                   (DEFINED(_etext) ? _etext :
                                   (DEFINED(etext) ? etext : __os_firmware_flash_start)));
PROVIDE(__os_data_lma_end         = (DEFINED(_sidata) && DEFINED(_edata) && DEFINED(_sdata))
                                  ? (_sidata + (_edata - _sdata)) : __os_ro_end);
PROVIDE(__os_ramfunc_lma_end      = (DEFINED(_framfuncs) && DEFINED(_eramfuncs) && DEFINED(_sramfuncs))
                                  ? (_framfuncs + (_eramfuncs - _sramfuncs)) : __os_ro_end);
PROVIDE(__os_firmware_flash_end   =
  __os_has_ro_end
    ? MAX(__os_ro_end, MAX(__os_data_lma_end, __os_ramfunc_lma_end))
    : __os_firmware_flash_start);

ASSERT(__os_firmware_flash_end > __os_firmware_flash_start,
       "Linker script must define _eronly, _etext, etext, or non-empty __os_firmware_flash_end");
ASSERT(__os_dtb_size > 0, "DTB partition size must be non-zero");
ASSERT(__os_dtb_end > __os_dtb_start, "DTB partition address overflow");
ASSERT(__os_dtb_start >= __os_flash_base, "DTB partition precedes chip flash base");
ASSERT(__os_dtb_end <= __os_flash_end, "DTB partition exceeds chip flash size");
ASSERT(__os_firmware_flash_end <= __os_dtb_start ||
       __os_dtb_end <= __os_firmware_flash_start,
       "Firmware flash image overlaps DTB partition");
```

### 7.6 `hardware.cmake`（Before 35 行 → After 19 行）

**After**（`ics-stm32h743xi`，删 15 个 `NUTTX_HARDWARE_ID_*` 与空 `NUTTX_HARDWARE_BOARD_HEADER`）：
```cmake
# Generated by CSConfig. Do not edit.
set(NUTTX_HARDWARE_BOARD [=[ics-stm32h743xi]=])
set(NUTTX_HARDWARE_PART [=[STM32H743XIH6]=])
set(NUTTX_HARDWARE_NUTTX_PART [=[STM32H743XI]=])
set(NUTTX_HARDWARE_PACKAGE [=[TFBGA240+25]=])
set(NUTTX_HARDWARE_CPU [=[cortex-m7]=])
set(NUTTX_HARDWARE_ARCH [=[arm]=])
set(NUTTX_HARDWARE_ARCH_FAMILY [=[armv7-m]=])
set(NUTTX_HARDWARE_CHIP_ID [=[stm32h7]=])
set(NUTTX_HARDWARE_ISA [=[armv7e-m]=])
set(NUTTX_HARDWARE_CPU_FLAGS [=[-mcpu=cortex-m7 -mthumb]=])
set(NUTTX_HARDWARE_SOC_DEFINES [=[STM32H743xx]=])
set(NUTTX_HARDWARE_LINKER_ENTRY_SYMBOL [=[start]=])
set(NUTTX_HARDWARE_LINKER_SCRIPT [=[native/scripts/flash.ld]=])
set(NUTTX_HARDWARE_FLASH_BYTES [=[2097152]=])
set(NUTTX_HARDWARE_FINGERPRINT [=[<64-char-v2-sha256>]=])
set(NUTTX_HARDWARE_DTB_ADDRESS [=[0x081e0000]=])
set(NUTTX_HARDWARE_DTB_SIZE [=[131072]=])
set(NUTTX_HARDWARE_DERIVED_BOARDS [=[]=])
```

---

## 8. 独立审计发现 100% 闭环追踪矩阵（`78de3f31`: 4/4 P1, 12/12 P2, 8/8 P3）

| # | 级别 | 审计发现摘要（`78de3f31`） | 原文实证位置 | 对应章节 | 处置 | 专项回归测试 / 验证断言 |
| :---: | :---: | :--- | :--- | :---: | :---: | :--- |
| **1** | **P1** | 衍生板 `CIdent` / `#include` 泄露入 `typed_firmware.c` + `BuildFirmwareObjects` 设备列表不一致 | `TypedFirmwareEmitter.cs:26–29, 111–122`; H723 `L128,129,167,205,214` | §4.1–4.3 | 根治 | `TypedFirmwareCompileChecks` 删 `StripCompileTimeChecks`，断言 `mainOnly == withDerived` 逐字节相等 + 编译 `derived_constants_check.c` + 衍生板篡改常量编译失败；`H743SocAndPll3Checks` 共享固定 VCO3 验算 |
| **2** | **P1** | `EmitterHelpers.cs` 2,074 行上帝类（混杂 7 个域） | `EmitterHelpers.cs:1–2074` | §3.4 | 根治 | `EmitterHelpers.cs` 不存在；7 类单文件 ≤ 530 行；全套 28/28 C# 检查通过 |
| **3** | **P1** | `TypedFirmwareEmitter.Emit` 682 行原始 `StringBuilder` 且缺 `InvariantCulture` | `TypedFirmwareEmitter.cs:11–693` | §3.3, §3.6 | 根治 | `CodegenChecks` 在 `fr-FR` / `ar-SA` `CurrentCulture` 下运行 `CSourceWriter` 与 `TypedFirmwareEmitter.Emit`，断言输出与 `InvariantCulture` 逐字节一致 |
| **4** | **P1** | 3× hex 循环（含 1,475 / 2,599 行尾随空白与 `,  \`）、3× `CInt` 范围、2× `IsValidIdentifier` | `CValueEmitter.cs:95–211`; `TypedFirmwareEmitter.cs:641–652`; `FirmwareFingerprintEmitter.cs:436–447`; `PlatformDtbWriter.cs:811–888`; `EmitterHelpers.cs:1083–1135` | §3.2, §3.3 | 根治 | `CodegenChecks` 测 `CValueValidation` + `AppendHexByteRows`；CI 门禁断言全部生成文本文件 `trailing_ws == 0` 且 `",  \\"` 不存在 |
| **5** | **P2** | 10 行/字段 `os_dtb_field_desc` 占 47% 行数 + 内联大数组 `g_os_default_dtb` | H743 `L167–2247, 2910–4388`; H723 `3,408 + 2,604` 行 | §5.1, §5.2 | 根治 | `BootArtifactsChecks` & `TypedFirmwareCompileChecks` 编译链接 `typed_firmware.c` + `default_dtb.c`（`-std=c11 -Wall -Wextra -Werror -Wpedantic`） |
| **6** | **P2** | `ConfigSchema` 虚假外设基址/IRQ 原型常量（`I2C3_BASE`, `SDMMC2_BASE`, `USB1_OTG_HS_PERIPH_BASE`, `SPI4_BASE` 等） | 12 个 `Stm32H7*Node.cs` + `Stm32H7Providers.cs:53–69` | §4.4 | 根治 | H743 `typed_firmware.c` 断言不含 `I2C3_BASE` / `SDMMC2_BASE` / `USB1_OTG_HS_PERIPH_BASE`；H723 不含 `SPI4_BASE` |
| **7** | **P2** | 死参数 `expectedFingerprint` | `TypedFirmwareEmitter.cs:14, 22, 689` | §3.6 | 根治 | 参数删除，新签名 `Emit(HardwareProfile, uint mainDtbSize)` |
| **8** | **P2** | `deviceCapacity > 0 && resourceCapacity == 0` 触发 ISO C11 `[0u]` 零长数组 | `TypedFirmwareEmitter.cs:344–348` | §5.4 | 根治 | `TypedFirmwareCompileChecks` 新增 0-resource 设备板夹具并以 `-Wpedantic -Werror` 编译通过，断言无 `[0u]` |
| **9** | **P2** | `firmware_layout.ld` 277 列超长行 + 未守卫 `_eronly` | `FirmwareLayoutEmitter.cs:89–106`; `firmware_layout.ld:10` | §5.7 | 根治 | `TypedFirmwareCompileChecks` 新增 `_etext`-only、**缺失全部 RO 符号失败**、**仅自定义非空 `__os_firmware_flash_end > __os_firmware_flash_start` 成功**、自定义重叠/空镜像失败及 `!hasFlash` linker 用例；断言最大行宽 ≤ 120 |
| **10** | **P2** | `hardware.cmake` 15 个零消费者 `NUTTX_HARDWARE_ID_*` + `False` 勘误泄露 + 空 `BOARD_HEADER` | `NuttXFirmwareGenerator.cs:95–122`; `hardware.cmake:15,21–35` | §5.8 | 根治 | `test_selected_board.py` 断言无任何 `NUTTX_HARDWARE_ID_*` 与 `NUTTX_HARDWARE_BOARD_HEADER` |
| **11** | **P2** | 4 个软件 USB 类驱动虚拟 `reserved` `hw_config` | `usb_{serial,net,msc,bulk}_storage.h/.c`; `Usb*Family.cs` | §6.2 | 根治 | H743/H723 `typed_firmware.c` 不含 `g_os_fields_drv_os_usb_*`；`board.dtb` 不含 `"reserved"`；4 个 USB C 测试全绿 |
| **12** | **P2** | `FirmwareFingerprintEmitter` `FingerprintCapTag` 遗留、缺失 `AppendU32(count)`、6 个 `*_v1` 标签、`extraFirmwareSymbols` 未排序 | `FirmwareFingerprintEmitter.cs:198–405`; `IFamilyPackage.cs:67` | §6.1 | 根治 | `BootArtifactsChecks` 新增 `extraFirmwareSymbols` 乱序等价 + 容量边界前缀碰撞负例（`["a":1,"b":2]` vs 跨族） |
| **13** | **P2** | 零分节横幅、扁平 `#include` 墙、文件中部 `extern` / `OS_ONCHIP_HEAPS_ATTR`、位置魔数 `.entries` | `TypedFirmwareEmitter.cs:405–419, 491–517`; `IncludeCollector.cs:153–159` | §3.3, §5.3 | 根治 | `TypedFirmwareCompileChecks` 断言 10 个 `/* === N.` 横幅、6 层 include 顺序、0 文件中部 `extern const os_console_transport_ops`、0 `#define OS_ONCHIP_HEAPS_ATTR`、含 `[0] = { .cpu_base = 0u }` |
| **14** | **P2** | `_Generic` 不统一 & 最长 218 列 | `TypedFirmwareEmitter.cs:218–220, 244–248, 800–802`; H723 `L271` | §5.2 | 根治 | Gate 4 负例扩充（标量字段类型篡改 `uint16_t→uint32_t` / `bool→uint8_t` / `uint32_t→float` 编译失败）；全文件 `max_col <= 120` |
| **15** | **P2** | 指纹算 4×、DTB 算 2×、磁盘 3× 重复 `board.dtb` | `PlatformArtifacts.cs:20–95`; `NuttXFirmwareGenerator.cs:23–26,110` | §3.5 | 根治 | `BootArtifactsChecks` 校验 `BuildBundle` 单次路径；`test_workspace.py` / `test_selected_board.py` 断言 `dtb/board.dtb` 不再生成 |
| **16** | **P2** | 隐式排序、`priv_pool` (`uintptr_t`) vs `dev_pool` (`uint8_t *`)、缺 `UnsafeRelaxedJsonEscaping`、`BitConverter` 端序 | `TypedFirmwareEmitter.cs:297–629`; `platform.h:121`; `OnChipHeapSpecEmitter.cs:26`; `NuttXFirmwareGenerator.cs:55,60` | §3.7, §6.3 | 根治 | `OnChipHeapSpecEmitter` 含 `+` 名称测试无 `\u002B`；`test_dtb_robustness` & `test_spi_family` `uint8_t *priv_pool` 通过 ASan |
| **17** | **P3** | `firmware_fingerprint.h` 未使用 `#include <stdint.h>` | `FirmwareFingerprintEmitter.cs:428` | §5.6 | 根治 | `BootArtifactsChecks` 断言 `firmware_fingerprint.h` 不含 `<stdint.h>` 且独立 `-fsyntax-only` 编译通过 |
| **18** | **P3** | `firmware_layout.ld` `=` 列未对齐 | `FirmwareLayoutEmitter.cs:100–111` | §5.7 | 根治 | `BootArtifactsChecks` 断言 5 行顶层赋值 `=` 均位于同一列（col 17） |
| **19** | **P3** | `"HAL constant mismatch"` 误标框架枚举 + 位掩码十进制 | `TypedFirmwareEmitter.cs:148,152`; H743 `L84,90,100,112–128,134` | §5.5 | 根治 | 断言 `"Constant mismatch:"`（0 处 `"HAL constant mismatch:"`）+ `0x00010000u` / `0x00000200u` / `0x08000000u` 十六进制字面量 |
| **20** | **P3** | `_Alignas(8)` 缺 `u` 后缀；`g_os_drv_priv_` 未经 `SanitizeSymbolFragment` | `TypedFirmwareEmitter.cs:351,532,639` | §5.5 | 根治 | 断言 `_Alignas(8u)`（0 处 `_Alignas(8)`）；`CodegenChecks` / `TypedFirmwareCompileChecks` 验证 |
| **21** | **P3** | 空 `CBytes` 输出 `{ .data = 0, .len = 0u }` | `CValueEmitter.cs:220` | §3.3 | 根治 | `CodegenChecks.cs:151` 更新断言 `{ .data = NULL, .len = 0u }` + `IncludeCollector` 自动补 `<stddef.h>` |
| **22** | **P3** | DTB kebab vs snake 双轨 & `totalsize % 4 != 0` | `DtbWriter.cs:146`; H743 `17703%4=3` | §6.4 | 4B 对齐根治 + 双轨文档化 | `HardwareContractsChecks` 断言任意字符串长度 `dtb.Finish().Length % 4 == 0`；H743=`17,656`、H723=`31,096` |
| **23** | **P3** | 双下划线 include guard `__GENERATED_TYPED_*` | `DevicesHeaderEmitter.cs:25`; `FirmwareFingerprintEmitter.cs:426` | §5.6 | 根治 | 断言 `GENERATED_TYPED_DEVICES_H` / `GENERATED_TYPED_FIRMWARE_FINGERPRINT_H` |
| **24** | **P3** | DTB `driver-symbol` / `resource-kind` 与别名双 `.optional` | `PlatformDtbWriter.cs:178,192`; `platform.h:162,169` | §6.4 | 论证保留 | 见 §6.4.C 成本收益与铁律 #6 论证（`dtb_decode.c:2585` 纵深防御 + 12 个公开头稳定契约） |

**闭环统计**：**4 / 4 P1 (100%)、12 / 12 P2 (100%)、8 / 8 P3 (100%)** — 全部 24 项发现零遗漏。

---

## 9. 精确影响面清单（Blast Radius）

- **上游 Apache NuttX 核心（0 行改动）**：`nuttx/sched/`、`nuttx/fs/`、`nuttx/mm/`、`nuttx/net/`、`nuttx/libs/`、`nuttx/arch/`、`nuttx/boards/` 均零修改。
- **C 头文件与运行时（12 文件）**：
  - `nuttx/include/nuttx/typed/driver.h`（+16 行：`OS_DRIVER_DECLARE_NO_CONFIG`、`OS_DRIVER_NO_CONFIG`）
  - `nuttx/include/nuttx/typed/dma.h`（+6 行：`OS_ONCHIP_HEAPS_ATTR`）
  - `nuttx/include/nuttx/typed/platform.h`（1 行：`priv_pool` `uintptr_t` → `uint8_t *`）
  - `nuttx/drivers/typed/platform/dtb_decode.c`（~6 行：`L2608–2639` `uint8_t *priv_pool` 算术与 `NULL` 判空）
  - `nuttx/include/nuttx/typed/backend/usb_{serial,net,msc,bulk}_storage.h`（4 文件：删 `os_usb_*_hw_config`）
  - `nuttx/drivers/typed/usb/usb_{serial,net,msc,bulk}.c`（4 文件：`probe(dev)` + `OS_DRIVER_NO_CONFIG`）
- **CMake 构建胶水（1 文件）**：
  - `nuttx/cmake/nuttx_module_native.cmake`（`L308–350`：接入 `default_dtb.c` 与条件 `derived_constants_check.c`）
- **CSConfig 通用程序集（7 文件 = 增 2 + 改 5）**：
  - `Hardware/CValueValidation.cs` *(增)*、`Hardware/DtbWriter.cs`、`Hardware/PlatformDtbWriter.cs`、`Hardware/PlatformContracts.cs`
  - `Codegen/CSourceWriter.cs` *(增)*、`Codegen/CValueEmitter.cs`、`Codegen/IncludeCollector.cs`
- **CSConfig.NuttX 宿主层**：
  - 删除：`Emitters/EmitterHelpers.cs`（−2,074 LOC）
  - 新增：`Emitters/{DiagnosticFormatter,AliasCollector,FlashLayoutValidator,SchemaExtractor,CValueValidator,StorageLayoutBuilder,ArenaBudgetEstimator}.cs`（7 文件）+ `Emitters/Firmware/{FirmwareEmitContext,NuttXIncludeTiers,ConstantAssertEmitter,DerivedConstantsCheckEmitter,DecodeTableEmitter,StaticPoolEmitter,RegistryTableEmitter,DefaultDtbEmitter}.cs`（8 文件）
  - 修改：`BoardProfiles.cs`、`BoardTreeLoader.cs`、`NuttXFirmwareGenerator.cs`、`PlatformArtifacts.cs`、`Emitters/{DevicesHeaderEmitter,FirmwareFingerprintEmitter,FirmwareLayoutEmitter,NuttXDtbEmitter,OnChipHeapSpecEmitter,TypedFirmwareEmitter}.cs`、`Families/IFamilyPackage.cs`、`Families/FamilyDmaValidation.cs`、18 个 `Families/**/*Family.cs`（删 `FingerprintCapTag`；9 个同步 `StorageLayoutBuilder.AppendMergedNamedDomainPools`；4 个 USB 删 `DriverConfig*`）、`Families/Usb/UsbCompositeCompiler.cs`（`DiagnosticFormatter.NormalizeSourceRef`）
- **SoC Host（16 文件，均在 `modules/ST/soc/stm32/h7/host/`）**：
  - `Stm32H7Chip.cs`、`Stm32H7ClockPlan.Host.cs` *(Stage 1 命名)*、`Stm32H7Providers.cs`、13 个 `Stm32H7{Adc,Dma2d,Eth,Fdcan,FmcSdram,I2c,Ltdc,OspiFlash,Sdmmc,Spi,Tim,Uart,UsbDev}Node.cs`（§4.4 `ConfigSchema` 净化 12 文件 + §5.5 `Hex32`/`Hex64` 位掩码含 `FmcSdram`）
- **受影响测试文件**：
  - **Host C 测试**：`test_console_transport.c`、`test_usb_net_ncm.c:368, 452`（删 `g_usb_net_hw_cfg` 且 `g_devs[1].hw_config = NULL;`）、`test_usb_serial_bulk.c`（`OS_DRIVER_NO_CONFIG`）；`test_dtb_robustness.c`、`test_spi_family.c`（`(uint8_t *)priv_pool`）；可选 14 个 `test_*` 将位置 `os_driver_entry` 的第 5 项 `0u` → `NULL`。
  - **C# 测试**：
    - `TypedFirmwareEmitter.Emit` 新签名 `(profile, (uint)dtb.Length)` 调用点：`BdmaMemoryChecks.cs`、`BlockFamilyChecks.cs`、`BoardProfileChecks.cs`、`BootArtifactsChecks.cs`、`DriverInclusionChecks.cs`、`GpioFamilyChecks.cs`、`H723FmcSdramChecks.cs`、`H723UsbChecks.cs`、`I2cFamilyChecks.cs`、`PwmFamilyChecks.cs`、`UsbCompilerChecks.cs`（共 11 文件）。
    - 生成物文件列表 / 文本 / 链接断言同步：
      - `BlockFamilyChecks.cs:1134–1137`（`"Constant mismatch:"`）与 **`BlockFamilyChecks.cs:1980–1991`**（Clang 编译链接 `fwCPath` 时一并传入 `default_dtb.c`！）；
      - **`UsbCompilerChecks.cs:76`**（删除文件中部 `extern const os_console_transport_ops g_os_usb_serial_console_ops;` 断言）；
      - `BootArtifactsChecks.cs`（加 `default_dtb.c`、`derived_constants_check.c`、`31_096 B`、`(uint8_t *)` `priv_pool`；**`L133–136`** 将 `SPI4_BASE` / `RCC_PERIPHCLK_SPI4` / `DMA_REQUEST_SPI4_RX` / `SPI4_IRQn` 断言从 `typed_firmware.c` 迁至 `derived_constants_check.c`！）；
      - `TypedFirmwareCompileChecks.cs`（删 `StripCompileTimeChecks`、编译 `default_dtb.c` & `derived_constants_check.c`、`OS_FIELD(...)`、`"Constant mismatch:"`、补齐缺失 RO 符号失败与仅自定义 `__os_firmware_flash_end` 成功 linker 测试）；
      - `BoardProfileChecks.cs:58, 633`（`BoardHeaderFile` 删除 & `MAX(_etext,` → `DEFINED(_etext)`）、`CodegenChecks.cs:151`（`NULL`）、`DriverInclusionChecks.cs:159–160`（`(uint8_t *)` / `NULL`）、`Gfx2dFamilyChecks.cs:20`（删 `FingerprintCapTag`）、`H723MultiGraphChecks.cs:119`、`HardwareContractsChecks.cs:141`（`defaultChip.LinkerFlashEndSymbol is null` + 4B 对齐断言）、`H743SocAndPll3Checks.cs`（验证 15a/15b/15d 保持全绿）。
  - **Python 测试**：`test_selected_board.py`（加 `default_dtb.c` / 条件 `derived_constants_check.c`、删 `BOARD_HEADER` 断言、加 `NUTTX_HARDWARE_ID_*` 缺失断言）、`test_workspace.py`（同上 + 断言 `dtb/board.dtb` 不存在）。
  - **自动生成文档同步**：运行 `python -B nuttx/tools/generate_typed_api_index.py` 重新生成 `nuttx/Documentation/design/typed-driver-framework/API-INDEX.md`（清理已删除 `os_usb_*_hw_config` 的 12 处引用）。
  - *(注：0 个树外原生 C 驱动改动，0 个 WPF 源码改动，0 个板级 `board.cs` 改动！)*

---

## 10. 不相交并行实施工作包（`EMIT-WP1..6`）与完整验证协议

### 10.1 并行工作包与文件所有权（Disjoint Ownership）

```mermaid
flowchart LR
  WP1["EMIT-WP1<br/>Hardware + Codegen 通用基元"]
  WP2["EMIT-WP2<br/>C 运行时 + USB 无配置驱动 + CMake"]
  WP3["EMIT-WP3<br/>ST H7 ConfigSchema 净化 + Hex 位掩码 + I39 时钟"]
  WP4["EMIT-WP4<br/>EmitterHelpers 7 拆 + 指纹 v2 + Family 清理"]
  WP5["EMIT-WP5<br/>TypedFirmwareEmitter 拆解 + ArtifactBundle + 其余 Emitters"]
  WP6["EMIT-WP6<br/>测试迁移 + 全量门禁 + Gate B 复审"]

  WP1 --> WP4 --> WP5 --> WP6
  WP2 --> WP6
  WP3 --> WP5
```

*`EMIT-WP1`、`EMIT-WP2`、`EMIT-WP3` 文件集合 **100% 不相交**，可由 3 个并行 subagent 同时施工！*

| 工作包 | 独占修改文件范围 | 核心交付 | 完成自检 |
| :--- | :--- | :--- | :--- |
| **EMIT-WP1** *(可并行)* | `Hardware/{CValueValidation,DtbWriter,PlatformDtbWriter}.cs`, `Codegen/{CSourceWriter,CValueEmitter,IncludeCollector}.cs` | 单源 `CValueValidation`、`CSourceWriter` (`InvariantCulture` + 延迟缩进)、统一 `AppendHexByteRows`、空 `CBytes→NULL`、`IncludeCollector` 分层、`DtbWriter` 4B 对齐、`PlatformDtbWriter.cs:135` `/memory-windows` 排序同步 | `dotnet build CSConfig.Codegen` 0 警告；`check_architecture_boundaries.py` 0 违规 |
| **EMIT-WP2** *(可并行)* | `nuttx/include/nuttx/typed/{driver,dma,platform}.h`, `backend/usb_*_storage.h`, `nuttx/drivers/typed/platform/dtb_decode.c`, `usb/usb_*.c`, `nuttx/drivers/typed/tests/*.c`, `nuttx/cmake/nuttx_module_native.cmake`, `API-INDEX.md` | `OS_DRIVER_NO_CONFIG` + 删 4 个 USB `reserved` 结构体（含 `usb_net.c:1584` & `test_usb_net_ncm.c:368,452`）；`OS_ONCHIP_HEAPS_ATTR` 迁入 `dma.h`（含非 GNU 空 `#else`）；`priv_pool` 改 `uint8_t *` + `dtb_decode.c:2637` 回绕守卫；CMake `file(GLOB ... CONFIGURE_DEPENDS)` 接 `default_dtb.c` + 条件 `derived_constants_check.c`；重建 `API-INDEX.md` | 26/26 Host Clang ASan C 测试全绿 (`-j 1`)；`generate_typed_api_index.py` 无残留 |
| **EMIT-WP3** *(可并行)* | `modules/ST/soc/stm32/h7/host/{Stm32H7Chip,Stm32H7ClockPlan.Host,Stm32H7Providers,Stm32H7*Node}.cs`, `Hardware/PlatformContracts.cs` *(`LinkerFlashEndSymbol => null` + `ValidateDerivedDevices`)* | 全仓 `ConfigSchema` 虚假 `CIdent` → `new CInt(0, ...)`；位掩码改 `Hex32`/`Hex64`；删 `Stm32H7Chip.cs:58` 冗余覆写；`ValidateDerivedDevices` 固定 `VCO3` + `PLL3Q`/手动 `Pll3R` 同分频校验 + `IStm32H7ClockConsumer` 回调 | `dotnet build` + H743 `WKS70` + `480x272` 共享 `665.625 MHz` VCO3 + 15a/15b/15d 绿 |
| **EMIT-WP4** *(依赖 WP1)* | 删 `EmitterHelpers.cs`；增 7 个拆分类；`BoardProfiles.cs`, `BoardTreeLoader.cs`, `Families/**/*.cs`, `Emitters/FirmwareFingerprintEmitter.cs` | 7 类无环拆解（0 转发壳）；删 `FingerprintCapTag` 18 处 + v2 统一帧 + 修复 `AppendU32(count)` + `extraFirmwareSymbols` 排序；4 USB 族 `CNull.Value`；缓存键 `v3→v4`；`BinaryPrimitives`；删 `BoardHeaderFile` | `CSConfig.NuttX` 编译 0 警告 |
| **EMIT-WP5** *(依赖 WP3, WP4)* | `Emitters/{TypedFirmwareEmitter,DevicesHeaderEmitter,FirmwareLayoutEmitter,NuttXDtbEmitter,OnChipHeapSpecEmitter}.cs`, `Emitters/Firmware/*.cs`, `PlatformArtifacts.cs`, `NuttXFirmwareGenerator.cs` | 协调器 + 8 个 `Firmware/` 类（4 节子发射器 + 2 独立发射器 + 2 辅助类）；`default_dtb.c`；`derived_constants_check.c`；`OS_ARRAY_LEN`（EOF `#undef`）+ 加固 `OS_FIELD*`/`OS_FK_*`；10 横幅 + 6 层 `#include` + 前置 `extern g_os_onchip_heaps` + 多行 `g_os_providers[]`；`g_os_resource_pool` 守卫；`firmware_layout.ld` 非恒真 `ASSERT` + `!hasFlash` + 折行对齐；`hardware.cmake` 瘦身；`FirmwareArtifactBundle` `sealed class` + 删 `dtb/board.{dtb,hex}` | `CSConfig.Cli` + `CSConfig.Wpf` 构建 0 警告 |
| **EMIT-WP6** *(依赖 WP2, WP5)* | `nuttx/tools/CSConfig/Tests/*.{cs,py}`, `modules/ST/soc/stm32/h7/host/tools/H743SocAndPll3Checks.cs`, `v2-requirements.md` §5.5 小节同步（补充 `default_dtb.c`）, `API-INDEX.md` 复核 | 迁移测试断言（含 `BlockFamilyChecks.cs:1980–1991` 链接 `default_dtb.c`、`UsbCompilerChecks.cs:76`、`BootArtifactsChecks.cs:133–136`、`HardwareContractsChecks.cs:141`）+ 补齐 §8 专项回归用例（含缺失 RO 符号失败与自定义 `__os_firmware_flash_end` 成功 linker 测试）；执行 §10.2 全量门禁矩阵（含 `generate_typed_api_index.py`）；派独立设计评审委员会执行 **Gate B** 复审 | 全部门禁 100% PASS + Gate B ≥ 9.5/10 `APPROVE` |

### 10.2 完整验证门禁协议

| # | 门禁类别 | 精确命令 / 范围 | 硬性合格标准 |
| :---: | :--- | :--- | :--- |
| **1** | **三目标干净构建** | 分别执行 `ics-stm32h723zg` (`build`)、`ics-stm32h743xi` (`build-h743`)、`sim` (`build-sim`) 完整配置与 `cmake --build <dir>`（含 `dtb` 与 `patch_onchip_heaps.py`） | 3/3 编译链接零警告零错误；`typed_firmware.c`、`default_dtb.c`、`(H723) derived_constants_check.c` 均 `-Wall -Wextra -Werror` 通过；`derived_constants_check.o` `.text/.rodata/.data/.bss == 0` |
| **2** | **Host Clang ASan C 单测** | `ctest --test-dir <host-test-build> --output-on-failure -j 1` | **26 / 26 PASS**，0 ASan/UBSan 报告 |
| **3** | **Python 单元测试** | 运行全部 11 套 Python 测试：`AuthorCompiler/test_author_compiler.py`、`Config/Examples/Sum/test_sum.py`、`Convert/test_{convert,product_sync}.py`、`Tests/test_{module_catalog,patch_onchip_heaps,project_init,selected_board,workspace}.py`、`modules/ST/.../test_selected_parts.py`、`modules/ST/.../checks_h723_parts.py` | **11 / 11 PASS** |
| **4** | **C# / WPF 检查套件** | 运行全部 28 套：24 个 `nuttx/tools/CSConfig/Tests/*Checks.cs` + `Config/Tests/CycleChecks.cs` + `H743SocAndPll3Checks.cs` + `Tests/NuttXWpfChecks` + `Wpf/Tests/HostChecks` | **28 / 28 PASS**，0 warnings |
| **5** | **架构边界与依赖守卫** | `python -B nuttx/tools/CSConfig/Tests/check_architecture_boundaries.py` | **0 violations**（源码 + PE `#Strings`/`#US`/`#Blob` + `AssemblyRef`） |
| **6** | **文档符号一致性** | `python -B nuttx/tools/check_typed_doc_symbols.py` | exit 0 (`OK: Verified ...`) |
| **7** | **生成产物洁癖硬断言** | 对 `build-h743/` 与 `build/` 下全部生成文本文件（`typed_firmware.c`, `default_dtb.c`, `derived_constants_check.c`, `devices.h`, `firmware_fingerprint.h`, `firmware_layout.ld`, `firmware_memory.ld`, `onchip_heap_spec.json`, `hardware.cmake`）运行 Python 扫描 | `CRLF == 0`；**`trailing_ws == 0`**；**`lines_gt_120 == 0`**；`parent_rel_includes == 0`；`bare_void_ptr == 0`；`",  \\" == 0`；`"HAL constant mismatch:" == 0`；`"[0u]" == 0`；`"_Alignas(8)" == 0`；`NUTTX_HARDWARE_ID_* == 0`；`dtb/board.dtb` 不存在；H743 `board.dtb == 17,656 B`、H723 `board.dtb == 31,096 B`、H723-B `== 8,044 B` 且全部 `totalsize % 4 == 0` |
| **8** | **I39 逐字节不变性与区域性无关** | 验证 `Emit(H723_main_only) == Emit(H723_with_board_b)`（无 `StripCompileTimeChecks`），以及 `fr-FR` `CurrentCulture` 下输出 SHA-256 与 `InvariantCulture` 100% 相同 | 0 byte diff |
| **9** | **Gate B 独立美学复审** | 派出独立设计评审委员会复审落地源码与真实 H743/H723 生成产物（参照 `78de3f31` 同等标尺） | **0 P0、0 P1、综合 ≥ 9.5 / 10 `APPROVE`** |
