# DeviceTree C# DSL v3 架构设计规格（Pure Declarative Graph + Algebraic Types）

> **文档修订**：**v3（Gate A Round 3）** — 已 100% 闭环 Round 1（40/40）与 Round 2 双独立宏观资深架构师评审全部缺陷（`0 P0 / 0 P1` 残留），并完整合入 `USER-1` 与 `USER-2`。
> **文档定位**：可执行 C# 设备树（支柱二）v3 声明式 DSL 的权威第一性原理设计规格。
> **状态**：Proposed v3 — 提交 **Gate A Round 3** 复审（硬门禁：0 P0/P1 且双评审均 ≥ 9.5 / 10）批准后进入实施。
> **规范基线**：
> 1. [产品与系统架构总纲（PRODUCT-ARCHITECTURE.md）](../PRODUCT-ARCHITECTURE.md)
> 2. [v2 重构需求规格（v2-requirements.md）](../v2-requirements.md)（DEC-6/7/8/12/14、规则 B1–B6、§5.0–5.6、Gate 1–8）
> 3. [NuttX 设备树与驱动开发约定（nuttx/AGENTS.md）](../../../../AGENTS.md)
> **工程铁律**：**零向后兼容，先删除（Delete First）**；零 C/H 固件源码改动；零上游 NuttX 改动；零 WPF 改动；**`*.dtb`、`devices.h`、`firmware_fingerprint.h` 与 `typed_firmware.c` 100% 逐字节等价**。
> **编译器与运行期实证**：本文档全部核心 C# 14 契约已使用工作区同款 **.NET SDK `10.0.301`**（`TargetFramework = net10.0`、`LangVersion = preview`、`Nullable = enable`、`TreatWarningsAsErrors = true`）在独立 scratch 工程中实测**编译通过（0 warnings, 0 errors）并运行断言通过**（含 `GpioMode.Input(..., irq: new())` 非空 `DebounceMs == 0` 与 `irq: new(20)` 非空 `DebounceMs == 20` 实测）。

---

## 0. Gate A Round 1 评审闭环矩阵（Closure Matrix）

Round 1 评审基线：Senior Architect #1（`1d6bf20a`）`8.8/10`（0 P0, 3 P1, 7 P2, 6 P3）；Senior Architect #2（`7c238383`）`7.3/10`（4 P0, 6 P1, 6 P2, 6 P3）；叠加用户批准的两项正交增强（`USER-1`、`USER-2`）。**每一项均已 100% 闭环**：

| ID | 级别 | 关联项 | 问题 / 需求摘要 | v2 落点 | 具体解决方案 |
|---|---|---|---|---|---|
| **USER-1** | 增强 | — | 从纯硬件 `Sdmmc`/`BlockNodeBase` 剥离 OS `vfsPath` 桥接 | §1.1, §3.1, §4.5, §5.2–5.3, §8, §9.2, §10 | `CSConfig.Hardware` 仅增 3 行 OS 中立 `IChosenPolicy` + `Chosen.Policies`；`CSConfig.NuttX.Families` 定义 `BlockVfsBridge` 与 `PosixVfs.Block(target, path?)`（支持设备名或别名，默认 `"/dev/" + dev.Name`）；`BlockFamily.CompilePlatformDevices` 校验并降级写入 `internal CompiledVfsPath`，未桥接即纯裸 `/dev/typed/<name>`；DTB `/chosen` 与 `family-config/vfs_path` 逐字节不变 |
| **USER-2** | 增强 | `A1-P2-5` | `UsbNet`/`UsbMsc`/`Eth` 极简化 + 清除框架层客户硬编码 | §1.1, §4.12, §5.4, §8.3–8.4, §9.2 | `UsbMscFamily.cs:28–29,521–522` `"ICS     "`→`"NuttX   "`（8 B）、`"SD Card Reader  "`→`"Mass Storage    "`（16 B）；`UsbNetFamily.cs:534` MAC→`"02:00:00:00:00:01"`（对齐 schema L36），`NetifPrefix = "usb"`；`Eth` 维持极简默认；ICS `board.cs` 显式写客户字串，指纹与 DTB 0 字节差异 |
| **A2-P0-1** | **P0** | `A1-P3-4` | `CanBitRate.ClassicRate`/`FdRate` 5× `CS0534` + `CS0108` | §2.2 (T12), §4.8, §8.4 | 基类 `private CanBitRate(...)` 承接全部非抽象只读属性，消除位置 record 非覆写错误；并拆为 `Classic(bps)`、`Fd(nominalBps)`、`FdBrs(nominalBps, dataBps)` |
| **A2-P0-2** | **P0** | — | `UsbDev.Phy` 与 `abstract UsbDevNodeBase.Phy` 冲突（`CS0102`/`CS0534`） | §2.2 (T12), §5.2, §5.3 | 基类改名 `public abstract UsbPhyKind PhyKind { get; }` + 显式接口 `UsbPhyKind IUsbDeviceNode.Phy => PhyKind;`；`UsbDev` 暴露 `required UsbPhy Phy` |
| **A2-P0-3** | **P0** | `A1-P1-3` | `DeviceNode.Parent`（`CS0546`/`CS8856`/`CS1715`/`CS0102`）& `BounceSectors` | §2.2 (T11), §3.2, §4.5, §5.2–5.4 | `DeviceNode` 改为 `protected virtual IDeviceNode? ParentNode => null;` + 显式 `IDeviceNode.Parent => ParentNode;`（根节点隐藏 `Parent`）；`BlockNodeBase.BounceSectors` 改 `uint?` + 懒计算 `EffectiveBounceSectors` |
| **A2-P0-4** | **P0** | `A1-P1-2` | `UsbDev.Ep0BufBytes` 默认值误写 `64`（活代码 `256`） | §5.3 (#18), §9.2 | 修正为 `UsbDevFamily.DefaultEp0BufBytes`（`256u`），锁定 `ep0_buf_bytes` 与存储池逐字节一致 |
| **A1-P1-1** | **P1** | `A2-P1-3` | 遗漏 `BoardProfiles.cs:1748–1812` 衍生板 Rule B4 校验 + `Aliases` 缺口 | §6.2–6.3, §10.2 | `BoardProfiles.cs:1748–1812` 单点消费 `EmitterHelpers.CollectFirmwareAliases(mainPlatform)`；删除 `EmitterHelpers.cs:270–278,285–286` 旧重叠合并；拒主板 `AliasOptionality.Unspecified`；`Pairs` 遍历原始 `entries`；构造 null 守卫；`BoardProfiles.cs:247` 复用不可变 `rawAliases`；`BoardContracts.cs:62` 用 `Aliases.Empty` |
| **A1-P1-2** | **P1** | `A2-P0-4` | `UsbDev.Ep0BufBytes` 默认值错误 | §5.3 (#18), §9.2 | 同 `A2-P0-4`（`256u`） |
| **A1-P1-3** | **P1** | `A2-P0-3` | `DeviceNode.Parent` 只读 `virtual` 冲突 | §2.2 (T11), §3.2 | 同 `A2-P0-3`（`protected ParentNode` + 显式 `IDeviceNode.Parent`） |
| **A2-P1-1** | **P1** | — | `PlatformGraphBinder` 环透传破坏 `IBindableDeviceNode` 环并误报缺失父节点 | §3.4 | Kahn 剩余 `inDegree > 0`：(a) 无 `IBindableDeviceNode` 则原样不克隆透传给 `OrderDevices`；(b) 含任一 `IBindableDeviceNode` 则直接报 `OSCFG_TOPOLOGY: Cyclic device dependency detected involving: {sortedNames}.` 并中止于 Pass 2 之前 |
| **A2-P1-2** | **P1** | `A1-P2-6` | 外部缺失 `Parent`/`Trigger.Tim` 及孤儿子节点在 Pass 2 抛未捕获异常 | §3.4, §4.4–4.6 | `Resolve<T>` 缺席时原样返回不抛；`Bind()` 校验必需父节点与类型并在出错时中止于 B3/B4 之前；`Resources`/`Storage`/`HwConfig`/`FamilyConfig`/`MemoryWindows` 全面守卫 `IsBound`/`Parent is null`/`Pin is null` |
| **A2-P1-3** | **P1** | `A1-P1-1` | `HardwareProfile.From` 衍生板别名校验与调用点更新 | §6.2–6.3 | 同 `A1-P1-1` |
| **A2-P1-4** | **P1** | `A1-P3-1` | 合成 `ToString()` 崩溃/栈溢出 & 合成 `GetHashCode()` 散列可变缓存字段 | §2.2 (T2), §3.2, §5.2–5.3, §10.2 | `DeviceNode` 增加 `public sealed override string ToString() => $"{GetType().Name}({Name})";`；强制**全部 14 个 `*NodeBase` 与全部 24 个具体记录**覆写 `GetHashCode() => RuntimeHelpers.GetHashCode(this);` + `HardwareContractsChecks.cs` 反射不变量测试 |
| **A2-P1-5** | **P1** | `A2-P2-1` | 手写 `record` 拷贝构造缺 `[SetsRequiredMembers]` 报 `CS9035` | §2.2 (T3, T12), §3.2, §3.5 | 采用 **`(Owner, ...)` 自标记元组**（`Fdcan`、`Ltdc`、`lastValidatedStorage`）+ `Bind()` 清零：**零手写拷贝构造、零 `CS9035`、零漏拷字段风险**；同时在 T12 注明若未来手写拷贝构造须标 `[SetsRequiredMembers]` |
| **A2-P1-6** | **P1** | — | 可空 `Uart.KernelSource?` 静默触发 C# lifted `!=` 误报时钟冲突 | §2.2 (T13), §4.10 | `Stm32H7ClockPlan.Host.cs`（`ResolveEffectiveMuxes`）及所有 UART 校验/Early-UART 辅助强制读取 `uart.EffectiveKernelSource` |
| **A1-P2-1** | P2 | `A2-P3-6` | `GpioMode`/`GpioIrq` 混入 STM32 `PinSpeed` 与 NVIC `Priority = 10` | §4.7, §5.3 (#16), §8.4 | 将中立 `GpioMode` 与 `GpioIrq(uint DebounceMs = 0)` 迁入 `CSConfig.NuttX.Families`（`GpioFamily.cs`）；`Speed` 与 `byte? IrqPriority`（默认 `10`，非中断模式禁设）留在 ST `Gpio` |
| **A1-P2-2** | P2 | — | `I2c` 缺 `II2cDeviceNode` 与 `Devices = []` 与 `Spi` 不对称 | §5.2, §5.3 (#3) | `I2cFamily.cs` 新增 `public interface II2cDeviceNode : IDeviceNode`；ST `I2c` 新增 `Devices = []` + `IHasChildDevices` |
| **A1-P2-3** | P2 | — | `IoMode.cs` 顶层暴露 3 个哨兵 token & `Io.Dma(rx, tx)` 反序隐患 | §4.1, §7 | 3 个哨兵嵌套进 `Io` 并标 `[EditorBrowsable(Never)]`（顶层仅 6 类型）；约定双参 `Io.Dma` 使用命名参数 `rx:`/`tx:`（同步修 §7 ESP32-P4 示例）；注明 `Io.Poll`/`Irq` 属性与 `Io.Dma()` 方法差异 |
| **A1-P2-4** | P2 | — | `SerialNorSpec` 命名过宽 | §4.11, §5.3 (#7), §5.5 | 重命名为 **`QuadNorSpec`**，为未来 `OctalNorSpec`/`SerialNandSpec` 留出正交空间 |
| **A1-P2-5** | P2 | `USER-2` | `board.cs` 隐式依赖框架客户默认值 `"ICS     "` | §4.12, §5.4, §8.4 | 同 `USER-2` |
| **A1-P2-6** | P2 | `A2-P1-2` | 孤儿子节点与 `default(PinSignal)` Pass 2 NRE | §3.4, §4.2 | 同 `A2-P1-2` |
| **A1-P2-7** | P2 | `A2-P2-2` | `EnsureSnapshot()` 缺重名/`null`/环守卫 & 2 处绕过快照 | §3.3 | `EnsureSnapshot()` 完整实现：`TryAdd` + `Ambiguous` 集、`visited` 环守卫、全 `null` 守卫；修 `DerivedBoard<TBase>.Devices`（`BoardContracts.cs:173`）与 `ResolveMainSourceFile`（`BoardProfiles.cs:2268`） |
| **A2-P2-1** | P2 | `A2-P1-5` | `lastValidatedStorage` 在同规格跨 DMA 主控 `with` 拷贝后误命中 | §3.2 | `(DeviceNode Owner, StorageRequest Request)?` 自标记 + `Bind()` 清零 |
| **A2-P2-2** | P2 | `A1-P2-7` | `EnsureSnapshot()` 健壮性与 2 处绕过 | §3.3 | 同 `A1-P2-7` |
| **A2-P2-3** | P2 | — | `Bind()` 返回序（`IMemoryWindowContributor`）、`RemapOnly` 规格 & Pass 1 全子情形 | §3.4, §9.2 | 强制 `Bind()` 按 `orderedOrig`（Pass 1 DFS 前序）返回；给出完整 `PlatformCompileContext.RecordReplacement` + `RemapOnly`（含 `IsRemapOnly`、传递拓扑、跳过未受影响节点）；列全 4 种重复实例子情形 |
| **A2-P2-4** | P2 | `A1-P1-1` | `Aliases` null 守卫、`ToBindings()` 清 `Source`、枚举器 | §6.2–6.3 | 构造 null 守卫、`ToBindings()` 置 `Source = null`、列出 `GetEnumerator()`/`IEnumerable.GetEnumerator()`、`CollectFirmwareAliases` 遍历原始 `entries` |
| **A2-P2-5** | P2 | — | 遗漏 31 个 `*NodeBase` 测试桩、`test_selected_board.py` 行与文档符号检查 | §2.2 (T1), §5.2, §10.1–10.2 | 补全 8 文件 **31 个**真实 `*NodeBase` 测试桩（`CS8865`）+ 默认 `virtual Bind()`；补全 `test_selected_board.py` `L229`/`L320–322`/`L336–337`；补全 `ARCHITECTURE-OVERVIEW.md:14,34` 与 `ADR-005:20,37` |
| **A2-P2-6** | P2 | — | 构造赋值属性 `{ get; init; }`、非法引脚列表守卫 & `DeclaredReferences` 过滤 `null` | §3.2, §4.4–4.6, §5.2–5.3 | 强制构造赋值属性 `{ get; init; }`；守卫空/非法引脚数；`DisplayNodeBase`/`AdcStream`/`Yt8512h` 的 `DeclaredReferences` 过滤 `null` |
| **A1-P3-1** | P3 | `A2-P1-4` | 可变字段 `GetHashCode` 与环 `ToString` | §3.2 | 同 `A2-P1-4` |
| **A1-P3-2** | P3 | — | `ResetGpio` vs `ResetPin`、`TxIo` 取舍、`AdcStream` 默认、`Support(uint)`、`BounceSectors` | §4.5, §5.2–5.3, §5.5 | 统一 `ResetPin`（DTB 字段名保持 `reset_gpio_dev`）；说明 `TxIo`/`RxIo` 取舍；对齐 `AdcStream` 默认 `Resolution = Bits12`/`Vref = External(3300)`；全仓 11 处 `Support(int)` 统一为 `uint maxDevices = 1`；懒 `EffectiveBounceSectors` |
| **A1-P3-3** | P3 | — | After 单板残留 5 处默认值冗余 | §8.4–8.5 | 删除 H723 `adc3`/`adc1_wave` 冗余 `Vref`、`gpio_in0` 改 `irq: new()`、删除 `board_b` 两处 `MaxHz = 20_000_000` 及冗余 `override Chosen` |
| **A1-P3-4** | P3 | `A2-P0-1` | `CanBitRate.Fd` 允许 `(dataBps: 2M, brs: false)` | §4.8 | 拆为 `Classic` / `Fd` / `FdBrs`，删除 `bool? brs` |
| **A1-P3-5** | P3 | — | `Tim.Validate()` `TrgoUpdate` 一致性 & `AdcChannelSpec` 私有构造 | §4.9, §5.3 (#9) | `Tim.Bind()` 记录 `hadNestedChannels`，`Tim.Validate()` 拦截 `TrgoUpdate` 配通道/可变周期/失配 `PeriodNs`；`AdcChannelSpec` 构造改 `private` |
| **A1-P3-6** | P3 | — | 消除文件名未决问号 + `v2-requirements.md:204` Rule B4 同步 | §5.3, §10.1–10.2 | 锁定 1:1 重命名映射表（删 `?`）；`DSL-WP4` 显式同步 `v2-requirements.md:182,187,204` |
| **A2-P3-1** | P3 | — | `ReferenceEqualityComparer` 计数 `13` → `12` | §2.2 (T2), §3.2 | 修正为 `12`（4 + 4 + 1 + 3） |
| **A2-P3-2** | P3 | — | 区分 `CS8864` 与 `CS8865` | §2.2 (T1), §5.2 | 显式标注 `CS8864`（`record : class`）与 `CS8865`（`class : record`） |
| **A2-P3-3** | P3 | — | 具体节点数 `17/23` → `18/24` | §1.2, §5, §5.3 | 修正为 **18 个 ST H7 具体记录（`FmcSdram` + `FmcSdramSecondary`）/ 共 24 个具体记录** |
| **A2-P3-4** | P3 | — | 代码片段补齐 `using` 指令 | §3.2, §4.1, §6.2 | 补齐 `System.Runtime.CompilerServices`、`System.Diagnostics.CodeAnalysis`、`System.Collections`、`System.ComponentModel` |
| **A2-P3-5** | P3 | — | `AdcChannelSpec.Internal` 标注为新增 | §4.9 | 显式标为新增方法（`AdcStream.Validate` L1268 已拒绝内部通道） |
| **A2-P3-6** | P3 | `A1-P2-1` | `default(GpioIrq)` `Priority = 0` 陷阱 | §4.7 | 随 `Priority` 迁出且 `GpioIrq` 改为 `sealed record` 引用类型（见 `R2-P0-1`）彻底消除 |

### 0.2 Gate A Round 2 → v3 Delta 闭环表

Round 2 评审基线（Round 1 全部缺陷已 100% 闭环）：Senior Architect #1（`1d6bf20a`）`9.4/10`（0 P0, 2 P1, 2 P2, 2 P3）；Senior Architect #2（`7c238383`）`8.8/10`（1 P0, 1 P1, 4 P2, 4 P3）。以下全部增量缺陷已在 **v3** 精准闭环：

| ID（#2 / #1） | 级别 | 问题摘要 | v3 落点 | 具体修复 |
|---|---|---|---|---|
| **A2 `R2-P0-1` / A1 `R2-P1-1`** | **P0 / P1** | `readonly record struct GpioIrq` 令 `GpioIrq?` 上的 `irq: new()` 按 ECMA-334 §12.8.17.2.4 静默求值为 `null`（关断 `gpio_in0` EXTI11 & 破坏 H723 DTB SHA-256），且 `irq: new(20)` 报 `CS1503` | §2.2 (T14), §4.7 | 改为 **`public sealed record GpioIrq(uint DebounceMs = 0);`**（引用类型）：`irq: new()` 分配非空 `GpioIrq(0)`、`irq: new(20)` 分配非空 `GpioIrq(20)`、省略/`null` 关闭中断；增补 **T14** 并经 .NET 10 scratch 运行期断言实证 |
| **A2 `R2-P1-1` / A1 `R2-P1-2`** | **P1** | `BlockFamily.CompilePlatformDevices` 直接向跨板共享 `ValidationContext`（`BoardProfiles.cs:1348–1354,1585–1590`）写 `vfs-path` `Claim`，导致 `ics-stm32h723zg-b` 跨板误报冲突 | §3.4, §4.5 (#8), §10.2 | 抽 `internal static void ValidateVfsPath(string? vfsPath, string deviceName, SourceRef source, ValidationContext ctx)`；`BlockFamily.CompilePlatformDevices` 内创建**每板局部 `var boardVfsCtx = new ValidationContext();`**，仅转发 `boardVfsCtx.Diagnostics` 回外层 `ctx`（对齐 `UsbCompositeCompiler.cs:102,145–151`） |
| **A2 `R2-P2-1` / A1 `R2-P2-1`** | P2 | `BlockFamily.CompilePlatformDevices` 重名设备/别名未用 `TryAdd`、别名重复桥接绕过、`MarkPolicyHandled` 比较器、`bridge.Source` 归一、早退循环误报未处理策略 | §3.4, §4.5 (#2–6) | `byName` 与原始 `Aliases` 均用 `TryAdd` + `ambiguous*` 集；用 `HashSet<int> bridgedIndices` 按原下标去重；`MarkPolicyHandled`/`IsPolicyHandled` 用 `HashSet<IChosenPolicy>(ReferenceEqualityComparer.Instance)`；`NormalizeSourceRef` 回落 `"{BoardSourceFile}:Chosen"`；未处理策略检查加 `if (!hasFatalError)` 守卫 |
| **A2 `R2-P2-2` / A1 `R2-P2-2`** | P2 | `EnsureSnapshot()` 将 `Devices => null!` 静默转为 `[]` | §3.3 | 快照存储可空 `IDeviceNode[]? Roots`（`GetDeclaredDevices()` 返回 `IReadOnlyList<IDeviceNode>?`），保持 `BoardProfiles.cs:299–302` 的 `"BoardDefinition.Devices must not be null."` fail-closed |
| **A2 `R2-P2-3` / A1 `R2-P3-2`** | P2 / P3 | 遗漏独立 `NuttXPlatform.Validate` 重叠分支（`BoardProfiles.cs:936–980`）、`extra alias ''` 噪音、`fwAliases` 空守卫 | §6.3, §10.1–10.2 | 同步删除/更新 `BoardProfiles.cs:936–980` 旧重叠分支；额外别名循环加 `!string.IsNullOrWhiteSpace(kv.Key)`；在 `BoardProfiles.cs:1503` 既有 `try/catch` 捕获 `fwAliases` 并守卫 `if (fwAliases is not null)` |
| **A2 `R2-P2-4` / A1 `R2-P3-1`** | P2 / P3 | `Fdcan.EffectiveMessageRamWords` 未编译误返 `0`；`Tim.Bind` 在 `RemapOnly` 下覆写 `hadNestedChannels` | §3.5, §5.3 (#9) | `Fdcan.EffectiveMessageRamWords` 未命中时回落 `ComputeMessageRamWords()`（`ushort` 钳位，对齐 `Stm32H7FdcanNode.cs:91–92,209–210,330–331`）；`Tim.Bind` 仅在 `!ctx.IsRemapOnly` 时更新 `hadNestedChannels` |
| **A1 `R2-P3-2`** | P3 | `Gpio.Button` 默认 `byte irqPriority = 10` 令 `with { Mode = GpioMode.Input() }` 误报 `IrqPriority is not null` | §4.7 | 改为 `byte? irqPriority = null`（有中断时由 `EffectiveIrqPriority` 默认得 `10`） |
| **A2 `R2-P3-1`** | P3 | `§10.1` `VfsPath` 命中计数误含 DTB/C 字面量 `vfs_path` | §10.1–10.2 | 修正为 `BlockFamilyChecks.cs` **82**、`H723MultiGraphChecks.cs` **5**、`DriverInclusionChecks.cs:475` **1**、`H723FmcSdramChecks.cs:944` **1**（移除非迁移点 `BootArtifactsChecks.cs:100` 与 `TypedFirmwareCompileChecks.cs:175–176`） |
| **A2 `R2-P3-2`** | P3 | `Ltdc.solvedPll3Override` 值元组非指针原子 | §3.5, §5.3 (#14) | 封装为 `private sealed record SolvedPll3(Ltdc Owner, RgbPanel Panel, uint Pll3R, uint ActualPclkHz);`（64 位 CLR 引用读写原子） |
| **A2 `R2-P3-3`** | P3 | `DisplayNodeBase.Bind` / `RemapBacklight` 缺 `Backlight is null` 守卫 | §5.2 | 显式守卫 `Backlight is null`（回落 `DisplayBacklight.None` 或原样 `null` 交 `Validate`） |
| **A2 `R2-P3-4`** | P3 | `FromHere` 未守卫空 `callerFile`/`callerMember` | §3.6 | 与 `DeviceNode` 构造保持一致的空串回落 |

---

## 1. 执行摘要与问题诊断

### 1.1 问题根因（v2 DSL 的七处结构性缺陷）

审查当前真实板级文件（`modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs` 290 行、`modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs` 418 行、`modules/ICS/boards/ics-stm32h723zg/devicetree/derived/board_b.cs` 62 行）后，现有 v2 DSL 存在 7 处违背第一性原理的冗余与耦合：

| # | 缺陷 | 实证位置 | 根因 |
|---|---|---|---|
| D1 | **上下文参数病毒式重复** | `ics-stm32h743xi/board.cs:99,110,131,163,176,185,189,197,208,219`；`ics-stm32h723zg/board.cs:63–307` | 声明节点构造期直接要求 `(H743, ClockPlan, H743.PERIPH)`；实际上 `Peripheral.Part`、`ChipPin.Part`、`ChipDmaStream.Controller.Part` 已有反向归属指针（`PartSelection.cs:114,133`、`DmaPeripheral.cs:54`），且 17 个 ST H7 旧节点类中仅 2 个在 ctor 中急切读时钟（`Stm32H7AdcNode.cs:1050`、`Stm32H7LtdcNode.cs:237`）。 |
| D2 | **双类仪式与厂商前缀噪音** | 15 个 `Stm32H7*Node.cs` 均并存 `Stm32H7FooNode` + `static class Stm32H7Foo.Create`（17 个静态工厂）；`W25qxxNode` + `W25qxx`；`Yt8512hNode` + `Yt8512h`；`Stm32H7ClockPlanAdapter` + `Stm32H7Clock.From` | 已位于 `ST.STM32.STM32H7.Host` 命名空间却仍重复 `Stm32H7*` 前缀；且 `*.Create` 静态工厂把 15–30 个参数平铺在位置/命名参数里，无法使用 C# 14 原生 `record` + `required init` + `with { ... }`。 |
| D3 | **松散多参数允许非法状态** | `Uart` 拆 `txTransport + rxTransport + rxDma + txDma`；`UsbDev` 拆 `vbusSensing + vbusSensePin` 且允许 ULPI HS 传 `Irq`；`Gpio` 拆 `direction + drive + enableIrq + debounceMs`；`Fdcan` 拆 `fdEnabled + brsEnabled + dataBps + maxPayloadBytes`；`FmcSdram`/`Sdmmc`/`LtdcPins` 手写可由引脚数组长度推导的位宽/行数/体数/总线格式 | 缺少代数联合类型（Algebraic Data Types）与物理真相自动推导，导致大量互斥/冗余参数只能拖到运行期 `Validate()` 报错。 |
| D4 | **扁平父子拓扑强迫提升局部变量** | `tim3`/`bl0`、`usb0`/`usb_cdc0`/`usb_net0`/`usb_bulk0`/`usb_msc0`、`adc3`/`ain_*`、`eth0`/`phy0`、`spi4`/`flash0` | 缺少通用 `IHasChildDevices` 嵌套声明与 Phase B 展平，作者被迫先声明一堆 `var` 再在 `return [...]` 中重复罗列一遍。 |
| D5 | **`Aliases` 与 `OptionalAliases` 双写 + 冗余 `FamilyRef`** | `ics-stm32h743xi/board.cs:248–264, 273–288`（33 行纯别名声明，13 个别名写两遍）；`ics-stm32h723zg/board.cs:324–354, 373–401`（60 行纯别名声明，25 个别名写两遍） | 主板已绑定的可选别名必须在 `Firmware.OptionalAliases` 中再次手写 `(alias, FooFamily.Ref)`，尽管 `FamilyRef` 已由目标设备唯一确定；同时 `Aliases : Dictionary<string, string>`（`BoardContracts.cs:44`）会静默覆盖重复键。 |
| D6 | **共享 NOR 规格重复 + `BoardDefinition.Device()` 引用身份 Bug** | `OspiNorProfile`（`Stm32H7OspiFlashNode.cs:8–21`）与 `W25qxxNorSpec`（`W25qxxNorSpec.cs:8–21`）13 字段 100% 重复，迫使 `ics-stm32h723zg/board.cs:404–417` 手写 14 行 `ToOspiNorProfile`；`BoardDefinition.Device(string name)`（`BoardContracts.cs:67–83`）每次调用重算 `Devices` getter | 缺少中立 `QuadNorSpec`；且 `Device()` 不缓存快照导致衍生板先后调用 `Base.Device("tim3")` 与 `Base.Device("bl0")` 时 `ReferenceEquals(bl0.Parent, tim3) == false`，并迫使测试手写 `WithPanel(..., backlight: ...)` 规避。 |
| D7 | **OS 策略与客户字串渗漏进硬件/框架层** | `Sdmmc`/`BlockNodeBase` 携带 POSIX VFS 路径 `vfsPath: "/dev/sd0"`（`BlockFamily.cs:550`、`Stm32H7SdmmcNode.cs:96`）；`UsbMscFamily.cs:28–29,521–522` 硬编码 `"ICS     "` / `"SD Card Reader  "`；`UsbNetFamily.cs:534` 硬编码 `"02:49:43:53:72:30"`（ASCII `"ICS"`） | 违背“物理硬件拓扑 vs OS 桥接策略”正交分层及“公共框架零客户硬编码”铁律（`USER-1`、`USER-2`）。 |

### 1.2 核心设计决策与量化收益

| 维度 | v2 现状 | v3 目标（v3 规格） | 净变化 |
|---|---|---|---|
| **编译管线分层** | 构造即绑定 + 急切求解 + 原地可变状态 | **Phase A 纯声明图 → Phase B 快照/展平/拓扑绑定/族编译重映射 → Phase C 校验与发射** | 完全正交、零共享可变状态 |
| **板级 `chip`/`clock` 传参** | H743: 13 处 `H743` + 8 处 `ClockPlan`（21）；H723: 23 处 `H723` + 15 处 `ClockPlan`（38）；`board_b`: 3 + 3（6）；合计 **65** 处 | **0 处**（仅 `Chip => ...` 与 `Clock { get; } = ...` 各写 1 次） | **-100%** |
| **双类/适配壳删除** | 17 个 `Stm32H7*` 静态工厂 + 2 个器件静态壳（`W25qxx`/`Yt8512h`）+ `Stm32H7ClockPlanAdapter`/`Stm32H7Clock` + `OspiNorProfile`/`W25qxxNorSpec` + `AdcStreamChannel`（另删 `Ltdc.WithPanel` 与硬件 `VfsPath`） | **全部删除**，收敛为 **14 个 `*NodeBase` + 24 个具体 `sealed record`**（18 ST H7 + 4 USB + 2 器件）+ `partial Stm32H7ClockPlan` + `QuadNorSpec` | 净删 **24** 个冗余类型 |
| **OS 策略与框架去客户化** | `vfsPath` 耦合硬件 `Sdmmc`；框架硬编码 `"ICS     "` / `02:49:43:53:72:30` | `Chosen.Policies = [PosixVfs.Block("sd0")]`（默认 `"/dev/" + dev.Name`）；框架改 `"NuttX   "` / `"Mass Storage    "` / `02:00:00:00:00:01` | 硬件/OS/客户三层严格正交 |
| **别名双写（`Aliases` + `OptionalAliases`）** | H743: 33 行（13 重复）；H723: 60 行（25 重复 + 1 预留） | H743: **8 行（0 重复）**；H723: **16 行（0 重复 + 1 预留）** | **-75.8% / -73.3%** |
| **`ics-stm32h743xi/board.cs` 行数** | 290 行 | **164 行**（含同等注释密度） | **-43.4%** |
| **`ics-stm32h723zg/board.cs` 行数** | 418 行 | **230 行**（含同等注释密度 + 显式 ICS MSC 字串） | **-45.0%** |
| **`ics-stm32h723zg/derived/board_b.cs` 行数** | 62 行 | **37 行**（含同等注释密度，继承 `Base.Chosen`） | **-40.3%** |
| **产物二进制差异（`*.dtb`、`devices.h`、`firmware_fingerprint.h`、`typed_firmware.c`）** | 锁定基线（§9.1） | **与锁定 SHA-256 100% 逐字节一致** | **0 bytes** |
| **C/H 固件、上游 NuttX、`CSConfig.Wpf` 改动** | — | **0 行** | **0 files** |

---

## 2. 设计公理、工具链基线与 C# 14 陷阱防线

### 2.1 运行环境与规范约束（已核实）

- **工具链**：.NET SDK **`10.0.301`**，`TargetFramework = net10.0`。`nuttx/tools/CSConfig/Config/RoslynCompiler.cs:10–11, 74` 启用 `LanguageVersion.Preview`（C# 14）与 `NullableContextOptions.Enable`，完整支持 `record`、`required`、`init`、`with`、集合表达式 `[...]`、`[CollectionBuilder]`、`params ReadOnlySpan<T>`、`[CallerFilePath]`、`[CallerMemberName]`。
- **全局 `using`**：`RoslynCompiler.cs:13–21` 注入 `System`、`System.Collections.Generic`、`System.IO`、`System.Linq`、`System.Threading`、`System.Threading.Tasks`。其中 `System.Threading.Timer` 处于全局作用域，因此定时器节点 **必须命名为 `Tim`，严禁命名为 `Timer`**。
- **架构边界守卫**：`nuttx/tools/CSConfig/Tests/check_architecture_boundaries.py` 强制执行：
  - `CSConfig.Hardware` 只能引用 `CSConfig.Config`（`L156–174`；已核实 `CSConfig.Hardware.csproj` 仅含 `ProjectReference ../Config/CSConfig.Config.csproj`）；
  - 对通用目录（`Config`/`AuthorCompiler`/`Hardware`/`Codegen`/`Hosting`/`Cli`/`Wpf`）的**原始源码文本（含注释）**及**编译后 PE/CLR `#Strings`/`#US`/`#Blob`/Resources**执行禁用关键字扫描（`L30–57, L729–758`）：`nuttx`、`os_device_desc`、`kconfig`、`base_defconfig`、`defconfig`、`product.csconfig`、`sidecarindex`、`applicationmenus`、`stm32`、`armv7m`、`uartdevicenode`、`w25q`、`os_uart`、`os_spi`、`os_mtd`、`os_block`、`os_sdmmc`、`os_usb`、`sdmmc`、`apps/`、`CONFIG_`、`AssemblyMetadataAttribute`、`CSConfig.RepoRoot`。
  - 器件模块（`Winbond`、`Motorcomm`）编译时**零 SoC 程序集引用**（`BoardTreeLoader.cs:455` 仅传 `HostBridgeReferences()`：`Config` + `Hardware` + `NuttX`）。
- **规则 B1–B6 与 Gate 1 / I39**：驱动自动收录、容量仅由 `MainBoard + AlsoSupport + Capacity` 推导、固件指纹零衍生板耦合、别名遵循 Linux DT `aliases` 契约且主板别名必选/可选在编译期冻结。

### 2.2 预先消灭的 14 个 C# 14 / CLR / 图语义陷阱

| 编号 | 陷阱 | 若疏忽的后果 | 本设计中的根治措施 |
|---|---|---|---|
| T1 | **CS8864 & CS8865**：`record`/`class` 不可混继承 | `sealed record Uart : class UartNodeBase` 报 **CS8864**；测试桩 `class FakeSdmmcSlotNode : record SdmmcSlotNodeBase` 报 **CS8865** | `CSConfig.NuttX.Families` 全部 **14** 个 `*NodeBase` 转为 `abstract record`（均继承 `DeviceNode` 并提供默认 `virtual Bind()`，避免 31× `CS0535`）；8 个测试文件中全部 **31** 个真实 `*NodeBase` 测试桩同步改 `class` → `record`（§5.2）。 |
| T2 | **`record` 结构相等、`ToString()` 炸弹与可变 `GetHashCode()`** | 相同参数两节点误碰撞；含环图调用 `Equals`/`ToString` 栈溢出；未绑定节点调用 `ToString()` 急切读 `HwConfig` 抛异常；合成 `GetHashCode()` 散列私有可变缓存字段导致插入集合后哈希漂移 | `DeviceNode` 覆写 `Equals(DeviceNode?) => ReferenceEquals(this, other)` 与 **`public sealed override string ToString() => $"{GetType().Name}({Name})";`**；**全部 14 个 `*NodeBase` 与全部 24 个具体记录**覆写 `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);`（不可 `sealed`，防 `CS0239`），配 `HardwareContractsChecks.cs` 反射守卫；全仓 **12** 处节点/存储集合维持 `ReferenceEqualityComparer.Instance`（§3.2）。 |
| T3 | **`record` 浅拷贝 `with` 污染缓存与求解状态** | `can1 = can0 with { Name = "can1" }` 继承 `can0_std_filters` 缓存或 `compiledMessageRamOffset`；`sdValidated with { Instance = SDMMC1 }` 误命中 `lastValidatedStorage` | 懒加载 `StorageRequest` getter 统一按四元组 `(Name, Bytes, Align, MemoryDomain)` 校验重建；`Fdcan`、`Ltdc` 及 `lastValidatedStorage` 全部采用**自标记元组/私有记录** + `Bind()` 清零，**零手写拷贝构造**即可 100% 免疫 `with` 拷贝污染（§3.2、§3.5）。 |
| T4 | **非 `Parent` `CRefNode` 悬空引用** | `lcd0.Backlight = DisplayBacklight.Pwm(bl0)` 指向未绑定的旧 `bl0`，展平绑定后 `validSet` 仅含 `bl0'` → 报 `OSCFG_TOPOLOGY` 未知节点 | `PlatformGraphBinder` Pass 2 按 `{AssignedParent} ∪ DeclaredReferences` 做 Kahn 拓扑序绑定，经 `NodeBindContext.Resolve<T>` 重映射全部 `Parent` 与 `CRefNode`（§3.4）。 |
| T5 | **未绑定节点提前求值 `HwConfig`** | 若 Pass 2 调 `PlatformDtbWriter.CollectReferencedDevices(d)` 发现依赖，会触发 `AdcStream.HwConfig` 读未绑定 `Clock` 崩溃 | 新增零副作用默认接口属性 `IBindableDeviceNode.DeclaredReferences => []`，仅 3 类含非 `Parent` 引用的节点（`DisplayNodeBase`、`Yt8512h`、`AdcStream`）覆写并过滤 `null`（§3.4）。 |
| T6 | **CS1736**：结构体参数默认值须为编译期常量 | `IrqOrDma transfer = Io.Irq` 作为方法可选参数编译报错 | `IrqOrDma` 内部以 `byte encoded` 存储（`0 = Irq`, `1 = Dma`），使 `default(IrqOrDma)` 即 `TransportMode.Irq`，方法参数写 `transfer = default`；属性初始化器直接写 `= Io.Irq`（§4.1）。 |
| T7 | **CS0552** 与 `struct` 协变缺失 | `PinSignal<ChipPin>` 不能协变赋给 `PinSignal<IPin>`；C# 禁止定义往返接口 `IPin` 的用户隐式转换 | 定义非泛型 `readonly record struct PinSignal(IPin Pin, SignalPolarity Polarity)` 与泛型 `PinSignal<TPin>`，在 `PinSignal<TPin>` 上提供 `implicit operator PinSignal(PinSignal<TPin>)`（§4.2）。 |
| T8 | **CS0231**：`params` 必须是最后一个参数 | `Alias.OptionalSelf(params ReadOnlySpan<string> names, [CallerFilePath] ...)` 编译报错 | `OptionalSelf`/`RequiredSelf`/`BindSelf` 不带 caller-info 参数，`Source` 留 `null` 并由 `NuttXPlatform.Validate` 回落至 `devicetree/board.cs:Aliases`（§6.2）。 |
| T9 | **Color-Color 成员名遮蔽 `Io` 与 `CanMode` 冲突** | 节点属性命名为 `Io` 会在类体内遮蔽静态类 `CSConfig.Hardware.Io`；`CanMode` 已被 `CanFamily.cs:7` 占用 | 传输属性统一命名为 `Transfer`（单向 `Uart` 用 `TxIo`/`RxIo`），`OspiFlash` 4 线引脚命名为 `Data`（与 `FmcSdram.Data`/`Sdmmc.Data` 对齐）；CAN 帧率代数类型命名为 `CanBitRate`（§4.8）。 |
| T10 | **`DerivedBoard<TBase>.Aliases` 默认继承误报** | 若禁止衍生板别名携带 `Required`/`Optional`，未覆写 `Aliases` 的衍生板会因 `BoardContracts.cs:174` 直接继承主板条目而被误杀 | `DerivedBoard<TBase>.Aliases` 返回 `Base.Aliases.ToBindings()`（将 `Optionality` 归一为 `Unspecified` 且清 `Source = null`）；衍生板显式书写 `Alias.Required`/`Alias.Optional` 时精准报 `OSCFG_TOPOLOGY`（§6.3）。 |
| T11 | **`DeviceNode.Parent` & `BounceSectors` 协变 `init` 冲突（CS0546 / CS8856 / CS1715 / CS0102）** | 只读 `virtual IDeviceNode? Parent` 无法在 9 个子节点追加 `init` 或协变返回类型；`new Tim? Parent` 会静默使 `((IDeviceNode)n).Parent == null`；`BlockNodeBase.BounceSectors`（`uint`）与 `Sdmmc`（`uint?`）冲突 | `DeviceNode` 改为 **`protected virtual IDeviceNode? ParentNode => null;` + 显式 `IDeviceNode? IDeviceNode.Parent => ParentNode;`**（根节点彻底隐藏 `Parent`，子节点直接写 `public TParent? Parent { get; init; }`）；`BlockNodeBase` 改为 `public uint? BounceSectors { get; init; }` + 懒计算 `EffectiveBounceSectors`（§3.2、§4.5）。 |
| T12 | **位置 `record` 非覆写（CS0534 / CS0108）、`Phy` 遮蔽（CS0102）与 `CS9035`** | 位置 `record` 主构造参数永不生成 `override` 属性（`CanBitRate` 5× `CS0534`）；`UsbDev.Phy`（`UsbPhy`）与 `abstract UsbDevNodeBase.Phy`（`UsbPhyKind`）冲突；含 `required` 成员的手写 `record` 拷贝构造缺 `[SetsRequiredMembers]` 报 `CS9035` | `CanBitRate` 由 `private CanBitRate(...)` 基类构造承接非抽象只读属性（§4.8）；`UsbDevNodeBase` 改名 **`PhyKind`** + 显式 `IUsbDeviceNode.Phy => PhyKind`（§5.2）；`Fdcan`/`Ltdc` 零手写拷贝构造，`Tim.Trigger` 私有构造标 `[SetsRequiredMembers]`（若未来手写拷贝构造亦必标 `[SetsRequiredMembers]`）。 |
| T13 | **可空 `Uart.KernelSource?` 静默 lifted `!=` 缺陷** | `prev16 != uart.KernelSource` 在 `uart.KernelSource == null` 时 0 错误 0 警告编译通过，但求值为 `true`，导致同 RCC mux 组双 UART 误报 `OSCFG_CLOCK_CONFLICT` | `Stm32H7ClockPlan.Host.cs`（`ResolveEffectiveMuxes`，原 `Stm32H7ClockPlanAdapter.cs:419–452`）及所有 UART 校验/Early-UART 辅助**强制读取 `uart.EffectiveKernelSource`**（§4.10）。 |
| T14 | **`Nullable<struct>` 目标类型 `new()` 静默得 `null`（ECMA-334 §12.8.17.2.4）** | 若 `GpioIrq` 为 `record struct`，则对参数 `GpioIrq? irq = null` 书写 `irq: new()` 绑定至 `new Nullable<GpioIrq>()`（`HasValue == false`），**0 错误 0 警告编译通过却在运行期静默关闭 EXTI 中断**；且 `irq: new(20)` 触发 `CS1503` | `GpioIrq` **刻意定义为引用类型 `public sealed record GpioIrq(uint DebounceMs = 0);`**（非 `record struct`）：`irq: new()` 与 `irq: new(20)` 均分配非空实例，省略或 `null` 才关闭中断（§4.7）。禁止对可空值类型 DSL 配置参数依赖目标类型 `new()`。 |

---

## 3. 第一性原理三阶段架构（Declaration → Binding → Compilation）

### 3.1 总体流水线

```mermaid
flowchart LR
  subgraph PA["Phase A: Pure Declaration (board.cs)"]
    A1["BoardDefinition.Devices\nImmutable DeviceNode records\nZero chip / clock / eager solve"]
    A2["BoardDefinition.Aliases\nRequired / Optional / Bind"]
    A3["BoardDefinition.Clock\npartial Stm32H7ClockPlan : IClockPlan"]
    A4["BoardDefinition.Chosen\nConsole + IChosenPolicy (PosixVfs.Block)"]
  end

  subgraph PB["Phase B: Snapshot, Flatten and Bind (Per-Board)"]
    B1["B1: BoardDefinition.GetDeclaredDevices()\nSingle-eval lazy snapshot + cycle-safe index"]
    B2["B2: PlatformGraphBinder.Bind()\nDFS flatten + Kahn bind + halt on error\nReturns orderedOrig (DFS pre-order)"]
    B3["B3: IFamilyPackage.CompilePlatformDevices()\nBlockFamily VFS + UsbComposite + RemapOnly"]
    B4["B4: Pass 2 Structural Checks\nResources / Storage / Configs / Windows"]
    B1 --> B2 --> B3 --> B4
  end

  subgraph PC["Phase C: Validation and Codegen"]
    C1["C1: OrderDevicesForDtb\n(Level, topo, Ordinal Name)"]
    C2["C2: NuttXPlatform.Validate()\nClaims + Validate + FDCAN MsgRAM"]
    C3["C3: Chip.BuildFirmwareObjects()\nJoint multi-board PLL3 + Early UART"]
    C4["C4: Deterministic Emitters\n*.dtb / devices.h / typed_firmware.c"]
    C1 --> C2 --> C3 --> C4
  end

  A1 --> B1
  A3 --> B2
  A4 --> B3
  A2 --> B3
  A2 --> C2
  B4 --> C1
```

**核心不变量**：
1. **Phase A 零副作用**：构造任何 `DeviceNode` 不读取 `IClockPlan`、不求解 PLL3/TIMINGR/FDCAN/TIM 分频、不依赖 `Parent` 已非空、不修改任何外部状态。
2. **Phase B 零共享可变性**：`mainBoard` 与每一块 `derivedBoard` 经 `PlatformGraphBinder.Bind` 各自获得**完全独立的已绑定 `IDeviceNode` 克隆图**。原始 `BoardDefinition` 快照（以及 `Base.Device(...)` 返回的对象）在整个进程生命周期内**永不被修改**。
3. **Phase C 接口零破坏**：`IDeviceNode`（`DeviceContracts.cs:80–95`）的全部只读属性签名保持不变，`PlatformDtbWriter`、`CValueEmitter`、`TypedFirmwareEmitter`、`DevicesHeaderEmitter`、`FirmwareFingerprintEmitter` 与 `CSConfig.Wpf` 无需改写消费契约。

### 3.2 `DeviceNode` 根记录、引用相等与 `with` 拷贝安全

在 `nuttx/tools/CSConfig/Hardware/DeviceContracts.cs` 中新增 OS/厂商中立的抽象根记录 `DeviceNode`：

```csharp
using System.Runtime.CompilerServices;

namespace CSConfig.Hardware;

/// <summary>
/// Abstract record root for declarative device nodes.
/// Enforces graph-node reference identity while retaining C# record 'with' immutability.
/// </summary>
public abstract record DeviceNode : IDeviceNode
{
    protected DeviceNode(string name, string callerFile, string callerMember, SourceRef? source = null)
    {
        Name = name;
        Source = source ?? new SourceRef(
            string.IsNullOrWhiteSpace(callerFile) ? "board.cs" : callerFile,
            string.IsNullOrWhiteSpace(callerMember) ? (string.IsNullOrWhiteSpace(name) ? nameof(BoardDefinition.Devices) : name) : callerMember);
    }

    public string Name { get; init; }
    public SourceRef Source { get; init; }

    // Protected backing hook + explicit IDeviceNode.Parent eliminates CS0546/CS8856/CS1715/CS0102:
    // root nodes never expose a spurious Parent property, while child records declare a strongly
    // typed `public TParent? Parent { get; init; }` and override `ParentNode => Parent;`.
    protected virtual IDeviceNode? ParentNode => null;
    IDeviceNode? IDeviceNode.Parent => ParentNode;

    public abstract FamilyRef Family { get; }
    public abstract DriverRef Driver { get; }
    public virtual InitLevel Level => InitLevel.Bus;
    public abstract IEnumerable<ResourceUse> Resources { get; }
    public abstract CValue HwConfig { get; }
    public abstract CValue FamilyConfig { get; }
    public virtual IEnumerable<StorageRequest> Storage => [];
    public abstract void Validate(ValidationContext ctx);

    // Reference identity prevents structural deduplication of distinct physical instances
    // and short-circuits derived record.Equals(T?) before recursing into Parent / references.
    public virtual bool Equals(DeviceNode? other) => ReferenceEquals(this, other);

    // Non-sealed (sealed triggers CS0239 on derived record synthesis); EVERY *NodeBase and concrete
    // record MUST declare `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);`.
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    // C# 10+ sealed override suppresses PrintMembers synthesis so ToString() / debugger hover
    // never evaluates unbound HwConfig, mutates lazy Storage slots, or overflows on cyclic Parent.
    public sealed override string ToString() => $"{GetType().Name}({Name})";
}
```

**相等性、哈希、`ToString()` 与 `{ get; init; }` 硬契约**：
- **`Equals` 证明**：对任意派生 `sealed record D : ... : DeviceNode`，Roslyn 合成的 `D.Equals(D? other)` 首行检查 `ReferenceEquals(this, other)`，随后以非虚 IL `call` 逐级调用 `base.Equals(other)` 直至 `DeviceNode.Equals`；不同引用立即短路返回 `false`，**绝不递归遍历 `Parent` 或列表字段**。
- **`GetHashCode` 全覆写纪律**：Roslyn 合成的 `record.GetHashCode()` 会散列全部实例字段（**包括私有可变懒缓存/求解字段**，如 `bounceStorage`、`lastValidatedStorage`、`compiledMessageRam`、`solvedPll3Override`），且不能在 `DeviceNode` 上标 `sealed`（触发 `CS0239`）。因此规范强制：**全部 14 个 `*NodeBase` 抽象记录与全部 24 个具体 `DeviceNode` 记录均须显式声明 1 行 `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);`**，保证 `O(1)`、对环免疫且插入集合后永不漂移。在 `HardwareContractsChecks.cs` 新增反射不变量测试：遍历已加载程序集内所有非泛型 `DeviceNode` 派生类型，断言 `t.GetMethod(nameof(object.GetHashCode), Type.EmptyTypes)!.DeclaringType == t`，并验证访问 `Storage`/`Validate()`/`CompileSharedMessageRam()`/`ApplySolvedPll3()` 前后哈希值恒等。
- **`ToString()` 防爆**：`public sealed override string ToString() => $"{GetType().Name}({Name})";` 抑制所有派生记录的 `PrintMembers` 合成，调试器悬停、日志插值与断言输出绝不触碰未绑定 `HwConfig` 或递归 `Parent`。
- **构造赋值属性统一 `{ get; init; }`**：所有由显式构造函数赋值的节点属性（`Instance`、`Channel`、`Pin`、`Mode`、`Bank`、`Channels`、`Name`、`Source`）**必须声明为 `{ get; init; }`**（而非只读 `{ get; }`），确保 `can0 with { Instance = H723.FDCAN2 }`、`uart0 with { Instance = H723.USART2 }` 等 `record with` 改写合法编译。
- **全仓集合比较器核查**（已 grep 核实全部 **12** 处）：
  - `PlatformDtbWriter.cs:115, 369, 419, 501`（4 处） — `ReferenceEqualityComparer.Instance`
  - `BoardProfiles.cs:656, 1836, 2337, 2367`（4 处） — `ReferenceEqualityComparer.Instance`
  - `EmitterHelpers.cs:1999`（1 处） — `ReferenceEqualityComparer.Instance`
  - `UsbCompositeCompiler.cs:65, 66, 101`（3 处） — `ReferenceEqualityComparer.Instance`

**`StorageRequest` 缓存与 `(Owner, ...)` 自标记防串扰协议**：
- `BoardProfiles.cs:2367` 与 `EmitterHelpers.cs:1999` 对 `StorageRequest` 使用 `ReferenceEqualityComparer.Instance`，因此**同一节点实例内**连续访问 `Storage` 与 `FamilyConfig`/`HwConfig` 中的 `CRefStorage(...)` 必须返回**同一 `StorageRequest` 对象引用**。
- 所有含懒缓存 `StorageRequest?` 的基类与节点（`UartNodeBase`、`BlockNodeBase`、`CanBusNodeBase`、`AdcStreamNodeBase`、`UsbDevNodeBase`、`UsbSerial`、`UsbBulk`、`UsbMsc`、`UsbNet`、`Fdcan`）统一采用**四元组键校验辅助函数**（`GetOrRebuild(ref StorageRequest? slot, string name, uint bytes, uint align, string? domain)`）：
  ```csharp
  internal static StorageRequest GetOrRebuild(
      ref StorageRequest? slot, string name, uint bytes, uint align, string? memoryDomain)
  {
      var cur = slot;
      if (cur is not null &&
          string.Equals(cur.Name, name, StringComparison.Ordinal) &&
          cur.Bytes == bytes &&
          cur.Align == align &&
          string.Equals(cur.MemoryDomain, memoryDomain, StringComparison.Ordinal))
      {
          return cur;
      }

      cur = new StorageRequest(name, bytes, align, memoryDomain);
      slot = cur;
      return cur;
  }
  ```
- 当执行 `var can1 = can0 with { Name = "can1", Instance = H723.FDCAN2, Tx = ..., Rx = ... }` 时，`can1` 首次访问 `Storage` 或 `HwConfig` 发现 `cur.Name ("can0_std_filters") != "can1_std_filters"`，立刻原子替换 `can1` 自身的 `slot`（不触碰 `can0` 的 `slot`）；后续访问持续返回同一引用。
- **`Uart` 核时钟懒推导**：`Uart.KernelSource` 保留为可空 `UartClockSource? KernelSource { get; init; }`，`EffectiveKernelSource => KernelSource ?? (Instance.IsApb2 ? UartClockSource.Pclk2 : UartClockSource.Pclk1)`，避免 `uart0 with { Instance = H723.USART2 }` 残留 APB2 的 `Pclk2`（全仓读取点强制使用 `EffectiveKernelSource`，见 T13 与 §4.10）。
- **`lastValidatedStorage` 自标记防误放行（修复同规格跨 DMA 主控 `with` 拷贝漏洞）**：若仅比对 `ReferenceEquals(lastValidatedStorage, req)`，在 `(Name, Bytes, Align, MemoryDomain)` 四元组未变但 DMA 主控已变的拷贝（如 `sdValidated with { Instance = H723.SDMMC1 }` 或 `uartValidated with { RxIo = Io.Dma(H723.BDMA.Channel0) }`）上会误判为已校验。改为 **`private (DeviceNode Owner, StorageRequest Request)? lastValidatedStorage;`**（`Validate()` 写入 `(this, req)`，`IsStorageValidated(req)` 要求 `v is { } s && ReferenceEquals(s.Owner, this) && ReferenceEquals(s.Request, req)`），并在 `!ctx.IsRemapOnly` 的 `Bind()` 中显式清零 `lastValidatedStorage = null`（立即释放旧引用）。同理用于 `Fdcan` 与 `Ltdc`（§3.5），**彻底消除手写拷贝构造与 `CS9035`**。

### 3.3 修复 `BoardDefinition.Device()` 快照缓存与衍生板复用语义

**修复对象**：`nuttx/tools/CSConfig/Hardware/BoardContracts.cs:56–83, 173` 与 `nuttx/tools/CSConfig/Hosts/NuttX/BoardProfiles.cs:2268`。

当前 `Device(string name)` 每次调用都重新求值 `Devices.FirstOrDefault(...)`，导致每次返回的都是全新节点图。v3 在 `BoardDefinition` 上引入**单次求值、不缓存异常、环安全、`null` 安全、重名歧义安全**的轻量快照：

```csharp
public abstract class BoardDefinition
{
    private readonly object snapshotLock = new();
    private (IDeviceNode[]? Roots, Dictionary<string, IDeviceNode> ByName, HashSet<string> Ambiguous)? cachedSnapshot;

    /// <summary>
    /// Evaluates <see cref="Devices"/> at most once per <see cref="BoardDefinition"/> instance
    /// (exceptions are NOT cached) and indexes both top-level and nested child nodes in pre-order.
    /// Returns the raw, unbound top-level array (or <c>null</c> when <see cref="Devices"/> returned
    /// <c>null</c>, preserving fail-closed validation) without mutating any node.
    /// </summary>
    public IReadOnlyList<IDeviceNode>? GetDeclaredDevices() => EnsureSnapshot().Roots;

    private (IDeviceNode[]? Roots, Dictionary<string, IDeviceNode> ByName, HashSet<string> Ambiguous) EnsureSnapshot()
    {
        lock (snapshotLock)
        {
            if (cachedSnapshot is { } snap)
                return snap;

            var raw = Devices;
            IDeviceNode[]? roots = raw is null ? null : raw.ToArray();
            var byName = new Dictionary<string, IDeviceNode>(StringComparer.Ordinal);
            var ambiguous = new HashSet<string>(StringComparer.Ordinal);
            var visited = new HashSet<IDeviceNode>(ReferenceEqualityComparer.Instance);

            void Visit(IDeviceNode? node)
            {
                if (node is null || !visited.Add(node))
                    return; // Guards null entries and cyclic IHasChildDevices against StackOverflowException.

                if (node.Name is { Length: > 0 } n && !byName.TryAdd(n, node))
                    ambiguous.Add(n); // Never throw ArgumentException here; let Validate() emit OSCFG_TOPOLOGY.

                if (node is IHasChildDevices container && container.ChildDevices is { } children)
                {
                    foreach (var child in children)
                        Visit(child);
                }
            }

            if (roots is not null)
            {
                foreach (var r in roots)
                    Visit(r);
            }

            snap = (roots, byName, ambiguous);
            cachedSnapshot = snap;
            return snap;
        }
    }

    public IDeviceNode Device(
        string name,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        string srcFile = string.IsNullOrWhiteSpace(file) ? GetType().Name : file;
        string srcMember = string.IsNullOrWhiteSpace(member) ? nameof(Devices) : member;
        if (string.IsNullOrWhiteSpace(name))
            throw new InvalidDataException($"{srcFile}:{srcMember} OSCFG_TOPOLOGY: Device name must not be empty.");

        var snap = EnsureSnapshot();
        if (snap.Ambiguous.Contains(name))
            throw new InvalidDataException($"{srcFile}:{srcMember} OSCFG_TOPOLOGY: Device name '{name}' is ambiguous on board '{Name}'.");

        if (snap.ByName.TryGetValue(name, out var match))
            return match;

        throw new InvalidDataException($"{srcFile}:{srcMember} OSCFG_TOPOLOGY: Device '{name}' was not found on board '{Name}'.");
    }

    public TDevice Device<TDevice>(
        string name,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") where TDevice : class, IDeviceNode
    {
        var dev = Device(name, file, member);
        if (dev is TDevice typed)
            return typed;

        string srcFile = string.IsNullOrWhiteSpace(file) ? GetType().Name : file;
        string srcMember = string.IsNullOrWhiteSpace(member) ? nameof(Devices) : member;
        throw new InvalidDataException(
            $"{srcFile}:{srcMember} OSCFG_TOPOLOGY: Device '{name}' on board '{Name}' has type '{dev.GetType().Name}', expected '{typeof(TDevice).Name}'.");
    }
}
```

- **同步消除 2 处绕过快照的调用点（并保持 `Devices => null!` fail-closed）**：
  1. `DerivedBoard<TBase>.Devices`（`BoardContracts.cs:173`）：改为 `public override IEnumerable<IDeviceNode> Devices => Base.GetDeclaredDevices()!;`（原样透传 `null`，不掩盖畸形主板）；
  2. `ResolveMainSourceFile`（`BoardProfiles.cs:2268`）：改为 `mainBoard.GetDeclaredDevices()?.FirstOrDefault()`；
  3. `NuttXPlatform.TryCreate`（`BoardProfiles.cs:298–302`）：调用 `board.GetDeclaredDevices()`，若为 `null` 照常报 `OSCFG_TOPOLOGY: BoardDefinition.Devices must not be null.`。

**嵌套子树在衍生板中的 5 条精确语义**：

| 衍生板写法 | 行为 | 理由 |
|---|---|---|
| `[ Base.Device("tim3") ]` | 自动携带嵌套在 `tim3.Channels` 中的 `bl0` | `tim3` 原始快照未清 `Channels`，整棵子树一次复用。 |
| `[ Base.Device("tim3"), Base.Device<Ltdc>("lcd0") with { Panel = P2 } ]` | `lcd0.Backlight` 仍指向 `MainBoard` 的同一个 `bl0` 对象；Phase B 将 `tim3.Channels[0]` 与 `lcd0.Backlight.Device` 同步重映射为 `bl0Bound` | **无需重复传 `Backlight`**，也无需手写 `WithPanel(...)`！ |
| `[ Base.Device<UsbDev>("usb0") with { Functions = [ Base.Device<UsbSerial>("usb_cdc0") ] } ]` | 仅保留 `usb_cdc0`，剔除主板其余 USB 功能 | 原始 `usb_cdc0` 从未被原地修改（`Parent == null`），可安全挂到新克隆 `usb0'` 下。 |
| `[ Base.Device("tim3"), Base.Device("bl0") ]` | **报错 `OSCFG_TOPOLOGY`**：`Device 'bl0' is already nested inside 'tim3'; omit the redundant top-level entry.` | 严格单点归属，防止无意重复声明。 |
| `[ Base.Device("bl0") ]`（不含 `tim3`） | **报错 `OSCFG_TOPOLOGY`**：`PWM 'bl0' requires a parent Tim device.` | 脱离父节点必须显式挂到新 `Tim`（`new Tim(...) { Channels = [ Base.Device<Pwm>("bl0") ] }` 或 `with { Parent = myTim }`）。 |

**`SourceRef` 归属与 `IsOwnedByBoardFile`（`BoardProfiles.cs:575–605`）**：
- 未修改的 `Base.Device("uart0")` **保留**主板 `Source`（`devicetree/board.cs:Devices`），因此在衍生板校验顺序 `GetDevicesInValidationOrder()` 中仍排在 `inherited` 组，引脚冲突时精确归责于衍生板新增节点（保持 `H723MultiGraphChecks` 既有语义）。
- 衍生板用 `Base.Device<Ltdc>("lcd0") with { Panel = badPanel }` 改写字段时，可在需要精确指向衍生板文件名的场景追加 1 行 `.FromHere()`（定义于 `DeviceNodeBindingExtensions`：`node with { Source = new SourceRef(file, member) }`），不污染 `Base.Device(...)` 自身。

### 3.4 `PlatformGraphBinder` 通用契约与两遍绑定算法

在 `nuttx/tools/CSConfig/Hardware/` 新增 **2 个极简接口 + 1 个上下文类 + 1 个静态绑定器**（零 OS/厂商关键字）：

```csharp
namespace CSConfig.Hardware;

public interface IHasChildDevices
{
    IEnumerable<IDeviceNode> ChildDevices { get; }
}

public sealed class NodeBindContext
{
    private readonly IReadOnlyDictionary<IDeviceNode, IDeviceNode> remap;
    private readonly ValidationContext diag;

    public IChip Chip { get; }
    public IClockPlan? Clock { get; } // non-null in board compilation; optional for standalone clock-free unit tests
    public IDeviceNode? AssignedParent { get; }

    /// <summary>
    /// True during post-family-compile <see cref="PlatformGraphBinder.RemapOnly"/> passes:
    /// nodes MUST preserve compiled family state and bound platform handles, updating ONLY
    /// <c>Parent</c> and non-parent device references via <see cref="Resolve{T}"/>.
    /// </summary>
    public bool IsRemapOnly { get; }

    /// <summary>Returns the bound/replaced clone when present in the board graph; otherwise returns <paramref name="node"/> unchanged (never throws on external nodes).</summary>
    public T Resolve<T>(T node) where T : class, IDeviceNode =>
        remap.TryGetValue(node, out var bound) && bound is T typed ? typed : node;

    public T? ResolveOrNull<T>(T? node) where T : class, IDeviceNode =>
        node is null ? null : Resolve(node);

    public void Error(SourceRef source, string category, string description) =>
        diag.Error(source, category, description);
}

public interface IBindableDeviceNode : IDeviceNode
{
    /// <summary>Non-Parent device references held by this node, evaluated without touching HwConfig (must yield no nulls).</summary>
    IEnumerable<IDeviceNode> DeclaredReferences => [];

    /// <summary>
    /// Returns a NEW immutable node instance bound to <paramref name="ctx"/> without mutating <c>this</c>.
    /// When <c>!ctx.IsRemapOnly</c>, nodes implementing <see cref="IHasChildDevices"/> MUST clear their child
    /// collection and reset transient validation/compiled/solver state so binding is idempotent.
    /// When <c>ctx.IsRemapOnly</c>, nodes MUST preserve already-compiled state and remap references only.
    /// </summary>
    IDeviceNode Bind(NodeBindContext ctx);
}
```

**`PlatformGraphBinder.Bind(roots, chip, clock, fallbackSourceFile, sourceRootDir, ctx)` 精确算法**：

1. **Pass 1 — 确定性前序 DFS 展平与结构守卫**：
   - 维护 `orderedOrig : List<IDeviceNode>`、`visited : HashSet<IDeviceNode>(ReferenceEqualityComparer.Instance)`、`inStack : HashSet<IDeviceNode>(ReferenceEqualityComparer.Instance)`、`assignedParent : Dictionary<IDeviceNode, IDeviceNode>(ReferenceEqualityComparer.Instance)`、`isTopLevel : HashSet<IDeviceNode>(ReferenceEqualityComparer.Instance)`。
   - 遍历 `roots`（`roots` 为 `null` 或含 `null` 元素记录 `OSCFG_TOPOLOGY` 并跳过）；访问节点 `n`（可选嵌套父 `p`）：
     - 若 `inStack.Contains(n)` → 报 `OSCFG_TOPOLOGY: Cyclic nested child device declaration involving '{n.Name}'.`，立即返回；
     - 若 `!visited.Add(n)` → 精确覆盖全部 **4 种重复实例子情形** 并报 `OSCFG_TOPOLOGY` 后返回：
       1. **先嵌套后顶层**（`[tim3 { bl0 }, bl0]`，`p is null && assignedParent.ContainsKey(n)`）：`"Device '{n.Name}' is already nested inside '{assignedParent[n].Name}'; omit the redundant top-level entry."`；
       2. **先顶层后嵌套**（`[bl0, tim3 { bl0 }]`，`p is not null && isTopLevel.Contains(n)`）：`"Device '{n.Name}' is declared both at top level and nested inside '{p.Name}'; omit the redundant top-level entry."`；
       3. **同实例挂于两个父节点**（`[tim3a { bl0 }, tim3b { bl0 }]`，`p is not null && assignedParent.ContainsKey(n)`）：`"Device '{n.Name}' is nested inside multiple parents ('{assignedParent[n].Name}' and '{p.Name}')."`；
       4. **顶层重复同一实例**（`[bl0, bl0]`，`p is null && isTopLevel.Contains(n)`）：`"Duplicate device instance '{n.Name}' detected in board Devices."`。
     - 若 `p is null` 记录 `isTopLevel.Add(n)`；否则：
       - 若 `n.Parent is not null && !ReferenceEquals(n.Parent, p)` → 报 `OSCFG_TOPOLOGY: Device '{n.Name}' declares explicit Parent '{n.Parent.Name}' conflicting with enclosing parent '{p.Name}'.`；
       - 记录 `assignedParent[n] = p`；
     - `orderedOrig.Add(n)`；
     - 若 `n is IHasChildDevices container`：压入 `inStack`，按声明顺序遍历 `container.ChildDevices`（拒绝 `null` 集合或 `null` 子项 → `OSCFG_TOPOLOGY`），递归访问 `(child, p: n)`，弹出 `inStack`。
2. **Pass 1.5 — 基础元数据核验**：对展平后的全部节点执行原 `BoardProfiles.cs:318–384` 的 `Source`/`Name`/`Driver`/`Family` 非空检查（此时无需 `Clock`）。若 Pass 1 或 Pass 1.5 产生任何错误则中止并返回 `null`。
3. **Pass 2 — Kahn 拓扑序不可变绑定、引用重映射与环/孤儿守卫**：
   - 构建 `indexByOrig : Dictionary<IDeviceNode, int>(ReferenceEqualityComparer.Instance)`。
   - 对每个节点 `i`（`n = orderedOrig[i]`），收集其前置依赖集合（自动忽略 `null`）：
     - `assignedParent.TryGetValue(n, out var ap) ? ap : n.Parent`；
     - 若 `n is IBindableDeviceNode bn`，追加 `bn.DeclaredReferences`（跳过 `null`）。
     - 仅当依赖 `dep` 存在于 `indexByOrig` 时添加边 `dep -> i`（**不在本板上的外部 `Parent`/`CRefNode` 经 `Resolve<T>` 原样保留**，交由 Phase C `BoardProfiles.cs:683,697` 报规范 `OSCFG_TOPOLOGY` 缺失错误）。
   - 使用 `PriorityQueue<int, int>`（按声明序号 `i` 破平，100% 确定性）弹出 `inDegree == 0` 的节点：
     - 若 `n is IBindableDeviceNode bn`：构造 `NodeBindContext(chip, clock, resolvedAssignedParent, remap, ctx, isRemapOnly: false)`，调用 `bound = bn.Bind(nodeCtx)`；校验 `!ReferenceEquals(bound, bn)`（强制返回新实例，杜绝意外原地修改，与 `UsbCompositeCompiler.cs:123` 同等纪律）；存入 `remap[n] = bound`。
     - **孤儿与错类型父节点拦截**：所有需父节点的子记录（`FmcSdramSecondary`、`Pwm`、`AdcChannel`、`W25qxx`、`Yt8512h`、`UsbSerial`、`UsbBulk`、`UsbMsc`、`UsbNet`）在 `Bind(ctx)` 内校验 `effectiveParent = ctx.AssignedParent ?? Parent` 非空且匹配期望父类型，否则调用 `ctx.Error(Source, "OSCFG_TOPOLOGY", ...)`。
     - 否则（最小自定义/测试 `IDeviceNode`）：`remap[n] = n`。
   - **环节点两分支精确处置（防止破坏 `IBindableDeviceNode` 环或误报 `"missing parent"`）**：
     - 若 Kahn 结束后仍有 `remaining = { i | inDegree[i] > 0 }` 非空：
       - **(a) `remaining` 中无任何 `IBindableDeviceNode`**（例如 `MutableTopoNode` @ `H723MultiGraphChecks.cs:685`、`MutableCRefNode` @ `DisplayFamilyChecks.cs:577`）：**原样不克隆透传**（`remap[n] = n`），保留完整环边，交由 `PlatformDtbWriter.OrderDevices` 输出规范环诊断。
       - **(b) `remaining` 中包含至少 1 个 `IBindableDeviceNode`**：对 `remaining` 节点名按 `StringComparer.Ordinal` 排序，在 `PlatformGraphBinder.Bind` 中**直接发射**与 `PlatformDtbWriter.cs:540` / `BoardProfiles.cs:774` / `EmitterHelpers.cs:1943` 逐字一致的诊断：
         `OSCFG_TOPOLOGY: Cyclic device dependency detected involving: {string.Join(", ", sortedNames)}.`
         并置致命错误，**立即返回 `null` 中止于 Phase B3 / B4（`BoardProfiles.cs:409` Pass 2）之前**，绝不对未绑定节点求值 `HwConfig`。
   - **错误即中止（Fail-Closed before Pass 2）**：若 Pass 2 期间 `ctx.Errors.Count` 增长（含任何孤儿子节点、错类型父节点或环错误），`NuttXPlatform.TryCreate` 置 `hasFatalError = true` 并**跳过 B3（`CompilePlatformDevices`）与 B4（`BoardProfiles.cs:409–476` Pass 2）**。
   - **纵深防御（零未捕获 `InvalidOperationException` / `NullReferenceException`）**：因外部缺失 `Parent`/`Trigger.Tim` 仍需穿过 B4 到达 Phase C `BoardProfiles.cs:683,697` 报规范诊断，且 `BoardProfiles.cs:471` `catch` 不捕获 `InvalidOperationException`/`NullReferenceException`，规范要求：
     - `AdcChannel.HwConfig` 检查 `Parent is { IsBound: true }`；
     - `AdcStream.ActualSampleHz` / `FamilyConfig` / `HwConfig` 检查 `Trigger?.Tim is { IsBound: true }`；
     - `FmcSdramSecondary` 始终读取**自身** `BoundClock`（不解引用未绑定的外部 `Parent.SdclkHz`）；
     - 全部子节点在 `Resources`、`Storage`、`HwConfig`、`FamilyConfig`、`MemoryWindows` 中守卫 `Parent is null` 与 `Pin is null`（如 `default(PinSignal)`）。
   - **强制返回序（保持 `/memory-windows` 确定性）**：`Bind()` **必须按 `orderedOrig`（Pass 1 DFS 前序）顺序返回** `[for each n in orderedOrig => remap[n]]`，**严禁**按 Kahn 出队序返回（`BoardProfiles.cs:1151–1253` `BuildMergedMemoryWindows` 不排序 `contributedWindows`，DFS 前序保证 H723 上 `sdram0` 恒在 `ospi0` 之前，见 §9.2）。
4. **Phase B3 — `PlatformCompileContext` 与 Post-Family-Compile `RemapOnly`**：
   - 统一 `IFamilyPackage.CompilePlatformDevices`（Delete First，全仓仅 `UsbDevFamily.cs:72` 一处实现与 `BoardProfiles.cs:393` 一处调用，不保留旧重载）：
     ```csharp
     // namespace CSConfig.NuttX.Families (IFamilyPackage.cs)
     public sealed class PlatformCompileContext
     {
         public Chosen Chosen { get; }
         public Aliases Aliases { get; }
         public string BoardName { get; }
         public bool IsDerived { get; }
         public string BoardSourceFile { get; }
         public string? SourceRootDirectory { get; }
         public void RecordReplacement(IDeviceNode original, IDeviceNode replacement);
         public void MarkPolicyHandled(IChosenPolicy policy);
         internal bool HasPendingReplacements { get; }
         internal IReadOnlyDictionary<IDeviceNode, IDeviceNode> ConsumeReplacements();
         internal bool IsPolicyHandled(IChosenPolicy policy);
     }
     ```
     `IReadOnlyList<IDeviceNode> CompilePlatformDevices(IReadOnlyList<IDeviceNode> devices, PlatformCompileContext compileCtx, ValidationContext ctx) => devices;`
     - `PlatformCompileContext` 内部使用 **`HashSet<IChosenPolicy>(ReferenceEqualityComparer.Instance)`** 跟踪已处理策略（防止值相等的不同 `record` 策略实例互相掩盖），且 `RecordReplacement` 使用 `ReferenceEqualityComparer.Instance`。
     - **跨板 `ValidationContext` 隔离铁律**：`HardwareProfile.From`（`BoardProfiles.cs:1348–1354, 1585–1590`）在主板与全部衍生板间**共享同一个外层 `ctx`**；任何 `CompilePlatformDevices` 实现若需调用 `Claim` / `CheckConsistentValue`，**必须**创建每板局部 `new ValidationContext()` 并在结束后仅转发 `Diagnostics` 至 `ctx`（对齐 `UsbCompositeCompiler.cs:102, 145–151` 与 `BoardProfiles.cs:634, 790–799`）。
   - 在 `BoardProfiles.cs:390–405` 逐族调用后：
     - 若无新增错误且 `compileCtx.HasPendingReplacements`，调用 `PlatformGraphBinder.RemapOnly(devices, compileCtx.ConsumeReplacements(), chip, clock, ctx)`：
       1. 以 `ReferenceEqualityComparer.Instance` 计算受影响节点闭包：凡 `Parent` 或 `DeclaredReferences` 直接命中 `replacements.Keys` 的节点标为 affected，并沿依赖边**传递**扩展（如 `Y -> X -> usb_cdc0`）。
       2. **零开销跳过未受影响节点**：若 affected 为空（含已被 `UsbCompositeCompiler` 更新过 `Parent = usb0'` 的 `usb_cdc0'`），直接原样返回 `devices`（绝不重复克隆 `CompiledTopology`/`CompiledAllocation`/`CompiledVfsPath`）。
       3. 对 affected 子集按 Kahn 拓扑序调用 `bn.Bind(nodeCtx)`，传入 `isRemapOnly: true`（保留已编译状态，仅重映射引用），将 `remap[orig] = updated` 写入映射表，并**严格按输入 `devices` 数组下标位置**替换输出。
     - 全部族循环结束后，**仅在 `if (!hasFatalError)` 时**核查 `chosen.Policies`（已在 Phase B0 拒绝 `Policies is null` 或 `null` 元素；防止前序族失败 `break` 跳过后续族后产生虚假“未识别策略”噪音）：任何未被 `MarkPolicyHandled` 的 `IChosenPolicy` 立即报 `OSCFG_TOPOLOGY: Unrecognized Chosen policy of type '{policy.GetType().Name}'.`（fail-closed）。
   - 已核实 `UsbCompositeCompiler.cs:85–99` 扫描展平后的 `rawDevices` 并按 `fn.Parent is IUsbDeviceNode` 分组，**不依赖** `usbDevBound.Functions`，因此 `UsbDev.Bind` 清空 `Functions` 与 USB 复合编译 100% 兼容。
   - **嵌套与扁平 `Parent` 自然共存**：因 9 个子记录本身持有 `Parent` `init` 属性以支持 `record with` 绑定，作者既可内联嵌套（推荐），亦可在衍生板需要引用父节点变量时写扁平 `Parent = spi4`；只要同一实例不同时出现在嵌套列表与顶层列表即可（零额外兼容代码）。

**方案对比（为何选择每板不可变绑定克隆）**：

| 候选方案 | 优点 | 致命缺陷 | 结论 |
|---|---|---|---|
| **A. `PlatformGraphBinder` 每板不可变绑定克隆（选用）** | 零线程局部状态；天然并发安全；`IDeviceNode` 零接口破坏；顺带根治 `Fdcan` / `Ltdc` 跨板共享状态污染；单测 `.Bind(chip, clock)` 1 行 | 仅需 2 个极简接口 + ~140 行通用绑定器 | **采纳** |
| B. `AsyncLocal<(IChip, IClockPlan)>` 隐式环境作用域 | 节点无需存 `boundClock` 字段 | 离开 `using` 块后读取 `profile.MainPlatform.Devices[i].HwConfig` 崩溃；无法解决嵌套 `Parent` 绑定与 `Fdcan`/`Ltdc` 跨板隔离 | 拒绝 |
| C. 将 `(IChip, IClockPlan)` 透传至 `IDeviceNode` 所有方法 | 显式纯函数 | 破坏 `IDeviceNode` 及 `Hardware`/`Codegen`/`NuttX` 全部调用点与所有测试桩；仍需单独解决嵌套 `Parent` 与 `CRefNode` 重映射 | 拒绝 |

### 3.5 `Fdcan` 共享 Message RAM 与 `Ltdc` 联合 PLL3 求解的跨板隔离

v2 中 `Stm32H7FdcanNode.CompileSharedMessageRam`（`Stm32H7FdcanNode.cs:575`）与 `Stm32H7LtdcNode.ApplySolvedPll3`（`Stm32H7LtdcNode.cs:245`）均**原地写入私有字段**。在 v3 中，主板与衍生板经过 Phase B 后持有各自独立的 `Fdcan`/`Ltdc` 克隆实例：

```mermaid
sequenceDiagram
  participant Snap as BoardDefinition Snapshot
  participant Main as MainPlatform (can0, can1, lcd0)
  participant Der as DerivedPlatform (can1 only, lcd0_480)
  participant Fw as BuildFirmwareObjects

  Snap->>Main: PlatformGraphBinder.Bind() -> clones m_can0, m_can1, m_lcd0
  Snap->>Der: PlatformGraphBinder.Bind() -> clones d_can1, d_lcd0 (Panel=480x272)
  Note over Snap: Snapshot stays 100% immutable (boundClock=null, msgRamOffset=0, solvedPll3=null)
  Main->>Main: Validate() -> CompileSharedMessageRam: m_can0=0W, m_can1=928W
  Der->>Der: Validate() -> CompileSharedMessageRam: d_can1=0W (m_can1 stays 928W!)
  Main->>Main: ValidateDisplayBandwidth() -> m_lcd0 lazy single-board PLL3 solve
  Der->>Der: ValidateDisplayBandwidth() -> d_lcd0 lazy single-board PLL3 solve
  Fw->>Main: ApplySolvedPll3(mainR, mainHz) on m_lcd0 only
  Fw->>Der: ApplySolvedPll3(derR, derHz) on d_lcd0 only
  Note over Main,Der: Concurrent DTB serialization is 100% race-free
```

- **`Ltdc` 懒求解与 `SolvedPll3` 自标记不变量（零手写拷贝构造、零 `CS9035`、指针原子替换）**：
  - `private sealed record SolvedPll3(Ltdc Owner, RgbPanel Panel, uint Pll3R, uint ActualPclkHz);` + `private SolvedPll3? solvedPll3Override;`（`ApplySolvedPll3` 原子写入 `new SolvedPll3(this, Panel, r, hz)`，在 64 位 CLR 上为天然指针原子交换；**不手写拷贝构造**，完全沿用 Roslyn 合成拷贝构造，避免 `CS9035` 与未来新增字段漏拷风险）。
  - `EffectivePll3R` 与 `EffectivePixelClockHz`：仅当 `solvedPll3Override is { } s && ReferenceEquals(s.Owner, this) && ReferenceEquals(s.Panel, Panel)` 时返回缓存值；任何 `lcd0 with { ... }` 立即因 `s.Owner != this` 自动失效，且 `!ctx.IsRemapOnly` 的 `Bind()` 顺带将其置 `null` 释放旧引用。未命中时对已绑定 `BoundClock` 懒调用 `TrySolveSingleBoard(BoundClock, Name, Panel)`（`BoundClock is null` 且仅读 `DisplayNodeBase.PixelClockHz` 时返回 `Panel.PclkTypHz`）。
  - 因此单板校验期（`DisplayFamily.ValidateDisplayBandwidth`）与联合求解期（`BuildFirmwareObjects`）行为与 v2 **100% 一致**。
- **`Fdcan` `(Owner, ...)` 自标记不变量**：
  - `private (Fdcan Owner, ushort Offset, ushort Words)? compiledMessageRam;`（`CompileSharedMessageRam` 按 `Stm32H7FdcanNode.cs:209–210` 钳位至 `ushort` 写入 `(this, offset, words)`；`EffectiveMessageRamOffset` 在未命中 `ReferenceEquals(m.Owner, this)` 时返回 `(ushort)0`，**`EffectiveMessageRamWords` 在未命中或 `m.Words == 0` 时回落 `ComputeMessageRamWords()`**，严格对齐活代码 `Stm32H7FdcanNode.cs:91–92, 330–331`；`!ctx.IsRemapOnly` 的 `Bind()` 置 `null`）。即便单测在 `Validate()` 后直接 `boundCan0 with { Name = "can1" }` 不重新调用 `Bind()`，也不会继承 `can0` 的偏移；因 `Fdcan` 已覆写 `GetHashCode() => RuntimeHelpers.GetHashCode(this);`，自引用元组对哈希/相等/`ToString` 零副作用。

### 3.6 独立单元测试绑定人体工学

全仓经核实共有 **40 处**独立 `node.Validate(ctx)` 调用分布在 **8 个**测试文件中（精确清单见 §10.1）。在 `CSConfig.Hardware` 提供极简扩展方法：

```csharp
using System.Runtime.CompilerServices;

namespace CSConfig.Hardware;

public static class DeviceNodeBindingExtensions
{
    public static TNode Bind<TNode>(this TNode node, IChip chip, IClockPlan? clock = null)
        where TNode : class, IBindableDeviceNode;

    public static IReadOnlyList<IDeviceNode> BindGraph(
        this IEnumerable<IDeviceNode> devices,
        IChip chip,
        IClockPlan clock,
        ValidationContext? ctx = null);

    public static TNode FromHere<TNode>(
        this TNode node,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        where TNode : DeviceNode =>
        node with
        {
            Source = new SourceRef(
                string.IsNullOrWhiteSpace(callerFile) ? "board.cs" : callerFile,
                string.IsNullOrWhiteSpace(callerMember)
                    ? (string.IsNullOrWhiteSpace(node.Name) ? nameof(BoardDefinition.Devices) : node.Name)
                    : callerMember)
        };
}
```

- **需时钟节点**（`Uart`、`Spi`、`I2c`、`Fdcan`、`FmcSdram`、`FmcSdramSecondary`、`OspiFlash`、`Sdmmc`、`Tim`、`Adc`、`AdcStream`、`Ltdc`、`Eth`、`UsbDev`）：未绑定 `Clock` 时访问时钟派生属性或 `Validate(ctx)` 立即抛出清晰 `InvalidOperationException("Device 'uart0' is not bound to a clock plan. Load via HardwareProfile.From(board) or call node.Bind(chip, clock) in unit tests.")`（fail-fast，绝不静默返回 0 Hz；其中跨节点读时钟如 `AdcChannel.HwConfig` / `AdcStream.ActualSampleHz` 须先守卫 `IsBound`，见 §3.4）。
- **无时钟节点**（`Gpio`、`Dma2d`）：在 `BoardDefinition` 编译时 `PlatformGraphBinder` **必然**注入 `boundPart = board.Chip`，确保跨芯片误配（如 `H743` 板上挂 `H723.DMA2D`）100% 检出；独立单测可直接 `new Gpio(...).Validate(ctx)`（回落 `Pin.Part` / `Instance.Part`），也可显式 `new Dma2d("gfx0", H723.DMA2D).Bind(H743).Validate(ctx)` 测跨芯片报错。

---

## 4. 代数类型系统：让非法状态不可表示

### 4.1 传输模式代数（`nuttx/tools/CSConfig/Hardware/IoMode.cs`）

全部类型位于 `CSConfig.Hardware`，零芯片/架构/外设族概念，零禁用关键字，且板级代码**永远不写 `<ChipDmaStream>`**。3 个零尺寸哨兵 token 嵌套在 `public static class Io` 内并标注 `[EditorBrowsable(EditorBrowsableState.Never)]`（保持 `public` 以便第三方 SoC 扩展自定义载体 struct，同时不污染 `board.cs` 顶层补全），因此 `CSConfig.Hardware` 顶层仅暴露 **6 个公开类型**（5 个载体 struct + `Io`）：

```csharp
using System.ComponentModel;

namespace CSConfig.Hardware;

/// <summary>Poll or Irq only (default = Poll). Rejects DMA at compile time.</summary>
public readonly record struct PollOrIrq
{
    private readonly byte encoded; // 0 = Poll, 1 = Irq
    private PollOrIrq(byte encoded) => this.encoded = encoded;
    public TransportMode Mode => encoded == 1 ? TransportMode.Irq : TransportMode.Poll;
    public static implicit operator PollOrIrq(Io.PollToken _) => new(0);
    public static implicit operator PollOrIrq(Io.IrqToken _) => new(1);
}

/// <summary>Irq or built-in DMA only (default = Irq, enabling CS1736-safe '= default'). Rejects Poll at compile time.</summary>
public readonly record struct IrqOrDma
{
    private readonly byte encoded; // 0 = Irq, 1 = Dma
    private IrqOrDma(byte encoded) => this.encoded = encoded;
    public TransportMode Mode => encoded == 1 ? TransportMode.Dma : TransportMode.Irq;
    public static implicit operator IrqOrDma(Io.IrqToken _) => new(0);
    public static implicit operator IrqOrDma(Io.InternalDmaToken _) => new(1);
}

/// <summary>Poll, Irq, or built-in master DMA (default = Poll). Rejects external DMA channel tokens at compile time.</summary>
public readonly record struct InternalIo
{
    private readonly TransportMode mode; // default(TransportMode) == Poll (0)
    private InternalIo(TransportMode mode) => this.mode = mode;
    public TransportMode Mode => mode;
    public static implicit operator InternalIo(Io.PollToken _) => new(TransportMode.Poll);
    public static implicit operator InternalIo(Io.IrqToken _) => new(TransportMode.Irq);
    public static implicit operator InternalIo(Io.InternalDmaToken _) => new(TransportMode.Dma);
}

/// <summary>Single-direction Poll, Irq, or external DMA bound to a non-null channel token (default = Poll).</summary>
public readonly record struct IoMode<TDma> where TDma : class
{
    private IoMode(TransportMode mode, TDma? channel) => (Mode, Channel) = (mode, channel);
    public TransportMode Mode { get; }
    public TDma? Channel { get; }

    public static IoMode<TDma> Dma(TDma channel) =>
        new(TransportMode.Dma, channel ?? throw new ArgumentNullException(nameof(channel)));

    public static implicit operator IoMode<TDma>(Io.PollToken _) => new(TransportMode.Poll, null);
    public static implicit operator IoMode<TDma>(Io.IrqToken _) => new(TransportMode.Irq, null);
}

/// <summary>Full-duplex Poll, Irq, or external DMA bound to a non-null (rx, tx) channel pair (default = Poll).</summary>
public readonly record struct DuplexIo<TDma> where TDma : class
{
    private DuplexIo(TransportMode mode, TDma? rx, TDma? tx) => (Mode, Rx, Tx) = (mode, rx, tx);
    public TransportMode Mode { get; }
    public TDma? Rx { get; }
    public TDma? Tx { get; }

    public static DuplexIo<TDma> Dma(TDma rx, TDma tx) => new(
        TransportMode.Dma,
        rx ?? throw new ArgumentNullException(nameof(rx)),
        tx ?? throw new ArgumentNullException(nameof(tx)));

    public static implicit operator DuplexIo<TDma>(Io.PollToken _) => new(TransportMode.Poll, null, null);
    public static implicit operator DuplexIo<TDma>(Io.IrqToken _) => new(TransportMode.Irq, null, null);
}

/// <summary>Unified non-generic transport DSL entry point.</summary>
public static class Io
{
    [EditorBrowsable(EditorBrowsableState.Never)]
    public readonly struct PollToken;

    [EditorBrowsable(EditorBrowsableState.Never)]
    public readonly struct IrqToken;

    [EditorBrowsable(EditorBrowsableState.Never)]
    public readonly struct InternalDmaToken;

    public static PollToken Poll => default;
    public static IrqToken Irq => default;

    // Method syntax (not property) because C# forbids overloading a property name with Dma<TDma>(...) methods.
    public static InternalDmaToken Dma() => default;
    public static IoMode<TDma> Dma<TDma>(TDma channel) where TDma : class => IoMode<TDma>.Dma(channel);
    public static DuplexIo<TDma> Dma<TDma>(TDma rx, TDma tx) where TDma : class => DuplexIo<TDma>.Dma(rx, tx);
}
```

**C# 14 类型推导与 7 种能力矩阵验证**：

| 能力档位 | 属性类型 | 合法写法（零泛型参数） | 编译期直接拒绝的非法写法 | 适用节点 |
|---|---|---|---|---|
| 1. `Poll \| Irq` | `PollOrIrq` | `Io.Poll`、`Io.Irq` | `Io.Dma()`、`Io.Dma(s)`、`Io.Dma(r, t)` | `OspiFlash.Transfer`、`Fdcan.Transfer` |
| 2. `Irq \| 内置 DMA` | `IrqOrDma` | `Io.Irq`、`Io.Dma()`、`default` (=Irq) | `Io.Poll`、`Io.Dma(s)`、`Io.Dma(r, t)` | `UsbPhy.EmbeddedFs(..., transfer: ...)` |
| 3. `Poll \| Irq \| 内置 DMA` | `InternalIo` | `Io.Poll`、`Io.Irq`、`Io.Dma()` | `Io.Dma(s)`、`Io.Dma(r, t)` | `Sdmmc.Transfer` |
| 4. `Poll \| Irq \| 单路外置 DMA` | `IoMode<ChipDmaStream>` | `Io.Poll`、`Io.Irq`、`Io.Dma(s)` | `Io.Dma()`、`Io.Dma(r, t)` | `Uart.TxIo`、`Uart.RxIo`、`Adc.Transfer` |
| 5. `Poll \| Irq \| 双工外置 DMA` | `DuplexIo<ChipDmaStream>` | `Io.Poll`、`Io.Irq`、`Io.Dma(rx: r, tx: t)` | `Io.Dma()`、`Io.Dma(s)` | `Spi.Transfer`、`I2c.Transfer` |
| 6. 强制单路外置 DMA | `required ChipDmaStream` | `H723.DMA1.Stream6` | `Io.Poll`、`Io.Irq`、`null` | `AdcStream.Dma` |
| 7. 强制内置 DMA | 无传输属性 | （不变量，无需书写） | 任何非 DMA 配置 | `UsbPhy.UlpiHs`、`Eth`、`Ltdc`、`Dma2d` |

- **重载零歧义**：`Io.Dma` 三个重载参数个数分别为 `0`、`1`、`2`，C# 重载决议严格正交。
- **默认值 100% 合法**：`default(PollOrIrq) == Poll`、`default(IrqOrDma) == Irq`、`default(InternalIo) == Poll`、`default(IoMode<T>) == (Poll, null)`、`default(DuplexIo<T>) == (Poll, null, null)`；`Mode == Dma && Channel is null` 数学上不可构造。
- **目标类型条件表达式**：`cond ? Io.Irq : Io.Dma(s)` 按 C# 9+ target-typed conditional 规则两分支各自隐式转换至 `IoMode<ChipDmaStream>`，完全合法。
- **语法与命名参数规范**：
  - `Io.Poll` / `Io.Irq` 为零参属性，而 `Io.Dma()` 为零参方法（因 C# 禁止同名属性与 `Dma<TDma>(...)` 方法重载）。
  - 双参 **`Io.Dma(rx: ..., tx: ...)` 强制推荐使用命名参数**（因 `Uart`/`Fdcan` 习惯 `Tx` 在前 `Rx` 在后，而 `DuplexIo` 形参为 `(TDma rx, TDma tx)` 且两参数同类型，在支持 DMAMUX 的芯片上位置反序不会报路由错；命名参数彻底消除静默互换风险）。

### 4.2 信号极性原语（`nuttx/tools/CSConfig/Hardware/PinSignal.cs`）

```csharp
namespace CSConfig.Hardware;

public enum SignalPolarity : byte
{
    ActiveHigh = 0,
    ActiveLow = 1
}

/// <summary>Chip-independent pin + electrical polarity pair for cross-vendor device packages.</summary>
public readonly record struct PinSignal(IPin Pin, SignalPolarity Polarity)
{
    public bool IsActiveLow => Polarity == SignalPolarity.ActiveLow;
}

/// <summary>Strongly typed pin + electrical polarity pair preserving SoC pin type safety.</summary>
public readonly record struct PinSignal<TPin>(TPin Pin, SignalPolarity Polarity)
    where TPin : class, IPin
{
    public bool IsActiveLow => Polarity == SignalPolarity.ActiveLow;

    // Solves lack of C# struct covariance without triggering CS0552 (no interface conversion).
    public static implicit operator PinSignal(PinSignal<TPin> signal) =>
        new(signal.Pin, signal.Polarity);
}

public static class PinSignalExtensions
{
    public static PinSignal<TPin> ActiveLow<TPin>(this TPin pin) where TPin : class, IPin =>
        new(pin ?? throw new ArgumentNullException(nameof(pin)), SignalPolarity.ActiveLow);

    public static PinSignal<TPin> ActiveHigh<TPin>(this TPin pin) where TPin : class, IPin =>
        new(pin ?? throw new ArgumentNullException(nameof(pin)), SignalPolarity.ActiveHigh);
}
```

**为何故意不提供 `implicit operator PinSignal<TPin>(TPin)`**：
- 若裸 `H723.PE4` 隐式转为 `ActiveHigh`，在 SPI 片选（`Cs = H723.PE4`）、按键、复位脚、SD 卡检测脚等天然多为低电平有效的电路上会**静默反相极性**。
- 统一书写 `.ActiveLow()` / `.ActiveHigh()` 仅增 12–13 字符，比旧写法 `activeLow: true` / `cdActiveLow: true` 更短，且彻底消灭极性反转隐患。
- `H723.PE4.ActiveLow()` 返回 `PinSignal<ChipPin>`，既可直接赋给 `Sdmmc.CardDetect`（`PinSignal<ChipPin>?`，经 C# 提升转换）和 `Gpio.Led(...)`（`PinSignal<ChipPin>`），也可经 `implicit operator PinSignal` 直接赋给芯片无关的 `W25qxx.Cs`（`PinSignal`）。
- 校验器仍对 `default(PinSignal)`（`Pin is null`）报 `OSCFG_PIN_CONFLICT`；同时 `W25qxx`、`Sdmmc`、`Gpio` 等节点的 `Resources` / `HwConfig` 在 `Pin is null` 时安全跳过该引脚而不抛出未捕获 `NullReferenceException`（保障 Phase B4 Pass 2 安全穿过至 `Validate()`）。

### 4.3 `UsbPhy` 与 `ChipPin? VbusSense`

```csharp
public abstract record UsbPhy
{
    private UsbPhy() { }
    public abstract UsbPhyKind Kind { get; }
    public abstract TransportMode Transport { get; }

    public sealed record EmbeddedFsPhy(
        ChipPin Dm,
        ChipPin Dp,
        IrqOrDma Transfer = default, // default == TransportMode.Irq (CS1736 safe)
        ChipPin? Id = null,
        ChipPin? Sof = null) : UsbPhy
    {
        public override UsbPhyKind Kind => UsbPhyKind.EmbeddedFs;
        public override TransportMode Transport => Transfer.Mode;
    }

    public sealed record UlpiHsPhy(
        ChipPin Ck,
        ChipPin Stp,
        ChipPin Dir,
        ChipPin Nxt,
        IReadOnlyList<ChipPin> Data) : UsbPhy
    {
        public override UsbPhyKind Kind => UsbPhyKind.ExternalUlpiHs;
        public override TransportMode Transport => TransportMode.Dma; // Invariant!
    }

    public static UsbPhy EmbeddedFs(
        ChipPin dm, ChipPin dp, IrqOrDma transfer = default, ChipPin? id = null, ChipPin? sof = null) =>
        new EmbeddedFsPhy(dm, dp, transfer, id, sof);

    public static UsbPhy UlpiHs(
        ChipPin ck, ChipPin stp, ChipPin dir, ChipPin nxt, IReadOnlyList<ChipPin> data) =>
        new UlpiHsPhy(ck, stp, dir, nxt, data);
}
```

- 消灭 `Stm32H7UsbDevNode.cs:56–77` 的 16 个互斥可空引脚字段与 `bool vbusSensing` 冗余布尔：`VbusSense` 非空即启用 `vbus_sensing_enable = true` 并申请 VBUS 引脚资源，`VbusSense == null` 即关闭。
- `UlpiHs` 在类型层面锁定 `TransportMode.Dma`（对应 `Stm32H7UsbDevNode.cs:456` 硬件约束），并将 `d0..d7` 8 个散列参数收敛为 `Data: [d0..d7]`（校验 `Data.Count == 8`）。

### 4.4 `FmcSdram` 与 `FmcSdramSecondary`

- **主 Bank（`FmcSdram`）自动推导三项物理几何事实**：
  - `BusWidth` ← `Data.Count`（`8 | 16 | 32`，否则 `Validate()` 报 `OSCFG_PIN_CONFLICT`）
  - `RowBits` ← `Address.Count`（`11 | 12 | 13`，否则 `OSCFG_PIN_CONFLICT`）
  - `InternalBanks` ← `BankAddress.Count switch { 1 => 2, 2 => 4, _ => 0 }`（否则 `OSCFG_PIN_CONFLICT`）
  - `ByteMasks.Count` 校验必须等于 `BusWidth / 8`（`1 | 2 | 4`）。
  - **`ColumnBits` 保留为 `required byte ColumnBits { get; init; }`**：因为 SDRAM 行/列地址**时分复用**同一组 `A0..A12` 物理引脚，列宽（8/9/10/11 bit）无法由引脚数唯一确定。
- **双 Bank 从 Bank（`FmcSdramSecondary`）**：
  - 删除 `Create8Bit` / `Create16Bit` / `Create32Bit` / `CreateSecondaryBank` 以及 `bool sharedBusPins` 与 4 个可空总线控制脚（`Sdclk?`/`Sdnras?`/`Sdncas?`/`Sdnwe?`）。
  - 主 `FmcSdram` 的全部总线引脚均为非空 `required`，并暴露 `public FmcSdramSecondary? SecondaryBank { get; init; }`（通过 `IHasChildDevices` 展平，也支持扁平 `Parent = bank1`）。
  - `FmcSdramSecondary` 仅声明从 Bank 独占的 `Bank`、`Sdcke`、`Sdne`、`ColumnBits`、`Timing` 等属性；`byte? BusWidth`、`byte? RowBits`、`byte? InternalBanks` 默认继承 `PrimaryBank`（支持 H7 异构双 Bank 显式覆写），且**读取自身 `BoundClock`**（不解引用可能未绑定的外部 `Parent.SdclkHz`），输出完全相同的 `DriverRef`（`"stm32h7_fmc_sdram_driver"`）、`InitLevel.SocCore` 与 `stm32h7_fmc_sdram_driver_config_t`。二者共用 `private protected` 公共基记录 `FmcSdramBase`（或 `internal static FmcSdramHelpers`）承接时序/刷新计数/`MemoryWindows`/`HwConfig` 生成，**零代码拷贝粘贴**。
- **Pass 2 非法引脚列表守卫**：`FmcSdram`、`FmcSdramSecondary`、`OspiFlash` 与 `UsbPhy.UlpiHsPhy` 在 `Resources`/`HwConfig`/`MemoryWindows` 求值中均守卫 `null` 列表、`null` 元素及非法引脚长度（例如 `Data = []` 时返回安全占位/空集，由 `Validate()` 统一报 `OSCFG_PIN_CONFLICT`）。

### 4.5 `Sdmmc` 纯硬件声明与 OS POSIX VFS 桥接分层（`USER-1`）

**硬件层极简声明（零 OS/POSIX 耦合）**：
- `public required IReadOnlyList<ChipPin> Data { get; init; }` 自动推导 `BusWidth`：`1 → Width1Bit`、`4 → Width4Bit`、`8 → Width8Bit`（其他长度或空/含 `null` 列表在 `Resources`/`HwConfig` 安全降级，并由 `Validate()` 报 `OSCFG_PIN_CONFLICT`）。删除 `Create1Bit` / `Create4Bit` / `Create8Bit` 与 `d0..d7` 8 个散列参数。
- `public PinSignal<ChipPin>? CardDetect { get; init; }` 取代 `(cd, cdActiveLow)`；`public PinSignal<ChipPin>? WriteProtect { get; init; }` 取代 `(wp, wpActiveLow)`。
- **懒 `EffectiveBounceSectors`（修复 `BlockNodeBase` `uint` vs `uint?` 与 `with` 失真）**：
  - `BlockNodeBase` 声明 `public uint? BounceSectors { get; init; }`、`protected virtual uint DefaultBounceSectorsForTransport => 0u;`、`public uint EffectiveBounceSectors => BounceSectors ?? DefaultBounceSectorsForTransport;`；
  - `SdmmcSlotNodeBase` 覆写 `protected override uint DefaultBounceSectorsForTransport => Transport == TransportMode.Dma ? BlockFamily.DefaultBounceSectors : 0u;`；
  - 于是 `dmaSd with { Transfer = Io.Irq }` 自动得 `EffectiveBounceSectors == 0u`（不触发 `BlockFamily.cs:683` 误报），显式 `{ Transfer = Io.Irq, BounceSectors = 4u }` 仍精确报错，显式 `{ Transfer = Io.Dma(), BounceSectors = 0u }` 仍可关闭弹跳缓冲，普通 `BlockNodeBase` 测试桩默认仍为 `0u`。
- **DTB 字节等价关键细节**：见 §9.2（`cd_active_low = CardDetect?.IsActiveLow ?? true`、`wp_active_low = WriteProtect?.IsActiveLow ?? false`）。

**OS POSIX VFS 桥接剥离（`USER-1` — 删除硬件 `VfsPath`）**：
- POSIX VFS 块设备暴露（`/dev/sd0`）属于 **OS 运行期桥接策略**，绝非硅片/PCB 物理接线属性。从 `Sdmmc`、`SdmmcSlotNodeBase`、`BlockNodeBase` 公开声明 API 中**彻底删除 `VfsPath`**，仅保留 `internal string? CompiledVfsPath { get; init; }`（在 `!ctx.IsRemapOnly` 的 `BlockNodeBase.Bind()` 中强制清零，杜绝跨板/拷贝残留）与 `public string EffectiveVfsPath => CompiledVfsPath ?? string.Empty;`。
- **严格零边界泄露的两层契约**：
  1. **`CSConfig.Hardware/BoardContracts.cs`**（100% OS/POSIX/VFS/外设/厂商中立，仅增 3 行，源码含注释与 PE 零禁用词）：
     ```csharp
     namespace CSConfig.Hardware;

     /// <summary>Marker contract for host-defined runtime policies attached to <see cref="Chosen"/>.</summary>
     public interface IChosenPolicy
     {
         SourceRef? Source { get; }
     }

     public sealed record Chosen
     {
         public string? Console { get; init; }
         public IReadOnlyList<IChosenPolicy> Policies { get; init; } = [];
         public SourceRef? Source { get; init; }
     }
     ```
  2. **`CSConfig.NuttX.Families/BlockFamily.cs`**（复用板级已有的 `using CSConfig.NuttX.Families;`，零新增 `using`）：
     ```csharp
     using System.Runtime.CompilerServices;
     using CSConfig.Hardware;

     namespace CSConfig.NuttX.Families;

     public sealed record BlockVfsBridge(
         string Target,
         string? Path = null,
         SourceRef? Source = null) : IChosenPolicy;

     public static class PosixVfs
     {
         /// <summary>
         /// Exposes a typed block device through the NuttX POSIX VFS bridge.
         /// <paramref name="target"/> accepts either a device name (e.g. "sd0") or board alias (e.g. "sdcard").
         /// When <paramref name="path"/> is null, defaults to <c>"/dev/" + device.Name</c>.
         /// </summary>
         public static BlockVfsBridge Block(
             string target,
             string? path = null,
             [CallerFilePath] string file = "",
             [CallerMemberName] string member = "") =>
             new(target, path, new SourceRef(file, member));
     }
     ```
- **`BlockFamily.CompilePlatformDevices` 精确编译规则（Phase B3）**：
  1. 若 `compileCtx.Chosen.Policies` 不含 `BlockVfsBridge`，直接原样返回 `devices`（零开销）。
  2. 预建**重名安全索引**（因 Phase B3 早于 Phase C 重名检查且无 `try/catch`，**严禁 `ToDictionary`**）：
     - `indexByName : Dictionary<string, int>(Ordinal)` + `ambiguousNames : HashSet<string>(Ordinal)`：遍历原始 `devices[i]`，用 `TryAdd(d.Name, i)` 登记，冲突则加入 `ambiguousNames`（**保持原下标，不随克隆改写**）；
     - `aliasToTarget : Dictionary<string, string>(Ordinal)` + `ambiguousAliases : HashSet<string>(Ordinal)`：遍历原始 `compileCtx.Aliases` 条目（跳过 `null`/空名），用 `TryAdd(e.Name, e.Target)` 登记，若重复键指向不同目标（或任意重复键）则加入 `ambiguousAliases`；
     - `bridgedIndices = new HashSet<int>()`（按设备数组下标去重，防止克隆后经别名二次命中绕过检测）；
     - **`var boardVfsCtx = new ValidationContext();`**（**每板独立局部校验上下文**，防止污染跨板共享 `ctx`！）。
  3. 遍历 `BlockVfsBridge` 条目，并调用 `compileCtx.MarkPolicyHandled(bridge)`（引用相等集合）。诊断位置 `diagSrc`：取 `fallbackSrc = new SourceRef(compileCtx.BoardSourceFile, nameof(BoardDefinition.Chosen))`；若 `bridge.Source` 为 `null` 或 `File` 为空则用 `fallbackSrc`；否则经 `EmitterHelpers.NormalizeSourceRef(bridge.Source, compileCtx.SourceRootDirectory)` 归一（若 `compileCtx.IsDerived` 且非衍生板文件所有，自动归一至 `fallbackSrc`）。
  4. 目标解析（**fail-closed 零歧义**）：空/空白 `Target` 报 `OSCFG_TOPOLOGY`；若 `ambiguousNames.Contains(target)` 或 `ambiguousAliases.Contains(target)` 直接报 `OSCFG_TOPOLOGY` 歧义错误；同时查 `indexByName[target]` 与 `aliasToTarget[target]`——若**两者皆命中且 `aliasTarget != devices[nameIdx].Name`**（自别名 `"sd0" -> "sd0"` 合法），报 `OSCFG_TOPOLOGY` 歧义错误；若通过别名解析且 `ambiguousNames.Contains(aliasTarget)` 亦报 `OSCFG_TOPOLOGY`；否则定位唯一 `targetIndex`。
  5. 缺失目标报 `OSCFG_TOPOLOGY: Block VFS bridge target '{target}' was not found on board '{BoardName}'.`（`IsDerived == true` 时附提示：若衍生板有意移除该设备请覆写 `Chosen`）。
  6. 非 `block` 族设备（`devices[targetIndex] is not BlockNodeBase blockDev`）报 `OSCFG_TOPOLOGY` 类型不匹配错误；若 `!bridgedIndices.Add(targetIndex)`（如同时写 `PosixVfs.Block("sd0")` 与 `PosixVfs.Block("sdcard")`），报 `OSCFG_TOPOLOGY: Block device '{blockDev.Name}' is bridged to POSIX VFS more than once.`。
  7. 路径推导：若 `bridge.Path is ""`（显式空串）报 `OSCFG_TOPOLOGY`（如需纯裸 `/dev/typed/<name>`，直接省略 `PosixVfs.Block(...)`）；否则 `resolvedPath = bridge.Path ?? $"/dev/{blockDev.Name}"`。
  8. **每板隔离路径校验**：将校验逻辑抽为 `internal static void ValidateVfsPath(string? vfsPath, string deviceName, SourceRef source, ValidationContext ctx)`（与内核 `nuttx/drivers/typed/block/block.c:is_valid_vfs_path` 逐条锁步：`"/dev/"` 前缀、非空后缀、排除 `"/dev/typed"` 及子路径、禁尾 `'/'`、禁 `'//'`/`'.'`/`'..'`、仅 `[A-Za-z0-9_.-]`、单段 `<= 31` 字符、本板 `vfs-path` 去重与 `vfs-inode-kind` 目录/块冲突）。在 `CompilePlatformDevices` 中**仅传入局部 `boardVfsCtx`**，循环末尾**仅将 `boardVfsCtx.Diagnostics` 转发回外层 `ctx`**（严禁向跨板共享 `ctx` 写入 `Claim`/`CheckConsistentValue`，对齐 `UsbCompositeCompiler.cs:102, 145–151`；确保 `ics-stm32h723zg` 与 `ics-stm32h723zg-b` 共用 `/dev/sd0` 零误报！）。`BlockNodeBase.Validate(localCtx)` 继续在每板独立 `localCtx`（`BoardProfiles.cs:634`）中登记，保留跨族 `/dev/*` inode 冲突检查。
  9. 生成不可变克隆 `updated = blockDev.WithCompiledVfsPath(resolvedPath)`（`this with { CompiledVfsPath = resolvedPath }`，**零修改共享 `Base.Device("sd0")`**），调用 `compileCtx.RecordReplacement(blockDev, updated)` 并写入输出数组 `result[targetIndex] = updated`。
  10. 省略 `PosixVfs.Block(...)` 时 `CompiledVfsPath == null` → `EffectiveVfsPath == ""` → `FamilyConfig` 发射 `vfs_path = ""`（纯裸 `/dev/typed/<name>`，零 VFS/FAT 耦合）；桥接时发射 `vfs_path = "/dev/sd0"`，**DTB `/chosen` 节点保持仅含 `console` + `console-phandle` 不变** → **锁定 `board.dtb` SHA-256 100% 逐字节一致，C 运行时与 `CSConfig.Wpf`（`BlockFamily.DescribeDevice` 仍读 `EffectiveVfsPath`）0 行改动**！
- **用法对照**：
  ```csharp
  // 1) 主板默认暴露 /dev/sd0（由设备名自动推导，硬件 Sdmmc 零 VFS 字段）
  public override Chosen Chosen => new() { Console = "uart0", Policies = [PosixVfs.Block("sd0")] };

  // 2) 通过别名暴露并覆写自定义路径
  public override Chosen Chosen => new() { Console = "uart0", Policies = [PosixVfs.Block("sdcard", "/dev/mmcsd0")] };

  // 3) 衍生板 board_b：省略 override Chosen，自动继承 Base.Chosen（Console + /dev/sd0）
  // 4) 衍生板 C（纯裸 /dev/typed/sd0，零 VFS/FAT 耦合）：
  public override Chosen Chosen => Base.Chosen with { Policies = [] };
  ```
- **跨 OS 扩展性**：未来 `CSConfig.NuttX` 可按需增加 `PosixVfs.AutoMount(...)`、`PosixVfs.Tty(...)`，其他 OS 宿主（Zephyr/FreeRTOS/裸机）可挂接各自 `IChosenPolicy`，**`CSConfig.Hardware` 零行改动**。

### 4.6 `LtdcPins`

- `Stm32H7LtdcPins` 更名为 `LtdcPins`（`sealed record`），删除 `Rgb888`/`Rgb666`/`Rgb565` 三个静态工厂，`BusFormat` 由 `(Red.Count, Green.Count, Blue.Count)` 自动推导（`Red`/`Green`/`Blue` 为 `null` 或含 `null` 元素时安全返回 `null`，`Resources`/`HwConfig` 不抛 NRE）：
  - `(8, 8, 8) → Rgb888`（偏移 `0, 0, 0`）
  - `(6, 6, 6) → Rgb666`（偏移 `2, 2, 2`）
  - `(5, 6, 5) → Rgb565`（偏移 `3, 2, 3`）
  - 其余组合返回 `null`，`Ltdc.Validate()` 报 `OSCFG_PIN_CONFLICT` 并列出实测 `(R, G, B)` 线数。
- 信号打包顺序保持 `[LTDC_CLK, LTDC_HSYNC, LTDC_VSYNC, LTDC_DE, R*, G*, B*]`（`Stm32H7LtdcNode.cs:95–120`）。

### 4.7 中立 `GpioMode` / `GpioIrq`（`CSConfig.NuttX.Families`）与 ST `Gpio` 预设

为彻底避免 NXP/ESP32/Renesas/PowerPC 未来重复拷贝 `GpioMode`，将**芯片无关的电气逻辑模式与去抖中断**置于 **`nuttx/tools/CSConfig/Hosts/NuttX/Families/GpioFamily.cs`**（`namespace CSConfig.NuttX.Families`），剥离 STM32 专有 `PinSpeed`（`Stm32H7Providers.cs:22`）与 Cortex-M NVIC `Priority = 10`：

```csharp
namespace CSConfig.NuttX.Families;

// Deliberately a reference type (`sealed record`, NOT `record struct`) per T14 / ECMA-334 §12.8.17.2.4:
// on `GpioIrq? irq = null`, `irq: new()` yields non-null `new GpioIrq(0)` and `irq: new(20)` yields
// non-null `new GpioIrq(20)` (a `Nullable<struct>` would silently evaluate `new()` to `null`!).
public sealed record GpioIrq(uint DebounceMs = 0);

public abstract record GpioMode
{
    private GpioMode() { }

    public sealed record OutputMode(
        bool InitialActive = false,
        GpioDrive Drive = GpioDrive.PushPull,
        GpioPull Pull = GpioPull.None) : GpioMode;

    public sealed record InputMode(
        GpioPull Pull = GpioPull.None,
        GpioIrq? Irq = null) : GpioMode;

    public static GpioMode Output(bool initialActive = false, GpioPull pull = GpioPull.None) =>
        new OutputMode(initialActive, GpioDrive.PushPull, pull);

    public static GpioMode OpenDrain(bool initialActive = false, GpioPull pull = GpioPull.None) =>
        new OutputMode(initialActive, GpioDrive.OpenDrain, pull);

    public static GpioMode Input(GpioPull pull = GpioPull.None, GpioIrq? irq = null) =>
        new InputMode(pull, irq);
}
```

- 在类型层面彻底消灭 4 类非法组合：`Output + EnableIrq`、`Output + DebounceMs > 0`、`Input + OpenDrain`、`Input + InitialActive`；`GpioIrq` 采用 `sealed record` 引用类型（Host 构建期单次 24 B 对象可忽略），根治 `Nullable<struct>` 下 `irq: new()` 静默为 `null` 与 `irq: new(20)` 报 `CS1503` 的双重陷阱（T14），且 `Priority` 迁出后彻底不存在 `Priority = 0` 未初始化陷阱。
- **芯片电气/中断旋钮留在 `ST.STM32.STM32H7.Host.Gpio`**（与 `Uart.PinSpeed`/`Spi.PinSpeed`/`I2c.PinSpeed`/`Sdmmc.PinSpeed`/`Pwm.Speed` 完全一致）：
  - `public PinSpeed Speed { get; init; } = PinSpeed.Low;`
  - `public byte? IrqPriority { get; init; }`（`public const byte DefaultIrqPriority = 10;`；`EffectiveIrqPriority => Mode is GpioMode.InputMode { Irq: not null } ? (IrqPriority ?? DefaultIrqPriority) : (byte)0;`；`Gpio.Validate()` 在 `Mode` 无中断时若 `IrqPriority is not null` 报 `OSCFG_CONFIG_MISSING`）。
- 单一节点类 `Gpio` 上保留 3 个高辨识度语义预设（均无 `bool enableIrq` 标志）：
  - `Gpio.Led(string name, PinSignal<ChipPin> pin, bool initialOn = false, PinSpeed speed = PinSpeed.Low, ...)`
  - `Gpio.Button(string name, PinSignal<ChipPin> pin, GpioPull pull = GpioPull.Up, uint debounceMs = 20, byte? irqPriority = null, ...)`（默认 `irq: new GpioIrq(debounceMs)` + `IrqPriority = irqPriority`，`EffectiveIrqPriority` 在有中断时默认输出 `10`；从而 `Gpio.Button(...) with { Mode = GpioMode.Input() }` 不会误报 `IrqPriority is not null`！无中断轮询输入直接写 `new Gpio(name, pin, GpioMode.Input(pull: ...))`）
  - `Gpio.Reset(string name, PinSignal<ChipPin> pin, bool assertedInitially = false, GpioDrive drive = GpioDrive.PushPull, GpioPull pull = GpioPull.None, PinSpeed speed = PinSpeed.Low, ...)`

### 4.8 `CanBitRate`（规避 `CanMode` 冲突，零 `CS0534`，封死非法 `dataBps + !brs`）

因 `CanMode`（`Normal | ListenOnly | InternalLoopback | ExternalLoopback`）已存在于 `nuttx/tools/CSConfig/Hosts/NuttX/Families/CanFamily.cs:7`，帧格式与比特率代数类型命名为 **`CanBitRate`**（位于 `CSConfig.NuttX.Families`）。采用**基类 `private CanBitRate(...)` 构造承接全部非抽象只读属性**（杜绝位置 record 5× `CS0534` + `CS0108`），并拆分为 **`Classic` / `Fd` / `FdBrs` 三态**，彻底删除 `bool? brs`：

```csharp
namespace CSConfig.NuttX.Families;

public abstract record CanBitRate
{
    private CanBitRate(
        uint nominalBps,
        uint dataBps,
        uint nominalSamplePointPermille,
        uint dataSamplePointPermille,
        byte maxPayloadBytes,
        bool fdEnabled,
        bool brsEnabled)
    {
        NominalBps = nominalBps;
        DataBps = dataBps;
        NominalSamplePointPermille = nominalSamplePointPermille;
        DataSamplePointPermille = dataSamplePointPermille;
        MaxPayloadBytes = maxPayloadBytes;
        FdEnabled = fdEnabled;
        BrsEnabled = brsEnabled;
    }

    public uint NominalBps { get; }
    public uint DataBps { get; }
    public uint NominalSamplePointPermille { get; }
    public uint DataSamplePointPermille { get; }
    public byte MaxPayloadBytes { get; }
    public bool FdEnabled { get; }
    public bool BrsEnabled { get; }

    public sealed record ClassicRate : CanBitRate
    {
        public ClassicRate(uint nominalBps, uint samplePointPermille = 800)
            : base(nominalBps, nominalBps, samplePointPermille, 750, 8, fdEnabled: false, brsEnabled: false) { }
    }

    public sealed record FdRate : CanBitRate
    {
        public FdRate(uint nominalBps, byte maxPayloadBytes = 64, uint samplePointPermille = 800)
            : base(nominalBps, nominalBps, samplePointPermille, 750, maxPayloadBytes, fdEnabled: true, brsEnabled: false) { }
    }

    public sealed record FdBrsRate : CanBitRate
    {
        public FdBrsRate(
            uint nominalBps,
            uint dataBps,
            byte maxPayloadBytes = 64,
            uint nominalSamplePointPermille = 800,
            uint dataSamplePointPermille = 750)
            : base(nominalBps, dataBps, nominalSamplePointPermille, dataSamplePointPermille, maxPayloadBytes, fdEnabled: true, brsEnabled: true) { }
    }

    public static CanBitRate Classic(uint bps, uint samplePointPermille = 800) =>
        new ClassicRate(bps, samplePointPermille);

    public static CanBitRate Fd(uint nominalBps, byte maxPayloadBytes = 64, uint samplePointPermille = 800) =>
        new FdRate(nominalBps, maxPayloadBytes, samplePointPermille);

    public static CanBitRate FdBrs(
        uint nominalBps,
        uint dataBps,
        byte maxPayloadBytes = 64,
        uint nominalSamplePointPermille = 800,
        uint dataSamplePointPermille = 750) =>
        new FdBrsRate(nominalBps, dataBps, maxPayloadBytes, nominalSamplePointPermille, dataSamplePointPermille);
}
```

- 在编译期同时消灭两类非法状态：(a) `Classic` 搭配 `brsEnabled: true` / `dataBps != nominalBps` / `maxPayloadBytes > 8`；(b) `Fd` 搭配 `(dataBps: 2_000_000, brs: false)`；且 `CanBitRate.FdBrs(500_000, dataBps: 500_000)` 天然覆盖 `dataBps == nominalBps` 的合法 ISO CAN-FD BRS 边界用例。

### 4.9 `AdcChannelSpec` 统一

- 直接删除重复转发壳 `AdcStreamChannel`（`Stm32H7AdcNode.cs:76–83`）。
- 将 `AdcChannelSpec`（`Stm32H7AdcNode.cs:45–49`）构造函数改为 **`private`**（彻底封死外部同时传入 `(pinA, pinB, VrefInt)` 的非法状态）。
- 统一暴露 `AdcChannelSpec.SingleEnded(pin, minSampleNs: 300)`、`AdcChannelSpec.Differential(pos, neg, minSampleNs: 300)`，以及**新增**的 `AdcChannelSpec.Internal(input, minSampleNs: 10_000)`（活代码 `Stm32H7AdcNode.cs:45–74` 此前无此工厂；已核实 `AdcStream.Validate` @ `L1268` 已拒绝 `spec.InternalInput.HasValue`）。

### 4.10 `Stm32H7ClockPlan` `partial` 统一（删除 Adapter）

- 沿用 `Stm32H7Chip.cs:9–13` 已验证的 `partial` 模式（`Stm32H7Host.csproj:11` 与 `BoardTreeLoader.cs:210–214` 均将 `devicetree/**/*.cs` 与 `host/*.cs` 编译为同一程序集）：
  - `modules/ST/soc/stm32/h7/devicetree/STM32H7/Stm32H7ClockPlan.cs:3`：`public abstract partial class Stm32H7ClockPlan`（**零 `using CSConfig.*`**）。
  - 将 `host/Stm32H7ClockPlanAdapter.cs` 替换为 `host/Stm32H7ClockPlan.Host.cs`：`namespace ST.STM32.STM32H7; public abstract partial class Stm32H7ClockPlan : IClockPlan`。
  - **直接删除** `Stm32H7ClockPlanAdapter` 与 `Stm32H7Clock.From(...)`！
  - `Source` 属性为 `public SourceRef? Source { get; init; }`，默认 `null`，`BoardProfiles.cs:635` 自动回落到 `devicetree/board.cs:Clock`（比旧静态字段名 `ClockPlan` 更准确）。
  - **强制 `uart.EffectiveKernelSource`（防 T13 lifted `!=` 静默缺陷）**：在 `Stm32H7ClockPlan.Host.cs` 的 `ResolveEffectiveMuxes`（原 `Stm32H7ClockPlanAdapter.cs:419–452` 全部 3 个 mux 分支：`Lpuart1`、`Usart16910`、`Usart234578`）以及 `Uart` 校验/Early-UART 辅助中，**严禁直接比较可空 `uart.KernelSource`**，一律读取非空 `uart.EffectiveKernelSource`。

### 4.11 共享中立 `QuadNorSpec`（消除 `OspiNorProfile` 与 `ToOspiNorProfile`）

- 在 **`nuttx/tools/CSConfig/Hosts/NuttX/Families/MtdFamily.cs`**（**绝不放 `CSConfig.Hardware`**！）定义芯片无关、厂商无关的 13 字段 **`QuadNorSpec`**（诚实命名，精确匹配 Quad-SPI SDR NOR 语义，为未来 Octal DDR NOR 的 `OctalNorSpec` 与 SPI NAND 的 `SerialNandSpec` 留出正交空间）：
  ```csharp
  public sealed record QuadNorSpec(
      string Name,
      uint ExpectedJedecId,
      uint TotalBytes,
      uint EraseSize,
      uint BlockEraseSize,
      uint PageSize,
      byte QuadReadCmd,
      byte QuadReadDummy,
      byte QuadProgCmd,
      byte SectorEraseCmd,
      byte BlockEraseCmd,
      bool VolatileQeWrite,
      uint MaxHz);
  ```
- **直接删除** `OspiNorProfile`（`Stm32H7OspiFlashNode.cs:8–21`）、`W25qxxNorSpec` 重复记录（`W25qxxNorSpec.cs`），以及 `ics-stm32h723zg/board.cs:404–417` 的 14 行 `ToOspiNorProfile`。
- 在 `W25qxx` 类上直接暴露静态预设 `public static QuadNorSpec W25Q512JV { get; } = new(...);`（`board.cs` 写 `Profile = W25qxx.W25Q512JV`）。
- **依赖图证明**：`Winbond.w25qxx` → `CSConfig.NuttX` (`MtdFamily.QuadNorSpec`) ← `ST.stm32h7` (`OspiFlash.Profile`)；**`Winbond` 与 `ST` 之间零直接/传递引用**，完全满足 Gate 3 与 `BoardTreeLoader.cs:455`。

### 4.12 USB/ETH 极简默认与框架层去客户化（`USER-2`）

已对 `nuttx/tools/CSConfig/` 全量生产代码扫描客户硬编码字串，检出并清除全部 5 处残留（**0 处遗漏**）：

| 文件与行号 | 旧客户硬编码值 | 新中立框架默认值 | 宽度 / 校验核实 |
|---|---|---|---|
| `Families/Usb/UsbMscFamily.cs:28`（schema 原型） | `"ICS     "` | **`"NuttX   "`** | 精确 8 B（SCSI T10 Vendor ID） |
| `Families/Usb/UsbMscFamily.cs:29`（schema 原型） | `"SD Card Reader  "` | **`"Mass Storage    "`** | 精确 16 B（SCSI T10 Product ID） |
| `Families/Usb/UsbMscFamily.cs:521`（`UsbMsc.VendorStr`） | `"ICS     "` | **`"NuttX   "`** | 8 B 可打印 ASCII（`ValidateInquiryAscii(..., 8)`） |
| `Families/Usb/UsbMscFamily.cs:522`（`UsbMsc.ProductStr`） | `"SD Card Reader  "` | **`"Mass Storage    "`** | 16 B 可打印 ASCII（`ValidateInquiryAscii(..., 16)`） |
| `Families/Usb/UsbNetFamily.cs:534`（`UsbNet.MacAddress`） | `"02:49:43:53:72:30"`（ASCII `"ICS"`） | **`"02:00:00:00:00:01"`** | 对齐 `UsbNetFamily.cs:36` schema 原型（LAA 单播） |

- **`UsbNet` 与 `Eth` 极简默认**：`UsbNet.NetifPrefix` 默认 `"usb"`（可按需显式覆写）；`Eth` 保持 `NetifPrefix = "eth"`、`MacAddress = null`（硬件 UID-LAA）、`Mtu = 1500`、`RxDescriptors = 8`、`TxDescriptors = 4`、`NvicPriority = 9`、`Phy = null`（可选内联嵌套 `IEthPhyNode`）。
- **ICS 板级显式归位**：`ics-stm32h723zg/board.cs` 显式写 `VendorStr = "ICS     ", ProductStr = "SD Card Reader  "` 与 `MacAddress = "02:49:43:53:72:30"`；`ics-stm32h743xi/board.cs` 显式写 `MacAddress = "02:49:43:53:74:30"`（无 `UsbMsc`）；两板均省略冗余的 `NetifPrefix = "usb"` / `NetifPrefix = "eth"`。
- **零指纹/DTB 漂移证明**：已核实 `FirmwareFingerprintEmitter.cs:62–84, 247–259` 仅散列 `StructSchema`（字段名/类型/宽度），**不散列** `FamilyConfigSchemaPrototype` 中的 `CStr` 字面量（且 8 B 与 16 B 字节长度完全一致），因此 `firmware_fingerprint.h` 与全部 `*.dtb` **0 字节变化**。

### 4.13 `check_architecture_boundaries.py` 边界审计

| 新增/修改文件 | 所属程序集 | 依赖变化 | 禁用关键字检查 |
|---|---|---|---|
| `Hardware/BoardContracts.cs` | `CSConfig.Hardware` | 无（仅 `CSConfig.Config`） | 0 命中（`Alias`/`Aliases`/`AliasEntry`/`IChosenPolicy`/`Chosen.Policies`/`BoardDefinition` 均 100% OS/外设中立） |
| `Hardware/DeviceContracts.cs` | `CSConfig.Hardware` | 无 | 0 命中（`DeviceNode`/`IHasChildDevices`/`IBindableDeviceNode`/`NodeBindContext`） |
| `Hardware/IoMode.cs` | `CSConfig.Hardware` | 无 | 0 命中（`Io`/`IoMode`/`DuplexIo`/`InternalIo`/`PollOrIrq`/`IrqOrDma`，3 token 嵌套于 `Io`） |
| `Hardware/PinSignal.cs` | `CSConfig.Hardware` | 无 | 0 命中（`PinSignal`/`SignalPolarity`） |
| `Hardware/PlatformGraphBinder.cs` | `CSConfig.Hardware` | 无 | 0 命中 |
| `Hosts/NuttX/Families/{Mtd,Block,Gpio}Family.cs` | `CSConfig.NuttX` | 非通用层（`generic: False`） | 放置 `QuadNorSpec`、`PosixVfs`/`BlockVfsBridge`、`GpioMode`/`GpioIrq` 完全合规 |

> **实施警告**：`check_architecture_boundaries.py:751` 与 `BoardProfileChecks.cs:43–49` 扫描通用目录的**全部原始源码文本（含 `///` XML 注释与 `//` 行注释）**！严禁在 `CSConfig.Hardware/*.cs` 的注释中举 `STM32`、`UART`、`SDMMC`、`W25Q`、`NuttX`、`os_block`、`os_mtd` 或 `CONFIG_*` 作为示例（亦勿在 `IChosenPolicy` 注释中提 POSIX/VFS/block）。

---

## 5. 单一类统一设备节点全目录（14 基类 + 24 具体节点）

### 5.1 命名空间碰撞核查（已全仓扫描验证）

对 `ST.STM32.STM32H7.Host` 去掉 `Stm32H7*` 前缀后的 **18** 个具体节点名（含 `FmcSdramSecondary`）、4 个 USB 功能名、2 个器件名及新增原语名（`Io`、`PinSignal`、`QuadNorSpec`、`PosixVfs`、`BlockVfsBridge`、`IChosenPolicy`、`II2cDeviceNode`、`CanBitRate`）执行全仓 `class|record|struct|enum|interface` 扫描，结果：**仅命中待合并删除的 `static class W25qxx` 与 `static class Yt8512h`，其余名称零碰撞**。定时器节点保留 **`Tim`**，避开 `RoslynCompiler.cs:18` 的 `global using System.Threading;`（`System.Threading.Timer`）。

### 5.2 家族基类与强类型子设备标记接口（`CSConfig.NuttX.Families`）

全部 **14** 个 `abstract class *NodeBase` 转为 `abstract record *NodeBase : DeviceNode, IBindableDeviceNode`。统一要求：
- 每个 `*NodeBase` 显式声明 `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);`（防 T2 可变字段哈希漂移）；
- 提供默认 **`public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };`**（避免 31 个测试桩触发 31× `CS0535`）；派生具体记录通过 `((Concrete)base.Bind(ctx)) with { ... }` 跨程序集纯不可变复用基类清零与重映射逻辑。

| 基类（`abstract record`） | 源文件 | 关键改造点 |
|---|---|---|
| `UartNodeBase` | `UartFamily.cs:419` | `Line`/`RxMode` 改为 `init`；`TxTransport`/`RxTransport` 改为 `abstract`；`RxRingStorage` 四元组键校验；`lastValidatedStorage` `(Owner, Req)?` 自标记且 `!ctx.IsRemapOnly` 时 `Bind()` 清零 |
| `SpiBusNodeBase` | `SpiFamily.cs:213` | `MaxHz`/`MaxSessions` 改为 `init`；`Transport` 改为 `abstract`；新增 `public interface ISpiDeviceNode : IDeviceNode` |
| `I2cBusNodeBase` | `I2cFamily.cs:233` | `SpeedHz`/`MaxSessions`/`AutoRecover` 改为 `init`；`Transport` 改为 `abstract`；**新增 `public interface II2cDeviceNode : IDeviceNode`**（与 `Spi`/`Eth`/`UsbDev` 完全对称） |
| `BlockNodeBase` | `BlockFamily.cs:512` | `Transport` 改为 `abstract`；**`public uint? BounceSectors { get; init; }`** + `DefaultBounceSectorsForTransport` + 懒 `EffectiveBounceSectors`；**删公开 `VfsPath`**，改 **`internal string? CompiledVfsPath { get; init; }`** + `EffectiveVfsPath`（`!ctx.IsRemapOnly` 时 `Bind()` 清 `CompiledVfsPath` 与 `lastValidatedStorage`）；`BounceStorage` 四元组键校验 |
| `SdmmcSlotNodeBase` | `BlockFamily.cs:779` | `MaxHz`/`Media`/`Removable`/`Supports1v8Signaling` 改为 `init`；`BusWidth` 改为 `abstract`；覆写 `DefaultBounceSectorsForTransport => Transport == TransportMode.Dma ? BlockFamily.DefaultBounceSectors : 0u` |
| `CanBusNodeBase` | `CanFamily.cs:402` | `NominalBps`/`DataBps`/`MaxPayloadBytes`/`FdEnabled`/`BrsEnabled` 改为 `abstract`（由 `CanBitRate` 派生）；`RxRingStorage` 键校验 |
| `DisplayNodeBase` | `DisplayFamily.cs:501` | `Width`/`Height`/`PixelClockHz`/`DefaultFormat`/`ResetPulseMs`/`ResetSettleMs`/`PowerOnBlankFrames` 全为 `virtual`；`Parent { get; init; }` + `ParentNode => Parent`（支持 SPI LCD）；**`IDisplayNode.ResetGpio` / `ResetGpio` 统一更名为 `ResetPin`**（DTB 字段名保持 `reset_gpio_dev`）；`DeclaredReferences` **过滤 `null`**（仅 yield 非空 `ResetPin` 与 `Backlight?.Device`）；默认 `Bind()`/`RemapBacklight` 守卫 `Backlight is null` 并重映射 `Parent`/`ResetPin`/`Backlight` |
| `EthMacNodeBase` | `EthFamily.cs:309` | `Mtu`/`TxDescCount`/`RxDescCount`/`MacAddress`/`NetifPrefix` 改为 `init`；新增 `public interface IEthPhyNode : IDeviceNode` |
| `Gfx2dNodeBase` | `Gfx2dFamily.cs:227` | 极简 `abstract record` 继承 `DeviceNode` |
| `GpioNodeBase` | `GpioFamily.cs:284` | `Direction`/`Drive`/`Pull`/`InitialLevel`/`ActiveLow`/`EnableIrq`/`DebounceMs` 改为 `abstract`（由 `Pin` + `GpioMode` 派生） |
| `PwmChannelNodeBase` | `PwmFamily.cs:273` | `InitialPeriodNs`/`PeriodPolicy` 改为 `abstract`（从 `Parent` 懒读，守卫 `Parent is null`） |
| `AdcChannelNodeBase` | `AdcFamily.cs:266` | `ResolutionBits`/`GroupChannelCount`/`InputMode`/`InternalKind`/`FullScaleCode`/`VrefUv` 改为 `abstract`（从 `Parent` + `Channels` 懒读，守卫 `Parent is null`） |
| `AdcStreamNodeBase` | `AdcStreamFamily.cs:360` | **`ActualSampleHz` 改为 `virtual`/`abstract`**（消除 `Stm32H7AdcNode.cs:1050` 急切读时钟，守卫 `Trigger?.Tim is { IsBound: true }`）；`RingStorage` 键校验 |
| `UsbDevNodeBase` | `Usb/UsbDevFamily.cs:468` | **`Phy` 改名 `public abstract UsbPhyKind PhyKind { get; }`** + 显式 **`UsbPhyKind IUsbDeviceNode.Phy => PhyKind;`**（消除 `A2-P0-2` `CS0102`）；`Transport` 改为 `abstract`；`Identity`/`Ep0BufBytes = UsbDevFamily.DefaultEp0BufBytes (256u)`/`MsOs20VendorCode`/`CompiledTopology` 为 `init`（`!ctx.IsRemapOnly` 时 `Bind()` 清 `CompiledTopology`）；`setupDmaStorage`/`ep0Storage` 键校验 |

> **测试桩精确清单（31 个真实 `*NodeBase` 测试类 / 8 文件 — `CS8865`）**：经全仓含主构造正则核实，共 **31** 个测试内部 `class` 直接继承上述 `*NodeBase`（均改 `class` → `record` 即可，无需手写 `Bind()`）：`BlockFamilyChecks.cs`（**14**）、`H723MultiGraphChecks.cs`（**6**）、`DisplayFamilyChecks.cs`（**4**）、`Gfx2dFamilyChecks.cs`（**2**）、`UsbCompilerChecks.cs`（**2**，另 4 个继承文件内 `MockUsbFuncNodeBase` 不受影响）、`CodegenChecks.cs`（**1**）、`EthFamilyChecks.cs`（**1**）、`UartFamilyChecks.cs`（**1**）。

### 5.3 全部 18 个 STM32H7 具体节点（`namespace ST.STM32.STM32H7.Host`）

所有节点均为 `public sealed record`：
- 显式构造函数接收 `(string name, ...)` + 隐藏 `[CallerFilePath]`/`[CallerMemberName]`（**绝不使用含 caller 参数的 record 主构造**）；所有构造赋值属性均为 **`{ get; init; }`**；
- **每个具体节点均显式覆写 `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);`**；
- **统一 `Support(uint maxDevices = 1, ...)`**：对齐 `DriverSupport.MaxDevices : uint`（`BoardContracts.cs:18`），将全仓 **11 处**旧 `int maxDevices = 1`（`Adc`、`AdcChannel`、`AdcStream`、`Fdcan`、`Pwm`、`Tim`、`Yt8512h`、`AdcFamily`、`AdcStreamFamily`、`CanFamily`、`PwmFamily`）统一为 `uint maxDevices = 1`。
- **`Uart.TxIo` / `RxIo` 命名取舍**：仅 `Uart` 支持独立单向 DMA，短名 `TxIo`/`RxIo` 与单行双属性 `RxIo = Io.Dma(...), TxIo = Io.Dma(...)` 最紧凑且规避 `Io` Color-Color 遮蔽；其余单一传输属性节点统一命名为 `Transfer`。

| # | 新类名（删除旧类） | 构造签名 | `required` `init` 属性 | 可选 `init` 属性及默认值 | 嵌套/引用关系 & 静态成员 |
|---|---|---|---|---|---|
| 1 | **`Uart`**（删 `Stm32H7UartNode`、`Stm32H7Uart`） | `(string name, UartPeripheral instance)` | `ChipPin Tx`, `ChipPin Rx` | `Line = Line(115200)`, `RxMode = UartRx.Raw()`, `TxIo = Io.Irq` (`IoMode<ChipDmaStream>`), `RxIo = Io.Irq`, `KernelSource = null` (`EffectiveKernelSource` 懒推导), `ExpectedKernelHz = null`, `PinPull = Up`, `PinDrive = PushPull`, `PinSpeed = VeryHigh`, `RxDmaPriority = Low`, `TxDmaPriority = Low`, `Nvic = new(8,8,8)` | `Support(uint maxDevices = 1, txTransport, rxTransport, rxBytes)` |
| 2 | **`Spi`**（删 `Stm32H7SpiNode`、`Stm32H7Spi`） | `(string name, SPIPeripheral instance)` | `ChipPin Sck`, `ChipPin Miso`, `ChipPin Mosi` | `MaxHz = 20_000_000`, `Transfer = Io.Irq` (`DuplexIo<ChipDmaStream>`), `MaxSessions = 8`, `PinPull = None`, `PinSpeed = VeryHigh`, `RxDmaPriority = Medium`, `TxDmaPriority = Medium`, `Nvic = new(8,8,8)`, `Devices = []` (`IReadOnlyList<ISpiDeviceNode>`) | `IHasChildDevices` → `Devices`；`Support(uint maxDevices = 1, transport)` |
| 3 | **`I2c`**（删 `Stm32H7I2cNode`、`Stm32H7I2c`） | `(string name, I2CPeripheral instance)` | `ChipPin Scl`, `ChipPin Sda` | `SpeedHz = 100_000`, `PullUp = External`, `RiseTimeNs = 100`, `FallTimeNs = 20`, `Transfer = Io.Irq` (`DuplexIo<ChipDmaStream>`), `AutoRecover = true`, `MaxSessions = 8`, `AnalogFilter = true`, `Dnf = 0`, `PinSpeed = High`, `RxDmaPriority = Medium`, `TxDmaPriority = Medium`, `Nvic = new(8,8,8)`, **`Devices = []` (`IReadOnlyList<II2cDeviceNode>`)** | **`IHasChildDevices` → `Devices`**（对称于 `Spi`）；`Support(uint maxDevices = 1, transport)` |
| 4 | **`Fdcan`**（删 `Stm32H7FdcanNode`、`Stm32H7Fdcan`） | `(string name, FDCANPeripheral instance)` | `ChipPin Tx`, `ChipPin Rx` | `BitRate = CanBitRate.Fd(500_000)` (`CanBitRate`), `StdFilters = 32`, `ExtFilters = 16`, `HwRxFifo0Depth = 32`, `HwTxFifoDepth = 16`, `SwRxRingFrames = 64`, `Mode = CanMode.Normal`, `TxMode = CanTxMode.Fifo`, `IsoMode = true`, `AutoRetransmit = true`, `Transfer = Io.Irq` (`PollOrIrq`), `NvicPriority = 8` | `(Owner, Offset, Words)?` 自标记（零手写拷贝构造）；`Support(uint maxDevices = 1, ...)` |
| 5 | **`FmcSdram`**（删 `Stm32H7FmcSdramNode`、`Stm32H7FmcSdram`） | `(string name, FMCPeripheral instance, FmcSdramBank bank)` | `Address`, `BankAddress`, `Data`, `ByteMasks`, `Sdclk`, `Sdcke`, `Sdne`, `Sdnras`, `Sdncas`, `Sdnwe`, `ColumnBits`, `Timing` | `SdClockDivider = 2`, `CasLatency = 2`, `ReadBurst = true`, `ReadPipeDelay = 0`, `RefreshPeriodMs = 64`, `RefreshCount = null`, `AutoRefreshNum = 8`, `CachePolicy = WriteBack`, `WriteProtection = false`, `AllowExecute = false`, `WindowName = null`, `SecondaryBank = null` | `IHasChildDevices` → `[SecondaryBank]`；自动推导 `BusWidth`/`RowBits`/`InternalBanks`；`Support(uint maxDevices = 1)`、`Max(devices)` |
| 6 | **`FmcSdramSecondary`**（共用 `FmcSdramBase`） | `(string name, FmcSdramBank bank)` | `Sdcke`, `Sdne`, `ColumnBits`, `Timing` | `Parent = null`（`FmcSdram?` + `ParentNode => Parent`）, `BusWidth?`, `RowBits?`, `InternalBanks?`, 其余时序/缓存字段同主 Bank | 读自身 `BoundClock`；与 `FmcSdram` 共享 `DriverRef` |
| 7 | **`OspiFlash`**（删 `Stm32H7OspiFlashNode`、`Stm32H7OspiFlash`、`OspiNorProfile`） | `(string name, OCTOSPIPeripheral instance)` | `ChipPin Ncs`, `ChipPin Clk`, `IReadOnlyList<ChipPin> Data`（4 线 `IO0..IO3`）, **`QuadNorSpec Profile`** | `MaxHz = 100_000_000`, `ClockPrescaler = null`, `SampleShiftingHalfCycle = true`, `AllowXipExecute = true`, `Transfer = Io.Irq` (`PollOrIrq`), `NvicPriority = 10`, `WindowName = null` | 消费 `MtdFamily.QuadNorSpec`；`Support(uint maxDevices = 1)` |
| 8 | **`Sdmmc`**（删 `Stm32H7SdmmcNode`、`Stm32H7Sdmmc`） | `(string name, SDMMCPeripheral instance)` | `ChipPin Ck`, `ChipPin Cmd`, `IReadOnlyList<ChipPin> Data`（1/4/8 线） | `MaxHz = 50_000_000`, `Media = Auto`, `Removable = true`, `CardDetect = null` (`PinSignal<ChipPin>?`), `WriteProtect = null`, `Transfer = Io.Dma()` (`InternalIo`), `BounceSectors = null`（懒 `EffectiveBounceSectors`）, `BounceMemoryDomain = null`, `BusPull = Up`, `PinSpeed = VeryHigh`, `IrqPriority = 8` | **无 `VfsPath`**（改由 `Chosen.Policies = [PosixVfs.Block(...)]` 桥接）；`BusWidth` 由 `Data.Count` 推导；`Support(uint maxDevices = 1, transport, bounceSectors)` |
| 9 | **`Tim`**（删 `Stm32H7TimNode`、`Stm32H7Tim`；**禁改 `Timer`**） | `(string name, TIMPeripheral instance)` | `required ulong PeriodNs`（`Tim.Trigger` 通过 `[SetsRequiredMembers]` 私有构造免填） | `PeriodPolicy = PwmPeriodPolicy.Fixed`, `Channels = []` (`IReadOnlyList<Pwm>`)；`Tim.Trigger` 置 `TrgoUpdate = true`, `PeriodNs = sampleHz > 0 ? 1_000_000_000UL / sampleHz : 0UL` | `IHasChildDevices` → `Channels`；`Bind()` **仅在 `!ctx.IsRemapOnly` 时**记录 `hadNestedChannels = Channels is { Count: > 0 }` 并清空 `Channels`（`RemapOnly` 保留原标记）；**`Validate()` 拒 `TrgoUpdate` 配非空通道 / `Mutable` / 失配 `PeriodNs`**；`Support(uint maxDevices = 1)`、`Max(devices)` |
| 10 | **`Pwm`**（删 `Stm32H7PwmNode`、`Stm32H7Pwm`） | `(string name, TimChannel channel, ChipPin pin)` | （均已由构造传入） | `Parent = null`（`Tim?` + `ParentNode => Parent`）, `Polarity = ActiveHigh`, `IdleLevel = Low`, `InitialDutyPpm = 0`, `Speed = High` | `Validate()` 拒 `Parent.TrgoUpdate`；`Support(uint maxDevices = 1)` |
| 11 | **`Adc`**（删 `Stm32H7AdcNode`、`Stm32H7Adc`） | `(string name, ADCPeripheral instance)` | （无） | `Resolution = Bits12`, `Vref = AdcVref.External(3300)`, `Transfer = Io.Poll` (`IoMode<ChipDmaStream>`), `DmaPriority = Medium`, `IrqPriority = 10`, `Channels = []` (`IReadOnlyList<AdcChannel>`) | `IHasChildDevices` → `Channels`；`Support(uint maxDevices = 1, transport)`、`Max(devices)` |
| 12 | **`AdcChannel`**（删 `Stm32H7AdcChannelNode`、`Stm32H7AdcChannel`） | `(string name, IReadOnlyList<AdcChannelSpec> channels)` | （构造传入） | `Parent = null`（`Adc?` + `ParentNode => Parent`） | `SingleEnded`/`Differential`/`Internal`/`Group`、`Support(uint maxDevices = 1)` |
| 13 | **`AdcStream`**（删 `Stm32H7AdcStreamNode`、`Stm32H7AdcStream`、`AdcStreamChannel`） | `(string name, ADCPeripheral instance)` | `AdcTrigger Trigger`, `ChipDmaStream Dma`, `uint RingFrames`, `IReadOnlyList<AdcChannelSpec> Channels` | **`Resolution = Bits12`**, **`Vref = AdcVref.External(3300)`**（与 `Adc` 对齐！）, `DmaPriority = High`, `IrqPriority = 10` | `DeclaredReferences` → 过滤 `null` 返回 `Trigger?.Tim`；`ActualSampleHz` 懒计算且守卫 `IsBound`；`Support(uint maxDevices = 1, ringBytes)` |
| 14 | **`Ltdc`**（删 `Stm32H7LtdcNode`、`Stm32H7Ltdc`、`WithPanel`、`Stm32H7LtdcPins`） | `(string name, LTDCPeripheral instance)` | `RgbPanel Panel`, `LtdcPins Pins` | `Backlight = DisplayBacklight.None`, **`ResetPin = null`**（对齐 `Yt8512h.ResetPin`）, `DefaultBrightnessPpm = 800_000`, `DefaultBackgroundRgb888 = 0`, `NvicPriority = 10` | 继承 `DisplayNodeBase.DeclaredReferences` 与 `Bind()`；`SolvedPll3` 引用自标记；**补齐 `Ltdc.Support(uint maxDevices = 1)`** |
| 15 | **`Dma2d`**（删 `Stm32H7Dma2dNode`、`Stm32H7Dma2d`） | `(string name, DMA2DPeripheral instance)` | （无） | `DeadTimeCycles = 0`, `NvicPriority = 11` | **规范 `ResourceKey("dma2d", Instance.Name)`**（修 `Stm32H7Dma2dNode.cs:135` 的 `"peripheral"`）；`Support(uint maxDevices = 1)` |
| 16 | **`Gpio`**（删 `Stm32H7GpioNode`、`Stm32H7Gpio`） | `(string name, PinSignal<ChipPin> pin, GpioMode mode)` | （构造传入） | **`Speed = PinSpeed.Low`**, **`IrqPriority = null`**（`byte?`，中断模式默认 `10`，非中断模式禁设） | `Gpio.Led(...)`、`Gpio.Button(...)`、`Gpio.Reset(...)`、`Support(uint maxDevices = 1)` |
| 17 | **`Eth`**（删 `Stm32H7EthNode`、`Stm32H7Eth`） | `(string name, ETHPeripheral instance)` | `Mdc`, `Mdio`, `RefClk`, `CrsDv`, `Rxd0`, `Rxd1`, `TxEn`, `Txd0`, `Txd1` | `RxDescriptors = 8`, `TxDescriptors = 4`, `Mtu = 1500`, `MacAddress = null`, `NetifPrefix = "eth"`, `NvicPriority = 9`, `Phy = null` (`IEthPhyNode?`) | `IHasChildDevices` → `Phy is not null ? [Phy] : []`；`Support(uint maxDevices = 1)` |
| 18 | **`UsbDev`**（删 `Stm32H7UsbDevNode`、`Stm32H7UsbDev`） | `(string name, USBPeripheral instance)` | `UsbPhy Phy`, `UsbDeviceIdentity Identity` | `VbusSense = null` (`ChipPin?`), **`Ep0BufBytes = UsbDevFamily.DefaultEp0BufBytes`（`256`）**, `MsOs20VendorCode = 0x20`, `BufferMemoryDomain = null`, `IrqPriority = 8`, `Functions = []` (`IReadOnlyList<IUsbFunctionNode>`) | `override PhyKind => Phy.Kind`；`IHasChildDevices` → `Functions`；`WithCompiledTopology` 为 `this with { CompiledTopology = t }`；`Support(uint maxDevices = 1, ...)` |

**锁定 1:1 文件重命名决议（`DSL-WP3`，使用 `git mv` 保留历史，零悬而未决）**：`BoardTreeLoader` 按 `*.cs` 通配收集，无硬编码节点文件名。15 个 ST H7 节点文件与 2 个片外器件文件全部重命名为与类名 1:1 对应：

- `modules/ST/soc/stm32/h7/host/`: `Stm32H7{Adc,Dma2d,Eth,Fdcan,FmcSdram,Gpio,I2c,Ltdc,OspiFlash,Pwm,Sdmmc,Spi,Tim,Uart,UsbDev}Node.cs` → **`{Adc,Dma2d,Eth,Fdcan,FmcSdram,Gpio,I2c,Ltdc,OspiFlash,Pwm,Sdmmc,Spi,Tim,Uart,UsbDev}.cs`**（`Stm32H7ClockPlanAdapter.cs` 删除并替换为 **`Stm32H7ClockPlan.Host.cs`**；其余辅助文件 `Stm32H7{Chip,Providers,Pll3Solver,I2cTimingSolver,FdcanBitTimingSolver,BaseRoutes,PinSpec}.cs` 与 `IStm32H7ClockConsumer.cs` 保持原名）。
- `modules/Winbond/devices/w25qxx/host/`: `W25qxxNode.cs` → **`W25qxx.cs`**（删除 `W25qxxNorSpec.cs`）。
- `modules/Motorcomm/devices/yt8512h/host/`: `Yt8512hNode.cs` → **`Yt8512h.cs`**。

### 5.4 4 个 USB 功能节点（`namespace CSConfig.NuttX.Families.Usb`）

均由 `sealed class Usb*Function` 转为 `sealed record` 继承 `DeviceNode` 并实现 `IBindableDeviceNode`（均覆写 `GetHashCode() => RuntimeHelpers.GetHashCode(this);`）。同步将 `IUsbFunctionNode.WithCompiledAllocation`（`UsbDescriptorModels.cs:102`）首参收紧为 **`IUsbDeviceNode compiledParent`**（`UsbCompositeCompiler.cs:133` 本就传 `IUsbDeviceNode`），使 4 个功能节点统一声明 **`public IUsbDeviceNode? Parent { get; init; }`** + `protected override IDeviceNode? ParentNode => Parent;`（编译期拒绝 `Parent = uart0`！），`WithCompiledAllocation` 缩为 1 行 `this with { Parent = compiledParent, CompiledAllocation = allocation }`；`!ctx.IsRemapOnly` 时 `Bind()` 清零 `CompiledAllocation` 并校验 `effectiveParent is IUsbDeviceNode`；所有 `StorageRequest` 与派生字节数改为四元组键校验懒属性（守卫 `Parent is null`）：

| # | 新类名（删旧类） | 构造签名 | 可选 `init` 属性与默认值 |
|---|---|---|---|
| 19 | **`UsbSerial`**（删 `UsbSerialFunction`） | `(string name)` | `Parent = null`, `InterfaceName = "USB Serial"`, `RxRingBytes = 2048`, `TxBufBytes = 512`, `RequireDtr = false`, `ManualIntInEp = null`, `ManualBulkInEp = null`, `ManualBulkOutEp = null` |
| 20 | **`UsbBulk`**（删 `UsbBulkFunction`） | `(string name)` | `Parent = null`, `InterfaceName = "USB Vendor Bulk"`, `WinUsbInterfaceGuid = null`, `RxBufBytes = 2048`, `TxBufBytes = 2048`, `ManualBulkInEp = null`, `ManualBulkOutEp = null` |
| 21 | **`UsbMsc`**（删 `UsbMscFunction`） | `(string name)` | `Parent = null`, `InterfaceName = "USB Mass Storage"`, **`VendorStr = "NuttX   "`**（8 B）, **`ProductStr = "Mass Storage    "`**（16 B）, `RevisionStr = "1.00"`, `IoBufSectors = 8`, `ManualBulkInEp = null`, `ManualBulkOutEp = null` |
| 22 | **`UsbNet`**（删 `UsbNetFunction`） | `(string name)` | `Parent = null`, `InterfaceName = "USB Ethernet (NCM)"`, **`MacAddress = "02:00:00:00:00:01"`**, `NtbInMaxBytes = 2048`, `NtbOutMaxBytes = 2048`, `NetifPrefix = "usb"`, `ManualIntInEp = null`, `ManualBulkInEp = null`, `ManualBulkOutEp = null` |

### 5.5 2 个片外芯片无关器件节点

| # | 新类名（删旧类） | 命名空间 | 接口 | 构造与属性 | 静态成员 |
|---|---|---|---|---|---|
| 23 | **`W25qxx`**（删 `W25qxxNode`、`W25qxxNorSpec`） | `Winbond.Devices.W25qxx` | `DeviceNode`, `ISpiDeviceNode`, `IBindableDeviceNode` | `W25qxx(string name)`；`required PinSignal Cs`（`Resources`/`HwConfig` 守卫 `Cs.Pin is null`）；`ISpiBus? Parent = null`（+ `ParentNode => Parent`）；`MaxHz = 20_000_000`, `Mode = SpiMode.Mode0`, `CapacityBytes = 0`；覆写 `GetHashCode()` | `DriverRef`、`Support(uint maxDevices = 1)`、**`W25Q512JV`**（`QuadNorSpec`） |
| 24 | **`Yt8512h`**（删 `Yt8512hNode`） | `Motorcomm.Devices.Yt8512h` | `DeviceNode`, `IEthPhyNode`, `IBindableDeviceNode` | `Yt8512h(string name)`；`required byte PhyAddress`；`IEthMacNode? Parent = null`（+ `ParentNode => Parent`）；`IGpioNode? ResetPin = null`（`DeclaredReferences` 过滤 `null`）；`AutoNegotiate = true`, `PollIntervalMs = 500`；覆写 `GetHashCode()` | `DriverRef`、`Support(uint maxDevices = 1)`、`Max(devices)` |

---

## 6. 统一别名 DSL（消灭双写，100% 遵守 Rule B4）

### 6.1 方案权衡

| 方案 | 主板可选别名 | 仅衍生板预留别名（如 `storage`） | 优缺点 | 结论 |
|---|---|---|---|---|
| **A. 节点内联 `Alias`/`OptionalAlias`** | 写在设备节点属性上 | 无法表达（主板上无此节点） | 破坏“物理拓扑 vs 逻辑角色”正交分离（DEC-14）；不支持一设备多别名；衍生板交换 `debug`/`modbus` 被迫克隆节点 | 拒绝 |
| **B1. 全部并入 `Aliases`（含 `Reserve`）** | `Alias.Optional("display", "lcd0")` | `Alias.Reserve("storage", MtdFamily.Ref)` | 衍生板覆写 `Aliases` 时语义混杂（`Reserve` 属固件级声明而非单板映射） | 拒绝 |
| **B2. 单点真相分工（选用）** | `Aliases` 写 `Alias.Optional("display", "lcd0")` 或 `.. Alias.OptionalSelf(...)`（**自动从目标设备推导 `FamilyRef`**） | `Firmware.OptionalAliases` **仅**写主板上不存在的预留别名 `[("storage", MtdFamily.Ref)]` | 严格契合 `PRODUCT-ARCHITECTURE.md:75` 与 `v2-requirements.md:186,204`（Rule B4）；主板上重复写进 `Firmware.OptionalAliases` 直接报错 `OSCFG_TOPOLOGY`；零冗余 `FamilyRef` | **采纳** |

> **为何目标名保持 `string` 而非 `IDeviceNode` 引用？** 因为嵌套/内联声明下大多数设备不再需要提升 `var` 局部变量；目标名由 Host `NuttXPlatform.Validate`（`BoardProfiles.cs:832–836`）在构建期 100% 校验存在性与 `SupportsAlias`，且与 Linux DT `aliases` 语义一一对应。

### 6.2 精确 C# 14 契约（`CSConfig.Hardware/BoardContracts.cs`）

```csharp
using System.Collections;
using System.Diagnostics.CodeAnalysis;
using System.Runtime.CompilerServices;

namespace CSConfig.Hardware;

public enum AliasOptionality : byte
{
    Unspecified = 0, // Used on DerivedBoard bindings
    Required = 1,    // MainBoard required firmware alias
    Optional = 2     // MainBoard optional firmware alias (FamilyRef inferred from target)
}

public sealed record AliasEntry(
    string Name,
    string Target,
    AliasOptionality Optionality,
    SourceRef? Source = null);

public static class Alias
{
    public static AliasEntry Required(string name, string target,
        [CallerFilePath] string file = "", [CallerMemberName] string member = "") =>
        new(name, target, AliasOptionality.Required, MakeSource(file, member));

    public static AliasEntry Optional(string name, string target,
        [CallerFilePath] string file = "", [CallerMemberName] string member = "") =>
        new(name, target, AliasOptionality.Optional, MakeSource(file, member));

    public static AliasEntry Bind(string name, string target,
        [CallerFilePath] string file = "", [CallerMemberName] string member = "") =>
        new(name, target, AliasOptionality.Unspecified, MakeSource(file, member));

    // Distinct *Self names eliminate the 2-arg footgun where Optional("led0", "led1")
    // would silently rename led0 -> led1! No caller-info params (CS0231).
    public static AliasEntry[] RequiredSelf(params ReadOnlySpan<string> names) =>
        BuildSelf(names, AliasOptionality.Required);

    public static AliasEntry[] OptionalSelf(params ReadOnlySpan<string> names) =>
        BuildSelf(names, AliasOptionality.Optional);

    public static AliasEntry[] BindSelf(params ReadOnlySpan<string> names) =>
        BuildSelf(names, AliasOptionality.Unspecified);
}

[CollectionBuilder(typeof(Aliases), nameof(Create))]
public sealed class Aliases : IReadOnlyList<AliasEntry>
{
    private readonly AliasEntry[] entries;
    private readonly Dictionary<string, AliasEntry> byName; // first non-null entry kept; nulls/duplicates caught by Validate()

    private Aliases(AliasEntry[] entries)
    {
        this.entries = entries;
        byName = new Dictionary<string, AliasEntry>(entries.Length, StringComparer.Ordinal);
        foreach (var e in entries)
        {
            if (e is not null && e.Name is not null)
                byName.TryAdd(e.Name, e);
        }
    }

    public static Aliases Empty { get; } = new([]);
    public static Aliases Create(ReadOnlySpan<AliasEntry> items) => new(items.ToArray());

    public int Count => entries.Length;
    public AliasEntry this[int index] => entries[index];
    public bool ContainsKey(string alias) => byName.ContainsKey(alias);

    public bool TryGetValue(string alias, [NotNullWhen(true)] out string? target)
    {
        if (byName.TryGetValue(alias, out var e) && e.Target is not null)
        {
            target = e.Target;
            return true;
        }
        target = null;
        return false;
    }

    public bool TryGetEntry(string alias, [NotNullWhen(true)] out AliasEntry? entry) =>
        byName.TryGetValue(alias, out entry);

    public bool IsOptional(string alias) =>
        byName.TryGetValue(alias, out var e) && e.Optionality == AliasOptionality.Optional;

    /// <summary>Iterates raw <c>entries</c> (preserving duplicates for callers checking duplicate keys).</summary>
    public IEnumerable<KeyValuePair<string, string>> Pairs
    {
        get
        {
            foreach (var e in entries)
            {
                if (e is not null)
                    yield return new KeyValuePair<string, string>(e.Name, e.Target);
            }
        }
    }

    /// <summary>Strips Optionality and Source so inherited derived-board errors report against the derived board.</summary>
    public Aliases ToBindings() => new(
        entries.Select(static e => e is null ? null! : e with { Optionality = AliasOptionality.Unspecified, Source = null }).ToArray());

    public IEnumerator<AliasEntry> GetEnumerator() => ((IEnumerable<AliasEntry>)entries).GetEnumerator();
    IEnumerator IEnumerable.GetEnumerator() => entries.GetEnumerator();
}
```

### 6.3 校验规则、单一真相源与调用点闭环

1. **修复重复别名静默覆盖 & `null` 条目**：旧 `Dictionary<string, string>` 初始化器 `{ ["a"] = "x", ["a"] = "y" }` 静默丢弃 `"x"`；新 `Aliases` 保留原始数组 `entries`（`Pairs` 与 `GetEnumerator()` 均遍历原始 `entries`，绝不遍历去重后的 `byName`）。`NuttXPlatform.Validate`、`PlatformDtbWriter.Write`（`PlatformDtbWriter.cs:78,90`）与 `EmitterHelpers.CollectFirmwareAliases` 均直接遍历原始 `IReadOnlyList<AliasEntry>`，拦截 `null` 条目、空名与重复键并报 `OSCFG_TOPOLOGY: Duplicate alias '{name}' on board '{BoardName}'.`。
2. **`EmitterHelpers.CollectFirmwareAliases`（`EmitterHelpers.cs:192–292`）与独立 `NuttXPlatform.Validate`（`BoardProfiles.cs:936–980`）— 同步删除旧重叠合并**：
   - 遍历原始 `mainPlatform.Aliases`（`entries`）：若 `entry is null` 报 `OSCFG_TOPOLOGY`；若 `entry.Optionality == AliasOptionality.Unspecified` 报 `OSCFG_TOPOLOGY: Main board alias '{name}' must use Alias.Required or Alias.Optional.`；
   - **直接删除** `EmitterHelpers.cs:270–278`、`L285–286` **以及** `BoardProfiles.cs:936–980`（独立 `NuttXPlatform.Validate` 中允许 `Firmware.OptionalAliases` 与 `Aliases` 重名合并的旧分支，含 `L938–944, L959–968, L975`）；若某别名同时出现在 `mainPlatform.Aliases` 与 `mainPlatform.Firmware.OptionalAliases`，两处均直接报 `OSCFG_TOPOLOGY: Alias '{name}' is already bound on main board; use Alias.Optional("{name}", "{target}") in Aliases instead of repeating it in Firmware.OptionalAliases.`（`Firmware.OptionalAliases` 中的 `OS_FAMILY_NONE` 因无主板绑定设备一律报 `OSCFG_ALIAS`）；
   - 主板条目取 `isOptional = entry.Optionality == AliasOptionality.Optional`，追加 `Firmware.OptionalAliases` 中仅衍生板预留的条目（`Optional = true`），按 `AliasName` Ordinal 排序 — 产出 **100% 相同的 `IReadOnlyList<FirmwareAliasSpec>`**（含 `OS_FAMILY_NONE` 的 `Compatible`）。
3. **衍生板 Rule B4 校验单一真相源（`BoardProfiles.cs:1503, 1748–1812`）**：
   - 在 `BoardProfiles.cs:1501–1515` 既有的 `try/catch (InvalidDataException)` 中捕获 `IReadOnlyList<FirmwareAliasSpec>? fwAliases = EmitterHelpers.CollectFirmwareAliases(...)`；删除 `L1748–1812` 原先仅扫描 `mainPlatform.Firmware.OptionalAliases` 与 `mainPlatform.Aliases.Keys` 的 65 行双轨逻辑，在 **`if (fwAliases is not null)`** 守卫下统一校验必选存在性、`Family` 匹配、`OS_FAMILY_NONE` `Compatible` 匹配（**同时覆盖必选、主板可选与衍生板预留可选**）及额外非法别名（跳过空/空白键防重复噪音）：
     ```csharp
     if (fwAliases is not null)
     {
         var allowedDerivedAliases = new HashSet<string>(StringComparer.Ordinal);
         foreach (var spec in fwAliases)
         {
             allowedDerivedAliases.Add(spec.AliasName);
             bool hasDerived = dPlatform.Aliases.TryGetValue(spec.AliasName, out var dTarget);
             if (!spec.Optional && !hasDerived)
             {
                 ctx.Error(dAliasSrc, "OSCFG_CONFIG_MISSING",
                     $"Derived board '{dPlatform.BoardName}' is missing required alias '{spec.AliasName}' defined by main board '{mainPlatform.BoardName}'.");
                 continue;
             }
             if (hasDerived && dDevicesByName.TryGetValue(dTarget!, out var dDev))
             {
                 string kind = spec.Optional ? "optional alias" : "alias";
                 if (dDev.Family != spec.Family)
                     ctx.Error(dAliasSrc, "OSCFG_CONFIG_MISSING",
                         $"Derived board '{dPlatform.BoardName}' {kind} '{spec.AliasName}' maps to '{dTarget}' ({dDev.Family.Name}), expected family '{spec.Family.Name}'.");
                 else if (NoneFamily.IsNoneFamily(spec.Family) &&
                          !string.IsNullOrWhiteSpace(spec.Compatible) &&
                          !string.Equals(dDev.Driver.Compatible, spec.Compatible, StringComparison.Ordinal))
                     ctx.Error(dAliasSrc, "OSCFG_ALIAS",
                         $"Derived board '{dPlatform.BoardName}' {kind} '{spec.AliasName}' maps to '{dTarget}' (compatible '{dDev.Driver.Compatible}'), expected compatible '{spec.Compatible}'.");
             }
         }
         foreach (var dAlias in dPlatform.Aliases.Pairs
                      .Where(static kv => !string.IsNullOrWhiteSpace(kv.Key))
                      .Select(static kv => kv.Key)
                      .Distinct(StringComparer.Ordinal)
                      .OrderBy(static k => k, StringComparer.Ordinal))
         {
             if (!allowedDerivedAliases.Contains(dAlias))
                 ctx.Error(dAliasSrc, "OSCFG_CONFIG_MISSING",
                     $"Derived board '{dPlatform.BoardName}' declares extra alias '{dAlias}' that is not present in main board Aliases or Firmware.OptionalAliases.");
         }
     }
     ```
4. **衍生板密封可选性与调用点更新**：
   - `DerivedBoard<TBase>.Aliases`（`BoardContracts.cs:174`）默认返回 `Base.Aliases.ToBindings()`（清 `Optionality = Unspecified` 与 `Source = null`，确保继承别名报错精准归责至 `dAliasSrc`）；衍生板显式写 `Alias.Required`/`Alias.Optional` 时报 `OSCFG_TOPOLOGY: Derived board '{BoardName}' must not alter optionality of alias '{name}'; use Alias.Bind.`。
   - `BoardContracts.cs:62`：`public virtual Aliases Aliases => Aliases.Empty;`（删 `new()`）。
   - `BoardProfiles.cs:247`：`aliases = rawAliases;`（`Aliases` 已完全不可变，删 `new Aliases(rawAliases)`）。
5. **WPF 零改动 & 缓存一致性**：
   - `NuttXHardwareLoader.ToAliasSummaries`（`NuttXHardwareLoader.cs:187–213`）：同步读取 `p.Aliases.IsOptional(alias)` → `HardwareViewSummary` 不变 → **`CSConfig.Wpf` 0 行改动**。
   - `HardwareProfile.Fingerprint()`（`BoardProfiles.cs:2194–2197`）：改为散列 `CollectFirmwareAliases(MainPlatform).Where(a => a.Optional)`，确保把主板别名从 `Required` 切换为 `Optional` 会正确刷新主机侧增量缓存。

---

## 7. 跨厂商与多 ISA 未来验证（Zero ARM / STM32 Assumptions）

以下 **10 行核心声明** 展示假想 **RISC-V（Espressif ESP32-P4）** 单板如何原封不动复用 `CSConfig.Hardware`（`BoardDefinition`、`Io`、`PinSignal`、`IHasChildDevices`、`IBindableDeviceNode`、`Aliases`、`IChosenPolicy`）与芯片无关器件 `Winbond.Devices.W25qxx`：

```csharp
public sealed class DemoEsp32P4Board : BoardDefinition
{
    private static readonly Esp32P4Part P4 = ESP32P4.Chip;
    public override IChip Chip => P4;
    public override IClockPlan Clock { get; } = new Esp32P4ClockPlan { XtalHz = 40_000_000, CpuHz = 360_000_000 };
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", P4.UART0) { Tx = P4.GPIO37, Rx = P4.GPIO38, TxIo = Io.Dma(P4.GDMA.Ch0), RxIo = Io.Irq },
        new Spi("spi2", P4.SPI2) { Sck = P4.GPIO6, Miso = P4.GPIO7, Mosi = P4.GPIO8, Transfer = Io.Dma(rx: P4.GDMA.Ch1, tx: P4.GDMA.Ch2),
            Devices = [ new W25qxx("flash0") { Cs = P4.GPIO10.ActiveLow(), MaxHz = 40_000_000 } ] },
    ];
    public override Aliases Aliases => [ Alias.Required("debug", "uart0"), Alias.Optional("storage", "flash0") ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x403E0000, 64 * 1024) };
}
```

同理，在 **PowerPC（如 NXP MPC5748G e200z4）** 与 **AArch64 / x86** 上，`Io.Dma(mpc.EDMA.Ch3)` 与 `mpc.PA12.ActiveLow()` 自动推导 `TDma`/`TPin`；而在 **Zephyr / FreeRTOS / 裸机** 宿主上，`Sdmmc` 不含任何 POSIX `VfsPath` 污染，`Chosen.Policies` 可直接挂接各自 OS 的 `IChosenPolicy` 实现，`GpioMode`/`GpioIrq` 亦无 STM32 `PinSpeed` 或 NVIC 优先级污染——`CSConfig.Hardware` 与 `Winbond.Devices.W25qxx` **零行修改**。

---

## 8. 真实单板 Before / After 完整对照

### 8.1 行数与冗余对比

| 文件 | Before（行） | After（行） | 缩减 | `chip`/`clock` 重复传参 | 重复别名条目 |
|---|---:|---:|---:|---:|---:|
| `modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs` | 290 | **164** | **-43.4%** | 21 → **0** | 13 → **0** |
| `modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs` | 418 | **230** | **-45.0%** | 38 → **0** | 25 → **0** |
| `modules/ICS/boards/ics-stm32h723zg/devicetree/derived/board_b.cs` | 62 | **37** | **-40.3%** | 6 → **0** | 0 → **0** |
| **合计** | **770** | **431** | **-44.0%** | **65 → 0** | **38 → 0** |

### 8.2 典型片段 Before vs After 对比

```csharp
// BEFORE (ics-stm32h743xi/board.cs:163–167, 189–192, 219–228)
Stm32H7Uart.Create("uart0", H743, ClockPlan, H743.USART1, tx: H743.PA9, rx: H743.PA10,
    line: UartFamily.Line(115200), rxMode: UartRx.Raw(),
    txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma,
    rxDma: H743.DMA1.Stream0, txDma: H743.DMA1.Stream1),
Stm32H7Gpio.Led("led0", H743, H743.PA3, activeLow: true, initialOn: false),
Stm32H7Sdmmc.Create4Bit("sd0", H743, ClockPlan, H743.SDMMC1,
    ck: H743.PC12, cmd: H743.PD2, d0: H743.PC8, d1: H743.PC9, d2: H743.PC10, d3: H743.PC11,
    cd: null, maxHz: 50_000_000u, media: SdmmcMediaPolicy.SdOnly,
    transport: TransportMode.Dma, bounceSectors: 8u, vfsPath: "/dev/sd0"),

// AFTER (v3 DSL — 纯硬件拓扑 + OS Chosen 桥接，100% 相同 DTB 字节)
new Uart("uart0", H743.USART1) { Tx = H743.PA9, Rx = H743.PA10,
    RxIo = Io.Dma(H743.DMA1.Stream0), TxIo = Io.Dma(H743.DMA1.Stream1) },
Gpio.Led("led0", H743.PA3.ActiveLow()),
new Sdmmc("sd0", H743.SDMMC1) { Ck = H743.PC12, Cmd = H743.PD2,
    Data = [H743.PC8, H743.PC9, H743.PC10, H743.PC11], Media = SdmmcMediaPolicy.SdOnly },
// OS POSIX VFS 桥接（位于 BoardDefinition.Chosen；省略即为纯裸 /dev/typed/sd0）：
// Chosen => new() { Console = "uart0", Policies = [PosixVfs.Block("sd0")] };
```

### 8.3 `modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs`（完整 After：164 行）

```csharp
using CSConfig.Hardware;
using CSConfig.NuttX.Families;
using CSConfig.NuttX.Families.Usb;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H743;

namespace ICS.Boards;

public sealed class IcsStm32H743XiBoard : BoardDefinition
{
    internal static readonly PartSelection H743 = STM32H743XIH6.Chip;

    // 7" IPS WKS70WSV078-WCT parallel RGB888 panel (1024x600 @ 60 Hz, 51.2 MHz typ PCLK).
    internal static readonly RgbPanel Wks70Wsv078Wct = new(
        Name: "WKS70WSV078-WCT",
        Width: 1024, Height: 600,
        Hsw: 20, Hbp: 140, Hfp: 160,
        Vsh: 3, Vbp: 20, Vfp: 12,
        PclkMinHz: 40_800_000u, PclkTypHz: 51_200_000u, PclkMaxHz: 67_200_000u);

    // Core Board V1.1 40-pin FPC LCD1 24-bit RGB888 wiring (all 28 signals AF14; format derived from 8/8/8).
    internal static readonly LtdcPins CoreV11Lcd1Pins = new()
    {
        Red   = [H743.PI15, H743.PJ0,  H743.PJ1,  H743.PJ2,  H743.PJ3,  H743.PJ4,  H743.PJ5,  H743.PJ6],
        Green = [H743.PJ7,  H743.PJ8,  H743.PJ9,  H743.PJ10, H743.PJ11, H743.PK0,  H743.PK1,  H743.PK2],
        Blue  = [H743.PJ12, H743.PJ13, H743.PJ14, H743.PJ15, H743.PK3,  H743.PK4,  H743.PK5,  H743.PK6],
        Pclk = H743.PI14, Hsync = H743.PI12, Vsync = H743.PI13, Den = H743.PK7,
    };

    public override string Name => "ics-stm32h743xi";
    public override IChip Chip => H743;

    // 25 MHz HSE -> 480 MHz SYSCLK (VOS0, LdoOnly), 240 MHz HCLK, 120 MHz APB1/2/3/4.
    // PLL2R = 200 MHz -> 100.0 MHz FMC SDCLK & 200 MHz SDMMC kernel clock.
    // HSI48 + CRS drives USB2_OTG_FS, leaving PLL3 free for Stm32H7Pll3Solver auto-solve.
    public override IClockPlan Clock { get; } = new H743ClockPlan
    {
        HseCrystalHz = 25_000_000,
        SupplyMode = H743SupplyMode.LdoOnly,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
        Pll2M = 5, Pll2N = 80, Pll2R = 2,
        FmcSource = FmcClockSource.Pll2R,
        SdmmcSource = SdmmcClockSource.Pll2R,
        I2c1235Source = I2c1235ClockSource.Hsi,
        I2c4Source = I2c4ClockSource.Hsi,
        UsbSource = UsbClockSource.Hsi48,
        HasLseCrystal = true,
    };

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var bl0 = new Pwm("bl0", TimChannel.Ch3, H743.PB0);
            return
            [
                // Stage 10: U2 IS42S32800J-7BLI 32 MB 32-bit SDRAM on FMC Bank 2 @ 0xD0000000
                // (BusWidth=32, RowBits=12, InternalBanks=4 derived automatically from pin lists).
                new FmcSdram("sdram0", H743.FMC, FmcSdramBank.Bank2)
                {
                    Address =
                    [
                        H743.PF0,  H743.PF1,  H743.PF2,  H743.PF3,  H743.PF4,  H743.PF5,
                        H743.PF12, H743.PF13, H743.PF14, H743.PF15, H743.PG0,  H743.PG1,
                    ],
                    BankAddress = [H743.PG4, H743.PG5],
                    Data =
                    [
                        H743.PD14, H743.PD15, H743.PD0,  H743.PD1,  H743.PE7,  H743.PE8,  H743.PE9,  H743.PE10,
                        H743.PE11, H743.PE12, H743.PE13, H743.PE14, H743.PE15, H743.PD8,  H743.PD9,  H743.PD10,
                        H743.PH8,  H743.PH9,  H743.PH10, H743.PH11, H743.PH12, H743.PH13, H743.PH14, H743.PH15,
                        H743.PI0,  H743.PI1,  H743.PI2,  H743.PI3,  H743.PI6,  H743.PI7,  H743.PI9,  H743.PI10,
                    ],
                    ByteMasks = [H743.PE0, H743.PE1, H743.PI4, H743.PI5],
                    Sdclk = H743.PG8, Sdcke = H743.PH7, Sdne = H743.PH6,
                    Sdnras = H743.PF11, Sdncas = H743.PG15, Sdnwe = H743.PC0,
                    ColumnBits = 9,
                    Timing = new(LoadToActive: 2, ExitSelfRefresh: 8, SelfRefresh: 5,
                        RowCycle: 7, WriteRecovery: 3, RpDelay: 2, RcdDelay: 2),
                    ReadPipeDelay = 1,
                    AllowExecute = true,
                },

                // Stage 20/30: PWM backlight (20 kHz TIM3_CH3 on PB0, idle LOW to prevent boot flash).
                new Tim("tim3", H743.TIM3) { PeriodNs = PwmFamily.FreqHz(20_000), Channels = [bl0] },

                // Stage 20: Common-anode RGB LEDs (active-low) and EXTI buttons (20 ms debounce).
                Gpio.Led("led0", H743.PA3.ActiveLow()),
                Gpio.Led("led1", H743.PB1.ActiveLow()),
                Gpio.Button("key0", H743.PA8.ActiveLow()),
                Gpio.Button("wkup", H743.PA2.ActiveLow()),

                // Stage 30: COM Type-C + U6 CH340X -> USART1 (115200 8N1, DMA1 S0/S1).
                new Uart("uart0", H743.USART1)
                {
                    Tx = H743.PA9, Rx = H743.PA10,
                    RxIo = Io.Dma(H743.DMA1.Stream0),
                    TxIo = Io.Dma(H743.DMA1.Stream1),
                },

                // Stage 30: 24-bit RGB888 LTDC on 40-pin LCD1 (LCD_RST NC on WKS70WSV078-WCT).
                new Ltdc("lcd0", H743.LTDC)
                {
                    Panel = Wks70Wsv078Wct,
                    Pins = CoreV11Lcd1Pins,
                    Backlight = DisplayBacklight.Pwm(bl0),
                },

                // Stage 30: On-chip DMA2D (Chrom-ART v2) 2D raster accelerator.
                new Dma2d("gfx0", H743.DMA2D),

                // Stage 30: I2C2 (400 kHz, DMA1 S2/S3) -> FT5446U touch; I2C4 (400 kHz, IRQ) -> EEPROM.
                new I2c("i2c2", H743.I2C2)
                {
                    Scl = H743.PB10, Sda = H743.PB11, SpeedHz = 400_000,
                    Transfer = Io.Dma(rx: H743.DMA1.Stream2, tx: H743.DMA1.Stream3),
                },
                new I2c("i2c4", H743.I2C4) { Scl = H743.PD12, Sda = H743.PD13, SpeedHz = 400_000 },

                // Stage 30: MicroSD card slot -> SDMMC1 4-bit IDMA (pure hardware; VFS bridge in Chosen).
                new Sdmmc("sd0", H743.SDMMC1)
                {
                    Ck = H743.PC12, Cmd = H743.PD2,
                    Data = [H743.PC8, H743.PC9, H743.PC10, H743.PC11],
                    Media = SdmmcMediaPolicy.SdOnly,
                },

                // Stage 30/40: USB2_OTG_FS composite device (CDC-ACM VCOM + CDC-NCM Ethernet).
                new UsbDev("usb0", H743.USB2_OTG_FS)
                {
                    Phy = UsbPhy.EmbeddedFs(dm: H743.PA11, dp: H743.PA12, transfer: Io.Dma()),
                    Identity = new(0x1209, 0x7430, 0x0101, "ICS Industrial", "ICS H743 Composite Device", "ICS-H743-000000"),
                    Functions =
                    [
                        new UsbSerial("usb_cdc0") { InterfaceName = "ICS Debug VCOM" },
                        new UsbNet("usb_net0") { InterfaceName = "ICS USB Ethernet (NCM)", MacAddress = "02:49:43:53:74:30" },
                    ],
                },
            ];
        }
    }

    public override Aliases Aliases =>
    [
        Alias.Required("debug", "uart0"),
        Alias.Optional("display", "lcd0"),
        Alias.Optional("gfx2d", "gfx0"),
        Alias.Optional("sdcard", "sd0"),
        .. Alias.OptionalSelf("bl0", "led0", "led1", "key0", "wkup", "i2c2", "i2c4", "usb0", "usb_cdc0", "usb_net0"),
    ];

    public override Chosen Chosen => new() { Console = "uart0", Policies = [PosixVfs.Block("sd0")] };

    public override FirmwareDecl Firmware => new()
    {
        // Top 128 KB flash sector of STM32H743XI 2 MB Dual-Bank Flash (0x08000000..0x08200000).
        Dtb = DtbPartition.Flash(address: 0x081E0000, size: 128 * 1024),
    };
}
```

### 8.4 `modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs`（完整 After：230 行）

```csharp
using CSConfig.Hardware;
using CSConfig.NuttX.Families;
using CSConfig.NuttX.Families.Usb;
using Motorcomm.Devices.Yt8512h;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;
using Winbond.Devices.W25qxx;

namespace ICS.Boards;

public sealed class IcsStm32H723ZgBoard : BoardDefinition
{
    internal static readonly PartSelection H723 = STM32H723ZGT6.Chip;

    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => H723;

    // 8 MHz HSE -> 550 MHz SYSCLK, 275 MHz HCLK, 137.5 MHz APB1/2/3/4; HSI48 + CRS for USB.
    public override IClockPlan Clock { get; } = new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        Pll2M = 4, Pll2N = 200, Pll2P = 8, Pll2Q = 5, Pll2R = 2,
        SdmmcSource = SdmmcClockSource.Pll2R,
        AdcSource = AdcClockSource.Pll2P,
        FdcanSource = FdcanClockSource.Pll2Q,
        FmcSource = FmcClockSource.D1Hclk,
        OspiSource = OspiClockSource.Pll2R,
        I2c1235Source = I2c1235ClockSource.Hsi,
        UsbSource = UsbClockSource.Hsi48,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
    };

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var phyRst = Gpio.Reset("phy_rst", H723.PF10.ActiveLow());
            var tim6 = Tim.Trigger("tim6", H723.TIM6, sampleHz: 20_000);
            var can0 = new Fdcan("can0", H723.FDCAN1)
            {
                Tx = H723.PB9, Rx = H723.PB8,
                BitRate = CanBitRate.FdBrs(500_000, dataBps: 2_000_000),
            };

            return
            [
                // U9 W9825G6KH-6I 32 MB 16-bit SDRAM on FMC Bank 1 @ 91.67 MHz (PC2_C/PC3_C analog-switch pads).
                new FmcSdram("sdram0", H723.FMC, FmcSdramBank.Bank1)
                {
                    Address =
                    [
                        H723.PF0,  H723.PF1,  H723.PF2,  H723.PF3,  H723.PF4,  H723.PF5,
                        H723.PF12, H723.PF13, H723.PF14, H723.PF15, H723.PG0,  H723.PG1, H723.PG2,
                    ],
                    BankAddress = [H723.PG4, H723.PG5],
                    Data =
                    [
                        H723.PD14, H723.PD15, H723.PD0,  H723.PD1,  H723.PE7,  H723.PE8,  H723.PE9,  H723.PE10,
                        H723.PA4,  H723.PA5,  H723.PE13, H723.PE14, H723.PE15, H723.PD8,  H723.PD9,  H723.PD10,
                    ],
                    ByteMasks = [H723.PE0, H723.PE1],
                    Sdclk = H723.PG8, Sdcke = H723.PC3_C, Sdne = H723.PC2_C,
                    Sdnras = H723.PF11, Sdncas = H723.PG15, Sdnwe = H723.PC0,
                    ColumnBits = 9,
                    Timing = new(LoadToActive: 2, ExitSelfRefresh: 8, SelfRefresh: 5,
                        RowCycle: 7, WriteRecovery: 3, RpDelay: 2, RcdDelay: 2),
                    SdClockDivider = 3, CasLatency = 3, ReadPipeDelay = 1,
                    AllowExecute = true,
                },

                // U13 W25Q512JVEIQ 64 MB Quad-SPI NOR Flash @ 100 MHz (zero ToOspiNorProfile mapper!).
                new OspiFlash("ospi0", H723.OCTOSPI1)
                {
                    Ncs = H723.PG6, Clk = H723.PB2,
                    Data = [H723.PF8, H723.PF9, H723.PF7, H723.PF6],
                    Profile = W25qxx.W25Q512JV,
                },

                new Dma2d("gfx0", H723.DMA2D),

                // CN1 J-Link VCOM (USART1) & Header H3 auxiliary UART (USART2).
                new Uart("uart0", H723.USART1)
                {
                    Tx = H723.PA9, Rx = H723.PA10,
                    RxIo = Io.Dma(H723.DMA1.Stream0), TxIo = Io.Dma(H723.DMA1.Stream1),
                },
                new Uart("uart1", H723.USART2)
                {
                    Tx = H723.PD5, Rx = H723.PA3,
                    RxIo = Io.Dma(H723.DMA1.Stream2), TxIo = Io.Dma(H723.DMA1.Stream3),
                },

                // CARD1 microSD slot -> SDMMC2 4-bit IDMA (pure hardware; /dev/sd0 bridged in Chosen).
                new Sdmmc("sd0", H723.SDMMC2)
                {
                    Ck = H723.PD6, Cmd = H723.PA0,
                    Data = [H723.PB14, H723.PB15, H723.PG11, H723.PG12],
                    CardDetect = H723.PD12.ActiveLow(),
                    Media = SdmmcMediaPolicy.SdOnly,
                },

                // 4-in-1 USB 2.0 Composite Device (nested Functions; explicit ICS vendor/product strings).
                new UsbDev("usb0", H723.USB1_OTG_HS)
                {
                    Phy = UsbPhy.EmbeddedFs(dm: H723.PA11, dp: H723.PA12, transfer: Io.Dma()),
                    Identity = new(0x1209, 0x7230, 0x0101, "ICS Industrial", "ICS H723 Composite Device", "ICS-H723-000000"),
                    Functions =
                    [
                        new UsbSerial("usb_cdc0") { InterfaceName = "ICS Debug VCOM" },
                        new UsbBulk("usb_bulk0")
                        {
                            InterfaceName = "ICS HighSpeed Bulk",
                            WinUsbInterfaceGuid = "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}",
                        },
                        new UsbNet("usb_net0") { InterfaceName = "ICS USB Ethernet (NCM)", MacAddress = "02:49:43:53:72:30" },
                        new UsbMsc("usb_msc0")
                        {
                            InterfaceName = "ICS Card Reader",
                            VendorStr = "ICS     ", ProductStr = "SD Card Reader  ",
                            IoBufSectors = 64,
                        },
                    ],
                },

                // Board LEDs (active-high), button (SW2 EXTI2), ETH PHY reset, and H1 loopback pair.
                Gpio.Led("led0", H723.PE3.ActiveHigh()),
                Gpio.Led("led1", H723.PE4.ActiveHigh()),
                Gpio.Led("led2", H723.PE5.ActiveHigh()),
                Gpio.Button("key0", H723.PE2.ActiveLow()),
                phyRst,
                new Gpio("gpio_out0", H723.PE6.ActiveHigh(), GpioMode.Output()),
                new Gpio("gpio_in0",  H723.PE11.ActiveHigh(), GpioMode.Input(GpioPull.Down, irq: new())),

                // U7 YT8512H 100M RMII Ethernet MAC + nested chip-independent PHY.
                new Eth("eth0", H723.ETH)
                {
                    Mdc = H723.PC1, Mdio = H723.PA2, RefClk = H723.PA1, CrsDv = H723.PA7,
                    Rxd0 = H723.PC4, Rxd1 = H723.PC5, TxEn = H723.PB11, Txd0 = H723.PG13, Txd1 = H723.PG14,
                    Phy = new Yt8512h("phy0") { PhyAddress = 1, ResetPin = phyRst },
                },

                // Header H1.9 / H4.4 -> I2C3 @ 400 kHz + DMA1 S4/S5.
                new I2c("i2c3", H723.I2C3)
                {
                    Scl = H723.PA8, Sda = H723.PC9, SpeedHz = 400_000,
                    Transfer = Io.Dma(rx: H723.DMA1.Stream4, tx: H723.DMA1.Stream5),
                },

                // Shared fixed 20 kHz TIM3 & exclusive mutable 1 kHz TIM4 PWM hosts.
                new Tim("tim3", H723.TIM3)
                {
                    PeriodNs = PwmFamily.FreqHz(20_000),
                    Channels = [new Pwm("pwm0", TimChannel.Ch1, H723.PC6), new Pwm("pwm1", TimChannel.Ch2, H723.PC7)],
                },
                new Tim("tim4", H723.TIM4)
                {
                    PeriodNs = PwmFamily.FreqHz(1_000),
                    PeriodPolicy = PwmPeriodPolicy.Mutable,
                    Channels = [new Pwm("pwm2", TimChannel.Ch2, H723.PD13)],
                },

                // ADC3 (D3 domain, BDMA CH0) internal diagnostic channels.
                new Adc("adc3", H723.ADC3)
                {
                    Transfer = Io.Dma(H723.BDMA.Channel0),
                    Channels =
                    [
                        AdcChannel.Internal("ain_vrefint",   AdcInternalInput.VrefInt,    minSampleNs: 5_000),
                        AdcChannel.Internal("ain_chip_temp", AdcInternalInput.TempSensor, minSampleNs: 10_000),
                        AdcChannel.Internal("ain_vbat_div4", AdcInternalInput.VbatDiv4,   minSampleNs: 10_000),
                    ],
                },

                // ADC1 16-bit 20 kHz TIM6_TRGO + DMA1.S6 circular stream.
                tim6,
                new AdcStream("adc1_wave", H723.ADC1)
                {
                    Resolution = AdcResolution.Bits16,
                    Trigger = AdcTrigger.TimTrgo(tim6),
                    Dma = H723.DMA1.Stream6,
                    RingFrames = 256,
                    Channels = [AdcChannelSpec.SingleEnded(H723.PA6), AdcChannelSpec.SingleEnded(H723.PB1)],
                },

                // Dual CAN-FD transceivers sharing 10 KB Message RAM (can1 cloned via record 'with').
                can0,
                can0 with { Name = "can1", Instance = H723.FDCAN2, Tx = H723.PB13, Rx = H723.PB12 },
            ];
        }
    }

    public override Aliases Aliases =>
    [
        Alias.Required("debug", "uart0"),
        Alias.Required("modbus", "uart1"),
        Alias.Required("sdcard", "sd0"),
        Alias.Optional("vrefint", "ain_vrefint"),
        Alias.Optional("chip_temp", "ain_chip_temp"),
        Alias.Optional("vbat_div4", "ain_vbat_div4"),
        Alias.Optional("wave_in", "adc1_wave"),
        Alias.Optional("gfx2d", "gfx0"),
        .. Alias.OptionalSelf(
            "usb0", "usb_cdc0", "usb_bulk0", "usb_net0", "usb_msc0",
            "led0", "led1", "led2", "key0", "phy_rst", "gpio_out0", "gpio_in0",
            "i2c3", "pwm0", "pwm1", "pwm2", "can0", "can1", "eth0", "ospi0"),
    ];

    public override Chosen Chosen => new() { Console = "uart0", Policies = [PosixVfs.Block("sd0")] };

    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(address: 0x080E0000, size: 64 * 1024),
        AlsoSupport =
        [
            Spi.Support(maxDevices: 1, transport: TransportMode.Dma),
            W25qxx.Support(maxDevices: 1),
        ],
        Capacity =
        [
            UsbSerialFamily.Max(devices: 1, storageBytes: 3072),
            UsbMscFamily.Max(devices: 1, storageBytes: 33280),
        ],
        OptionalAliases = [("storage", MtdFamily.Ref)],
    };
}
```

### 8.5 `modules/ICS/boards/ics-stm32h723zg/devicetree/derived/board_b.cs`（完整 After：37 行）

```csharp
using CSConfig.Hardware;
using ST.STM32.STM32H7.Host;
using Winbond.Devices.W25qxx;
using static ICS.Boards.IcsStm32H723ZgBoard;

namespace ICS.Boards;

/// <summary>
/// Derived Board B sharing the exact single firmware image of IcsStm32H723ZgBoard:
/// swaps 'debug' (USART2) and 'modbus' (USART1), adds SPI4 + nested W25Qxx ('storage').
/// Inherits Base.Chosen (Console = "uart0", Policies = [PosixVfs.Block("sd0")]).
/// </summary>
public sealed class IcsStm32H723ZgBoardB : DerivedBoard<IcsStm32H723ZgBoard>
{
    public override string Name => "ics-stm32h723zg-b";

    public override IEnumerable<IDeviceNode> Devices =>
    [
        Base.Device("uart0"),
        Base.Device("uart1"),
        Base.Device("sd0"),
        new Spi("spi4", H723.SPI4)
        {
            Sck = H723.PE2, Miso = H723.PE5, Mosi = H723.PE6,
            Transfer = Io.Dma(rx: H723.DMA1.Stream4, tx: H723.DMA1.Stream5),
            Devices = [new W25qxx("flash0") { Cs = H723.PE4.ActiveLow() }],
        },
    ];

    public override Aliases Aliases =>
    [
        Alias.Bind("debug", "uart1"),
        Alias.Bind("modbus", "uart0"),
        Alias.Bind("sdcard", "sd0"),
        Alias.Bind("storage", "flash0"),
    ];
}
```

> **Gate 1 衍生板换屏 & 纯裸块设备示例（零 `WithPanel`，零 `Backlight` 重复，零 VFS 耦合）**：
> ```csharp
> public override IEnumerable<IDeviceNode> Devices =>
> [
>     Base.Device("sdram0"),
>     Base.Device("uart0"),
>     Base.Device("tim3"), // 自动携带嵌套 bl0
>     Base.Device<Ltdc>("lcd0") with { Panel = Panel480x272 }, // Backlight 自动重映射到 bl0Bound！
> ];
> public override Chosen Chosen => Base.Chosen with { Policies = [] }; // 如同时移除 sd0 或保留纯裸 /dev/typed/sd0
> ```

---

## 9. DTB 与生成物逐字节等价证明

### 9.1 锁定 Pre-DSL SHA-256 基线（已实测复核）

| 生成产物 | 字节数 | 锁定 SHA-256 |
|---|---:|---|
| `build-h743/dtb/board.dtb` | `17,703 B` | `2d7dc094f5a9a929a487f4750c8af1b372171c80b8e8a6f86f3e1a357e7fa0c2` |
| `build-h743/csconfig/generated/typed/devices.h` | `1,788 B` | `c5e8f94bc496e056cb193552b40899f39632241bc4c3f79a9554696318f0681a` |
| `build/dtb/board.dtb` | `31,191 B` | `4348683125a8a3e70d9a9d9a5d40636447f2d9e4d1f61bcbfaa9a055e4a868a5` |
| `build/csconfig/generated/typed/ics-stm32h723zg-b.dtb` | `8,044 B` | `7fcf0adf62fb2183ada7d66412ad3c655a1f3a12a158dbcaacdfc31c7397cace` |
| `build/csconfig/generated/typed/devices.h` | `3,373 B` | `2efbe81a5751665aca1fadba159941e5ca989882388f3048b3c026075f1b6894` |

### 9.2 逐项逐字节不变量清单

| 序列化组件 | 保持逐字节一致的硬条件 |
|---|---|
| **设备排序、`/memory-windows` 与 `phandle`** | `PlatformDtbWriter.OrderDevices`（`PlatformDtbWriter.cs:406–472`）按 `(InitLevel, 拓扑序, Ordinal Name)` 排序，设备与 `phandle` 与声明序无关；**但 `BuildMergedMemoryWindows`（`BoardProfiles.cs:1151–1253`）按 `devices` 数组顺序追加 `IMemoryWindowContributor`**，因此 `PlatformGraphBinder.Bind()` 强制按 **`orderedOrig`（Pass 1 DFS 前序）**返回（H723 上 `sdram0` 恒先于 `ospi0`），保证 `/memory-windows/item-i` 逐字节一致。 |
| **Provider 排序** | `Providers` 按 `Symbol` Ordinal 排序（`BoardProfiles.cs:546`），不变。 |
| **`Sdmmc.HwConfig` 默认极性** | **关键**：当 `CardDetect is null` 时发射 `cd_active_low = true`（`CardDetect?.IsActiveLow ?? true`），当 `WriteProtect is null` 时发射 `wp_active_low = false`（`WriteProtect?.IsActiveLow ?? false`），严格匹配 `Stm32H7SdmmcNode.cs:90,92,252–253`（否则 H743 `board.dtb` 差 1 字节！）。 |
| **`PosixVfs.Block` 降级与 `/chosen`（`USER-1`）** | `BlockFamily.CompilePlatformDevices` 将 `PosixVfs.Block("sd0")` 降级写入 `sd0.CompiledVfsPath = "/dev/sd0"`，`family-config/vfs_path` 仍精确发射 `"/dev/sd0"`（未桥接发射 `""`）；`board_b.cs` 继承 `Base.Chosen` 同样得 `"/dev/sd0"`；`PlatformDtbWriter` 的 `/chosen` 节点保持仅含 `console` + `console-phandle` 不变。 |
| **`UsbDev.Ep0BufBytes` 默认值** | 默认值严格保持 **`UsbDevFamily.DefaultEp0BufBytes`（`256u`）**（`UsbDevFamily.cs:13`、`Stm32H7UsbDevNode.cs:106,617,672`），保证 `ep0_buf_bytes = 256` 与 `g_os_usb_dev_storage_pool` 0 字节偏差。 |
| **USB/ETH 去客户化默认值（`USER-2`）** | `UsbMscFamily.cs:28–29` schema 原型中和为 `"NuttX   "`（8 B）/ `"Mass Storage    "`（16 B），`FirmwareFingerprintEmitter.cs:62–84,247–259` 仅散列结构 `StructSchema` 不散列 `CStr` 字面量；H723 `board.cs` 显式写 `VendorStr = "ICS     ", ProductStr = "SD Card Reader  "` 与 `MacAddress = "02:49:43:53:72:30"`，H743 显式写 `MacAddress = "02:49:43:53:74:30"`，`NetifPrefix` 维持默认 `"usb"` / `"eth"`。 |
| **Display `ResetPin` 命名** | C# 属性统一为 `ResetPin`（原 `ResetGpio`），但 `DisplayNodeBase.FamilyConfig`（`DisplayFamily.cs:570`）发射的 DTB 字段名保持 `"reset_gpio_dev"` 不变。 |
| **GPIO 引脚打包顺序** | `FmcSdram`: `[SDCKE, SDNE, SDCLK, SDNRAS, SDNCAS, SDNWE, BA*, NBL*, A*, D*]`；`Sdmmc`: `[CK, CMD, D0..Dn, CD?, WP?]`；`OspiFlash`: `[NCS, CLK, IO0..IO3]`；`LtdcPins`: `[CLK, HSYNC, VSYNC, DE, R*, G*, B*]`；`UsbDev`: FS `[DM, DP, ID?, SOF?, VBUS?]` / ULPI `[CK, STP, DIR, NXT, D0..D7, VBUS?]`；`Eth`: 与旧 `GetRmiiPinPairs()` 顺序完全一致。 |
| **`Gpio.HwConfig`** | 无 `Irq` 时 `irq_priority = 0u`、`irq_enabled = false`（匹配 `Stm32H7GpioNode.cs:122–123`）。 |
| **`Tim.Trigger` 周期公式** | `sampleHz > 0u ? 1_000_000_000UL / sampleHz : 0UL`（匹配 `Stm32H7TimNode.cs:425`）。 |
| **`Fdcan` 默认值与 RAM 布局** | `ClassicRate.DataSamplePointPermille = 750`；`CompileSharedMessageRam` 按 `(InstanceNumber, Name)` 排序分配偏移，不变。 |
| **`Ltdc` PLL3 求解** | `Stm32H7Pll3Solver` 未改动；`BuildFirmwareObjects` 仍按相同 `PixelClockConstraint` 顺序联合求解并写入各平台独立 `Ltdc` 克隆。 |
| **`Dma2d` `ResourceKey` 规范化** | `("peripheral", "DMA2D")` → `("dma2d", "DMA2D")` 仅用于 Host 冲突检测，**不写入 DTB 或 C 代码**。 |
| **USB 描述符与端点分配** | `UsbCompositeCompiler.cs:231` 按 `f.Name` Ordinal 排序，嵌套与扁平产出 100% 相同字节流。 |
| **别名表与 `devices.h`** | `CollectFirmwareAliases` 输出完全相同的 `(AliasName, Family, Optional, Compatible)` 集合并按 `AliasName` Ordinal 排序；DTB `/aliases` 仅含 `Target` 非空条目（H723 主板仍不含 `"storage"`）。 |
| **固件指纹域名标签** | `FirmwareFingerprintEmitter.DomainTag`（`FirmwareFingerprintEmitter.cs:11`）**必须保持 `"CSConfig.NuttX.FirmwareFingerprint.v1"` 不可修改**！ |
| **`typed_firmware.c` 无源码注释** | 已核实 `TypedFirmwareEmitter.cs` 全文仅 L130 一行固定头注释，**不含任何 `.Source` 或 C# 类名反射输出**，因此连 `typed_firmware.c` 与 `firmware_fingerprint.h` 亦保持 100% 逐字节等价。 |
| **`StorageRequest` 命名与对齐** | 所有存储请求名（如 `"{Name}_rx_ring"`、`"{Name}_std_filters"`）与对齐值保持原样。 |
| **衍生板 `board_b.cs` 复用** | `board_b.cs` 改为 `Base.Device("uart0")` / `Base.Device("uart1")` 与主板参数 100% 相同（`115200 8N1 Raw DMA1 S0/S1 & S2/S3`），`.dtb` 不含 `SourceRef`，故 `ics-stm32h723zg-b.dtb` 亦 100% 逐字节一致。 |

### 9.3 主机侧 Roslyn 缓存版本键递增（不影响 DTB 指纹）

为防止开发者本机旧缓存 `.dll` 污染增量构建，必须递增以下 5 个主机缓存键：

| 文件与行号 | 旧键 | 新键 |
|---|---|---|
| `nuttx/tools/CSConfig/Hosts/NuttX/BoardTreeLoader.cs:223` | `"CSConfig.SocHost.v6"` | `"CSConfig.SocHost.v7"` |
| `nuttx/tools/CSConfig/Hosts/NuttX/BoardTreeLoader.cs:274` | `"CSConfig.SocStat.v5"` | `"CSConfig.SocStat.v6"` |
| `nuttx/tools/CSConfig/Hosts/NuttX/BoardTreeLoader.cs:445` | `"CSConfig.DeviceHost.v2"` | `"CSConfig.DeviceHost.v3"` |
| `nuttx/tools/CSConfig/Hosts/NuttX/BoardTreeLoader.cs:486` | `"CSConfig.BoardAuthor.v5"` | `"CSConfig.BoardAuthor.v6"` |
| `nuttx/tools/CSConfig/Hosts/NuttX/BoardProfiles.cs:2151` | `"CSConfig.HardwareProfile.v2"` | `"CSConfig.HardwareProfile.v3"` |

---

## 10. 完整影响面与分阶段工作包（`DSL-WP1..4`）

### 10.1 精确影响面清单

- **零改动区域**：`nuttx/drivers/typed/**`、`nuttx/include/nuttx/typed/**`、`modules/**/native/**`、全部上游 NuttX 子系统、`nuttx/tools/CSConfig/Wpf/**`、`nuttx/tools/CSConfig/Config/**`、`nuttx/tools/CSConfig/Codegen/**`、`modules/ST/soc/stm32/h7/host/STM32H723/checks_h723_parts.py`（仅测 `PartSelection` 与 `H723ClockPlan`，`partial` 后仍完全兼容）。
- **生产源码（55 文件 + 删除 2 文件）**：
  - `CSConfig.Hardware`（6 文件 = 改 3 + 增 3）：改 `BoardContracts.cs`（`IChosenPolicy`、`Chosen.Policies`、`BoardDefinition` 快照、`DerivedBoard.Devices`/`Aliases`、`Alias`/`Aliases`）、`DeviceContracts.cs`、`PlatformDtbWriter.cs`（适配 `Aliases` 原始条目遍历 + 重复/null 守卫）；新增 `IoMode.cs`、`PinSignal.cs`、`PlatformGraphBinder.cs`。
  - `CSConfig.NuttX`（25 文件）：`BoardProfiles.cs`（`Bind` + `PlatformCompileContext` + `RemapOnly` + `if (!hasFatalError)` 未识别 `IChosenPolicy` 拒收 + `L247` + `L298–302` + **`L936–980` 删旧重叠分支** + `L1503` 捕获 `fwAliases` + `L1748–1812` 单点 Rule B4 + `L2151` + `L2194` + `L2268`）、`BoardTreeLoader.cs`、`NuttXHardwareLoader.cs`、`Emitters/EmitterHelpers.cs`（`CollectFirmwareAliases` 删旧重叠合并）、`Families/IFamilyPackage.cs`（`PlatformCompileContext` + `CompilePlatformDevices` 新签名）、13 个 `Families/{Adc,AdcStream,Block,Can,Display,Eth,Gfx2d,Gpio,I2c,Mtd,Pwm,Spi,Uart}Family.cs`（含 `PosixVfs`/`BlockVfsBridge` 与每板局部 `boardVfsCtx`、`GpioMode`/`sealed record GpioIrq`、`CanBitRate`、`QuadNorSpec`、`II2cDeviceNode`、`ResetPin`、11 处 `Support(uint)` 统一、`StorageRequest` 键校验与 `(Owner, Req)?`）、7 个 `Families/Usb/{UsbDescriptorModels,UsbCompositeCompiler,UsbDevFamily,UsbSerialFamily,UsbBulkFamily,UsbMscFamily,UsbNetFamily}.cs`（含 `WithCompiledAllocation(IUsbDeviceNode, ...)`、`RecordReplacement`、`PhyKind`、`DefaultEp0BufBytes = 256` 及去客户化默认值）。
  - `modules/ST/soc/stm32/h7/`（19 文件，删 `Stm32H7ClockPlanAdapter.cs`）：`devicetree/STM32H7/Stm32H7ClockPlan.cs`（加 `partial`）、`host/Stm32H7ClockPlan.Host.cs`（替换 `Adapter`，强制 `uart.EffectiveKernelSource`）、`host/Stm32H7Chip.cs`、`host/IStm32H7ClockConsumer.cs`、15 个 `git mv` 重命名后的 `host/{Adc,Dma2d,Eth,Fdcan,FmcSdram,Gpio,I2c,Ltdc,OspiFlash,Pwm,Sdmmc,Spi,Tim,Uart,UsbDev}.cs`（18 个具体 `sealed record`）。
  - 片外器件（2 文件，删 `W25qxxNorSpec.cs`）：`modules/Winbond/devices/w25qxx/host/W25qxx.cs`（`git mv` 自 `W25qxxNode.cs`）、`modules/Motorcomm/devices/yt8512h/host/Yt8512h.cs`（`git mv` 自 `Yt8512hNode.cs`）。
  - 真实单板（3 文件）：`ics-stm32h743xi/devicetree/board.cs`、`ics-stm32h723zg/devicetree/board.cs`、`ics-stm32h723zg/devicetree/derived/board_b.cs`。
- **测试套件（24 个 C# 测试文件 + 1 个 Python 集成测试）**：
  - `nuttx/tools/CSConfig/Tests/`（共 24 个顶层 `*.cs` 中 **23** 个需改动，仅 `UserConfigChecks.cs` 0 改动）：
    - **18 个**直接调用旧节点构造/工厂：`AdcFamilyChecks.cs`、`BdmaMemoryChecks.cs`、`BlockFamilyChecks.cs`（含 **82** 处 `VfsPath`/`vfsPath` [其中 53 处 `vfsPath:` 实参] 迁至 `Chosen.Policies = [PosixVfs.Block(...)]` 与 14 个 `*NodeBase` 测试桩；11 处 DTB JSON `vfs_path` 断言保持不变）、`BootArtifactsChecks.cs`（注：`L100` 为解码 DTB `vfs_path` 断言，非 `VfsPath` 迁移点）、`CanFamilyChecks.cs`、`DriverInclusionChecks.cs`（含 `L475` 1 处 `vfsPath:`）、`EthFamilyChecks.cs`、`Gfx2dFamilyChecks.cs`、`GpioFamilyChecks.cs`、`H723FmcSdramChecks.cs`（含 `L944` 1 处 `vfsPath:`）、`H723MultiGraphChecks.cs`（含 **5** 处 `vfsPath:` [`L1721,1735,1850,2028,2222`；`L1894` 为 DTB `vfs_path` 断言] 与 6 个 `*NodeBase` 测试桩）、`H723UsbChecks.cs`（含 `L699` `WithCompiledAllocation`）、`I2cFamilyChecks.cs`、`OspiFlashChecks.cs`、`PwmFamilyChecks.cs`、`SpiW25qxxChecks.cs`、`TypedFirmwareCompileChecks.cs`（注：`L175–176` 为 C 结构体 `vfs_path` 注释/断言，非 `VfsPath` 迁移点）、`UsbCompilerChecks.cs`（含 `WithCompiledAllocation` 与 2 个 `*NodeBase` 测试桩）；
    - **4 个**仅适配 `Aliases`/`OptionalAliases` 或 `*NodeBase` 测试桩：`BoardProfileChecks.cs`、`CodegenChecks.cs`、`DisplayFamilyChecks.cs`（4 个 `*NodeBase` 测试桩）、`HardwareContractsChecks.cs`（新增 `GetHashCode` 反射不变量测试）；
    - **1 个**仅将测试桩 `StubUartNode : UartNodeBase` 由 `class` 改为 `record`：`UartFamilyChecks.cs`。
    - **全仓 `*NodeBase` 测试桩合计**：**31** 个真实内部类分布于 **8** 个文件（`BlockFamilyChecks.cs` 14、`H723MultiGraphChecks.cs` 6、`DisplayFamilyChecks.cs` 4、`Gfx2dFamilyChecks.cs` 2、`UsbCompilerChecks.cs` 2、`CodegenChecks.cs` 1、`EthFamilyChecks.cs` 1、`UartFamilyChecks.cs` 1），均由 `class` → `record` 消除 `CS8865`；基类默认 `virtual Bind()` 避免 31× `CS0535`。
  - `modules/ST/soc/stm32/h7/host/tools/H743SocAndPll3Checks.cs`（1 个，含 `WithPanel` 3 处、`Stm32H7ClockPlanAdapter` 19 处、独立 `Validate(ctx)` 19 处）。
  - **独立 `node.Validate(ctx)` 精确分布（40 处 / 8 文件）**：`H743SocAndPll3Checks.cs`（19）、`GpioFamilyChecks.cs`（5）、`I2cFamilyChecks.cs`（5）、`BlockFamilyChecks.cs`（3）、`BootArtifactsChecks.cs`（3）、`SpiW25qxxChecks.cs`（2）、`UartFamilyChecks.cs`（2）、`BdmaMemoryChecks.cs`（1）。
  - `nuttx/tools/CSConfig/Tests/test_selected_board.py`（`L49–54` `install_lab_board` 与 `L314` `vfs_path == "/dev/sd0"` 断言保持不变）：
    - `L218–226`：内联 `LabBoardB` 字符串替换（去掉 `Stm32H7ClockPlanAdapter` 与 `Stm32H7Uart.Create`；`LabBoardB` 继承 `Base.Chosen` 自动获得 `/dev/sd0`）；
    - **`L229`**：`LabBoardB.Aliases` 改为 `[Alias.Bind("debug", "uart0"), Alias.Bind("modbus", "uart2"), Alias.Bind("sdcard", "sd0")]`；
    - **`L320–322`**：`rx: H723.PA10` → `Rx = H723.PA10` 与 `uart1` `460800` 波特率替换串同步为新 `board.cs` 写法；
    - **`L336–337`**：`uart1` `8300000` 波特率错误变异串同步为新 `board.cs` 写法；
    - `L338–339`：UART `Delimited(0)` 变异字符串同步；
    - `L340–341`：旧 `rxDma: null, txDma: null` 变异在新 DSL 下已是**编译期不可表示状态**，改为验证非法空 DMA 传入 `Io.Dma<ChipDmaStream>(null!)` 触发 `OSCFG_TOPOLOGY` 或 BDMA 域冲突触发 `OSCFG_DMA_DOMAIN`，并新增负例验证 `Io.Dma(null)` Roslyn 编译期报错。
- **同步更新的 v2 规范文档（确保 `check_typed_doc_symbols.py` 通过）**：
  - `nuttx/Documentation/design/typed-driver-framework/ARCHITECTURE-OVERVIEW.md:14, 34`（删除旧符号 `` `Stm32H7Spi` ``、`` `W25qxxNode` `` 引用，否则 `check_typed_doc_symbols.py` 退出 1）；
  - `nuttx/Documentation/design/typed-driver-framework/adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md:20, 37`；
  - `nuttx/Documentation/design/typed-driver-framework/v2-requirements.md:182, 187, 204`（含 **Rule B4 规范表行 `L204`**）。

### 10.2 分阶段工作包（单次原子绿色集成）

> 因遵守 **Delete First（零过渡兼容壳）**，`DSL-WP1..4` 在同一特性提交序列中按依赖顺序落地，每包完成即过对应编译/测试子门禁，最终以全绿合并。

| 工作包 | 核心交付 | 新增专项回归测试 |
|---|---|---|
| **DSL-WP1**<br>通用硬件契约 | `IoMode.cs`（哨兵嵌套于 `Io`）、`PinSignal.cs`、`PlatformGraphBinder.cs`（DFS 前序返回、4 种重复实例、环两分支处置、`RemapOnly` + `IsRemapOnly`）；`DeviceNode`（`protected ParentNode`、`sealed ToString()`、`GetHashCode()`）、`IHasChildDevices`、`IBindableDeviceNode`、`NodeBindContext`、`DeviceNodeBindingExtensions`；`BoardDefinition` 环/null/歧义安全快照 + `Device<T>` + `DerivedBoard.Devices` 复用快照；`IChosenPolicy` + `Chosen.Policies`；`AliasEntry`/`Alias`/`Aliases`（`[CollectionBuilder]`、`Pairs` 原始序、null 守卫、`ToBindings()` 清 `Source`）；`PlatformDtbWriter` 适配 | 快照引用相等与重名歧义/环防爆；嵌套前序展平与 `IMemoryWindowContributor` 序不变；4 种重复实例报错；非 `Parent` `CRefNode` 拓扑重映射；纯非可绑定环透传 vs 含 `IBindableDeviceNode` 环直接报 `OSCFG_TOPOLOGY`；外部缺失 `Parent` 报错；`Aliases` 重复/null 键检测；`DerivedBoard` 继承 `ToBindings()`（`Source == null`）vs 显式 `Alias.Optional` 拒绝 |
| **DSL-WP2**<br>NuttX 宿主与家族层 | 14 个 `*NodeBase` 转 `abstract record`（全覆写 `GetHashCode()` + 默认 `virtual Bind()` + `StorageRequest` 四元组键校验 + `(Owner, Req)?`）；`IFamilyPackage.CompilePlatformDevices` 切 `PlatformCompileContext`（引用相等 `MarkPolicyHandled`）；`BlockFamily` 删公开 `VfsPath` + 增 `PosixVfs.Block`/`BlockVfsBridge`（`TryAdd` + `bridgedIndices` + 每板局部 `boardVfsCtx`）与懒 `EffectiveBounceSectors`；`GpioMode`/`sealed record GpioIrq` 迁入 `GpioFamily.cs`；`CanBitRate`（`Classic`/`Fd`/`FdBrs`）；`QuadNorSpec` 迁入 `MtdFamily.cs`；`II2cDeviceNode`/`ISpiDeviceNode`/`IEthPhyNode`；`IDisplayNode.ResetPin` + null 过滤 `DeclaredReferences` + `Backlight is null` 守卫；`UsbDevNodeBase.PhyKind` + `DefaultEp0BufBytes = 256`；`UsbSerial`/`UsbBulk`/`UsbMsc`/`UsbNet`（`IUsbDeviceNode? Parent` + 去客户化默认值 `"NuttX   "`/`"Mass Storage    "`/`"02:00:00:00:00:01"`）；全仓 11 处 `Support(uint)` 统一；`BoardProfiles.cs` 接入 `Bind`、`RemapOnly`、`if (!hasFatalError)` 未识别 `IChosenPolicy` 拒收、`L247`、`L298–302`、`L936–980` 删旧重叠分支、`L1503` + **`L1748–1812` 单点 Rule B4 校验**、`L2268`；`CollectFirmwareAliases` 删旧重叠合并；5 个缓存键递增 | 跨板 `Base.Device("usb0")` 零污染；`PosixVfs.Block` 主板与衍生板共用 `"/dev/sd0"` 零跨板 `Claim` 冲突、重名设备/别名安全拒绝、别名重复桥接拒绝、显式空串拒绝、省略即纯裸 `/dev/typed/<name>`、衍生板继承与 `SourceRef` 归一、早退循环不误报未识别 `IChosenPolicy`；`GpioMode.Input(..., irq: new())` 非空 `DebounceMs == 0` 与 `irq: new(20)` 运行期断言；`Gpio.Button(...) with { Mode = GpioMode.Input() }` 零误报；`Devices => null!` 拒收；衍生板 `Alias.Optional` 异族/`Compatible` 拦截；`lastValidatedStorage` 跨 DMA 主控 `with` 失效；`GetHashCode()` 反射不变量测试；`UsbMsc`/`UsbNet` 中立默认值断言 |
| **DSL-WP3**<br>SoC / 器件 / 真实单板 | `Stm32H7ClockPlan` `partial : IClockPlan`（删 `Adapter` 与 `Stm32H7Clock.From`，强制 `uart.EffectiveKernelSource`）；15 个 ST H7 Host 文件 `git mv` 为 1:1 类名（18 个具体 `sealed record`，含 `I2c.Devices`、`Ltdc.Support`、`Ltdc.ResetPin`、`Dma2d` `ResourceKey("dma2d", ...)`、`Fdcan` 自标记（未编译回落 `ComputeMessageRamWords()`）、`Ltdc.SolvedPll3`、`Tim.Validate()` `TrgoUpdate`（`!ctx.IsRemapOnly` 保留 `hadNestedChannels`）、`AdcChannelSpec` 私有构造 + 新增 `Internal`、`AdcStream` 默认对齐、`Gpio.Speed`/`IrqPriority`、`Gpio.Button(byte? irqPriority = null)`、全员 `{ get; init; }` 与 `GetHashCode()`、删 `WithPanel`/`OspiNorProfile`/`AdcStreamChannel`）；`W25qxx.cs`（含 `W25Q512JV` `QuadNorSpec`，删 `W25qxxNorSpec.cs`）与 `Yt8512h.cs`；重写 H743 / H723 / `board_b` | `Fdcan` 主板双实例 (`0W`/`928W`) vs 衍生板单 `Base.Device("can1")` (`0W`) 并发隔离、未编译 `MessageRamWords == ComputeMessageRamWords()` 及 `boundCan0 with { ... }` 清零；`Ltdc` 懒求解 + `with { Panel = P2 }` 失效 + 联合 PLL3 求解；`Sdmmc`/`FmcSdram`/`LtdcPins` 引脚长度自动推导与非法/空引脚零 NRE 诊断；孤儿子节点与外部未绑定 `Parent`/`Trigger.Tim` 零 NRE/IOE 诊断；`Uart` `with { Instance = USART2 }` 切 `Pclk1` 及同 mux 组双 UART `KernelSource == null` 零误报；`Tim.Trigger` `with` 改写 `PeriodNs`/`Channels` 拦截（含 `RemapOnly` 保留） |
| **DSL-WP4**<br>测试迁移、验证与 Gate B | 迁移 24 个 C# 测试文件（含 31 个 `*NodeBase` 测试桩 `class→record`、40 处独立 `.Validate(ctx)`、89 处 `VfsPath`/`vfsPath` [60 处 `vfsPath:` 实参：`BlockFamilyChecks` 82、`H723MultiGraphChecks` 5、`DriverInclusionChecks` 1、`H723FmcSdramChecks` 1]→`PosixVfs.Block`）与 `test_selected_board.py`（`L218–229, L320–322, L336–341`）；运行完整门禁矩阵与 5 份锁定产物 SHA-256 逐字节比对；同步更新 `ARCHITECTURE-OVERVIEW.md:14,34`、`ADR-005:20,37`、`v2-requirements.md:182,187,204`（Rule B4）；执行 **Gate B** 独立设计评审委员会复审 | 编译期负例（Roslyn `EmitAssembly` 确认 `OspiFlash.Transfer = Io.Dma()`、`UsbPhy.UlpiHs` 传 `Irq`、裸 `ChipPin` 赋 `PinSignal`、`new UsbSerial("x") { Parent = uart0 }`、`Io.Dma(null)` 均触发 C# 编译错误） |

### 10.3 验收门禁命令矩阵

| 门禁 | 执行命令 | 合格标准 |
|---|---|---|
| **架构边界检查** | `python -B nuttx/tools/CSConfig/Tests/check_architecture_boundaries.py` | 0 violations（源码 + PE `#Strings`/`#US`/`#Blob` + `AssemblyRef`） |
| **CSConfig 全部 C# 单测** | `dotnet run`/`dotnet test`（按既有 CSConfig 测试入口运行全套 `*Checks.cs` + `H743SocAndPll3Checks.cs`） | 100% PASS，0 warnings |
| **ST H7 型号模型回归** | `python -B modules/ST/soc/stm32/h7/host/tools/test_selected_parts.py` | 100% PASS |
| **板级与便携工程 Python 测试** | `python -B -m unittest nuttx/tools/CSConfig/Tests/test_selected_board.py nuttx/tools/CSConfig/Tests/test_workspace.py nuttx/tools/CSConfig/Tests/test_project_init.py nuttx/tools/CSConfig/Tests/test_module_catalog.py` | 100% PASS |
| **H723 & H743 DTB / `devices.h` 重建** | `cmake --build build -t dtb` 与 `cmake --build build-h743 -t dtb`（及完整固件编译） | **5 份产物 SHA-256 与 §9.1 锁定基线 100% 逐字节一致** |
| **文档符号一致性** | `python -B nuttx/tools/check_typed_doc_symbols.py` | `OK: Verified ...`（exit 0） |
| **Gate B 美学复审** | 独立设计评审委员会源码复审 | 0 P0/P1 且评分 ≥ 9.5 / 10 |
