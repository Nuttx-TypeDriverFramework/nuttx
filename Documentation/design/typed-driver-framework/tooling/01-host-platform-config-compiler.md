# Host C#平台配置编译器

> 客户工程当前只交付 UART。下文涉及的独立 W25Qxx 包、PC 样板和 hosted MTD 测试均已退出当前源码树，对应路径、命令和验证结果仅供回顾原阶段。

Contract version：1.0。状态：厂商字段对齐及 H723 VGT6/ZGT6 封装规则已通过独立设计复核；当前已授权手动 PC/Host 最小节点实施，即一次 C# 强类型声明到 STM32 HAL `pre-native candidate` C 预览。ICS Board 保持 ZGT6；本批不接 CMake、不编译生成 C 或固件、不做板测。

## 1. 主权、执行位置与完整外设生命周期

本次厂商配置字段对齐修订已通过独立设计复核；当前最小 PC/Host 实施授权不等于本规范已实现或验证通过。

状态：当前已授权手动 PC/Host 最小节点实施，目标为现有 ICS / STM32H723ZGT6，并支持独立 VGT6 DIY 精确料号示例；节点范围与未验证事项见 §1.1。本阶段不要求 CMake 集成、固件或生成 C 编译及板测。设计复核不表示源码实现、生成、构建、测试或板测通过。本文 `S=modules/soc/st/stm32/h7`、`B=modules/boards/ics/ics-stm32h723zg` 均相对customer根目录，NuttX根是其nuttx子目录。PC使用.NET10普通C# file-based app及固定版本项目/包引用；MCU只有公共C API、静态native代码和生成描述，不执行C#、脚本或语言驱动wrapper。DTS仅可为受控生成中间，不能成为第二人工输入。普通file/socket FD与typed运行入口保持各自owner。

人工硬件选择唯一在早期C#声明：芯片包定义精确CPU架构/core/ISA、硬件能力与合法候选；Board声明一次PCB接线和外接器件；产品对具名endpoint Enable业务参数。唯一module resolver据所选芯片派生公共架构模块、兼容工具链和内部Kconfig架构/芯片符号。Kconfig人工输入只管OS软件功能并核对派生能力。CMake/pkg引用提供可用定义和构建环境，不独立选择第二块板或芯片。声明只运行一次，再派生native模块/宏并probe，最后确定性绑定，禁止按native数值回调重新选择硬件。

1. **Framework/API owner:** common family options, semantic signal-role vocabularies, units, validation hooks, source-origin machinery, canonical lowering targets and lifecycle. No STM32 AF constants, registers, port bits or package-pin tables in core SDK.
2. **SoC/chip package:** named physical controller/pin objects for the exact selected silicon and package; legal signal→pin alternatives; shared mux/remap constraints; internal clock/reset/power/DMA routes and native encoding/lowering. Package code imports existing native vendor macros instead of transcribing their numbers into C#. A new chip adds its own catalog/lowerer without core knowing its port nomenclature.
3. **Board package:** one typed source for actual PCB signal connections, mounted external parts/oscillator constraints and Board-owned supplies/reset connections. No AF numbers or STM32 GPIO macros. It exports stable named endpoints, e.g. `Fmc`, `Ethernet`, `DebugUart`. Board part timing/geometry facts continue to have one component/model owner; no second table in the app.
4. **Application/product:** named endpoint Enable and business/default operating parameters, publication path, software capacities and chosen consumer placement. It does not restate wiring, clock gates, GPIO resources or parent/child IDs. Where a product permits a real choice (e.g. an exposed connector pin function), Board explicitly exports that choice; arbitrary hidden pin remapping is not an application option.
5. **Host compiler:** validates all ownership joins, merges shared physical dependencies once and generates canonical data/C registration/provenance. BSP consumes this same generation, executes hardware operations and observes actual state. Host does not claim that a legal declaration was physically wired or has become Ready.

Default code contains no explicit generics. Existing generated `DeviceRef<TRole>` can remain internal/package plumbing; no `Type.Name` inference, string-based peripheral/resource search or public casts are introduced. StableName is still a real package identity, never inferred from a C# member name or `/dev` path.

The model is a **named peripheral instance with a professional contract, real hardware connections, desired operating configuration and a separately observed lifecycle state**. Pins, clock sources, IRQ priorities and DMA routes are aspects of binding that instance; they are not separate add-on features or a universal options bag. The same professional schema determines which fields exist, which connections are immutable/selectable, who may choose them and when a change is legal. The resource matrices below are coverage evidence for package/compiler authors, not a demand that an application fill every field for every peripheral.

| Stage | Single author / operation | State and failure contract |
|---|---|---|
| Declare | API owner declares the professional input/configuration/lifecycle schema; SoC package exports actual named native instances/capabilities/adapter signatures and private hardware constraints. | No hardware effects. An uncompiled or absent backend is not declared usable. Immutable fact and selectable input are explicitly different; a stale native default cannot decide an otherwise selectable input. |
| Bind | Board library connects physical signals/components/parent resources and selects each mutable internal resource (or a complete named resource profile), including clock source and interrupt settings. | The early C# pass records identity-only/symbolic bindings and actual model/package once; native facts are resolved/validated afterward. Inputs are frozen, not re-authored in CMake/Kconfig. The Board can describe mutually exclusive endpoints; only enabled product set reserves active resources. No native-value-dependent user code is run before facts exist. |
| Configure | Product calls a named endpoint's Enable with professional options and explicitly exposed business profile/priority override in the same early C# declaration pass. | Enable authors the **desired graph on PC**, not hardware enable. It records intended hardware/modules and literal/symbolic options before native configuration/probe. After probe the compiler resolves facts and validates/expands exactly once without re-executing C# callbacks. Missing choice/unsupported value/conflict fails with the captured typed path/origin; no partial candidate is published. |
| Native startup | After declaration/probe/resolution/P6 and native compile/link, the existing reset entry executes the generated NativeStartup program once ([core03 §1.2](../core/03-bsp-porting.md)). | This is the explicit pre-Load hardware phase for CPU/bootstrap requirements, with internal-safe stack/code, reset-safe bounded waits and actual readback. It is not a provider transaction or a second HAL_Init/SystemInit. Later immutable CPU/PLL outputs only Observe that established state. |
| Load | Existing `os_platform_description_load_static/load_dtb` reads the generated graph into an owned snapshot. | Read-only validation, no hardware effects. Validate compiled identities, schema, ranges, route/priority/resource constraints and budget independently of Host claims. Host objects do not survive or execute on MCU. |
| Enable/activate | Boot coordinator or existing `os_platform_switch_begin` executes the prepared affected closure. | Actual reset/power/clock/pins/IRQ/DMA/memory/backend sequencing belongs to native providers/family lifecycle. IRQ stays masked until the backend is ready. Prepare is side-effect-free; commit/publish requires actual Observe. Boot irreversible memory admission and running live-memory restrictions keep their existing failure/fatal-recovery contract. |
| Operate | Application opens `/dev/...`, queries the existing typed family interface and submits requests/subscribes to callbacks. | Only Ready supported functions run. Callback delivery is core-owned, not a caller-provided ISR. Each buffer/Request/Session/lease follows its owner lifetime; closing one Session does not free a live shared source or external-memory backing. |
| Reconfigure | Family maintenance/configuration owner handles its professional runtime option change, or platform config owner loads/switches a whole candidate. | Schema identifies what may change at runtime; Board wiring/immutable facts cannot be rewritten through a business option. Full affected shared-resource closure is quiesced and old IRQ markers/leases drain; unsupported fixed/boot-only changes fail before mutation. Failure restores and observes the old real state, or retains a diagnosed partial/fault state under the existing recovery contract. No claimed rollback based solely on old descriptors. |
| Stop/retire | Existing family/core lifecycle stops ingress, cancels/drains requests/callbacks, masks/drains IRQ and relinquishes dependencies in reverse order. | Actual hardware quiescence precedes freeing/reusing contexts/mappings. Timeout retains the required resources. Snapshot/provider/plan/retired instance references survive until their real holders release. ALWAYS_ON/fixed resources may lose a logical lease while remaining on. A live heap/code/stack backing cannot be retired as an ordinary idle peripheral. |

This establishes three finite choice classes for every field: **immutable selected fact** (never an author setter), **Board/package choice** (set once or by a complete explicitly exposed profile), and **product/runtime professional option** (owned by that family, with its stated change phase). The schema's owner classification is exhaustive. A newly added family must classify its inputs and connections before exposing its endpoint; it does not gain a generic escape hatch. No public `ConfigureAnything`, arbitrary register script or array of unrelated knobs is added.

The exact family APIs below stay small. Resource construction helpers in §2.2–2.4 are the typed **chip/Board package-authoring surface**; consumer code receives frozen endpoint views and the family owner's ordinary options. Series-wide typed references are validated against the selected full part before use. 本文是设计规范；PC/Host 实施已获用户授权，实际生成、构建和测试结果须另据证据记录；本批不要求固件或生成 C 编译及板测。

### 1.1 厂商配置字段对齐与单源生成

所有厂商 SoC/BSP 包均按已选且由模块版本 pin 住的固件库设计私有 Host typed 配置面。厂商库以初始化结构体、配置表或函数参数表达可配置项时，包内 DTO 对实际有配置意义且归该包所有的字段，尽可能保持原名称、嵌套层级、单位和枚举语义；例如 STM32 HAL 的 `Init.WordLength`、`Init.CLKPolarity`。不同厂商不必有 `InitTypeDef`，也不要求公共 SDK 复制这些名称。包作者在同一 typed 源字段与厂商 native 字段之间声明确定转换，记录所选头文件/库版本及字段来源；改版时按包版本检查差异。Host 端使用具名枚举、typed 数量和已选包事实，不让用户填写 HAL 宏的整数编码、寄存器地址或复刻 C 结构内存。

公共 UART baud、CAN nominal/data bitrate、SPI target 最大时钟等仍按协议/业务语义由专业 owner 拥有。若厂商库使用分频、时间段或消息 RAM 偏移，包内依据同一目标、已选真实时钟和共享资源分配做 checked 推导，并验证精度、范围、冲突；生成的私有 DTO/只读 normalized 记录可使用厂商原字段名，**同一物理选择不能再要求应用填写另一套 HAL 字段**。真正可由 Board/产品选择的厂商特性才作为受支持 typed 选项导出，并明确其 owner、阶段及默认来源。Board 只填 PCB 接线、器件与板内资源默认一次；应用只看到 Board 公布的业务选项。`Instance`/寄存器指针、handle 的 `State`/`Lock`、DMA handle/传输指针、回调、运行时计数与实际 Observe 值不是配置字段。引脚 AF 编码、底层对象地址由 SoC 事实/native 路线持有，Board 仍用具名 pin 和信号。

编译器在既有 P0–P6 单次声明、probe、归一和验证之后，从**同一份已验证图**投影现有 canonical C/DTB、可选受控二进制以及包内厂商 C 指定成员初始化器/数组；所有投影共享同一个字段来源映射和 pin 的包版本，不让生成的 C 与 DTB 各自读一份人工表。厂商初始化器只服务该包的 native adapter，不成为公共 wire schema；native 再按现有 Load/Prepare/Apply/Observe 合同核对和执行。可选二进制遵守 [platform02](../platform/02-device-tree-dynamic-config.md) 的显式字段/版本/长度编码，绝不 `memcpy` HAL struct 当持久 ABI：C 指针、padding、字节序及编译器布局均不可作为 wire 承诺。Host field map 报告源 C# 字段、派生依据、canonical 字段和厂商 C 字段；目标库字段变动或无法确定投影时配置失败。H7 的实际字段与受控生成示例见[STM32H7私有适配](../ports/stm32h7-clock-binding.md#7-厂商字段对齐示例)。

当前获授权的首个 PC 节点是手动运行一个 Host 可执行程序，执行一次 C# 强类型脚本声明，再看一份 STM32H7 HAL 初始化 C 文本。此节点以同一声明中的完整、强类型 `Init` 字段作为 UART/SPI/FDCAN 唯一可写配置输入；暂不同时开放 baud/bitrate/目标频率等可与 `Init` 冲突的第二套 setter，也不先实现完整 Board factory、goal solver、共享 FDCAN RAM allocator 或 P0–P9。ST 私有 HAL 头文件读取、宏规则与芯片 shape/初始化生成器归 `modules/soc/st/stm32/h7/host/tools`；`nuttx/tools` 仅保留芯片中立的 Host API、schema 与通用流程，不增加 ST 分支或通用插件框架。这个最小节点可从冻结的同一声明输出逐字段来源映射、诊断和标明 **pre-native candidate** 的可读 C 预览；尚未核实的 USART1 kernel clock、可达波特率/误差、native adapter 与 canonical `SourceFieldKey` 均明确记为 pending。该预览仅供审阅，不发布为 canonical C/DTB，不送入 CMake/native 构建，也不表示硬件 Ready。以后接通正式 P0–P6 时仍从这一次配置源做目标 probe、归一和验证，再按上段生产投影规则发布；不得另建一份可写 HAL 图。

## 2. Host公开编写API、单位与资源连接

命名空间 `Nuttx.PlatformConfig`，具体物理controller编写类在 `Nuttx.PlatformConfig.Authoring`，与compiler内部role marker区分。以下为设计的精确接口摘录，不表示现有程序集已经具备这些成员。SDK身份对象构造器仅SDK内部；外部SoC/Board程序集通过§9.2的public Packaging factories合法取得，再组合自己的具名facade，不继承sealed SDK身份类型。所有连接、部件和列表在附件时deep-copy/freeze；早期Board constructor内只记录symbolic draft，整个一次C#声明结束冻结。之后不执行用户数值回调。

```csharp
public readonly record struct Hertz(ulong Value);
public readonly record struct Nanoseconds(ulong Value);
public readonly record struct Bytes(ulong Value);
public readonly record struct ContractVersion(ushort Major, ushort Minor);
public enum TransportMode : uint { Pio=1, Irq=2, Dma=3 }
public enum RateGoalKind : uint { Exact=1, Ceiling=2 }
public readonly record struct FrequencyGoal(RateGoalKind Kind, Hertz Value)
{
    public static FrequencyGoal ExactHz(ulong value);
    public static FrequencyGoal CeilingHz(ulong value);
}
public sealed record SourceOrigin(string File,int Line,int Column,string FieldPath,string Expression);
public sealed record ConfigDiagnostic(string Code,string Message,SourceOrigin Origin,
    string Requested,string Supported,DiagnosticSeverity Severity);
public enum DiagnosticSeverity { Info,Warning,Error }
public sealed record TargetIdentity(string Soc,string SiliconProfile,string Board,string BoardRevision);
public sealed record CapabilityProvenance(string BindingSetVersion,string FactsRevision,string BoardConstraintsRevision);
public sealed record ResourceBudgets(uint InternalCriticalBytes);
// Nuttx.PlatformConfig: chip-neutral identity-bearing objects.
public sealed class ChipPin
{
    internal ChipPin();
    public string Name { get; }             // diagnostics; no address/AF/bit field
}
public sealed class PinElectricalProfile { internal PinElectricalProfile(); }

public sealed class RmiiPins
{
    public required ChipPin ReferenceClock { get; init; }
    public required ChipPin TransmitEnable { get; init; }
    public required ChipPin TransmitData0 { get; init; }
    public required ChipPin TransmitData1 { get; init; }
    public required ChipPin ReceiveData0 { get; init; }
    public required ChipPin ReceiveData1 { get; init; }
    public required ChipPin CarrierSenseDataValid { get; init; }
}
public sealed class MdioPins
{
    public required ChipPin Clock { get; init; }
    public required ChipPin Data { get; init; }
}

public sealed class FmcSdramPins
{
    // Exact bus-role collections, indexed by the physical signal number.
    public required IReadOnlyList<ChipPin> Address { get; init; } // A0..A(n-1)
    public required IReadOnlyList<ChipPin> Data { get; init; }    // D0..D(n-1)
    public required IReadOnlyList<ChipPin> BankAddress { get; init; } // BA0..
    public required IReadOnlyList<ChipPin> ByteMask { get; init; }    // NBL0..
    public required ChipPin Clock { get; init; }
    public required ChipPin ClockEnable { get; init; }
    public required ChipPin ChipSelect { get; init; }
    public required ChipPin RowAddressStrobe { get; init; }
    public required ChipPin ColumnAddressStrobe { get; init; }
    public required ChipPin WriteEnable { get; init; }
}

// Family endpoints: concrete public types, no generic resource bag.
public sealed class RmiiEthernetEndpoint
{
    internal RmiiEthernetEndpoint();
    public ClockConnection Clock { get; }
    public ResetConnection Reset { get; }
    public RmiiPins Pins { get; }            // frozen Board wiring view
    public MdioConnection? Management { get; } // conditional on bound PHY model
    public void Enable(EthernetEnableOptions options);
}
public sealed class FmcControllerEndpoint
{
    internal FmcControllerEndpoint();
    public ClockConnection Clock { get; }
    public ResetConnection Reset { get; }
    public PowerConnection Power { get; }
}
public sealed class SdramEndpoint
{
    internal SdramEndpoint();
    public void Enable(MemoryUseOptions options);
}
public readonly record struct MacAddress(byte A, byte B, byte C,
    byte D, byte E, byte F);
public enum LinkNegotiation : uint { Auto = 0, Fixed = 1 }
public sealed record EthernetEnableOptions(string Path, MacAddress Mac,
    uint MtuBytes, LinkNegotiation Negotiation, uint SpeedMbps,
    bool FullDuplex, EthernetTransferOptions Transfers);
public sealed record TransferOptions(TransportMode Mode, bool AllowBounce);
public sealed record EthernetTransferOptions(TransferOptions Transmit,
    TransferOptions Receive);
public sealed record MemoryUseOptions(bool UseForHeap);
```

`EthernetEnableOptions` mapsthe existing `os_net_config` writable fields, publication Path and explicit existing transport-policy intent. `LinkNegotiation` values come from the ETH owner's existing Auto0/Fixed1 contract; Auto requires SpeedMbps=0/FullDuplex=false, Fixed uses capability-supported 10/100/1000 and duplex. ABI/reserved are generated, MAC must be a valid six-byte unicast value and MTU must fit compiled capability. `Transfers.Transmit/Receive` cover NET DEFAULT operation TX/RX with exactly the requested PIO/IRQ/DMA mode and bounce policy; unsupported combinations fail. Physical DMA route/resource IDs are bound once by the SoC/Board connection's declared route selection, not passed as app integers. Where several legal routes exist the Board connection must nominate its supported/default route explicitly, or expose a typed route selector; the compiler does not choose a route heuristically. Other families generate their actual phase properties (ADC Finite/Stream, SD Command/Metadata/Sector, UART Tx/Rx) from the existing owner contract. No mode fallback or size threshold is introduced. No MAC/IP defaults are guessed. IP/socket configuration remains network-service/application policy rather than pin mux setup. `MemoryUseOptions` selects a mounted memory's product policy, not replacement SDRAM timing. DMA pool byte count has no new public argument: the compiler consumes the sole pinned `Pools` profile directly and computes existing memory placements; the app does not pass the same value through again.

MII has a separate concrete `MiiEthernetEndpoint.Pins:MiiPins`; there is no universal Ethernet `.Pins:RmiiPins` or mode cast. The seven RMII data/clock roles above are distinct from two management signals. Actual `drivers/ethernet.md` PHY/DT paragraph defines MDIO-managed PHY nodes with bus/address/reset/power; selected first PHY binding therefore requires `MdioConnection`. `Management` is nullable only for a future/selected PHY binding whose professional contract explicitly permits a different management path; an unsupported fixed/unmanaged link is rejected, not inferred from omitted MDIO. This design does not silently expand existing PHY capabilities.

Selected SoC package generates concrete `Stm32H723Zg` with `ChipPin PA0`, `PA1`, ... as series references checked against the selected bondout; `Fmc1:FmcController`, `Ethernet1:EthernetController` and other named series instances subject to selected-target validation. `FmcController` and `EthernetController` here are concrete Host authoring classes in `Nuttx.PlatformConfig.Authoring`, separate namespaces from existing role-marker interfaces. Their exact Bind signatures:

```csharp
public FmcBoardConnection BindSdram(FmcSdramPins pins, SdramComponent memory,
    PinElectricalProfile electrical);
public RmiiEthernetBoardConnection BindRmii(RmiiPins pins, EthernetPhyComponent phy,
    MdioConnection? management, PinElectricalProfile electrical);
```

They consume selected chip capability facts and selected compiled adapter catalogs. Controller-associated **immutable** clock/reset/power connections come from the SoC instance; configurable source/route/priority/voltage selections are explicitly authored in C# under §2.2–2.4, not hidden behind a native fixed default. Board connections additionally supply external supplies/reset lines/clock sources that are real PCB choices. The whole-chain contract below is normative for this contract and closes the earlier brief clock placeholder; it does not claim an already implemented solver or silently substitute a frequency.

### 2.2 时钟源、共享程序与phase

This revision applies to **all configurable peripheral resources**, not just pin mux. A configurable clock-source selector is a C# choice. Immutable internal wiring is automatic; a programmable source with several legal alternatives is never silently treated as immutable because the current native Board code hardcodes one selection. Core07 remains the owner of public clock records, phases and actual-state rules.

#### 2.2.1 引用与选择

The following declarations expand the short reference declarations in §3; there is only one type of each name. Every reference retains the same private context/module/version/silicon/package owner as ChipPin, plus its complete selected resource/physical identity. Only package/compiler factories construct them. All are frozen after Board binding; no app changes a shared connection by setting an ordinary property.

```csharp
public sealed class ClockOutput
{
    internal ClockOutput();
    public string Name { get; }
    public Hertz? DeclaredFixedRate { get; } // expected static fact; never ActualHz
}
public sealed class ClockInput
{
    internal ClockInput();
    public string Name { get; }
    public ClockConnection Connect(ClockOutput source, ClockGoal goal,
        ClockChangePhase phase, ClockProgram? program = null);
}
public sealed class ClockConnection
{
    internal ClockConnection();
    public ClockInput Input { get; }
    public ClockOutput Source { get; }
    public ClockOutput Output { get; }
    public ClockGoal Goal { get; }
    public ClockChangePhase Phase { get; }
}
public sealed class ClockGoal
{
    internal ClockGoal();
    public static ClockGoal Exact(ulong hertz);
    public static ClockGoal Exact(ClockOutput expectedSource);
    public static ClockGoal Within(ulong hertz, uint tolerancePpm);
}
public enum ClockChangePhase { BootOnly, Runtime }
public enum ClockProgramExecutionOwner { NativeStartup, FrameworkTransaction }
public sealed class ClockProgram
{
    internal ClockProgram();
    public ClockProgramExecutionOwner ExecutionOwner { get; }
}
public sealed class ClockController
{
    internal ClockController();
    public void UseProgram(ClockProgram program);
}
```

`ClockGoal.Exact(hz)` records desired_hz=hz/tolerance_ppm=0; `Within` records literal desired_hz and explicit ppm tolerance. `Exact(fixedSource)` records a typed source-rate reference, resolved once from verified native facts later; it does not read a HAL macro or unknown frequency while the early C# declaration runs. This is a closed internal literal-or-fixed-source expression, not arbitrary executable late code. On resolution requested Hz must be nonzero and core07 overflow-safe tolerance rules apply. These are **clock-output** goals; SPI etc. retain existing FrequencyGoal Exact/Ceiling protocol-rate semantics. A ceiling-only clock request requires an explicitly selected SoC/Board profile with a definite requested output satisfying the ceiling; it is not silently reduced to an arbitrary desired_hz. No rounding, parent replacement or tolerance expansion is permitted.

`ClockInput` is a named sink/mux selection point, e.g. `chip.Fmc1.Clock`, not a string resource query. `ClockOutput` names a physical provider's consumable output; its expected native rate is unavailable during declaration until resolution, so user code cannot branch on it to select hardware dependencies. `ClockConnection.Output` identifies the resulting peripheral output, allowing another sink to depend on it. All connections form one DAG. Parent identity lowers to `source_output_id`; resolved target rate/tolerance to `os_clock_output_desc`; power/ancestors/boot operations come from selected provider/claim metadata. A root has no invented parent. Multiple independent mux inputs have distinct ClockInput members even if they share one native controller/lock.

`Connect` is available to Board/source-definition code. `FmcBoardConnection.UseClock(ClockConnection)` and each equivalent family Board binding associates exactly the connection whose Input belongs to that actual controller. Bind rejects a connection from another peripheral, another package or another Host run. If the input is immutable and has one package-declared connection, omission uses that immutable connection. If selectable, Board must call UseClock explicitly or select a named Board resource profile that contains a definite choice. A raw native default is not an authoring declaration. App-facing `ClockConnection` has no Select/Connect method.

#### 2.2.2 私有程序与执行owner

ClockProgram is a sealed SDK-owned reference with no common register/divider/PLL fields. SoC generates its **private options DTO** from the existing private clock schema, not a derived ClockProgram class. Its factory passes that typed record and SDK-created native program descriptor through the public package-authoring context in §9.2; only the SDK constructs/freezes ClockProgram. Existing STM32H7 private M/N/P/Q/R/fraction fields remain SoC-specific. Common code carries complete binding/schema/silicon/owner metadata; framework-transaction-owned programs lower to the existing private attachment, while native-startup-owned programs lower to [core03 §1.2](../core/03-bsp-porting.md)'s early artifact. No C#/C object dump, common PLL cast or register script is added.

Closed SoC factory signature is `Stm32h723ClockPrograms.Create(Stm32h7PrivateClockOptions options):ClockProgram`; its instance holds the SDK-created ChipAuthoringContext and exact NativeClockProgramDescriptor. It calls that context's public ClockProgram factory (see §9.2), not an internal constructor or derived base. Early declaration checks owner/reference shape, deep-freezes typed input and captures provenance; numerical checks occur in post-probe resolution without rerunning the factory. `SelectedBoot` is explicitly a native-startup-owned choice under [core03 §1.2](../core/03-bsp-porting.md). Board selects one authoritative C# program/profile; current hardcoded Board macros cease to author it. Custom tuning uses this private DTO where supported; unsupported tuning fails. Numeric legal ranges remain the SoC schema/native HAL facts.

Every program privately binds its **actual physical controller owner**, execution owner and affected outputs. `ClockController.UseProgram` supplies it once in C# Board declaration. A native-startup program required by CPU/bootstrap remains required even when FMC is disabled; a framework-transaction program expands with its actual consumer closure. Identical repeat is idempotent; conflicting programs for one controller fail unless the Board exposes an explicit coherent alternative. Optional Connect(program) is restricted to a framework-transaction program owned by that sink provider; it cannot attach/replay an upstream native-startup PLL program on the FMC gate. Private options are never copied into each consumer.

No ClockProgram is required where a native binding can validate/prepare a source + public rate goal without private options; its deterministic quantization/division algorithm and legal ratio set are SoC-owned. If the source/target admits several valid internal programs and that binding has no unique declared selection rule, it must demand an explicit named program; common code does not pick an arbitrary divider. Public desired rate, chosen parent and private program must agree exactly (or within stated tolerance). Per-output shared PLL/circuit constraints are checked together; contradictory rates/programs are ConfigConflict even when each is individually in range.

Chips without PLL/VCO use the same references. A physically fixed/self-started source needs no program and no fake prepare/apply. A **programmable circuit already established by native startup**, such as selected H723 PLL1, can have a C# native-startup program yet expose only immutable SELF_STARTED/ALWAYS_ON/FIXED_RATE observation in the later OS epoch; these describe different lifecycle phases, not conflicting capabilities. [core03 §1.2](../core/03-bsp-porting.md) fixes that selected boundary. BOOT capability does not imply runtime change; unsupported native-startup changes return reboot-required without resetting/writing. Other chips' genuine framework-transaction Boot/Runtime capabilities remain unchanged.

#### 2.2.3 Board源与受支持程序

```csharp
// Board package code. Named outputs/programs must be exported by the selected
// SoC catalog; these members are design contracts; implementation is not claimed.
chip.Clocks.Pll1.UseProgram(chip.Clocks.Programs.SelectedBoot);
var fmcClock = chip.Fmc1.Clock.Connect(
    source: chip.Clocks.Pll1Q,
    goal: ClockGoal.Exact(chip.Clocks.Pll1Q),
    phase: ClockChangePhase.BootOnly);
Fmc.UseClock(fmcClock);

// On another selected chip/profile that actually supports these two sources:
var selectedSource = chip.PeripheralClocks.HighSpeedSource;
var selectedGoal = boardClockProfile.StorageGoal;
storage.UseClock(chip.Storage.Clock.Connect(selectedSource, selectedGoal,
    ClockChangePhase.Runtime, boardClockProfile.StorageProgram));
```

The second example is capability-parametric and claims no extra H723 mux/rate. In the selected first example, PLL1 program is consumed once by native startup; FMC selects its already-established Q output and controls only its own allowed gate/mux under the later transaction. Current Host exports still need implementation; source_output_id must become the real declared parent. `Exact(Pll1Q)` resolves a determinate nonzero **expected rate from the selected startup program and Board source facts**, checked using probed HAL numeric constraints. It is not silicon-inherently-fixed frequency or actual observation. Existing STM32_PLL1Q_FREQUENCY/Board macros become generated projections of this same program. Unprogrammed/unknown outputs fail resolution; actual rate/source remain independently observed.

Mounted crystal/oscillator nominal frequency, tolerance, startup and pins are Board component facts. `ExternalClockInput.Connect(ExternalClockComponent source):ClockOutput` is the exact Board API for such physical connections; the component's frozen `NominalRate:Hertz`, `TolerancePpm:uint`, `Startup:Nanoseconds` and signal/electrical requirements come from its single component/model definition. Internal oscillator calibration/capabilities are SoC facts. This separates expected nominal frequency from runtime observed actual_hz. Board C# selects a mounted source; corresponding early native declarations are generated from that one Board fact, not copied into board.h. Probe route/range facts cannot depend on a P6-selected oscillator value; SoC capability imports remain independent of Board programming, and Board value-dependent private validation runs after Board binding.

An application sees `board.Fmc.Clock.Source`/Goal for inspection and selects only Board-exported business resource profiles (e.g. storage performance modes) through its endpoint's generated Enable options. `PeripheralResourceProfile` is an internal-constructed frozen Board package handle containing a complete coherent clock/IRQ/DMA/power policy; per-board named members are generated, e.g. `board.Storage.Profiles.Normal`. A generated optional `Resources:PeripheralResourceProfile?` Enable field chooses that declared profile; null means the single explicitly declared Board default. Profile identity must belong to that endpoint/Board context. It is not a string bag, new policy file, capacity profile or way to override undeclared resources. Every profile fixes all configurable resource choices it affects; it cannot contain a dangling 'auto source'.

For the selected H723 NativeStartup owner a product/runtime resource profile cannot select a different shared PLL1 program. The Board selects its early program once for that firmware; optional endpoint profiles may choose only supported later-owned gate/mux choices against its established outputs. The general coherent-profile rule is not an exception permitting live startup-clock replay.

#### 2.2.4 验证与投影

Host checks selected source membership, exact sink identity, requested nonzero Hz/tolerance/phase, real compile capability, full private program identity/ranges, mutual/shared output constraints and graph cycles before P6. Missing source/profile/native support is an error, not fallback. For **FrameworkTransaction** ownership, C/DTB contain the same goals/outputs and applicable private attachments; native prepare checks actual silicon/revision/source/division, apply runs under its existing transaction/safe hook and Observe verifies enabled/ready/source/actualHz before publication. For **NativeStartup**, P6 instead emits the build-owned early artifact consumed once by reset startup before Load ([core03 §1.2](../core/03-bsp-porting.md)); it is not a later executable private attachment or provider apply. C/DTB carry only the corresponding immutable expected goals/outputs for later validation/Observe. Host stages have no hardware effects, and a goal/saved descriptor is never actual-state evidence in either phase.

### 2.3 IRQ线路、优先级与OS调用约束

IRQ configuration is not omitted merely because it is normally internal. Core07's existing **OS logical priority0 highest, range [0,priority_count)** remains unchanged. No NVIC bit shift, priority-group bit count, CPU interrupt-vector number or MCU-specific ordering appears in the public authoring API.

```csharp
public sealed class CpuTarget { internal CpuTarget(); public string Name { get; } }
public sealed class InterruptLine { internal InterruptLine(); public string Name { get; } }
public enum InterruptTrigger { RisingEdge=1, FallingEdge=2, LevelHigh=3, LevelLow=4 }
public sealed record InterruptSettings(uint Priority, CpuTarget Cpu,
    InterruptTrigger Trigger, bool Shared);
public sealed class InterruptInput
{
    internal InterruptInput();
    public InterruptTrigger RequiredTrigger { get; }
    public InterruptConnection Connect(InterruptLine line, InterruptSettings settings);
}
public sealed class InterruptConnection
{
    internal InterruptConnection();
    public InterruptLine Line { get; }
    public InterruptSettings Settings { get; }
}
public sealed record InterruptOverride(uint Priority, CpuTarget Cpu);
```

SoC generates typed named hardware cause/line inputs per controller (e.g. a controller may have one combined IRQ, or separate RX/TX/Error/DMA terminal lines) and named CpuTarget members. It declares which physical cause can reach which line/controller/CPU, supported triggers, effective logical priority count and whether priority/routing is fixed or programmable. Board supplies default InterruptSettings once for each needed line, either explicitly or through a named package/Board resource profile whose contents are inspectable in generated configuration. An enabled controller with missing configurable priority/default is an error; no priority number is invented by the compiler. An immutable line can supply its exact fixed settings automatically. `Priority=0` is legal only when that backend/RTOS combination can legally use it.

`UartBoardConnection.UseInterrupt(InterruptConnection)` is the single-line concrete binding signature; multi-line families generate exact named UseRxInterrupt/UseTxInterrupt/UseErrorInterrupt etc. according to selected native topology. If those roles share one physical line they refer to the same InterruptLine, not separate fake resources. App-facing family endpoint exposes read-only named InterruptConnection members. A Board can permit application priority/CPU tuning by generating optional `Interrupts:InterruptOverride?` in that endpoint's Enable options, validated against the Board's declared bounds/allowed CPUs. Null uses the declared Board default. This override never chooses a new peripheral cause, route, trigger or Shared flag. If the Board exposes no override, the property is absent from its concrete Enable type. A change to a live IRQ remains a platform configuration switch, never a direct OS interrupt operation from a configuration callback.

For a system with logical priority8 legal for this ISR, a source-level example is:

```csharp
DebugUart.UseInterrupt(chip.Uart3.Interrupt.Connect(
    chip.Interrupts.Uart3,
    new InterruptSettings(Priority: 8, Cpu: chip.Cpus.Cpu0,
        Trigger: chip.Uart3.Interrupt.RequiredTrigger, Shared: false)));
```

The integer8 is an example input requiring package validation, not a recommended/default H723 priority. `RequiredTrigger` is the declared member of the actual sealed InterruptInput type above. It returns the single fixed **semantic** trigger token recorded in the selected SoC cause descriptor and is available during early C# declaration without reading HAL numbers or hardware. If the input supports selectable triggers, the getter rejects with the existing reference diagnostic requiring an explicit supported InterruptTrigger in Connect; it does not choose one. If no fixed/selectable trigger contract is available, the getter/binding reports incomplete or unavailable selected IRQ metadata. The later native probe/bind must still verify the stated trigger capability. Thus this example is valid only for a selected input declaring one fixed trigger; it introduces no guessed level/edge or new pre-probe numeric getter. A fixed-priority8 line accepts8 and rejects7; non-routable CPU targets and shared grouping remain actual selected constraints. Common code does not fold priorities or guess a grouping.

**OS-calling ISR safety:** selected backend metadata declares the exact preallocated ingress/wakeup facilities required by its real kernel handler and the compatible logical-priority/CPU/controller policy. This is derived from/audited against the native handler, not a new user-selectable ISR class. Host intersects these requirements with line/Board constraints; incompatible priority fails before generation. Native IRQ bind repeats the restriction using compiled architecture/RTOS data before unmask. No universal RTOS threshold, NVIC syscall rule, public fast-ISR mode or second priority registry is added. If required metadata is absent, the package cannot claim that IRQ execution path usable. A priority where those required OS primitives are illegal is rejected; only an existing explicitly supported architecture-safe deferred path can make it usable, with its real resources in closure. Current core05/core07 ISR minimal-record/no-allocation/no-callback/no-blocking contract remains unchanged.

**Sharing:** when two enabled devices share an InterruptLine, every chosen CPU, logical priority, trigger and shared-controller policy must agree and supports_shared must be true. If not, reject with both endpoint paths and Enable origins. No 'highest priority wins', averaging or last-wins arbitration. Selected demultiplexer/handler ownership must be a real compiled native dispatch path and drain all affected handlers before rebinding. DMA IRQ priority is a real IRQ configuration too, owned by the selected DMA connection's handler and subject to the same sharing/OS-call constraints; changing peripheral IRQ alone does not silently change it.

Generated IRQ descriptors carry the existing interrupt/resource identities, logical priority, CPU index, trigger and shared fields. BSP translates to actual controller routing/encoding, observes actual priority/state and rejects impossible/fixed settings; readback or proven fixed state supplies actual. Mask/unmask ordering remains backend/lifecycle-controlled: configuration declares desired routing/priority, it does not unmask an unprepared device. Hardware pending cause acknowledgement is family-owned. User Request/event callbacks run through the existing dispatcher/worker contracts and are not user ISRs; no callback address/context is stored in Board configuration.

### 2.4 其余资源的封闭编写入口

The exact common reference/selection types below are Host-only, internal-constructed/frozen like ClockOutput. Family-specific Board bindings expose **only actual required members**, and omission is permitted only for immutable, declared internal dependencies. This table closes the normal choice, authority, validation and lowering for each resource category.

| Configuration | Typed C# entry/signature | Author/default and validation | Lowering/runtime owner |
|---|---|---|---|
| Reset source and intent | `ResetInput.Connect(ResetOutput source, ResetIntent intent):ResetConnection`; `ResetIntent` is `DeassertForUse` or `PulseBeforeInitialize`; external line is `GpioReset.Bind(ChipPin pin, ActivePolarity polarity):ResetOutput`. | SoC supplies immutable internal reset relation; Board binds external GPIO/polarity and chooses any legally exposed initialization intent once. Minimum pulse/delay comes from component/provider facts. Pulse allowed only with the selected professional claim role, full shared exclusivity and no live memory; ordinary reset dependency does not imply pulse. App has no Reset/Pulse imperative. | Existing reset descriptor/claims/BOOT_PULSE authority and provider; actual deassert must be observed. No duplicated register reset write. |
| Power domain | `PowerInput.Connect(PowerDomain source, PowerRequirement requirement):PowerConnection`; `PowerRequirement` has exact `State:PowerState` and `RetentionRequired:bool`; values Off/Retention/On map to current core07 encodings1/2/3. | Immutable chip domain auto; Board selects actual external/domain connection and permissible default states. App may select only a declared complete power/performance resource profile. Unsupported retention, actual required supply missing or unsafe off of live code/RAM fails. | Existing power descriptor, dependency DAG, preserve-memory observation and live-use barriers. |
| Voltage/regulator | `SupplyInput.Connect(VoltageRail source, VoltageRequirement requirement):SupplyConnection`; `VoltageRequirement(uint MinimumMicrovolts,uint MaximumMicrovolts)`; component startup/ramp deadlines are imported part facts. | Board chooses actual rail and voltage interval compatible with mounted parts/SoC mode; fixed rail publishes its exact interval and does not gain an invented voltage setter. A programmable profile must have real native support; no clamping or supplying unknown voltage. | Existing REGULATOR provider distinct from POWER; private hardware range/step/enable mapping, actual ready/voltage result. |
| DMA request path and channels | `DmaInput.Connect(DmaPath path, IReadOnlyList<DmaChannel> channels):DmaConnection`. | SoC supplies real request line/direction/master/view candidates and legal engine/channel sets; Board explicitly chooses among alternatives once or selects a named complete route profile. Channel list is exact allowed execution set, nonempty where path needs channels; fixed integrated IDMA can supply its actual fixed channel-less connection. Normal channel is not a new bus master. Unknown reachability or missing route fails; no best-effort arbitrary channel choice. | Existing DMA_ROUTE/transport path and channel allocator. Runtime scheduler chooses available channels **only inside the declared legal set** under existing reservation/concurrency rules; this is execution allocation, not configuration-source substitution. |
| Transfer phase/mode/bounce | Existing `TransferOptions(TransportMode Mode,bool AllowBounce)` through family-specific named phase/direction fields. | App sets explicit supported mode for each required phase (or a complete named Board default); exactly one rule, no missing/overlapping direction. Board binds physical routes/channels. DMA mode does not force DMA for command-only phases; phase rules remain the owner contract. | Existing transport policy; DMA/cache/bounce only in platform owner; no fallback PIO/IRQ or logical child second mapping. |
| IRQ for DMA/controller/external GPIO | §§2.3 typed InterruptInput/Connection/Settings; component interrupt can bind actual GPIO/EXTI input via SoC-generated `GpioInterrupt.Bind(ChipPin,InterruptTrigger):InterruptLine`. | Actual physical line/route once from chip+Board; priorities/CPU per explicit defaults or permitted app override. Conflicts and KernelCalls constraints checked jointly for all users. | Existing IRQ resource and real native demultiplexer/provider, not an app callback. |
| SPI/QSPI chip select | `SpiController.BindTarget(SpiChipSelect select, SpiTargetConnection connection):SpiBoardTarget`; fixed slots come from controller; `GpioChipSelect.Bind(ChipPin,ActivePolarity):SpiChipSelect` for supported GPIO CS. | Board chooses actual legal slot/GPIO and polarity once. Setup/hold/inactive minima come from part plus app's supported operating options; no raw CS number derived from path. QSPI target/window has its own owner-specific binding. | Existing SPI target primary/connection attachment ([SPI owner](../drivers/spi.md)) and resource claims; selected SPI physical layer owns actual CS operation. |
| I2C address/parent | `I2cController.BindTarget(I2cAddress address):I2cBoardTarget`; `I2cAddress(uint Value,I2cAddressMode Mode)` with SevenBit/TenBit. | Board mounted part fixes address/straps and typed parent; app-added part uses Board-exposed connector and typed Add. Family reserved-address/range/multi-master restrictions apply; no address guessed from StableName. | Existing parent/connection/default record; physical I2C executes, children forward. |
| Bus/bridge parent and bandwidth/trigger connections | Generated family `BindParent(<exact owner endpoint>)` / `BindTrigger(TriggerOutput)` signatures, never universal `object`/`Resource(string)`. | Topology fixed by SoC/Board; a selectable mux/trigger is a named typed candidate. App selects only Board-exposed functional choice. Mismatched family/role/connection, loop or incompatible rate fails. | Existing BUS/claim roles/device parents and professional defaults. No second graph. |
| Memory backing/master/views/cache | `MemoryInput.Connect(MemoryBacking backing, MemoryPolicy policy):MemoryConnection`; frozen `MemoryPolicy` contains `Cache:MemoryCachePolicy`, `Access:MemoryAccess`, `Shareable:bool` from existing platform schema; `MemoryBacking`/`MemoryMaster` are real selected identities, not byte-address constructors. | SoC owns physical reachability, aliases and cache mechanism; Board binds external backing/part and allowed CPU/DMA views. Product `MemoryUseOptions.UseForHeap` plus optional complete Board resource profile selects allowed use/cache policy; byte capacities remain profile-only. A DMA connection nominates its actual master automatically. Unknown permissions/unsupported cache/overlapping placement fail. | Existing memory report/intents/placements and DMA mapping/cache owner; actual Ready/MPU/cache observation and one physical pool ledger. Buffer/request/lease lifetime is core-owned, never a user 'free early' config flag. |
| Physical IRQ/pin/clock/bus memory domain dependency | Family owner-generated claim role and selected native connection metadata. | Auto-expand only immutable edges. A mutable selector must have an explicit selected value in Board/default resource profile. A dependency absent in hardware is absent in catalog; do not fabricate generic Reset/Power/Pins properties on every software endpoint. | Existing MEMORY_DOMAIN/BUS/resource DAG and epoch/retention; actual capabilities are never widened by Enable. |

Additional exact declarations used by the table: `ActivePolarity` has ActiveLow/ActiveHigh; `ResetIntent` as above; `PowerRequirement(PowerState State,bool RetentionRequired)`; `VoltageRequirement` as above. `MemoryCachePolicy`/`MemoryAccess` reuse the canonical owner-generated enum tokens, not new duplicate numeric enums. Every reference type (`ResetInput/Output/Connection`, `PowerInput/Domain/Connection`, `SupplyInput/VoltageRail/Connection`, `DmaInput/Path/Channel/Connection`, `MemoryInput/Backing/Master/Connection`, `SpiChipSelect`, `TriggerOutput`) is a sealed internal-constructed identity-bearing type; result connections publicly expose their selected source and frozen requirement for diagnostics. GpioReset/GpioChipSelect/GpioInterrupt are generated SoC operations that validate actual pin/route/electrical capability, not core hardware encoders.

A Board family binding consumes connection objects through exact generated methods such as `UseClock`, `UseReset`, `UsePower`, `UseSupply`, `UseTransmitDma`, `UseReceiveDma` and actual named IRQ roles. These methods exist only in Board authoring connection types and must match the selected input owner. App endpoint members are read-only views. Only genuinely mutable/exposed business choices become a concrete Enable option/Board profile; no ordinary product is forced to repeat all connection calls. A selected source shared by several endpoints is one identity/one merged resource graph; incompatible desired values fail with both sources rather than manufacturing duplicate providers.

Existing profile counts/bytes, runtime source schemas and consumer lifetime contracts remain their original owners. This table adds no second pool quota, capacity knob, hardware-specific core enum or public C resource interface. Missing native/provider implementation is a compile capability error even if the new Host type is present.

## 3. 目标能力manifest

```csharp
public sealed record TargetCapabilities(
    TargetIdentity Target,
    ContractVersion Schema,
    CapabilityProvenance Provenance,
    ResourceBudgets Budgets,
    IReadOnlyDictionary<ResourceKey, ResourceCapabilities> Resources,
    IReadOnlyDictionary<string, DeviceCapabilities> Devices, // key为StableName
    PlatformMemoryTopology Memory,
    IReadOnlyList<BindingIdentity> CompiledBindings,
    uint SiliconPlatformId);
```

P0的`TargetIdentity`来自早期C#唯一ChipSelection/Board声明，并与其派生且已pin的SoC/Board module及native hidden宏核相等；Kconfig不独立选择硬件，不是Host芯片观测：`Soc`和`Board`分别核唯一选中模块，`SiliconProfile`为C#选择的厂商完整订货料号、包内显式映射的series/die/package等事实及其SoC导出profile并与非零`SiliconPlatformId` typed目标事实、native expected-ID规则相符；宽泛`chipId=stm32h7`不足以辨H723。缺/歧义均拒绝。`BoardRevision`只有已pin生产/Board静态版本约束或可读board ID规则时为相应精确revision；两者均无时为保留字面`unknown`，manifest记`boardRevisionEvidence=unobserved`及`boardRevisionConstraint=null`。已声明但不可读的生产约束记`staticProductionConstraint`及pin来源；可读规则记`readableId`及预期规则来源，Host不声称实际读板。revision相关能力只有明确静态生产约束或可读规则才允许选择；真实可读ID和silicon仍由运行BSP报告比对。

`CapabilityProvenance.BindingSetVersion`是已选module target/version、binding ID/schema major.minor/input-root SourceKey的规范排序精确元组及selected SDK/schema ABI；`FactsRevision`为已选SoC/Board target@version与各已选目标事实输入formatVersion；`BoardConstraintsRevision`为Board target@version及确有且影响选中能力的已pin生产约束版本，无单独产物时只用Board包版并记productionConstraint=null。任何必需来源未pin则P0失败，不能把board.cs、运行实际值或占位数字伪作revision。module/package/version/linker/BoardRevision证据是manifest与capability-reference的selected pin，不为这些字符串或linker元数据造SourceFieldKey；真实typed silicon/memory/hook/report事实仍保留原专业schema的完整SourceKey/SourceFieldKey。

`ResourceBudgets`只保留`InternalCriticalBytes:uint`：P0将已选SoC/Board typed BootOnly内部RAM窗口与linker MEMORY放置交集，按真实物理backing区间去别名后checked求本产品可用**gross**字节，上限须能表示为u32；ROM、未Ready外RAM及不属于本产品的RAM不入IC。固定BSS、worker/emergency栈与早期KMM**不预减**，在P5唯一物理poolLedger内各收一次。P0只需已pin静态窗口而不等最终map；final ELF/map后按同窗口核真实section/heap无重叠，ROM另按其窗口核；运行KMM高水位和实际report仍独立验证。无可证明内部窗口拒绝，不造六个软件hardcap或用profilequota反填target cap。

ResourceCapabilities、DeviceCapabilities、PlatformMemoryTopology、BindingIdentity是schema生成的Host镜像：映射provider caps、family caps、memory/master/region/view与compiled catalog的字段和单位，定义点仍是其原模块。resource key按canonical `kind,id`分域，字典key必须等于record的完整ResourceKey；同kind同ID冲突，不同kind同数字ID合法，引用必须保留kind。StableName在产品谱系内唯一；引用携带目标库身份、family/role与节点身份，不能仅比较字符串。内部Device ID仍在单一device域唯一，无重复或悬空引用。

`B1-CATALOG`固定四镜像的**生成只读**形状（上方TargetCapabilities九个顶层字段及`SiliconPlatformId`不改）。`SourceKey=(NamespaceBindingId:u32,RecordId:u32)`及`SourceFieldKey=(SourceKey,FieldId:u32)`由[platform02 §3.5](../platform/02-device-tree-dynamic-config.md)唯一规定；`SourceValue`是schema生成的封闭typed union`(SourceKey,精确CAPABILITY record)`，不能使用`object`、JSON袋或Type.Name判别。`DeviceIdentity=(TargetIdentity target,string stableName,uint familyId,uint bindingId,uint bindingRole,HostConnectionRole connectionRole)`；wire `bindingRole`来自core02，Host `connectionRole`是生成的封闭token，不进入88B `os_platform_device`。`ResourceCapabilities=(ResourceKey Key,DeviceIdentity Provider,uint ProviderIndex,uint Flags,BindingIdentity? OptionBinding,IReadOnlyList<SourceValue> ProviderCaps)`；`DeviceCapabilities=(DeviceIdentity Identity,DeviceIdentity? Parent,IReadOnlyList<PlatformResourceRef> RequiredResources,IReadOnlyList<DefaultTemplate> Defaults,IReadOnlyList<SourceValue> FamilyCaps,IReadOnlyList<CompiledInterface> Interfaces,string Compatible,内部只读RegisterFacts)`；`BindingIdentity=(uint BindingId,ushort SchemaMajor,ushort SchemaMinor,uint FamilyId,uint BindingRole,uint OptionKind,IReadOnlyList<SourceKey> InputRoots,string ModuleTarget,string ModuleVersion,string NativeTarget,内部只读AdapterSymbol)`。`DefaultTemplate`固定`(role,binding,typed INPUT_DEFAULT root)`，来源缺失不得由factory猜默认。Provider的family/role固定NONE0/PROVIDER0。所有dictionary/list与nested record在构造后深冻结；board.cs没有能力/adapter/寄存器setter。

| Host成员 | 唯一静态来源/关联，运行去向 |
|---|---|
| Resource Key、ProviderIndex、Flags、OptionBinding | `os_platform_resource.kind/id/provider_index/flags/option_binding_id/option_major/minor`同源BSP声明；Provider由`provider_device_id`经目标identityMap反查完整DeviceIdentity；非CLOCK资源option kind须RESOURCE且OptionBinding非null；schema的CLOCK resourceKindBindings.bindingName=null时OptionBinding固定null，CLOCK_PLAN binding1仍独立在clocks[]中，MCU仍用原record。 |
| Device Identity、Parent、RequiredResources、Defaults | BSP具名实例或typed Add的StableName/Host role token联`os_platform_device.family_id/binding_id/parent_device_id`与compiled wire role；parent经identityMap反查；resource refs取该device的`os_platform_resource_ref`完整kind/id/role/parameter切片；defaults取`os_platform_default`键与专业模板。DeviceId/DescriptorId由normalizer配，不由Host类型/路径猜。 |
| FamilyCaps、ProviderCaps、Compatible、RegisterFacts | 前两项仅专业schema标CAPABILITY的SourceValue；`compatible/register_base/register_length`只由BSP受控投影且后两项不供产品改写。实际describe/Ready另用板上report验证，不以静态值伪造。 |
| BindingIdentity及Interfaces | binding ID/版本/option kind来自compiled binding entry，family/wire role来自core02；SourceKey roots及接口literal/版本/默认profile/validator/adapter从同一已pin module+专业schema的compiled catalog。adapter symbol只供生成直接C glue，不进候选wire。 |

每个`CompiledInterface`固定`InterfaceId(16B literal),InterfaceMajor:u16,InterfaceMinor:u16,FamilyId:u32,BindingId:u32,BindingRole:u32,HostConnectionRole或NONE,DefaultProfileRoot:SourceKey或显式NONE,DefaultProfileBindingId:u32,DefaultProfileRole:u32,DefaultProfileValidatorOwner:<module target+symbol>,CapabilityRoots:SourceKey[],AdapterSymbol:<compiled symbol>`。同一实例接口按16B literal唯一排序，额外接口只进compiled catalog/manifest与[core02的epoch slice](../core/02-device-namespace.md)，不加canonical device字段或新descriptor；缺任何必需默认Open/queue/RX profile拒绝。compiler内部Host role token→`familyId,bindingRole,required binding/default IDs,parent connection`由同schema生成discriminator，SPI controller来自BSP固定实例，SpiTarget要求`0x10000201`连接default并核完整controller/CS；两者虽同SPI family2/PRIMARY1仍不能互接。Host P0、Load、GenericOpen与typed Query从同一compiled interface闭包验证；Runtime多接口仍共享一个Session。

PIN_STATE binding4的Host typed输入只有一个`os_pin_state_pair_options SourceKey(0,2004)` RESOURCE root，提供`Active`与可选`Sleep`；其两项都使用原`os_pin_state_options SourceKey(0,1235)` NESTED定义及`os_pin_setting (0,1233)`元素。`has_sleep=0`时Sleep整项全零、不生成view；=1时完整核Sleep ABI/state/count与compiled supports_sleep，两组`settings_offset`均相对整个pair option block、span不交叠。Board只绑定具名signal→ChipPin/电气profile；编译器导出逻辑pin/function，SoC拥有HAL/CMSIS物理编码；一resource ID/一option block/一source root，C与DTB同源投影。Load仅物化一slot中两个可能的descriptor及独立owned pin数组，字节计在该代`Platform.SnapshotBytes`；不加第二可写profile或public getter。root2004是全局SourceKey，不是core slice局部号。

专业`resourceRef`的Host typed builder只消费[platform02 §3.4.1](../platform/02-device-tree-dynamic-config.md)每已编入binding/schema同源`claimRoles[]`，其`wireRole`为binding-local逻辑值、物理kind/id与真实min/max来自**selected native instance**；不把H723必需资源集合硬写入通用UART/FMC家族。P2按instance实际role计数、kind与mode核，Host P6仍只输出原24B`os_platform_resource_ref`，同一canonical与DTB逐字段对拍，不建第二resource graph。Load由compiled provider/typed表构造same-frame resolved claims view；compiled存在不等实际Ready，Boot/acquire Observe后才可执行。`parameter`按同kind/resource/use typed target的selector求index，PIN RUN只选pair.ACTIVE singleton；DMA_SELECTED_POLICY的0不是constraint index，需所选RX/TX path返回的真实DMA表index。FMC PROVIDER_ACTIVE lease跨liveRAM lifetime，观察Session Open/Close不放lease。 FMC`FMC_INIT_RESET` role2还须按同controller首次init target集合跨selected instance合计：0不pulse、1才允许一次BOOT_PULSE、>1即使同线也P2拒绝；现有target clock/pin/power resource IDs与role1/3/4完整kind/id一致，reset普通deassert依赖不冒role2。此count与真实instance refs同源，不新增BootAction或target输入字段。

placement的`owner_id=0`表示系统；非零值为同一sealed candidate中**已选**`os_platform_device.descriptor_id:u32`，Host/Load由已有identityMap反查唯一完整u64 DeviceId并在物理claim前核，不建第二build-owner目录，也不截断DeviceId。`RELEASE_BOOT_RESERVATION`仅允许Host从已pin selected BSP Board BootOnly**actual临时reservation ID**事实选定，操作仍发原BootAction；MCU在同一pinned BootOnly report按ID及owner/purpose/backing/安全空闲再核才释放。desired placement无reservation ID，新`D-A` claim ID由原plan owner归还而不能预写进BootAction；live heap/code/stack/DMA和活动consumer不释放。

DefaultTemplate/InputRoots必须消费[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)完整SourceKeys registry投影，逐接口显式一个profile或NONE；runtime_config标签不自动生成root，CRC算法profile/Timer deadline均runtime-only。CAN唯一root2005及非零RX队列由[CAN owner](../drivers/can.md)定义；不能沿旧固定16 ROOT列表漏掉已声明输入。compiled SPI controller key `(11,65538,2,1)` 的Interfaces为空仍可GenericOpen BasicUnknown；target key `(11,0x10000201,2,1)` 的SPI profile为 `(65538,1,0,1292)`，connection1298及transport2000是不同附件，W25父必须真实target。完整identity数值与附件职责唯一见[SPI §9.0](../drivers/spi.md)。

UART默认矩阵唯一行：已选UART family4/PRIMARY/binding65540的CompiledInterface.`DefaultProfileRoot=SourceKey(0,2003)`、DefaultProfileBindingId=65540、DefaultProfileRole=PRIMARY、validatorOwner=UART；该root仅含现有`os_uart_open_options`（其`rx_profile`为嵌套）与`os_uart_config initial_line`。ID由UART API/schema owner核全局registry后保留，避I2C候选2002，不由Host或本页猜局部projection号。board.cs对具名UART只给这一默认；P2验证line/ring/chunk/profile与实际capability、所选transport及容量，Load按同根物化。GenericOpen只使用此默认且flags=0不得取得配置权；显式owner便利Open仅在Session发布前覆盖ring/chunk/profile，initial_line仍是该DT默认。缺root/错版本/无compiled adapter一律拒绝，不把后续Configure当首开补丁。

Host角色判别从现有`abi.schema.json`的role/binding元数据生成封闭小表，每项字段固定`roleType`（C#完整类型token）、`familyId`、`bindingRole`、`connectionBindingSelector`、`connectionRecord`（无连接显式null）、`parentRoleType`（无父显式null）；连接binding ID只从现有binding catalog解析，不再手填第二数字。生成`Dictionary<Type,RoleDescriptor>`并用`typeof(TRole)`编译期类型引用查询。compiler内部 `CreateDevice<TRole>`/包lowering先核role表，再按DeviceIdentity.BindingId核实际已编入的BindingIdentity及family/wire role/连接/parent；`AttachDefault`另核option binding与schema。SPI controller/target虽同SPI family/PRIMARY仍由连接判别值区分；缺表、歧义、未编入或不匹配拒绝。禁止`Type.Name`或接口名字符串推断。

`PlatformMemoryTopology`为七张生成typed只读表：`Regions,Masters,Views,Edges,Reservations,TransportPaths`各逐字段投影[platform01](../platform/01-memory-master-dma.md)相应`os_memory_region_desc/os_bus_master_desc/os_master_address_view/os_master_region_edge/os_memory_reservation/os_transport_path_desc`的**静态范围/拓扑**；Master.controller_id经identityMap恢复完整DeviceIdentity，view/edge/reservation保留backing/master/owner ID，不合并同backing不同master视图。第七张`CpuStateConstraints`只能来自SoC静态schema声明的CPU/view/cache约束；memory01的`os_cpu_memory_snapshot`是运行ActualCpuStates报告，绝不作为Host已观察能力。无静态source字段、悬空关联、重复身份或schema单位冲突均生成失败。`SiliconPlatformId`及其report验证仍沿本节原合同，不与source namespace或product_id混用。

声明前identity-only shape及声明后验证的BSP实例/静态能力机器输入只引用已pin`module.json`编入身份、现有专业typed schema的`SourceKey/SourceField`、stable实例名及已有binding ID；字段类型、单位和必需性由原schema核。SoC私有identity/route shape格式由§4及§15.1.1封闭定义；其它专业事实继续用既有schema，不另立SocSilicon/CpuFact/PeripheralFact通用DSL，也不重复familyId/adapterSymbol/Kconfig写源。原生数值复用已pin目标编译器与TargetAbi probe通道取得，逻辑CPU index等已批准typed值可直接给出；当前H723空bindings不生成UART Add工厂。输出仍是本节四个只读镜像及C catalog。

manifest只读，由BSP库的同源具名实例/能力导出、board实际器件与预算产生，包含版本和目标身份来源，不由board脚本填一个更大的capability来通过校验。`SiliconPlatformId`是SoC/Board具名目标catalog的非零u32只读投影，进入target-capabilities、capability-reference及生成C target常量；board.cs无setter。BSP report的`platform_id`只从**真实可读取**芯片标识/修订验证得到该catalog身份；未知silicon失败。晶振装配、走线、不可读取的board revision等由已选、固定版本Board包/生产配置静态约束核对，来源记capability-reference；有可读board ID才运行对比。不可区分但能力不同的实体硬件须拆目标/生产约束或拒绝。`SiliconPlatformId`与canonical `product_id`独立，后者在MCU以u64全宽比对，绝不截断为u32。Host能证明声明符合已知静态能力，外RAMready、实际MPU/cache、频率及busy不能由PC伪造。

fixed/boot配置clock、没有PLL、多个PLL、无DMA或无cache都通过真实capabilities描述，Host不把这些特殊形态视为不完整芯片。SoC私有clock参数由[compiled clock binding](../core/03-bsp-porting.md)相同schema生成Host DTO，HostSoCBinding验证；common compiler不认识PLL/VCO寄存器算法。

## 4. 一次声明、派生native构建与确定性绑定

Public member **shape/identity** and target **numeric values** are separate stages. The package ships identity-only descriptors/types generated from its source; compiling the C# declaration must not require native hardware configuration first. This is ordinary typed C# execution producing a frozen declaration, not a new authored DSL. Fix the order:

1. Make explicitly referenced Host packages available (`#:project`/normal package references and version locks). Availability does not select their hardware. The package's independent bootstrap shape generator consumes its one semantic `.def`, metadata and professional schema; it emits full-part selectors and named typed references for the series directory. It reads literal identities/relations, never HAL numbers, `.config` hardware choices or Board constructors.
2. Compile the C# entry plus selected Board/SoC Host libraries against these identity-only types. Run the declaration once: Board's typed ChipSelection chooses the exact device/package; Board constructor records symbolic wiring/resources/components; product Configure records Enable and professional literal/symbolic options. Freeze the resulting typed declaration, identities and source origins as `hardware-declaration.json` (generated compiler intermediate, never an authored input). A native-fact-dependent getter is unavailable during this pass; code cannot branch on unknown capability values to discover more hardware later.
3. Resolve/pin the public arch/native module/adapter/toolchain closure **from that declaration, exact chip CPU facts** and normal package metadata. W25/SD/display/etc. component types contribute their actual package/protocol/parent dependencies. Generate selected-modules CMake and internal ARCH/CHIP/native device/driver flags, then run the existing kernel configuration with user OS software settings. CMake consumes this result rather than asking the user to choose BOARD/MODULES/chip/architecture again. Verify architecture/ISA/ABI/toolchain and OS capability compatibility; reject conflicting legacy OS_CONFIG ARCH/CHIP input with a migration diagnostic rather than overwriting it.
4. Native probe compiles the selected HAL/CMSIS exact model/feature projection and extracts the numeric facts/layout. Verify the package's identity shape, exact device/package guards, member membership and expected/provenance; reject missing/extra/mismatched entries. Shape declarations are not proof that native code exists; final adapter link remains required.
5. Deterministically resolve the frozen declaration against verified facts, validate routes/programs/priorities/resources and expand the canonical graph without rerunning callbacks or changing hardware/package selection. Normalize/P6/native compile/link follow; errors keep original paths/origins. All these Host stages have no hardware effects. On MCU reset, NativeStartup executes its early artifact once ([core03 §1.2](../core/03-bsp-porting.md)), **before** ordinary Load/activation; ordinary activation then verifies established outputs and applies only its later-owned resources.

The native semantic source has a closed **SoC-private C macro catalog**, not a universal hardware DSL: exact manufacturer orderable part identity and its explicit series/die/package/flash/temperature/CPU fact associations, bonded pad identity, physical instance identity and named resource port/output identity declarations, plus legal semantic signal/pad/profile route rows. `SOC_VARIANT` declares the existing selection symbol's exact part-to-native association; example `STM32H723ZGT6 → ARCH_CHIP_STM32H723ZG + STM32H723xx + LQFP144`. `STM32H723xx` is a shared HAL compilation define, not the full part identity. The package catalog records each supported manufacturer part explicitly; no suffix parser guesses capacity, temperature or package. Any manufacturer-documented ordering/packing suffix alias maps explicitly to the underlying device facts where appropriate, without pretending every order code is a different die. `SOC_PAD` and `SOC_INSTANCE` declare exact part/package membership and stable public identifiers; route/resource rows reference those declarations and real HAL/CMSIS symbols. Numerical values and actual guards stay in target C. Macro processing is implemented by the SoC package's shape exporter with a fixed literal-identity grammar; it does not parse arbitrary C expressions or infer public names from AF macros, addresses, register values or Type.Name.

H723 的同一 SoC 语义源显式列出 `STM32H723VGT6 → LQFP100` 与 `STM32H723ZGT6 → LQFP144` 两个完整料号；共用经核实的 H723 控制器定义，封装的 bonded GPIO/物理脚位关系则逐料号独立。完整 pin 数据取自 ST 官方 [STM32_open_pin_data 固定提交 `7d1f1514ed5583ec5007ad91236b4e1d377295b1`](https://github.com/STMicroelectronics/STM32_open_pin_data/tree/7d1f1514ed5583ec5007ad91236b4e1d377295b1)，其中 [VGTx/LQFP100 XML](https://github.com/STMicroelectronics/STM32_open_pin_data/blob/7d1f1514ed5583ec5007ad91236b4e1d377295b1/mcu/STM32H723VGTx.xml) 与 [ZGTx/LQFP144 XML](https://github.com/STMicroelectronics/STM32_open_pin_data/blob/7d1f1514ed5583ec5007ad91236b4e1d377295b1/mcu/STM32H723ZGTx.xml) 给出各自 1–100/1–144 物理脚位及 82/114 个 GPIO；[DS13313 Table 7](https://www.st.com/resource/en/datasheet/dm00701028.pdf) 是独立核对来源。导入这一完整官方数据并保留原名（含 `PC2_C`/`PC3_C`）、来源与许可声明；不手抄全表，不维护第二份可编辑 pin/probe 权威。每个料号先核 1-based 脚位范围、物理脚位与 GPIO 身份各自唯一，再建立该料号的有效引脚表；供电/复位等非 GPIO 脚位不能变成 `ChipPin`。脚位存在、信号/AF 路由合法和 PCB 实际接线分别验证，不能由共享的 `STM32H723xx` define 推断封装 bondout。

物理脚号与 GPIO 名是不同身份：VGT6 的 `#103` 超出 LQFP100 范围，包内导入应在 shape 发布前拒绝并报告完整料号、封装、脚号、合法范围和源字段；ZGT6/LQFP144 的 `#103` 是 `PA11`，VGT6 的 `PA11` 则是 `#70`。`PG11` 在 VGT6 不引出，在 ZGT6 是 `#126`；PC 验证 VGT6 的 chip.PG11 引用时报封装未引出；ZGT6 仍须满足信号路由约束。公共 API 不为此增加数字脚号 setter或字符串 pin 查询；数字 `#103` 的反例只测试包内数据导入边界。ICS Board 继续选择 ZGT6；VGT6 是独立 DIY 精确料号示例，不能当成 ICS PCB 的替代封装。上述 bondout 不证明任何板线或已选择 AF 的实际可用性。

`module.json` gains one SoC-only package-relative `hostShapeSource` pointing to this `.def`. Existing hostProject/schemaDir/native adapter metadata and package paths describe available implementation; **C# ChipSelection of an exact manufacturer part is the selecting authority**. Legacy siliconSelectionSymbol and family/native flags become generated/internal projections of the chosen `.def` part relation, checked for equality rather than separate editable chip choices. `schema/pin-signals.json`, hardware-declaration.json and shape/probe descriptors are generated outputs, never alternative authors. Shape descriptors contain full identities/schema/member tokens/native references, not substituted numeric values. The example part `STM32H723ZGT6` appears in the existing Board `.ioc` (`Mcu.CPN`), while actual production population of the ICS board still requires separate Board/physical evidence; the board name `ics-stm32h723zg` remains unchanged. ST's [product listing](https://www.st.com/en/microcontrollers-microprocessors/stm32h723zg.html) identifies this orderable part and LQFP144 package.

The series directory provides named typed references. Each reference carries the selected chip identity. The PC validates variant membership, bondout, routes, modes, applicable errata and active resource conflicts before publishing. The driver factory still requires the requested module, binding, role and native adapter. See [STM32 device tree authoring](02-stm32-device-tree-authoring.md).

Numeric native probes can contradict an authored shape relation; such contradiction fails **before canonical graph resolution/publication and before MCU hardware activation**, after the one already completed early C# Board/product declaration. It does not restore probe-first execution or rerun callbacks. A HAL conditional/source absence never silently deletes a compiled member and continues with another pin. C# member existence is not hardware proof. Stable device/descriptor IDs remain existing normalizer/history responsibility; explicit StableName survives member renaming.

SoC `.def`/exporter/professional schema/module metadata changes invalidate published/generated shape and dependent Host compilation. Early Board/product/part source or Host package lock changes invalidate declaration and derived module/native configure/probe/P6 closure; vendor/native/config changes invalidate probe and later stages without inventing a new C# hardware choice. Existing CMake configure/stage receipts and dependency mechanisms carry this closure. The generated Run shim records typed data through a Board factory and product delegate; public code stays `IcsH723Config.Run(args,identity,Configure)`. Native-fact resolution consumes that frozen generated declaration and does not rerun arbitrary C# or use a reflection/object bag.

This order has neither graph→Kconfig→probe feedback nor P6-header→pre-P0 dependence: C# declaration precedes native configuration, then numeric validation is one-way. Hidden projected hardware macros cannot be edited as independent inputs. Exact shape/probe/config mismatches fail instead of re-running with guessed selections. 该顺序取代旧metadata/Kconfig先行并在probe后执行Board callback的顺序。

### 4.0.1 唯一C#硬件选择与模块来源

Exact public selection entry types:

```csharp
public sealed class ChipSelection
{
    internal ChipSelection();
    public string VendorName { get; }
    public string ModelName { get; }
    public string PackageName { get; }
}
public sealed class PlatformDraft { internal PlatformDraft(); }
public static class PlatformConfig
{
    public static int Run(string[] args, ProductIdentity identity,
        Action<PlatformDraft> declare);
}
```

SoC package generates a **composed descriptor facade**, e.g. `ST.STM32.STM32H7.STM32H723.STM32H723ZGT6.Chip:STM32H723ZGT6Descriptor`, with `Selection:ChipSelection` built by the SDK typed-data factory from the same pinned package shape and `.Create(PlatformDraft):Stm32H723Zg`. Neither facade nor chip shape derives from ChipSelection. §9.2 gives legal construction across assemblies. DIY uses the exact package factory with no casts/generics; each supported package selector binds the series references to its own exact identity. Display strings are diagnostics, not core-parsed selectors.

Board declaration selects once:

```csharp
// Proposed exact selected Board source identity member.
public static STM32H723ZGT6Descriptor Chip => ST.STM32.STM32H7.STM32H723.STM32H723ZGT6.Chip;
```

That member belongs to `IcsH723Wiring`; its generated IcsH723Config shim calls the exact matching concrete factory and constructor. It evaluates the selection once during early declaration. App uses `IcsH723Config.Run(...)` and does not select STM32H723ZGT6 again. A conflicting generated constructor shape/Chip descriptor fails, not a fallback to whichever Kconfig symbol was set. A DIY platform may instead use `PlatformConfig.Run` and the concrete `.Create(draft)` factory directly, then declare its connections/components/Enable options in that same C# pass. Only one ChipSelection per platform is permitted by the current single-SoC product contract.

Hardware population and use are also C# declarations. Board mounted W25Q part, an SD-card slot and display/panel are typed component/connection objects from their actual packages; product Enable chooses the used endpoints/options. This contributes the driver/protocol/parent module closure before native configure. Removable SD card identity/state remains runtime enumeration; the physical slot/controller/pins/power and its software stack dependency are declared hardware. Application-added external devices use the same typed package Add against a Board-exported connector. C# package references only make definitions available; their presence does not automatically add all hardware or all drivers to the firmware.

Pseudocode for identity and hardware dependency selection (family binding spellings remain their owner contracts):

```text
Board library:
  Chip = ST.STM32.STM32H7.STM32H723.STM32H723ZGT6.Chip        // one exact physical selection
  Flash = bind W25Qxx.W25Q32JV to actual SPI parent/CS on this PCB
  Card  = bind removable SD slot to actual SDMMC2/pins/detect/power
  Panel = bind mounted display model to actual bus/reset/power

Product C# declaration:
  use IcsH723Board                         // inherits Chip and PCB facts once
  Enable Flash with its business/default profile
  Enable Card and Panel where used
  record literal/symbolic clock/IRQ/transport/protocol choices

Compiler describe result:
  one STM32H723ZGT6 identity
  required actual SoC/Board/SPI/W25Q/MTD/SDMMC/protocol/display modules
  derived exact target define + private native instance/driver code flags
  captured typed options/origins and references awaiting numeric native facts

Native configure:
  consume chip-derived architecture/module/toolchain choice; verify OS software settings
  probe exact selected HAL/CMSIS; resolve/validate frozen description; generate
```

The generated declaration intermediate has a closed typed schema: selected chip/Board/package identities, enabled instance/component/parent references, professional option records, typed resource choices, source origins and required package exports. Unresolved values are either typed native-fact references or fixed-source-rate references, never `object`, ad-hoc JSON dictionaries or serialized delegates. A symbolic reference retains full selected source identity and is resolved at the same professional field; a missing/contradictory fact is an error. The intermediate is compiler output and cannot become an alternate editable config source. No hardware choice is made by its serialization order.

The CMake consumer entry becomes `nuttx_add_firmware(NAME ... PLATFORM <C# source> OS_CONFIG <OS settings> SOURCES <app sources...>)`. PLATFORM is the sole hardware input; source/package references and the declaration determine actual Board/SoC/module closure. The Board package must publish a relocatable default `TOOLCHAIN_FILE`; an application may explicitly substitute a compatible toolchain, but registration still requires that default and the resolver checks the selected compiler against chip CPU/ABI, public arch, OS and every selected native module. SDK/toolchain search prefixes remain build-environment choices. Legacy BOARD/CONFIG hardware defconfig/MODULES arguments must be removed from the normal authoring path or accepted only as checks of the generated identity, never independent selections. Missing sources/version conflicts stop with a package diagnostic; no silent registry fallback to another board.

User Kconfig choices are OS software facilities (scheduler, FS/net/console services, diagnostics etc.). The selected exact chip package supplies CPU architecture/core/ISA and hardware capabilities; the one module resolver chooses the compatible public arch implementation and toolchain, then emits internal `CONFIG_ARCH_*`/`CONFIG_ARCH_CHIP_*` and required backend flags for native compatibility. These are generated projections and checked after olddefconfig, never independent user selectors. If OS_CONFIG or a legacy defconfig hand-writes a conflicting architecture/chip symbol, fail with the two origins and a migration diagnostic before it can be silently overwritten; if a requested OS service is disabled or needs an absent hardware capability, fail at that software setting. Float ABI, endianness mode and ABI flags are build policy choices constrained by chip facts, public arch support, compiler and OS together; they are not all physical chip facts. Selected toolchain target/triple, flags, layout probe and final native flags must agree. The CPU topology representation must allow actual per-core facts for later non-ST/multi-CPU targets without assuming a single core; this release resolves only H723 and does not add a generic hardware DSL or a second arch resolver. Old hardware menu options must be hidden/removed after consumer migration. This replaces `Kconfig决定编译可用包集合` and user-supplied `BOARD/MODULES` as hardware selection authority in current formal examples.

### 4.1 具名身份、自动映射与版本寿命

板级/器件库以具名节点声明连接事实；例如 `demo-board/spi0/flash-cs0` 是稳定逻辑名称，`/dev/spi0/flash0` 是可修改的发布路径，两者不推导。StableName由库作者给有业务含义的名字，不能用声明序号、源码行号、路径hash或型号代替实例身份。同一硬件换路径/移动代码/增删重排节点保留名称；换硬件实例或family/role时必须使用新名称。只修改生成C#成员名字而保留StableName不改变身份。BSP目标库从同一节点声明生成具名 `DeviceRef<TRole>` 成员；外接驱动包从同源连接schema生成typed Add工厂，由应用StableName和parent创建引用；两者生成同一manifest事实和引用schema，用户不写第二份ID或映射表。

Host所有device引用输入使用 `IDeviceRef<TRole>`；TRole按schema的family/连接用途生成（SPI controller和target分开、FMC controller和target分开）。公开构造器不存在；最终validator仍核对来自当前目标库或已注册SPI target/外接包工厂的真实引用、完整依赖闭包和角色，用户自定义接口实现不成为合法节点；已注册外接包工厂生成的引用由同一cfg登记为合法节点。宽用途（如外存controller）使用schema声明的角色基接口，FmcController继承MemoryController，协变引用可传入；禁止无条件把任意device降为整数。内部DTO的device_id、descriptor_id只有normalizer写入，不暴露可写Host属性；字段名称为兼容schema可仍叫ControllerDeviceId，但属性类型是角色引用。

身份映射是既有 `configuration-manifest.json` 的生成字段 `identityMap`：每项记录StableName、family/role、device_id、descriptor_id及retired状态，并有两个分配高水位。静态ID的两个范围取core02，各自分配、不截断。首次新产品构建既无CURRENT也无目标包/显式基线时，从1起分别分配，首次新名称按UTF-8名称排序；这只是首次分配算法，排序位置不是身份，后续绝不重编号。后续自动读取OutputRoot/CURRENT指向的完整manifest作为基线；新工作区优先使用目标包随版本附带的同产品生成manifest，包无基线才首次分配，普通用户无需搬运或编辑编号文件；已见名称保留配对，新名称按序取高水位后的未用值，删除项保留墓碑、不回收数字，再加入同一实例同名节点恢复原配对。跨目标库版本保留原StableName与family/role；不相容变化必须新名称。分配耗尽明确验证失败，不绕回。

映射与C/DTB在§7同一提交点发布；P3在现有跨进程OutputRoot发布锁内读取实际CURRENT（首建为显式absent sentinel），同一读取点捕获expectedCurrentToken；身份分配使用同次读取的基线或显式identity-base，P8把该token与stage目录冻结为receipt。链接时可释放锁；P9重取同一锁比较receipt token与当前CURRENT，失配拒绝，不在旧stage上rebase/重编号；失败不提交高水位。跨机器或分支可用CLI `--identity-base <configuration-manifest.json>` 指定工具生成的基线（显式优先于CURRENT、CURRENT优先于目标包基线，输入只读，必须同productId与目标谱系）；用户只保存/传递既有产物，无需编辑映射。没有基线仍能首次生成，但不保证与另一条独立首次生成历史的数字兼容。正式可切换版本应继承同一生成基线；分支合并后统一重生成产物，不能手工合并冲突数字。构建旧源码与运行回滚均允许，不要求revision递增；使用同一基线时名称仍解析到原配对。

MCU不新增字符串身份解析器：Load仍校验完整C身份映射及family/binding/role；运行switch只按core02身份/epoch/generation和既有资源屏障工作。若两份独立基线把同一数字配给不同节点，不属于可热切换谱系，不能仅因数值合法宣称兼容；发布工具对产品版本集合按StableName和完整双向identityMap（包括墓碑、family/role）执行一致性检查后才交付可切换集合，两个分支同数字不同名称必须报OSCFG_IDENTITY_CONFLICT，不误认同设备。动态发现实例仍由registry独立分区分配、只保证本次boot稳定；动态加载静态配置保留生成映射，不把Load次序当身份。旧配置回滚重建实例时generation更新，旧Session不被复活。

## 5. Board复用与产品配置入口

产品使用Board包的public生成入口，唯一ProductIdentity是product_id/revision/name；silicon身份另由Board静态Chip成员选择。Pools容量只读取§15唯一产品profile，不重复透传bytes。下例为精确设计接口的用法，非当前已实现/已上板声明；SDK/SoC/Board跨程序集构造完整见§9.2。

```csharp
return IcsH723Config.Run(args,
    new ProductIdentity(0x494353483732335AUL, 1, "ICS STM32H723ZG"), Configure);
static void Configure(IcsH723Board board)
{
    board.Fmc.Sdram1.Enable(new MemoryUseOptions(UseForHeap: true));
    // On a board that actually declares Ethernet:
    // board.Ethernet.Enable(new EthernetEnableOptions("/dev/eth0", productMac,
    //     1500, LinkNegotiation.Auto, 0, false,
    //     new EthernetTransferOptions(new(TransportMode.Dma, false),
    //                                 new(TransportMode.Dma, false))));
}
```

Board生成的具体facade片段如下，构造发生在Board自己的程序集，SDK对象由§9.2 public factory取得：

```csharp
public sealed class IcsH723Board
{
    internal IcsH723Board(BoardAuthoringContext context, IcsH723Wiring wiring);
    public IcsH723FmcEndpoint Fmc { get; }
    // Ethernet仅在实际PCB/PHY/typed adapter完整时生成。
}
public sealed record ProductIdentity(ulong ProductId, uint Revision, string Name);
public static class IcsH723Config
{
    public static int Run(string[] args, ProductIdentity identity,
        Action<IcsH723Board> configure);
}
```

IcsH723Config.Run签名为 `public static int Run(string[] args, ProductIdentity identity, Action<IcsH723Board> configure)`；ProductIdentity为 `public sealed record ProductIdentity(ulong ProductId,uint Revision,string Name)`。生成shim在一次PlatformConfig.Run声明中调用Board固定Chip facade.Create(draft)、draft.UseBoard(package)、Board constructor和产品Configure各一次。SDK factories创建sealed controller/target，Board具名wrapper只组合它们；普通产品没有cfg/ResourceKey、整数ID、AttachDefault或手动AddClock。

Board包自己的资源物化helper对**已用**CPU clock/power、SPI clock/bus pins/CS pin等selected resource，须先把P0 `TargetCapabilities.Devices` 中相应的`PlatformProvider`元数据设备用现有`Reference<PlatformProvider>`→`CreateDevice`→`AddDevice`在同一图中各enabled一次，再沿原`CreateResource`→`AddResource`路径加入资源；P0有provider身份不等于`root.Devices`已挂该设备。应用只消费Board已发布的具名连接，不重复连接CPU/pins或手写provider。demo与ICS Board helper均遵守这一调用边界；本批未验证ICS完整Stage，不因这一规则放宽P2或新增自动依赖系统。

W25/SD/display等实际器件以Board mounted component或Board公开connector上的typed包Add进入同一C#声明。包引用本身只提供可用定义；启用该部件才派生所需native driver/protocol/parent依赖。W25→SPI target→controller，NorBlock→MTD→W25保持各专业owner身份与FORWARDED寿命，详见[MTD](../drivers/mtd.md)、[Block](../drivers/block.md)、[SPI](../drivers/spi.md)。这里不另定义同义Add或父identity表。缺native adapter是支持错误；缺requested FS/FAT等OS功能明确报OS feature，不能静默启用或换硬件。

下一PC批只把**一个W25Q32JV、一个同仓测试Board、一次真实Host Stage**接进现有`ConfigProgram.Run`/`CanonicalPlatformCompiler`，不是第二CLI/SDK/图或完整P0–P9。唯一演示位于`nuttx/tests/platform_config/w25_demo/`；测试Board自己声明H723ZGT6上的SPI1 controller和低有效PA4 GPIO CS，从已pin SoC shape/native头取得PA5/6/7 SPI1信号及PA4 GPIO合法性，不修改ICS `board.cs`的接线/参数或声称ICS PCB已接W25。`board.cs`是正/负例与独立编译共用的一份普通PC Host file-app；入口首行关闭file-app默认AOT，随后两条直接项目引用为：

```csharp
#:property PublishAot=false
#:project ./board/host/PcW25DemoBoard.Host.csproj
#:project ../../../../modules/drivers/w25qxx/host/W25Qxx.Host.csproj
using W25Flash = global::W25Qxx.Host.W25Qxx;
```

普通PC Host运行不要求NativeAOT；`#:property PublishAot=false`须在同一demo file-app入口，对wrapper的`dotnet run --file`与直跑均生效。既有ICS `board.cs`也只在其原SDK `#:project`前加同一入口属性，不改板接线/参数。`SelectedManifestReader.VerifyOpenedPlatform`仍只核实际`#:project` pin，属性指令不成为module引用；不为此增加serializer sourcegen、wrapper runtime开关或包项目分叉。该入口修正待独立运行核JSON配置/Stage，不能把R7已失败的Stage倒写成功。

两路径按该脚本目录解析，分别须等于选中测试BOARD及W25包`module.json.hostProject`的规范绝对路径；两个项目各直接引用同一`PlatformConfigSdk.csproj`。原`SelectedManifestReader.VerifyOpenedPlatform`在opened source pin后逐一核实际直引的`#:project`：中立SDK直接引用合法，其余必须匹配**某个已选module**的`module root+hostProject`，重复、未选或另checkout拒绝；不要求所有已选module都被脚本直引，也不把全局允许集固定为Board/W25。wrapper在`dotnet run --file`前、`ConfigProgram.Run`在Preflight前共用该helper，直跑file-app不能绕过；本demo另专门断言Board/W25两项各一次，现有ICS `board.cs`只直引SDK是回归正例。

同一脚本以`ConfigProgram.Run(args,Build,new[] { W25Flash.SelectedBinding })`送入已选包描述值；先用`cfg.SelectSpiChipSelect(controller,DemoH723.Spi1FlashCs)`把测试Board具名member核成`SpiChipSelectRef`，再交§9既有`ConfigContext.CreateSpiTarget(PlatformDescription,string,IDeviceRef<SpiController>,SpiChipSelectRef,string,SpiTargetOptions)`，该方法只接受已pin受控CS，原子加入target primary`0x10000201`及config1292、connection1298、transport2000三附件；`W25Qxx.Host.csproj`提供唯一包factory `DeviceRef<MtdDevice> W25Qxx.Add(ConfigContext cfg,PlatformDescription platform,IDeviceRef<SpiTarget> parent,string stableName,string path,W25QxxOptions options,[CallerFilePath] string file="",[CallerLineNumber] int line=0)`；该脚本用`W25Flash.Add(...)`调用此既有factory，本批仅Model=W25Q32JV=1，Add一次加入binding`0x10000c01`/P:1 16B child及真实target parent，不配置父SPI或读Flash。测试Board的`spiChipSelects[]`/native事实头先经原TargetAbi小probe和P0证明已选controller/provider/PIO/CS，CS的中立字段与私有边界归[SPI §9.1](../drivers/spi.md)；缺正例所需可编译事实不能用“应失败”替代。

当前源码对给定selected manifest与TargetAbi先P0、后执行一次C# callback；本批如实在manifest说明这一限制，不称已实现正式§4“早期声明→自动解析全部pin”的P1。选中包仍限core+一个外部DRIVER；先由原Generator整套再生并核`--check`收敛四份旧HostSDK drift，再fresh编译SDK、两个Host项目及同一file-app；用当前实现已有的原CLI过渡入口`stage --source ...`生成同代C/DTB/compiled binding与source-map，完成P7独立等价后只返回`STAGED`，错误保留旧CURRENT。`P9 Commit`仍需同代ELF/map物理账；本批无固件、完整CMake或板运行，不能报`COMMITTED`、设备Ready或ICS物理路由已验证。§13的“CLI首版只有build”描述完整产品目标入口，不否定此受控Stage子集；原Host P0–P9全合同及后续验收保持不变。

本demo的SPI1 controller clock/PA5–PA7 bus pins与动态target PA4 CS三条已选`claimRoles`、各自`claimLimits`、两个独立PIN pair及唯一canonical resource-ref输出，均以[SPI §9.1–9.2](../drivers/spi.md)为owner；本工具沿同一generated role catalog、CS row及`ConfigContext.AddDevice`→`CanonicalGraphNormalizer`消费，不在Host文档复制角色表或让`BindingCatalogEmitter`二次发refs。Stage仅核选中声明/C/DTB同源，不表示MCU取得`PROVIDER_ACTIVE` lease。

完整产品目标CLI以 `build --source board.cs --profile product-profile.json --output out` 驱动§4早期声明及后续native配置/probe；不要求声明前提供完整target-capabilities。旧 ConfigProgram.Run(caps,cfg→graph)回调模式在完整产品目标流程中取消；本节上述下一PC批Stage子集仍如实使用当前先pin/P0后单次callback，不能从其通过推断完整P1时序已交付。解析固定项目/包引用、声明源、OS_CONFIG及工具链是同一次构建的输入，target事实在probe后生成且不触发重新执行C#。所有产物发布仍沿§7/P8/P9的唯一receipt/ELF/map提交点。

## 6. 两段验证与source-independent运行校验

阶段一在native configure/probe前执行可信C#一次，记录selected shape/Board/component/Enable的typed literal或封闭symbolic引用并冻结。native-fact getter此时不可用，禁止按未知target数值分支选择更多硬件；不可保存delegate作为晚期解算。脚本if/assert不替代校验，异常OSCFG_SCRIPT_FAILURE且不提交。probe后阶段P1只确定性绑定已冻结声明，不执行任何用户/Board callback。

阶段二compiler无条件对**最终完整对象图**验证：版本/target identity、ID/引用与闭包、资源冲突、units/overflow、capability/目标频率、compiled binding、budget、clock/memory/provider约束、status启停、外部几何和SoC私有schema。Exact/Ceiling通过对应专业family goal语义编码/归一，不能serializer丢掉精确性变成可降速请求。SoC私有validation只来自同binding库，不在common重新实现硬件算法。

无error才normalize成canonical model并序列化。冻结声明不等于验证成功；它无法用省略if、伪造caps或异常处理跳过compiler的最后验证。错误输出包含code、fieldpath、origin、requested与supported，例如 `OSCFG_UNSUPPORTED_RATE board.cs:10 /devices/20/spi/frequency-goal requested=1000000Hz supported<=500000Hz`。

MCU Loader仍检查格式、版本、完整u64 product_id、target/binding身份、完整extent和budget；启动/Activate再比较BSP实际report u32 silicon ID与编入目标catalog，并结合真实capability/Ready及当前资源preflight。BootOnly/Ready的候选report均为epoch0，只有core02同一frame publisher分别给两次真实epoch；Host产物不写运行epoch。Host manifest过期、实际clock不同、RAM未ready或当前lease占用时拒绝或返回Busy/Unsupported，不把PC通过当作真实硬件已Ready。运行验证与输入前端无关，不依赖是否DTS中间格式或是否某脚本有assert。

## 7. 输出、版本与失败提交

本节是产物basename的唯一权威：早期声明中间产物为 `hardware-declaration.json`，仅编译器输出、不可人工编辑；NativeStartup选择另产生 `generated/typed/early_clock_program.h/.c`，唯一reset消费者与phase见[core03 §1.2](../core/03-bsp-porting.md)。选择后的native pin header/注册胶水与canonical C/DTB来自同代resolved graph，不能回流为probe前置输入。需要所选BSP实例注册胶水时另生成platform-bsp-bindings.c，其只按core03已定义入口接入boot ops，不实现HAL驱动；输出为同一个canonical model的 `platform-description.c` 可读const聚合、`platform.dtb` 标准binary、`source-map.json`、`configuration-manifest.json`和`capability-reference.json`。选用内嵌binary时另输出`platform-dtb-array.c`，未选不生成；canonical JSON dump是可选诊断产物`platform-description.json`，不作为MCU必须输入。可选generated DTS为`platform.generated.dts`且只作为工具中间产物，不可手改；再次编译不读取它作为配置权威。platform02引用本清单，不维护第二basename表。

P8 required-file集合按本次选中输出核对，不能固定成旧的“八个文件”而漏掉新增build-owned输入：包含冻结声明的同代 `hardware-declaration.json`、本节canonical/manifest/glue/profile及selected native选择；只要选中NativeStartup程序，其 `generated/typed/early_clock_program.h/.c` 就必须随同代receipt完整保存，缺任一失败，未选则不要求。SoC shape/原生probe证据记录为所选输入闭包，不能把P6 early header作为probe前置依赖。子构建CMake从receipt绝对目录显式编入early .c并供唯一reset入口包含配套.h，selected pin header同代消费；不在link中途重新读CURRENT或重新执行C#。P9核同一ELF/map/输出代，不新增hash/security或第二publisher政策。

manifest记录同源BSP实例导出版本、schema/SDK/binding版本、TargetIdentity、product identity、field映射与预算；不主动增加哈希/签名。C数组采用scalar记录、ID和offset/count；DTB按格式编码，不memcpy本地C结构。MCU无需携带Host source-map全文，运行错误至少保留字段/catalog ID可由Host artifact映射回source。

output是稳定OutputRoot，内部为`generations/<generation-id>/`不可变产物代和UTF-8文本`CURRENT`。沿用唯一`GenerationPublisher`及现有跨进程`.publish.lock`（`FileShare.None`），不增加第二锁/发布器或产品字段。P3身份分配读取实际CURRENT时在该锁内**同一时点**捕获expectedCurrentToken，首次不存在用明确absent sentinel；显式`--identity-base`另保留来源，但不替代实际CURRENT token。P8 Stage执行required-file/path、写/flush staging、等价/manifest校验并移入不可变generation，**不改CURRENT**；返回冻结receipt`{absoluteGenerationDir,expectedCurrentToken}`。构建只用receipt中的同一绝对generationDir编译C/DTB/glue/profile及所选NativeStartupearly program/native pin derivatives并链接一个ELF，不在中途再解析CURRENT。显式Stage成功仅标`STAGED`，不能报告固件已发布。

该ELF的同次link map完成native物理BSS/data、code/const/vector/emergency及其它静态layout最终核账后，P9 Commit才重取上述锁，先比较receipt.expectedCurrentToken与此刻CURRENT，再核stage/ELF/map同代pin和最终预算。token失配报`OSCFG_OUTPUT_COMMIT`，旧CURRENT不变，必须从新基线重生；不在旧stage重新分配ID。核对成功后写/flush`CURRENT.pending`，同目录原子replace（首建rename）是唯一提交点。文件系统无法提供单文件原子语义则失败，不逐file覆盖。提交前失败保留旧CURRENT；提交点成功后即`COMMITTED`，后续清理失败只留诊断，不反报回滚或生成失败。reader读一次CURRENT读取已提交全代，旧reader持旧代仍完整。

staging/旧代cleanup不是发布必要步骤，本轮不自动删旧有效generation或输入。source-map、binary、C与manifest在同代，提交点失败保留可诊断staging；所有路径只限本次受控OutputRoot。productId/revision、schema与target identity在该代manifest明确存储。

CLI build exit：仅P9 Commit后0成功；显式内部Stage操作可exit0但只标STAGED，不代表发布；2脚本编译/运行失败，3描述/能力/schema验证失败，4输出/提交I/O失败，5SDK/target环境不兼容。诊断code固定前缀OSCFG_，包括PIN_ROUTE、PIN_SET、ENDPOINT_UNAVAILABLE、SCRIPT_FAILURE、SCHEMA_VERSION、TARGET_MISMATCH、REFERENCE、RESOURCE_CONFLICT、UNSUPPORTED_RATE、BINDING_VERSION、BUDGET、IDENTITY_CONFLICT、OUTPUT_COMMIT；不是把Host exception当MCU os_result编码。

## 8. 实施落点、预算与验收

拟Host工程 `tools/platform-config/`，SDK `tools/PlatformConfigSdk/`，schema生成器与目标manifest按各owner生成；MCU loader实现仍platform02的C代码。SoC binding可从同一字段schema生成Host DTO/validator与MCU decoder接口，芯片算法在对应SoC库，不在shared框架硬编码H7。

Host预算不是MCU每次请求预算：对象图规模、schema表/byte输出受TargetCapabilities.Budgets限制；大规范结构放Host堆/产物ROM，不把Host计算搬进ISR。MCU只承担已设计的descriptor/registry/report/normalizer工作区。

验收：首次生成无需人工ID，增删重排/改路径保持既有映射、墓碑重加入保留原ID，目标包基线跨机器复现，合法旧源码/回滚保留身份，独立分支碰撞拒绝交付为可切换集合；SPI target错传FMC controller编写类型拒绝，FMC/MTD transport引用与C/DTB完整映射一致；.NET10fileapp+project引用入口；早期C#声明只运行一次、无native值getter，后probe确定性绑定且最终validator必执行；Exact1M/500k拒绝、合法Ceiling不误拒；duplicateID/溢出/缺资源/binding错误定位sourcefield；C/DTB同canonical；输出失败旧产物完整；generated DTS改动不成为输入；固定无PLL/无DMA/无cache和多核目标均合法建模；Host旧manifest与MCU actual不符preflight拒绝；MCU不执行程序集/脚本；OS/family C ABI和file/socket FD没有变成Host语言包装。

## 9. Canonical SDK生成与包公开factory边界

本节前半仅供compiler/package lowerer编写canonical投影，不是普通产品默认使用面；§2/§5的具名endpoint才是产品面。这些是待实现 SDK 的规范签名，不表示今日已经存在程序集。所有公共通用配置类型在 `Nuttx.PlatformConfig`；专业输入 DTO 同样在此 namespace，SoC 私有 DTO 在该 SoC 包的 namespace（本页不声明厂商寄存器属性）。这是一套 PC 配置工具，既不是 MCU 驱动语言封装，也不输出运行操作、ops、callback、HAL handle 或 Request buffer 的 Host 属性。

命名算法严格引用 platform02 §3.5：源类型去 `os_` 后按下划线逐词 PascalCase，缩略词也按单词处理，例如 `os_fmc_target_desc`→`FmcTargetDesc`、`os_sdram_timing`→`SdramTiming`、`trcd_ns`→`TrcdNs`。唯一已固定的平台对象名例外为 `os_platform_description`→`PlatformDescription`、`os_platform_device`→`DeviceDescription`、`os_platform_resource`→`ResourceDescription`；其余保留 Platform 前缀，例如 `PlatformExternalMemory`、`PlatformResourceRef`。生成命名表列出这三个例外，canonical record命名不得另造同义DTO；§2具名authoring endpoint与one-to-many闭包是不同用途，仍禁止字符串属性袋。命名冲突在生成阶段报错，由源 schema 修名。

每个已归类可投影输入 record 生成 `public sealed class T : IConfigRecord`，具有 `public T()`（schema 默认值、尚未绑定 Owner）和可读写属性；必需值须在最终 validator 前填齐。绑定option根额外实现 `IBindingOptions<TRole>`（继承IBindingOptions），例如FmcOptions对应FmcController，SoC私有clock options对应PlatformProvider，其 BindingId/Schema 为只读生成常量，普通输入元素不能假装 option 根。下列接口固定补入现有 ConfigContext；标记接口由 SDK 生成，用户不得用自定义类冒充已注册 schema。

```csharp
public interface IConfigRecord { }
public interface IBindingOptions : IConfigRecord
{
    uint BindingId { get; }
    ContractVersion Schema { get; }
}
public interface IBindingOptions<TRole> : IBindingOptions where TRole : IDeviceRole { }
public readonly record struct BackingId(uint Value);
public readonly record struct ClockOutputId(uint Value);
public readonly record struct ConfigDefaultRef(uint Value); // Host内部引用，非手算root index
public sealed class ConfigMember<TRecord, TValue> where TRecord : IConfigRecord
{
    public uint SourceRecordId { get; }
    public uint SourceFieldId { get; }
}
// 以下为 ConfigContext 的新增成员；同一类，不是第二个context。
public T CreateRecord<T>(PlatformDescription platform) where T : class, IConfigRecord, new();
public T CreateOptions<T>(PlatformDescription platform, uint bindingId)
    where T : class, IBindingOptions, new();
public DeviceDescription CreateDevice<TRole>(PlatformDescription platform,
    IDeviceRef<TRole> device, string path) where TRole : IDeviceRole;
public ResourceDescription CreateResource(PlatformDescription platform, ResourceKey key);
public ConfigDefaultRef AttachDefault<TRole, T>(PlatformDescription platform, IDeviceRef<TRole> device,
    uint role, T options,
    [System.Runtime.CompilerServices.CallerFilePath] string file = "",
    [System.Runtime.CompilerServices.CallerLineNumber] int line = 0)
    where TRole : IDeviceRole where T : class, IBindingOptions<TRole>;
public void AddExternalMemory(PlatformDescription platform, PlatformExternalMemory memory,
    [System.Runtime.CompilerServices.CallerFilePath] string file = "",
    [System.Runtime.CompilerServices.CallerLineNumber] int line = 0);
public ConfigField<TValue> Field<TRecord, TValue>(TRecord record,
    ConfigMember<TRecord, TValue> member) where TRecord : class, IConfigRecord;
public void AddClock(PlatformDescription platform, ClockSwitchPlan goal,
    [System.Runtime.CompilerServices.CallerFilePath] string file = "",
    [System.Runtime.CompilerServices.CallerLineNumber] int line = 0);
public ConfigDefaultRef AttachClockPrivate<T>(PlatformDescription platform,
    ResourceId clockNodeId, IDeviceRef<PlatformProvider> providerDevice, T options,
    [System.Runtime.CompilerServices.CallerFilePath] string file = "",
    [System.Runtime.CompilerServices.CallerLineNumber] int line = 0)
    where T : class, IBindingOptions;
```

下一PC批对**已选一个外部DRIVER**只增同一SDK的只读包值桥；外部包DTO不实现SDK的internal `IConfigRecordIdentity/IConfigRecordValues`，也不要求无约束`TOptions`泛型。精确新增形状为：

```csharp
public interface ISelectedPackageOptionValues : IBindingOptions
{
    SourceKey Root { get; }
    void VisitWritableValues(Action<SourceFieldKey, uint> emit);
}
public DeviceRef<TChild> ConfigContext.AddSelectedPackageChild<TParent,TChild>(
    PlatformDescription platform, IDeviceRef<TParent> parent,
    GeneratedPackageBinding selectedBinding, string stableName,
    string path, ISelectedPackageOptionValues options,
    [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    where TParent : IDeviceRole where TChild : IDeviceRole;
```

两个跨程序集描述值由`PlatformConfigSdk`公开定义为immutable且有public构造器；它们只承载已生成身份，不授予选包、造设备或原始CS选择号的权力。具名CS的真实引用仍由SDK内部构造：

```csharp
public sealed record GeneratedPackageBinding(
    string ModuleTarget, string ModuleVersion, uint BindingId,
    uint FamilyId, uint BindingRole, SourceKey InputRoot,
    Type ChildRoleType, Type ParentRoleType);
public sealed record GeneratedSpiChipSelectMember(
    string ModuleTarget, string ModuleVersion,
    string StableName, string ControllerStableName);
public SpiChipSelectRef ConfigContext.SelectSpiChipSelect(
    IDeviceRef<SpiController> controller,
    GeneratedSpiChipSelectMember member);
```

core `hostRoles`新增**通用**`MtdDevice`的deferred `primaryBindingSelector=SELECTED_DRIVER`（family MTD、wire PRIMARY，无W25数字或默认实例）；`SpiTarget`的专业primary显式用`SPI_TARGET=0x10000201`，其同名connection selector/S:1298仍是附件，其它core role仍走`FAMILY_BASE`。`SchemaReader`对primary只接这三种闭合形状，deferred模板不输出假0 binding。W25包预生成`W25Qxx.SelectedBinding`用上述公开描述值承载其module/version/binding/family/role/root及`typeof(MtdDevice)`、`typeof(SpiTarget)`；包的adapter、route、connection、schema、interface/profile继续由P0选中module/projection/template唯一提供，不重复放在可构造描述值。演示file-app用`ConfigProgram.Run(args, Build, new[] { W25Flash.SelectedBinding })`，core-only原`Run(args,Build)`保持；两个overload进同一P0/Host路径并以`[CallerFilePath]`取得同一脚本，正常selected producer只写build outdir且核包内预生成Host源与同版module/header/projection相等，不在Stage回写包源。

P0仅对本批唯一外部DRIVER逐项核描述值与已pin W25 module target/version、family12/PRIMARY、binding/Root、父family2/PRIMARY/`SpiTarget`、connection record2、FORWARDED、MTD interface/profile/validator/adapter；child role token必须为core通用`MtdDevice`、parent token为已选具体`SpiTarget`。核过后从core concrete roles加这一条已选包MTD concrete descriptor形成唯一immutable`EffectiveRoleCatalog`：`RoleType=MtdDevice`、`StableRoleKey`沿core deferred模板、`FamilyId=12`/`BindingRole=PRIMARY`、`PrimaryBindingId`取选中包、`ParentRoleType=SpiTarget`、`ConnectionBindingId=null`、`ConnectionRecord`取包record2，`HostConnectionRole=(selected binding,record2,selected parent primary 0x10000201)`；record2只作Host parent token而非第二runtime default。`SelectedTargetFacts`与`ConfigContext`携同一effective role及动态device facts；`PackageFactsReader.BuildTarget`、`ConfigContext.CreateDevice/ValidateDeviceRole`、Identity、P2图校验、profile与`BindingCatalogEmitter`/`CanonicalImageWriter`都消费`context.Roles`/同一effective facts，动态target/W25不因`TargetCapabilities.Devices`只含静态实例而漏掉。原`GeneratedRoleCatalog`的这些调用点统一迁移，不做“先查core失败再查包”的双registry；错/重descriptor、parent、profile或role在挂图前拒。

测试Board Host生成的`DemoH723.Spi1FlashCs`仅是`GeneratedSpiChipSelectMember`的module/version/CS stableName/controller stableName；脚本先用`cfg.SelectSpiChipSelect(controller,DemoH723.Spi1FlashCs)`。SDK核成员与P0已选Board只读CS catalog、controller当前context及完整所属身份、非零且未占用的selector后，才以内建constructor产生`SpiChipSelectRef`；`CreateSpiTarget`与`CanonicalImageWriter.ChipSelectId`再按同一authority/stableName查catalog。错context/controller、未选成员或重复占用在目标挂图前拒且旧图不变；Board/app从不传数字CS、ST pinmap或任意路径构造引用。

P0从同代selected module pin、`product_host_projection.json`与`product_interface_templates.json`核包binding/root、父角色、FORWARDED route、interface/profile validator，将仍未由静态instance消费的已验证W25 template/projection保存在`SelectedTargetFacts.SelectedPackageHost`并传入`ConfigContext`和合并只读`SourceCatalog`。`GeneratedPackageBinding`只由该pin/projection生成并逐字段回核，不充第二作者表。桥在挂图**前**收集`VisitWritableValues`，按已选projection校验完整可写FieldId集合、唯一性、类型宽度/允许值，再用同一projection的ABI、版本、不可写字段默认及目标布局构造SDK内部`SelectedPackageOptionRecord`并复制值；错root/binding/schema/parent/template或额外/缺失字段不留半child。`CanonicalProjector`与原`CanonicalOptionBuilder`/DTB emitter随后消费这一同源record，外部DTO不直接入图、callback结束后不再读其值。包生成的`W25QxxOptions(W25QxxModel Model)`才持W25专有`SourceKey(0x10000c01,1)`、field2 Model=1及16B实例事实；其`VisitWritableValues`仅交Model一次，ABI/reserved由已选projection填零。中立SDK不含W25 binding/field/model/16B硬编码、CLR类型名或反射分支；`W25Qxx.Add`只是锁定`SpiTarget→MtdDevice`的薄包factory，不把父target复制成另一设备。薄包factory的可选caller-info捕获应用`Add`调用点并显式透传给已有SDK桥；应用仍只传原六个业务参数，source-map中W25直接initializer的`origin`须指向应用声明处，不得落到包factory源码。包字段投影只读取该包受限`OS_PACKAGE_OPTIONS_FIELDS(X)`/`OS_PACKAGE_ENUM_VALUES(X)`/简单u32型号宏与core imported ABI，未知宏语法/字段类型须生成失败，目标C布局仍由真实头断言与后续目标probe核。

选中producer在`product_host_projection.json`根部随既有`schemaHeader`路径另写`schemaHeaderSha256`，取值是本次实际读取的包options头**字节**SHA-256。P0用已有文件hash helper对该路径的当前头字节重算并核相等，再接纳`SelectedPackageHost`与包DTO；不相等或文件缺失即作为过期生成输入拒绝本次Stage、保持旧CURRENT。直接调用现有file-app Stage即使未重跑producer也必须过同一P0检查；这只是既有provenance模式的普通stale-input检查，不加JSON签名/防伪、第二C宏parser或W25 TargetAbi布局probe。头内容变更须先由原producer重生同代outdir投影，不能让旧allowedValues悄悄进入canonical图。

CreateRecord/CreateOptions 以生成类型的 schema 身份查 compiled catalog 并登记 Owner；未编译类型、错误 binding/schema、超预算均拒绝，不进行硬件操作。CreateOptions 的 bindingId 必须等于 T.BindingId，并与目标已编译 catalog 兼容，不能因为泛型是某类型就跳过身份验证。CreateDevice先按上述typeof(TRole)封闭表及实际已编入BindingIdentity核role/连接/parent；AttachDefault另核option binding/schema。CreateDevice 从 Target.Devices[device.StableName] 的只读事实复制family/binding/typed parent/required-resource与已声明默认模板；数字身份由§4.1自动解析，仅path是发布位置。此工厂的引用须来自当前目标库，不能从路径猜硬件或造未知实例；外接驱动包的新节点由§5受控Add工厂加入同一图，不受输入Target.Devices预置限制。CreateResource 从 Target.Resources[key] 复制 provider/index/options 模板并保留完整 kind/id。DeviceDescription.ResourceRefs为IReadOnlyList<PlatformResourceRef>，由上述required-resource模板逐项复制DeviceId/Kind/ResourceId/Role/Parameter，保留厂商schema的role/parameter，不从资源kind猜用途；生成root resource_refs及first/count时只按同源字段归一。CreateDevice可复制manifest明确给出的专业默认模板；无模板时必须通过AttachDefault提供本次配置，不能凭空补值。二者只创建待加入节点，仍需已有 AddDevice/AddResource；重复 Add 拒绝，不覆盖。manifest 缺少必要事实返回 OSCFG_REFERENCE，不偷偷补一个板级 preset。

AttachDefault 要求 device 已加入、options 与该节点及 role 的 compiled binding 相容，Owner 相同；成功按(device,binding_id,role)加入唯一defaults/option对象并返回 Host 引用。role 编码来自 core02 的 binding role catalog，例如 PRIMARY=1；MEMORY是错误/能力领域，不是device role；本方法不重分配编号。PlatformExternalMemory.DefaultIndex 的 Host 类型为 ConfigDefaultRef，由 normalizer 映射为实际 defaults index。其关联 controller 和 aggregate 唯一性仍按 platform02/FMC 校验。AddExternalMemory 验证 Owner、引用和重复 controller/bank，同 AddDevice 的 caller origin 规则。未挂接 DTO 不进入最终输出；挂接会遍历 nested/list，登记尚未绑定的 new T() 子对象，拒绝来自另一 Owner 的对象。禁止在两个 aggregate 共享可变子对象；编译冻结后不得再修改。

`CreateResource`/`AddResource`只将选中resource加入图，不隐式添加它的provider设备。每个实际使用的selected resource，其P0 `ResourceCapabilities.Provider`对应的`PlatformProvider`须由Board helper按§5已有`Reference<PlatformProvider>`/`CreateDevice`/`AddDevice`调用在同一`root.Devices`中enabled恰一次；P2继续校验该provider存在且enabled，遗漏应拒为OSCFG_REFERENCE，不从P0 catalog虚构已挂图对象。

CLOCK boot action的Host typed输入只在现有`ConfigContext`增加一个`AddBootProviderAction(PlatformDescription owner,PlatformBootStage stage,PlatformBootOperation operation,ResourceDescription provider,ClockSwitchPlan goal,Nanoseconds timeout,...)` overload；goal必须已`AddClock`、同Owner、provider.Kind=CLOCK且ID匹配goal.ResourceId，action→goal与原action→PlatformDefault互斥。非CLOCK原overload仍指`defaults[]`；P2按kind分别核clock goal/default，P4在已排序本代`clocks[]`为CLOCK写零基goal index（0有效），其它写defaults index，P6原样序列化32B BootAction。Load/boot用本候选snapshot的clocks[parameter]核完整provider/输出及binding1/schema，错index/provider发布前拒绝。CLOCK的PORT_PRIVATE仅是同clock node显式可选attachment，有则另按自己的default index读取配置，无则config=NULL；不能把goal index当私有default index或因无私有default拒绝合法fixed clock。Core07允许的immutable/self-started provider若prepare/apply/release_plan均NULL则只Observe，actual吻合goal成功、不符Unsupported，不调用空函数；有prepare ops时把可空config交专业provider。`AttachResourceOptions`只能接`OptionBinding is {OptionKind:RESOURCE}`，CLOCK null时拒绝，不能造NONE binding或把CLOCK_PLAN伪装RESOURCE。

AddClock 加入 core07 唯一 ClockSwitchPlan 目标及其 `IReadOnlyList<ClockOutputDesc> Outputs` 语义集合；output_first/count由normalizer填，ResourceId/SourceOutputId/PowerId/Enabled/ReadyTimeoutNs/ApplyFlags及output字段仍逐项取core07。Outputs取代wire first/count而非新增硬件语义，output ID不充当数组位置。AttachClockPrivate要求已加入clockNode、providerDevice存在且为该目标的真实provider；PORT_PRIVATE binding/type/major必须匹配该provider支持的compiled decoder。它按PROVIDER role=0加入defaults并创建platform02既有clock_node/default attachment映射；不新增canonical root字段，不把options塞进neutral goal。没有private配置时无需调用。多个冲突附件拒绝；common只持绑定身份，SoC库验证私有字段。

### 9.1 属性、集合、数值与字段定位

生成属性只镜像源 schema 的输入语义：u8/u16/u32/u64→byte/ushort/uint/ulong，signed 对应固定宽有符号类型；BOOL→bool 且编码为 u32 0/1；ENUM→底层宽度相同的 generated enum，常量值取源 schema，flag enum 才标 Flags。无具名枚举的数值字段保持 uint，不把 HAL 值转成公共 enum。HZ/NS/BYTES→Hertz/Nanoseconds/Bytes，BITS/COUNT/无单位保持整数；地址为 ulong，不是 Bytes。Device引用为schema规定的IDeviceRef<TRole>；例如FmcTargetDesc.ControllerDeviceId为IDeviceRef<FmcController>、TargetDeviceId为IDeviceRef<FmcTarget>，PlatformExternalMemory.ControllerDeviceId为IDeviceRef<MemoryController>，可选引用用nullable（null编码0）；资源引用保留 ResourceKey，源字段已固定单一资源域时为 ResourceId；backing/output 引用分别为 BackingId/ClockOutputId。所有宽度转换用 checked 和目标范围校验。

嵌套 RECORD 生成对应 class 属性；LIST/FIXED_ARRAY 为 IReadOnlyList<T>，fixed array 要求精确 N，Count 只读派生。pointerfree aggregate 已有 offset/count 或 first/count 的表，在 Host 使用同名语义集合：FmcOptions.Targets/SdramTimings/AsyncTimings/Sequences/Commands。FmcInitSequence 保留 FirstCommand/CommandCount 的 uint 语义表切片（由 source schema 范围验证），不把这些内部命令表 index 冒充 Device/Resource ID；compiler/package materializer可引用其Commands表中确定的序列，**无需填写任何 wire offset**。FmcTargetDesc.TimingIndex/InitializationSequenceIndex 同样保留零基表 index。ABI、reserved、padding、total_bytes、binding_version、各 span offset/count、字符串 offset/length及根表 first/count 均由 generator/normalizer填写，不开放第二套可写 Host 参数。FmcOptions 根五个集合可写，其余 header 派生。数值输入的唯一字段约束仍来自 FMC，不由本页再定义。

每个 T 生成静态嵌套类 `T.Fields`，每个可写属性 P 生成 `public static ConfigMember<T, PType> P { get; }`；例如 `FmcTargetDesc.Fields.PowerUpDelayNs` 为 ConfigMember<FmcTargetDesc,Nanoseconds>，`SdramTiming.Fields.TrcdNs` 为 ConfigMember<SdramTiming,Nanoseconds>。token 构造器内部，SourceRecordId/SourceFieldId **直接来自该 binding 的 compiled projection catalog**，不以 Host 属性名 hash、字符串猜测或本文新编号生成。Field(record,T.Fields.P) 返回既有 ConfigField<PType>，验证已登记 Owner、类型、schema 和 token 来源；目标路径按绑定树身份生成，如 `/defaults/<host-default-ref>/options/targets/0/power-up-delay-ns`。normalizer 将 host-default-ref 解析为 canonical default index，source-map 同时保存稳定 Device/binding/record/field 身份，避免仅靠数组序号追踪。

调用者用 `cfg.Set(cfg.Field(target,FmcTargetDesc.Fields.PowerUpDelayNs),new Nanoseconds(200_000))` 得到精确 caller 来源。直接 initializer 则由 Add/Attach 的 node origin 覆盖诊断，并明确 Column=0；不声称自动得到每个 initializer 精确列号。为 AddExternalMemory 前的对象使用 Field，应先以 CreateRecord 登记 Owner。修改后原 Field token 仍指同一 record；替换/删除 record 后旧 accessor失效。禁止从 schema 数字 ID 构造任意 ConfigField<T>。

### 9.1.1 Compiler/package canonical primitives

以下旧ConfigContext/role引用只供已冻结声明的compiler lowerer与专业包materializer；不得从普通产品绕过Board wiring，不具有probe后重新执行用户callback的入口。原ConfigProgram的caps-first委托已取消。具名资源查找字符串不得出现在产品调用层。

```csharp
// 引用只能由目标库生成，board.cs不能从整数或路径构造。
public interface IDeviceRole { }
public interface IDeviceRef<out TRole> where TRole : IDeviceRole
{
    string StableName { get; }
}
public sealed class DeviceRef<TRole> : IDeviceRef<TRole> where TRole : IDeviceRole
{
    internal DeviceRef();
    public string StableName { get; }
}
public interface PlatformProvider : IDeviceRole { }
public interface SpiController : IDeviceRole { }
public interface SpiTarget : IDeviceRole { }
public interface MtdDevice : IDeviceRole { }
public interface BlockDevice : IDeviceRole { }
public interface MemoryController : IDeviceRole { }
public interface FmcController : MemoryController { }
public interface FmcTarget : IDeviceRole { }
public interface TriggerSource : IDeviceRole { }
public readonly record struct ResourceId(uint Value);
public readonly record struct ResourceKey(uint Kind, ResourceId Id);
// 同源SPI配置投影，mode/bit-order数值取SPI owner。
public enum SpiMode : uint { Mode0 = 0, Mode1 = 1, Mode2 = 2, Mode3 = 3 }
public enum SpiBitOrder : uint { MsbFirst = 0, LsbFirst = 1 }
public sealed class SpiChipSelectRef
{
    internal SpiChipSelectRef();
    public string StableName { get; }
}
public sealed record SpiTargetOptions(SpiMode Mode, uint WordBits,
    SpiBitOrder BitOrder, FrequencyGoal Frequency, Nanoseconds Setup,
    Nanoseconds Hold, Nanoseconds Inactive);

public enum TransportDirection : uint { None=0, Tx=1, Rx=2, Both=3 }
public sealed record TransportPolicy(uint OperationClass, TransportDirection Direction, TransportMode Mode, uint PathId, bool AllowBounce);

public sealed class ConfigContext
{
    public TargetCapabilities Target { get; }
    public PlatformDescription CreatePlatform(ulong productId, ulong revision,
                                              string? displayName = null);
    public void AddDevice(PlatformDescription platform, DeviceDescription device,
        [System.Runtime.CompilerServices.CallerFilePath] string file = "",
        [System.Runtime.CompilerServices.CallerLineNumber] int line = 0);
    public void AddResource(PlatformDescription platform, ResourceDescription resource,
        [System.Runtime.CompilerServices.CallerFilePath] string file = "",
        [System.Runtime.CompilerServices.CallerLineNumber] int line = 0);
    public void Set<T>(ConfigField<T> field, T value,
        [System.Runtime.CompilerServices.CallerFilePath] string file = "",
        [System.Runtime.CompilerServices.CallerLineNumber] int line = 0,
        [System.Runtime.CompilerServices.CallerArgumentExpression("value")] string expression = "");
    public void Set<T>(ConfigField<T> field, T value, SourceOrigin origin);
    public void SetTransport<TRole>(PlatformDescription platform, IDeviceRef<TRole> device,
        IReadOnlyList<TransportPolicy> policies) where TRole : IDeviceRole;
    public DeviceRef<SpiTarget> CreateSpiTarget(PlatformDescription platform,
        string stableName, IDeviceRef<SpiController> controller,
        SpiChipSelectRef chipSelect, string path, SpiTargetOptions options);
    public SpiTargetBuilder SpiTarget(PlatformDescription platform,
                                      IDeviceRef<SpiTarget> device, string path);
}
public sealed class SpiTargetBuilder
{
    public IDeviceRef<SpiTarget> Reference { get; }
    public ConfigField<FrequencyGoal> FrequencyField { get; }
    public SpiTargetBuilder Frequency(FrequencyGoal goal,
        [System.Runtime.CompilerServices.CallerFilePath] string file = "",
        [System.Runtime.CompilerServices.CallerLineNumber] int line = 0);
}
public sealed class ConfigField<T>
{
    public PlatformDescription Owner { get; }
    public string FieldPath { get; }
    public ContractVersion Schema { get; }
}
```

Canonical primitive把单一resolved graph转换为schema records；它们不是第二hardware selecting authority。字段Set/Attach/Add的typed SourceOrigin仍保留，Enable来源与Board typed property path随声明捕获，错误可同时指出双方endpoint与Enable caller。

### 9.2 Public Packaging context与封闭typed factory

SDK→SoC Host→Board Host→应用分程序集，唯一扩展机制为composition。禁止继承sealed ChipSelection/ClockProgram/FmcControllerEndpoint，禁止InternalsVisibleTo、reflection/internal constructor、数字身份构造器或假设generator获得额外访问权。SDK descriptor/context构造器保持internal，跨程序集方法为以下public/protected。

The following typed Packaging factories are public so a generated SoC or Board assembly can call the SDK legally. Their input is immutable generated descriptor data emitted from the one pinned `module.json`/`.def` shape; they do not accept a package path, part-name string or member-name string. Package-file loading and key lookup belong to the Host compiler's importer/tooling assembly, not the public authoring SDK. The importer verifies the pinned source and supplies the data used by these generated C# values; it does not introduce a second catalog.

Generated package/Board source explicitly imports `Nuttx.PlatformConfig` and `Nuttx.PlatformConfig.Packaging`; source generation emits ordinary legal source in its own assembly and supplies no extra access privilege. Abbreviated method snippets below are members of their named owning classes, not a claim that a collection of class excerpts is a standalone C# file.

The identity data contract is the following immutable public record shape. A positional `record` supplies the shown public value constructor and init-only properties; all members are scalars or immutable record references, with no mutable list/object payload. `ModuleMetadataPath` is the canonical pinned module.json source, `HostShapeSource` is the canonical pinned SoC `.def` source (null only for Board package), and `DeclaredRow` is the source row identity in that same `.def`; it is not a runtime peripheral lookup string. `SchemaSource` is the existing `SourceKey` where that member has a professional schema row, otherwise null. `NativeMemberKind` is the closed 25-value enum listed in the table below, not an extensible string. These identity values are the only new data in this adapter layer; clock/IRQ/DMA/AF/register numeric facts remain in the existing native probe and professional schema.

```csharp
namespace Nuttx.PlatformConfig.Packaging;

public sealed record GeneratedPackageData(
    string ModuleTarget, string ModuleVersion,
    string ModuleMetadataPath, string? HostShapeSource);
public sealed record GeneratedPartData(
    GeneratedPackageData Package, string ManufacturerPartNumber,
    string DeclaredRow);
public sealed record GeneratedMemberIdentityData(
    GeneratedPartData Part, NativeMemberKind Kind,
    string StableMemberKey, string DeclaredRow, SourceKey? SchemaSource);
public enum NativeMemberKind
{
    Pin, ClockInput, ClockOutput, ClockController, PinProfile, Cpu,
    InterruptInput, InterruptLine, FmcController, EthernetController,
    ClockProgram, ResetInput, ResetOutput, PowerInput, PowerDomain,
    SupplyInput, VoltageRail, DmaInput, DmaPath, DmaChannel,
    MemoryInput, MemoryBacking, MemoryMaster, SpiChipSelect, TriggerOutput
}
// For every K in the closed table below, the SDK declares a distinct:
// public sealed record GeneratedKData(GeneratedMemberIdentityData Identity);
// The notation K is a generation rule, not a public generic or object type.
```

The existing shape exporter emits these record constructor calls and static **named** fields in the SoC assembly from one pinned metadata/`.def` source; for a Board it emits `GeneratedPackageData` from that Board's pinned metadata. It never imports arbitrary user-authored identity rows. The SDK factory checks package source/version, full-part row and member `Kind`/stable key/row/schema reference against that selected source before constructing its internal descriptor; a mismatched row is a configuration error, not a substitute member. The series facade exposes typed references; PC validation rejects a reference absent on the selected part. This is provenance/normal-flow validation, not a new authentication layer. No friend assembly, reflection access, second authored catalog or numeric fact copy is introduced.

```csharp
namespace Nuttx.PlatformConfig.Packaging;

public static class GeneratedShapeFactory
{
    public static PackageDefinition Package(GeneratedPackageData data);
    public static ChipSelection Chip(GeneratedPartData data);
    // Exactly one public K(GeneratedKData) -> NativeKDescriptor
    // overload exists for every K in the closed table below.
}
public sealed class PackageDefinition { internal PackageDefinition(); }
public sealed class ChipSelection { internal ChipSelection(); }
public sealed class ChipAuthoringContext
{
    internal ChipAuthoringContext();
    public ChipPin Get(NativePinDescriptor member);
    public ClockInput Get(NativeClockInputDescriptor member);
    public ClockOutput Get(NativeClockOutputDescriptor member);
    public ClockController Get(NativeClockControllerDescriptor member);
    public PinElectricalProfile Get(NativePinProfileDescriptor member);
    public CpuTarget Get(NativeCpuDescriptor member);
    public InterruptInput Get(NativeInterruptInputDescriptor member);
    public InterruptLine Get(NativeInterruptLineDescriptor member);
    public Authoring.FmcController Get(NativeFmcControllerDescriptor member);
    public Authoring.EthernetController Get(NativeEthernetControllerDescriptor member);
    public ClockProgram ClockProgram(NativeClockProgramDescriptor member,
        IClockProgramInput input);
}
public sealed class BoardAuthoringContext
{
    internal BoardAuthoringContext();
    public FmcControllerEndpoint FmcEndpoint(FmcBoardConnection declaration,
        string stableName);
    public SdramEndpoint SdramEndpoint(SdramBoardConnection declaration,
        string stableName);
    public RmiiEthernetEndpoint RmiiEndpoint(
        RmiiEthernetBoardConnection declaration, string stableName);
}
public abstract class BoardWiring
{
    protected BoardWiring(BoardAuthoringContext context);
}
```

PlatformDraft's members are ordinary methods in their actual namespace:

```csharp
namespace Nuttx.PlatformConfig;
public sealed class PlatformDraft
{
    internal PlatformDraft();
    public Packaging.ChipAuthoringContext UseChip(ChipSelection exactPartDescriptor);
    public Packaging.BoardAuthoringContext UseBoard(Packaging.PackageDefinition package);
}
```

Public `protected BoardWiring(context)` is a legal base call from the separate Board assembly; it stores/validates the SDK-created Board context and grants no identity construction from raw IDs. SDK context constructors remain internal. Generated factory overloads for other selected professional families/resource references follow the same **typed descriptor argument → exact sealed result** rule; no `Get<T>(id)`, generic object factory or return-type-only overload is used.

The following table is the closed source for the 25 concrete SDK declarations. For **each** row `K`, the SDK declares at SDK build time the distinct `public sealed record GeneratedKData(GeneratedMemberIdentityData Identity)` with its public value constructor and read-only `Identity` property, plus `public static NativeKDescriptor K(GeneratedKData data)` on GeneratedShapeFactory; there is no public generic `GeneratedXData`, `object` payload or string selector. The table gives the exact descriptor/result type where its spelling differs from `K`. The constructor requires `Identity.Kind == NativeMemberKind.K`, its `Part.Package` is the single pinned SoC package, and its `Part.ManufacturerPartNumber`/`DeclaredRow`/`StableMemberKey`/`SchemaSource` must match the selected `.def` and referenced schema. The exporter only instantiates these fixed SDK data types and emits a `GeneratedKData` field for that full part's declared member. SDK-owned descriptor constructors remain internal; all data constructors and factory methods are public for a normal cross-assembly C# call. Public context `Get` consumes that descriptor and returns the result type in the last column; ClockProgram uses its named method plus `IClockProgramInput`. This table does not encode numeric capabilities; it only names existing typed kinds.

| K / `NativeMemberKind` | Generated data → public factory → internal descriptor | Public context result |
|---|---|---|
| Pin | `GeneratedPinData → Pin → NativePinDescriptor` | `Get → ChipPin` |
| ClockInput | `GeneratedClockInputData → ClockInput → NativeClockInputDescriptor` | `Get → ClockInput` |
| ClockOutput | `GeneratedClockOutputData → ClockOutput → NativeClockOutputDescriptor` | `Get → ClockOutput` |
| ClockController | `GeneratedClockControllerData → ClockController → NativeClockControllerDescriptor` | `Get → ClockController` |
| PinProfile | `GeneratedPinProfileData → PinProfile → NativePinProfileDescriptor` | `Get → PinElectricalProfile` |
| Cpu | `GeneratedCpuData → Cpu → NativeCpuDescriptor` | `Get → CpuTarget` |
| InterruptInput | `GeneratedInterruptInputData → InterruptInput → NativeInterruptInputDescriptor` | `Get → InterruptInput` |
| InterruptLine | `GeneratedInterruptLineData → InterruptLine → NativeInterruptLineDescriptor` | `Get → InterruptLine` |
| FmcController | `GeneratedFmcControllerData → FmcController → NativeFmcControllerDescriptor` | `Get → Authoring.FmcController` |
| EthernetController | `GeneratedEthernetControllerData → EthernetController → NativeEthernetControllerDescriptor` | `Get → Authoring.EthernetController` |
| ClockProgram | `GeneratedClockProgramData → ClockProgram → NativeClockProgramDescriptor` | `ClockProgram(member,input) → ClockProgram` |
| ResetInput | `GeneratedResetInputData → ResetInput → NativeResetInputDescriptor` | `Get → ResetInput` |
| ResetOutput | `GeneratedResetOutputData → ResetOutput → NativeResetOutputDescriptor` | `Get → ResetOutput` |
| PowerInput | `GeneratedPowerInputData → PowerInput → NativePowerInputDescriptor` | `Get → PowerInput` |
| PowerDomain | `GeneratedPowerDomainData → PowerDomain → NativePowerDomainDescriptor` | `Get → PowerDomain` |
| SupplyInput | `GeneratedSupplyInputData → SupplyInput → NativeSupplyInputDescriptor` | `Get → SupplyInput` |
| VoltageRail | `GeneratedVoltageRailData → VoltageRail → NativeVoltageRailDescriptor` | `Get → VoltageRail` |
| DmaInput | `GeneratedDmaInputData → DmaInput → NativeDmaInputDescriptor` | `Get → DmaInput` |
| DmaPath | `GeneratedDmaPathData → DmaPath → NativeDmaPathDescriptor` | `Get → DmaPath` |
| DmaChannel | `GeneratedDmaChannelData → DmaChannel → NativeDmaChannelDescriptor` | `Get → DmaChannel` |
| MemoryInput | `GeneratedMemoryInputData → MemoryInput → NativeMemoryInputDescriptor` | `Get → MemoryInput` |
| MemoryBacking | `GeneratedMemoryBackingData → MemoryBacking → NativeMemoryBackingDescriptor` | `Get → MemoryBacking` |
| MemoryMaster | `GeneratedMemoryMasterData → MemoryMaster → NativeMemoryMasterDescriptor` | `Get → MemoryMaster` |
| SpiChipSelect | `GeneratedSpiChipSelectData → SpiChipSelect → NativeSpiChipSelectDescriptor` | `Get → SpiChipSelect` |
| TriggerOutput | `GeneratedTriggerOutputData → TriggerOutput → NativeTriggerOutputDescriptor` | `Get → TriggerOutput` |

`GeneratedPackageData` serves SoC and Board module identity; `GeneratedPartData` is SoC-only and requires that package's non-null HostShapeSource. Thus the entire chain is **one pinned module/.def/schema row → public immutable Generated*Data constructor → public kind-specific GeneratedShapeFactory method → SDK-internal sealed Native*Descriptor constructor → public typed Get/ClockProgram → named full-part C# member**. Result connections still use the existing SDK-owned Connect/Bind methods. Component/Board factories receive the SDK-created Board context; local wrapper constructors remain in their own assembly.

The Host compiler importer reads and pins the single package metadata/shape source. The same exporter generates closed typed `Generated*Data` values and `Native*Descriptor` fields in the SoC assembly, then GeneratedShapeFactory builds SDK-owned sealed descriptors from those inert values. Internal catalog keys may remain in generated metadata/compiler tooling, but no public Board/app path exposes `PackageDefinition.Open(string)`, `Chip(string)` or `Members.X(string)`. Native descriptors retain full package target/version/source, exact part/package membership, professional kind/schema, physical key and owner connection information. `ctx.Get(descriptor)` checks that tuple against the exact part selected by `draft.UseChip`; it creates/caches the SDK reference only for a matching declared member. A descriptor from another part/run or kind is rejected. C# checks resource kinds. The Host checks exact-part membership and legal electrical/route/numeric combinations using package and probe facts. C#/HAL numeric values are not interpreted by the typed factory.

The compiler importer alone receives the canonical module.json path from the existing package publisher and checks the same version/hostShapeSource as ModuleSdk. The SoC generated assembly embeds exact full-part data and exposes its named series references bound to the selected chip; no ordinary Board/app call parses an order code or selects a part by runtime string. `PlatformDraft.UseChip(ChipSelection exactPartDescriptor)` is a public cross-assembly SDK method, but its argument is the SDK-owned typed descriptor produced from that full-part row, not a key. Package availability still differs from the later single hardware selection through UseChip. Board `UseBoard` receives its generated typed PackageDefinition and checks its declared SoC dependency against the selected chip context. Board endpoint factories bind a real typed connection plus the one Board attribute's stable name; they do not create device/resource identities from numeric arguments. Normalization later assigns runtime IDs as before.

### 9.2.1 私有Clock DTO的公开typed投影

External generated options cannot rely on SDK-internal ConfigRecordGuard/record visitor interfaces. For this narrow factory the SDK owns the record writer and copies values during the early declaration:

```csharp
public interface IClockProgramInput
{
    void Write(ClockProgramWriter writer);
}
public sealed class ClockProgramWriter
{
    internal ClockProgramWriter();
    public NativeClockProgramDescriptor Descriptor { get; }
    public void UInt32(NativeUInt32Field field, uint value);
    public void Boolean(NativeBooleanField field, bool value);
    public void UInt32Fact(NativeUInt32Field field, NativeScalarFactDescriptor fact);
    public void Records(NativeRecordListField field, int count,
        Action<int, ClockProgramWriter> writeElement);
}
```

NativeClockProgramDescriptor exposes its exact schema's typed field descriptors through typed accessors (e.g. UInt32Field, BooleanField, RecordListField with generated stable field names); descriptors are SDK-created and not raw SourceFieldKey constructors. The SoC-generated `Stm32h7PrivateClockOptions` implements the **public** IClockProgramInput method by directly reading its own typed properties and writing those exact fields. It needs no SDK-internal member. The SDK invokes Write synchronously in ClockProgram factory, validates descriptor/field/schema ownership, copies/finalizes values and then discards the callback/input reference. Records invokes each typed element writer during that same call; count/field/projection come from the actual private schema. No delegate, `object`, JSON bag or reflection converter is saved in the declaration/MCU program. A typed native-fact reference remains a schema-bound reference, not executable late code. Numeric validation remains post-probe. The writer is only the explicit cross-assembly projection for ClockProgram, not a new user-facing generic hardware DSL.

### 9.2.2 SDK→SoC→Board→产品的合法调用

```csharp
// SoC Host assembly. GeneratedH723ZGT6Shape is emitted from the pinned
// module.json hostShapeSource; its data/fields are not user-written keys.
internal static class GeneratedH723ZGT6Descriptors
{
    internal static readonly ChipSelection Part =
        GeneratedShapeFactory.Chip(GeneratedH723ZGT6Shape.Part);
    internal static readonly NativePinDescriptor PA4 =
        GeneratedShapeFactory.Pin(GeneratedH723ZGT6Shape.PA4);
    internal static readonly NativeFmcControllerDescriptor Fmc1 =
        GeneratedShapeFactory.FmcController(GeneratedH723ZGT6Shape.Fmc1);
    internal static readonly NativeClockProgramDescriptor Pll1SelectedBoot =
        GeneratedShapeFactory.ClockProgram(GeneratedH723ZGT6Shape.Pll1SelectedBoot);
}
public sealed class STM32H723ZGT6Descriptor
{
    public ChipSelection Selection => GeneratedH723ZGT6Descriptors.Part;
    public Stm32H723Zg Create(PlatformDraft draft) =>
        new Stm32H723Zg(draft.UseChip(Selection));
}
public sealed class Stm32H723Zg
{
    internal Stm32H723Zg(ChipAuthoringContext context)
    {
        PA4 = context.Get(GeneratedH723ZGT6Descriptors.PA4);
        Fmc1 = context.Get(GeneratedH723ZGT6Descriptors.Fmc1);
    }
    public ChipPin PA4 { get; }
    public Authoring.FmcController Fmc1 { get; }
}

// SoC factory; options implements the public projection contract above.
public ClockProgram Create(Stm32h7PrivateClockOptions options) =>
    context.ClockProgram(GeneratedH723ZGT6Descriptors.Pll1SelectedBoot, options);

// Board Host assembly. No inheritance from FmcControllerEndpoint.
public sealed class IcsH723FmcEndpoint
{
    private readonly FmcControllerEndpoint controller;
    internal IcsH723FmcEndpoint(BoardAuthoringContext context,
        FmcBoardConnection declaration)
    {
        controller = context.FmcEndpoint(declaration, "board/ics-h723/fmc1");
        Sdram1 = context.SdramEndpoint(declaration.Sdram,
            "board/ics-h723/fmc1/sdram1");
        Pins = declaration.Pins;
    }
    public ClockConnection Clock => controller.Clock;
    public ResetConnection Reset => controller.Reset;
    public PowerConnection Power => controller.Power;
    public FmcSdramPins Pins { get; }
    public SdramEndpoint Sdram1 { get; }
}
```

The quoted stable-name literals in generated Board calls come only from BoardEndpoint/Board child declarations; they are generated copies, not an additional authored map. `FmcBoardConnection.Sdram:SdramBoardConnection` is the SDK-created bound target produced by BindSdram. For multi-target hardware the Board generator uses actual declared target connections, not the fixed name Sdram1 in common framework. IcsH723Board's own internal constructor and generated Run shim are in the **same Board assembly**, so they may legally create the wrapper classes there. The Board assembly's generated static `PackageDefinition` comes from `GeneratedShapeFactory.Package(GeneratedBoardShape.Package)` using its pinned Board metadata; the shim calls public PlatformConfig.Run and passes that typed descriptor to `draft.UseBoard`, then invokes the Board constructor and app Configure exactly once. The application calls that public generated Run and reads public Board members only. Every call crossing an assembly boundary above is public/protected; SDK descriptor/context constructors are called only inside the SDK factories, while local internal constructors are called only in their owning assembly.

This is the sole construction mechanism for the remaining sealed references in §2.2–2.4: the pinned shape exporter emits typed descriptor data into the SoC/Board assemblies, public SDK factories turn it into sealed descriptors, and selected SDK contexts create common sealed references. Existing Connect/Bind methods remain SDK-owned and create result connections. The external packages only compose/project them. Compiler-importer keys are private tooling data; public Board/application code sees the concrete `chip.PA4`, `chip.Fmc1` and other verified named typed members. No derived ChipSelection/ClockProgram/FmcControllerEndpoint appears anywhere in the revised contract.

## 10. FMC Board接线、产品用法与canonical lowering

Board端完整39角色迁移设计示例：address13/data16/bank-address2/byte-mask2/控制6。静态Chip成员只选一次精确STM32H723ZGT6；SoC factory和Board constructor的合法跨程序集路径见§9.2。Mounted SDRAM geometry/timing/commands来自唯一component/part model，产品仅选UseForHeap与唯一Pools profile。下列为设计接口用法，不证明实际PCB、器件时序或生成/板测已通过。

```csharp
// B/host/IcsH723Wiring.cs — reusable PCB definition, not the product callback.
public sealed class IcsH723Wiring : BoardWiring
{
    public static STM32H723ZGT6Descriptor Chip => ST.STM32.STM32H7.STM32H723.STM32H723ZGT6.Chip;
    [BoardEndpoint("board/ics-h723/fmc1")]
    public FmcBoardConnection Fmc { get; }

    public IcsH723Wiring(BoardAuthoringContext context, Stm32H723Zg chip,
        IcsH723Components parts) : base(context)
    {
        chip.Clocks.Pll1.UseProgram(chip.Clocks.Programs.SelectedBoot);
        Fmc = chip.Fmc1.BindSdram(new FmcSdramPins
        {
            Address = new[] { chip.PF0, chip.PF1, chip.PF2, chip.PF3, chip.PF4,
                chip.PF5, chip.PF12, chip.PF13, chip.PF14, chip.PF15,
                chip.PG0, chip.PG1, chip.PG2 },
            Data = new[] { chip.PD14, chip.PD15, chip.PD0, chip.PD1,
                chip.PE7, chip.PE8, chip.PE9, chip.PE10,
                chip.PA4, chip.PA5, chip.PE13, chip.PE14, chip.PE15,
                chip.PD8, chip.PD9, chip.PD10 },
            BankAddress = new[] { chip.PG4, chip.PG5 },
            ByteMask = new[] { chip.PE0, chip.PE1 },
            Clock = chip.PG8, ClockEnable = chip.PC3_C, ChipSelect = chip.PC2_C,
            RowAddressStrobe = chip.PF11, ColumnAddressStrobe = chip.PG15,
            WriteEnable = chip.PC0
        }, parts.Sdram1, chip.Fmc1.Electrical.Sdram);
        Fmc.UseClock(chip.Fmc1.Clock.Connect(chip.Clocks.Pll1Q,
            ClockGoal.Exact(chip.Clocks.Pll1Q), ClockChangePhase.BootOnly));
    }
}
```

PA4/PA5 FMC_D8/D9及PC2_C/PC3_C pad alias须按[H723 port事实](../ports/stm32h7-clock-binding.md)验证；旧NuttX map遗漏不准迫使改成PE11/PE12。SelectedBoot是§2.2定义的NativeStartup program，source输出保持为封闭symbolic引用，数值probe后解析；不能在这里复制硬编码PLL/频率。FMC.UseClock只绑定本gate/mux，不把共享PLL程序重复attach到FMC。完整部件internal-bank与VCI冲突仍须按port记录核实，不能以示例猜定真实值。

#### 10.1 Compiler lowering完整有限fixture（假想目标，不是H723配置）

本fixture只供serializer/materializer对拍，所有数字均为假想已验证SoC/Board/component facts的resolved结果，绝非普通board.cs手工构图教程。选中controller/target引用由normalizer转内部DeviceId；provider节点100、output/CLOCK resource7、PIN_STATE8、POWER9。固定100MHz源无parent/power/private program，只Observe；FMC binding0x1000e/PRIMARY/schema1.0，目标bank1/backing11。compiler为enabled endpoint自动创建唯一clocks/output/resource/claims/default/external_memory引用。

| 已归一字段组 | 完整fixture值 |
|---|---|
| clock goal/output | provider100，source0，power0，enabled1，timeout1,000,000ns，apply_flags0；output7→clock100，desired100,000,000Hz，tolerance0，enabled1 |
| SDRAM timing ns | Trcd20/Trp20/Tras45/Trc65/Txsr70/Tmrd20/Twr20，RefreshMaxInterval7,800；minimum cycles依次2/2/4/6/7/2/2，RefreshSafetyCycles1 |
| target身份与资源 | controller/target为同代具名引用，backing11，kindSDRAM，bank1，clock7/pins8/power9；timing_index0/sequence_index0 |
| geometry | row12/column8/internalBanks4/dataWidth16/rank1/capacity8MiB/base0xC0000000 |
| SDRAM属性 | CAS3/burstLength1/sequential0/writeProgrammed0/readPipe0/readBurst1/powerUp200,000ns/refreshRows4096/mode0x30 |
| 非SDRAM字段 | ECC、NAND page/spare/pagesPerBlock、LCD command/data offsets全部0；AsyncTimings空 |
| sequence | FirstCommand0/CommandCount6；下行完整Commands列表，保持声明顺序 |
| commands | ClockEnable(mask2,count0,mode0,delay200,000ns)；PrechargeAll(2,0,0,0)；AutoRefresh(2,8,0,0)；LoadMode(2,0,0x30,0)；SetRefresh(2,779,0,0)；Delay(2,0,0,20ns) |
| options/外存 | Targets[上述target]、SdramTimings[上述timing]、AsyncTimings[]、Sequences[上述sequence]、Commands[上述6项]；external memory controller同target.controller、region/backing11、clock7、base/length同geometry、bank1、kindSDRAM、enabled1、default_index唯一指此FMC aggregate、provider_binding0x1000e |

ABI/reserved/wire offset/count/root default index由generator填写；CLR布局不能dump为C/DTB。target canonical160B、register_plan208B及所有专业规则仍归FMC。bank1只选mask2，双bank1+2 mask0x6；非DELAY零mask、未知/disabled bank、bank>=32、SDRAM opcode选NOR均拒绝。DELAY mask0仅本sequence全局等待。逻辑mask不直接写STM寄存器。SetRefresh779仅假想actual100MHz、fixed latency0、安全1且counter范围支持时成立；真实SoC caps/实际clock按FMC计划重算，不成为跨芯片/H723默认。C/DTB解析必须得到完全同一canonical对象。

## 11. 新厂商/新家族 SDK 交付与使用验收

厂商在自己的 source schema 给输入 record 分类、枚举、units、binding版本、paired list/count 与字段稳定身份；schema generator同时生成 Host类型、Fields token、目标 manifest、MCU typed decoder声明及 C/DTB映射清单。SoC validator库负责真实芯片组合约束，common不复制该算法。新增厂商不要求重写 ConfigContext 或增加公共 PLL/VCO属性；厂商私有clock输入只属于BSP包内部生成/验证面，普通产品只给neutral goals或选择厂商提供的具名profile，不抄PLL寄存器参数；内部准确C#示例与构造面见 [H7 binding页](../ports/stm32h7-clock-binding.md)。

实施交接必须验证：每个输入源字段出现在生成清单或明确 RUNTIME_ONLY；同名字段单位/宽度正确；generic option身份不匹配拒绝；用本文合法跨程序集factory、完整Board FMC绑定与短产品Enable完成声明，并验证原canonical fixture；字段 Set 的caller错误定位；省略资源/序列悬空拒绝；root default引用、FMC表和C/DTB同源；Host运行成功不替代实际clock/RAM Ready。此处设计示例未执行Host、源码构建或硬件验证。




## 12. 实施文件清单与编译 pass（规范，不是现有工具）

本节路径均相对NuttX根。现有的是本设计目录以及NuttX构建设施；下列Host工程、schema、生成文件和验收文件均为**拟议实施落点**，不得据此报告已有SDK或生成成功。每个生成目录由构建清空后重建，不允许手改generated文件。

| 拟议文件/目录 | 责任及依赖 |
|---|---|
| `tools/PlatformConfigSchema/PlatformConfigSchema.csproj`、`SchemaReader.cs`、`ProjectionGenerator.cs` | 唯一schema reader和双端projection生成器；不引用板库，不执行HAL |
| `tools/PlatformConfigSchema/schema/platform.schema.json`、`families/`、`bindings/` | 将本设计各owner的规范字段落实为机器schema；record/field/binding身份由owner显式声明；不能从名称hash分配 |
| `tools/PlatformConfigSdk/PlatformConfigSdk.csproj`、`ConfigContext.cs`、`PlatformConfig.cs`、`generated/` | net10.0 SDK、图构造及生成DTO；generated输入只取上述schema |
| `tools/platform-config/platform-config.csproj`、`Program.cs`、`GraphValidator.cs`、`IdentityAllocator.cs`、`CanonicalNormalizer.cs`、`CEmitter.cs`、`DtbEmitter.cs`、`GenerationPublisher.cs` | CLI与顺序pass；共享SDK规范模型；一个serializer不从另一serializer产物重建语义 |
| `modules/soc/st/stm32/h7/host/Stm32h7.csproj` | 私有schema、Host SoC validator；准确路径及私有算法见ports页 |
| `tools/ExampleBoard/ExampleBoard.csproj`、`modules/drivers/{w25qxx,nor-block}/` | 前者仅验收fixture，后者分别交付Host项目、同源package catalog和native库构建描述；不是BSP下的芯片特例 |
| `tests/PlatformConfig.Tests/` | pass、身份历史、serializer、命令及失败注入验收；不得把fixture能力当真实板能力 |

BSP能力导出、SoC .def identity/route关系及Board wiring各按core03职责单源输入；generator读取其机器表达后输出目标项目的`generated/Instances.g.cs`、`target-capabilities.json`和C catalog。生成的C注册符号/调用签名从catalog typed adapter声明原样引用。schema本身须声明 source C type、record/field identity、输入/输出方向、宽度、单位、enum/flags、optional、role约束、默认、数组上限与paired-count。缺项报schema错误；禁止根据字段英文名猜指针配对或引用角色。手工C adapter继续使用厂商库既有寄存器定义，schema不复制地址位图。

在§4 early declaration→derived module/native config→probe完成后，pass严格顺序如下；任一error终止后续pass。P3捕获CURRENT基线及token、P8冻结receipt、P9比较/提交均使用同一现有跨进程锁；构建/link期间可释放，不要求持锁穿过编译。P0可在获取lock前执行；不持锁下载或更新依赖。`B1-CATALOG`的TargetAbi probe是SDK/CMake在resolved `.config`及其基础`config.h`就绪后、CLI的数值P0之前执行的**独立只读前置输入**；早期C#声明已经执行并冻结，不让P7在Host工具内调用编译器，也不等待P6胶水/native archive；见§15.1。P0校验probe来源，P5只消费该目标编译器已测的私有布局。

| Pass | 输入 → 输出 | 确定算法 / 失败后的状态 |
|---|---|---|
| P0 Resolve | 命令、固定SDK/包引用及TargetAbi probe → compiled schema/catalog/target | 先核对各包binding身份、schema major及native adapter导出清单，并核probe的target/toolchain/flags/config/module pin与当前子构建一致；重复身份不同内容或缺布局行拒绝。只读输入，失败无output发布 |
| P1 ResolveDeclaration | frozen hardware-declaration + verified target facts → Host图 | 确定性解析typed literal/native fact/fixed-source引用、校验完整owner并展开enabled闭包；不执行Board/product callback、不改变包/芯片选择，缺/冲突事实拒绝且零输出 |
| P2 Validate | frozen图 → validated图 | 必选/enum/单位溢出、role、enabled引用、唯一path、资源冲突、完整预算；依赖边consumer→provider。Kahn拓扑排序以稳定名称UTF8字节序破同优先级，未弹完即环；诊断列出按最小名称起点的环链 |
| P3 Identity | 基线 + validated图 → identityMap与expectedCurrentToken | 在现有发布锁内同点读取实际CURRENT/token（缺失sentinel），显式identity-base另记来源；先验证基线双向唯一、product/target谱系及高水位；保留已有pair/墓碑；新名称按UTF8序分别递增两域高水位；不存在节点置retired。family/role变化同名拒绝；不写回基线 |
| P4 Normalize | graph + identityMap → pointerfree canonical model | 按下段排序，解析所有typed引用，再逐表checked计算offset/count；输入树只遍历一次形成typed规范值，不借C#对象地址；default/private附件由owner规则展开 |
| P5 TargetValidate | canonical model + Host SoC validator + TargetAbi → ready-to-emit model | 模式/路径、Exact/Ceiling、私有时钟组合、按§15.1已知固定C stride/独立数组count作provisional预算；native BSS/data等须本次link map才知extent的已有poolLedger row保留source/countFormula并标unresolved-final-gate，绝不填Count=0或假PASS；实际硬件Ready不能在此填入；unsupported DMA/IRQ/PIO明确拒绝，不选另一mode |
| P6 Emit | 一个model → C、DTB、manifest、source-map、catalog glue、selected native pins/NativeStartup artifact | C只发scalar initializer及offset；DTB按platform02 codec；source-map保存原field身份及归一位置；glue仅调用core03/各family既有typed adapter |
| P7 Equivalence | 两种生成表示 → canonical semantic dumps | 用同schema独立reader比较所有标量、序列、options及引用；C emitter的结构布局清单与生成offsetof断言一致；不同即内部生成错误，禁止提交 |
| P8 Stage | 全部产物 → receipt{absoluteGenerationDir,expectedCurrentToken} | 冻结P3同点捕获token与完整不可变generation；检查必需文件/同代身份、flush全部；Stage成功仅STAGED，I/O失败旧CURRENT不变，不能P8再读新CURRENT为旧身份盖章 |
| P9 Commit | receipt + 同次ELF/map最终静态gate → CURRENT | 重取原锁先比较expected token（首建absent），失配OSCFG_OUTPUT_COMMIT且不rebase；逐项核同代link map/实际native物理池后单文件原子提交，成功才build exit0。提交后cleanup失败只记诊断，不反称回滚 |

P7是工具内部表示一致性检查；它不宣称Host工具在生成期间调用C编译器或证明目标ABI。C编译器的sizeof/offsetof断言和链接属于固件构建独立验收，不能以P7替代。

canonical排序固定：devices按完整u64 device_id；resources按(kind,id)；cpus按id；clocks/outputs按各自id；aliases按UTF8 path；defaults按(device_id,binding_id,role)，同key不重复；resource refs按(device_id,kind,resource_id,role,parameter)；dependencies按consumer完整key再provider完整key；memory intents/placements/external memories按各owner唯一身份，重复唯一身份先报错。用户顺序有语义的FMC命令、ADC channels及专业list保持声明顺序；boot actions按stage再依赖拓扑生成，同层同优先级以provider完整key排序，不重排专业操作内部序列。strings按UTF8字节序去重，offset指字符串起点；option blocks按defaults顺序、每块8对齐，块内list依schema字段顺序深度优先放置。每个offset先对齐、再checked加length；总长越u32/预算立即失败。

## 13. CLI、诊断文件及所有Host方法的验收面

CLI首版只有`build`子命令。外层消费`--source`并启动其file app，其余参数交PlatformConfig.Run或生成Board Run；直接Run不接受`build`或`--source`。两层均拒绝未知参数、重复参数、无值参数，报OSCFG_ARGUMENT、exit5。路径相对启动working directory解析为绝对路径，不相对target文件；#:project仍遵循.NET file app自己的相对源文件语义。

| 参数 | 类型、默认及约束 |
|---|---|
| `--source` | build必需，存在的`.cs`文件；Run不接收 |
| `--target` | 仅构建内部post-probe数值阶段的同代只读target-capabilities输入；普通早期Run不以它构图，不重新调用callback；完整package/config/probe pin必须一致 |
| `--profile` | 必需，只读product-profile.json，内部容量/期限schema及全部字段见§15；与target同产品谱系 |
| `--output` | 必需，OutputRoot；不得指向输入文件或包目录；包含CURRENT及generations |
| `--configuration` | `Debug`或`Release`，默认Release；外层同时用于dotnet执行与记录manifest，不能只写日志 |
| `--identity-base` | 可选，只读既有configuration-manifest.json，优先级按§4.1；显式路径不存在/不相容必须失败，不退回CURRENT |
| `--emit-dtb-array` | 无值开关，默认关；产生§7可选C byte array |
| `--emit-canonical-json` | 无值开关，默认关；产生§7可选诊断dump |
| `--emit-dts` | 无值开关，默认关；产生受控中间DTS，不接受输入DTS |
| `--diagnostics` | 可选JSON文件路径；在OutputRoot generation之外，允许失败时写出本次诊断；不得覆盖任一输入或CURRENT |

wrapper实际启动`dotnet run --configuration <configuration> --file <source> -- <Run参数>`，传递参数数组不拼shell字符串。SDK、包恢复失败为exit5；目标编译/脚本执行失败为exit2；最终图非法exit3；发布失败exit4。锁占用立即OSCFG_OUTPUT_BUSY/exit4，不用无限等待。diagnostics文件I/O失败写stderr，若原先已有错误保持原exit，若编译发布尚未发生则exit4；诊断应在P9前完成，避免成功发布却报失败。stdout在显式Stage成功可输出STAGED receipt供同次CMake使用；build仅P9 Commit成功才输出COMMITTED generation绝对路径，stderr为人读诊断。成功无诊断时JSON仍输出空数组；SourceOrigin不含异常堆栈猜测出的列号。

JSON envelope固定`formatVersion:1, exitCode, diagnostics:[]`；每项恰为§2 ConfigDiagnostic字段的camelCase：code/message/origin/requested/supported/severity，severity字符串`info|warning|error`。数字语义在requested/supported中使用十进制和明确单位；所有来源文件为记录时原路径，fieldPath归一后同时在source-map关联稳定身份。脚本级错误使用origin `{file:<source>,line:0,column:0,fieldPath:"/",expression:""}`；这是程序级diagnostic例外，不允许传给Set显式来源重载。诊断稳定排序为file ordinal、line、column、fieldPath、code；同一字段多错误不抑制，但错误依赖无效父对象时不级联臆造支持范围。

```json
{"formatVersion":1,"exitCode":3,"diagnostics":[{"code":"OSCFG_UNSUPPORTED_RATE","message":"Exact frequency exceeds controller capability","origin":{"file":"board.cs","line":21,"column":0,"fieldPath":"/devices/5/spi/frequency-goal","expression":"FrequencyGoal.ExactHz(1_000_000)"},"requested":"exact 1000000 Hz","supported":"maximum 500000 Hz","severity":"error"}]}
```

下表覆盖本文所有Host公开行为；DTO getter/setter/ctor按schema逐字段生成矩阵，不逐一复写专业ABI。SDK构造操作遇到违约立即产生同一ConfigDiagnostic并抛SDK配置异常，由Run收集为exit3；普通用户脚本异常exit2。**图变更采用先验证后一次挂接**：任何抛出后图与调用前相同。若错误被脚本catch，Run仍保留error并禁止发布。

| 公开面 | 成功后状态 | 必须验收的拒绝与原子性 |
|---|---|---|
| PlatformConfig.Run / generated Board Run | early declaration单次执行，derived config/probe后确定性绑定、final验证、单提交 | native值getter不可用于早期硬件分支；无参/未知参数/异常/跨context/后probe callbacks拒绝，CURRENT不变 |
| CreatePlatform | 建立当前cfg所属根 | 0 product/revision、第二根/跨cfg结果拒绝；一次Run只输出一个根 |
| CreateRecord / CreateOptions | Owner登记，schema默认 | 未注册类、wrong binding、wrong major拒绝；无图节点加入 |
| CreateDevice / CreateResource | 从manifest复制独立待挂接DTO | 伪引用、错误目标库、未知key拒绝；不隐式Add |
| AddDevice / AddResource | 节点加入并记node origin | duplicate、跨Owner、缺parent拒绝；被拒对象不污染索引 |
| Set两重载 / Field | 同schema token读写及来源定位 | stale accessor、wrong T/Owner、显式来源错field拒绝；旧字段值保留 |
| SetTransport | 唯一策略附件 | 重复、方向交叠/缺覆盖、DMA path非法拒绝；UART TX/RX及SD阶段按owner固定，不fallback |
| CreateSpiTarget | target+parent+CS/default原子加入 | CS冲突、控制器未加入、能力/预算不足；无残留ref |
| SpiTarget / SpiTargetBuilder.Reference/FrequencyField/Frequency | 仅取得现有target builder；Frequency等价Set | path须等于已有路径，否则拒绝；不隐式创建/改名；wrong controller role拒绝 |
| AttachDefault / AttachClockPrivate | default ref/附件同图加入 | duplicate key、错误provider、未加入clock、options owner冲突全部撤回 |
| AddClock / AddExternalMemory | 加入目标及其语义数组 | duplicate身份、shared child、extent/关联非法不留半数组 |
| FrequencyGoal.ExactHz / CeilingHz | 构造指定kind及Hz值 | 0值允许构造单位对象但最终按目标字段拒绝；checked转换不能截断 |
| W25Qxx.Add / NorBlockAdapter.Add | 包节点和连接default一次加入 | 包缺native、wrong role、unsupported model/profile、重复StableName拒绝；父节点不改变 |
| generated DTO ctor/property、ConfigMember/Field getter、typed ref getter | schema默认、类型/单位保持 | reserved/identity/offset无可写setter；冻结后setter拒绝；list复制防止调用者后改 |

## 14. 完整身份历史fixture与包构建交付

下面是§5脚本的**设计验收fixture**；其ExampleBoard能力完全由§5定义，不表示真实板。fixture初始无任何baseline，productId为脚本十六进制值，revision=1。五个名字按UTF8排序得到以下完整identityMap投影；这是输出，使用者不填写数字。family/role列使用family及Host typed连接角色表示可读dump；SpiController/SpiTarget不是wire binding role枚举，二者的专业binding role均仍取core02 PRIMARY。正式JSON分别保留familyId、bindingRole及hostRole，禁止将此表文字作为MCU枚举输入。

| StableName | family/role | device_id | descriptor_id | retired |
|---|---|---:|---:|---|
| demo-board/platform | NONE/PROVIDER | 1 | 1 | false |
| demo-board/spi0 | SPI/SpiController | 2 | 2 | false |
| product/storage/disk | BLOCK/PRIMARY | 3 | 3 | false |
| product/storage/flash | MTD/PRIMARY | 4 | 4 | false |
| product/storage/flash-bus | SPI/SpiTarget | 5 | 5 | false |

高水位为(5,5)。本节是固定resolved图的compiler身份历史fixture，所有hardware已在early声明中冻结，不能据此恢复旧ExampleBoard/caps callback。完整设备连接输出为`5→2, 4→5, 3→4`，provider1无额外资源边；路径依次为`/dev/platform0,/dev/spi0,/dev/disk0,/dev/flash0,/dev/spi0/flash-bus`。target5的SPI default保持mode0、8bits、MSB、Exact1000000Hz、setup/hold/inactive100ns；transport default是operation0/BOTH/PIO/path0/allowBounce=false。flash4 model=W25Q32Jv；disk3 profile=FtlRmw，容量由包实例ready报告给出，Host不输出臆造的可用block count。其余未声明表为空；C/DTB完整字节编码按platform02 §12，专业option字段仍由其owner提供。

revision2删除disk、把flash路径改为`/dev/storage0`、独立节点声明顺序颠倒（parent仍先于子节点加入）：map保留5项、disk3 retired=true，其余身份不变，高水位仍5；依赖只剩5→2、4→5。revision3重新加入相同disk并加新名`product/storage/second-bus`：disk恢复3/3，新节点分配6/6，高水位6。新节点仍必须具备另一合法CS，fixture若未扩展ExampleBoard能力则P2拒绝且CURRENT仍revision2；**身份算法演示不授权凭空增加硬件**。构建revision1旧源码使用revision2基线时disk恢复3/3，revision允许倒退；运行切换仍生成新epoch/generation，不回退运行计数。两条分支独立给不同名字分配6时，可切换版本集合拒绝；选一个基线重生另一分支，不手改两份产物。

外接source包首构建顺序固定：包连接schema/typed adapter声明及模块元数据/芯片identity shape → Host options/Add与capability声明合并 → board.cs一次组合并冻结精确芯片与硬件声明 → 唯一resolver按芯片CPU事实解析公共arch、native依赖与兼容工具链 → preconfig安装SoC/Board Kconfig与派生内部ARCH/CHIP及路径 → resolved Kconfig只核计划编入声明catalog和OS软件能力 → P0核对版本/ABI/native声明 → P6生成配置与实例glue → native编译 → 唯一固件链接验证精确typed符号。Host阶段不等待预构建archive，不把计划声明称为已编入证明；链接成功才确认该固件实际具备导出。`W25Qxx.Host.csproj`和`NorBlock.Host.csproj`只依赖SDK及自身schema，NorBlock通过MtdDevice角色连接，不依赖W25Qxx类；两者都不引用ExampleBoard或Stm32h7项目。native archive及adapter符号名称由各包交付清单定义并原样进入生成构建依赖，不在工具中根据型号拼名。固件build只消费Stage receipt给出的同一个不可变generation目录；只有最终Commit后运行/后续产品读取才消费CURRENT，C/DTB选其一作为平台输入，不能重复注册两份；glue与描述来自同代且链接所有选中包。未选择包的archive不要求whole-archive；被glue直接引用的adapter使链接器保留真实依赖。

确定验收包括：P0–P9每个失败点保持旧CURRENT；两个进程只一个publisher；删除/重排/回滚/map耗尽/分支冲突；所有方法上表正反例；C/DTB每字段等价及真实C编译断言；W25经另一合法BSP的SPI target复用而Host/native包无厂商依赖；缺native导出在链接失败；UART方向、SD阶段只执行已配置mode、资源不可得报具名失败。上述均为待实施验收，本文没有执行命令或测试。

容量生成还须执行platform02 §13.1：成功路径与失败retained/fault账一并准入，manifest给出同时保留old/new/report/plan/cookie的峰值明细；不以各池分别可装下证明总体预算可装下。MCU生成头/projection/codec统一输出到构建目录`generated/typed/`，来自tools/PlatformConfigSchema，SDK生成到各项目generated/；不得在include目录再手写一份结构。
### 14.1 manifest/source-map的序列化身份字段

configuration-manifest的identity字段固定：`productId`、`revision`为u64十进制字符串；`deviceHighWater`同为字符串，`descriptorHighWater`为u32 JSON整数；`identityMap`为按StableName UTF8排序的数组，每项含`stableName`字符串、`familyId`u32、`bindingRole`u32、`hostRole`为schema已登记角色名、`deviceId`u64十进制字符串、`descriptorId`u32、`retired`bool。target字段为§2 TargetIdentity的camelCase四项，另在manifest记录`boardRevisionEvidence=unobserved|staticProductionConstraint|readableId`及可空`boardRevisionConstraint`和相应pin/rule来源；`unknown`只代表未观察的板修订，不是任意revision能力通配。schema为`{major,minor}`；provenance按§3选中元组与来源，package引用按包清单精确版本保存。高水位须不小于含retired在内任一已分配ID；显式基线缺上述身份字段不是首版基线，报OSCFG_IDENTITY_CONFLICT。同名节点的familyId/bindingRole/hostRole均属于身份兼容检查，不以C#类型名运行时ToString代替schema角色名。

source-map每项固定保存`stableName,deviceId,descriptorId,bindingId,optionBindingId,sourceNamespaceBindingId,sourceRecordId,sourceFieldId,canonicalFieldPath,origin`；`bindingId`仍是该device primary binding，`optionBindingId`是所属option/projection slice，后面三项构成[platform02 §3.5](../platform/02-device-tree-dynamic-config.md)的完整SourceFieldKey；非device根字段的前三项分别为null，不能填0伪造设备身份。origin使用§2结构，canonicalFieldPath必须可在该代canonical dump解析；同包同local record ID、shared namespace0及跨family transport展开都须可逆。defaults位置变化更新canonicalFieldPath，但上述身份不变化。C与DTB从同一已解析投影表定位，不为不同serializer手写另一套来源规则。configuration-manifest还保存已pincompiled interface模板及初代descriptor镜像；后者只供初代对拍，**不是**后续静态candidate的descriptor白名单，候选每epoch索引由[core02 §9.1](../core/02-device-namespace.md)从模板及当代identity/defaults生成。

capability-reference记录选定target的完整identity/provenance、`siliconPlatformId`非零u32、BoardRevision的unknown/staticProductionConstraint/readableId证据与pin规则、已用具名实例/包binding版本，以及从BootOnly内部RAM与linker MEMORY交集派生的gross `InternalCriticalBytes`（含物理window来源）；target-capabilities使用同一catalog字段，不从board.cs另取值。实际频率/Ready不进入该静态证据。所有JSON UTF8无BOM、LF换行；对象字段采用本节声明顺序，数组按本页规范排序，JSON格式稳定仅为可审阅与复现，不赋予hash/security语义。字段布局的物理表放置顺序固定按platform02 root span声明顺序，空表offset/count均0；由每表规范排序决定其内部顺序。

SPI target连接唯一schema见[drivers/spi §9](../drivers/spi.md)：CreateSpiTarget内部把SpiChipSelectRef解析成其所属controller完整device引用与compiled CS catalog的稳定selector，生成该专业connection default；用户不填写selector整数。catalog同源声明hardware slot或GPIO CS及pin资源/active level，CreateDevice选择预声明target同样复制此连接模板。最终全图与Load都核对controller/selector和资源闭包；它不以path或实例注册次序选片选。backend plan消费已验证chip_select_id的专业契约仍由SPI页拥有，本工具不重复ABI。
## 15. 产品内部容量profile（I-01 / HC-01唯一输入owner）

产品内部容量输入固定为`product-profile.json`，通过新增必填CLI `--profile <path>`读取（wrapper及PlatformConfig/Board Run均接受，相对working directory解析，只读；缺失exit5/OSCFG_ARGUMENT）。这是资源容量/内部期限编译输入，不是第二硬件拓扑源，不增加ResourceBudgets或MCU公共wire ABI；Board wiring与产品board.cs组合成唯一C#硬件声明源。机器schema拟落`tools/PlatformConfigSchema/schema/product-profile.schema.json`，唯一reader和生成器沿§12；产品文件与board.cs同产品版本管理。P0读schema1，P2核对实例数量/启用功能，P5核对checked峰值及目标预算，P6从**同一份规范profile**生成`generated/typed/product_profile.h`、`product_profile.c`及同代manifest.capacity字段；固件不得在Kconfig或源文件再填R/K等另一套值。Kconfig人工输入只决定OS软件能力并核对芯片派生的架构/硬件能力；真实hardware/backend源由C#声明派生，静态内存上限由selected facts核，不能覆盖产品容量或独立选择硬件。

JSON字段大小写固定为下表PascalCase，`SchemaVersion=1`。除`Pools[0].PoolBytes`为u64 JSON整数0..UINT64_MAX（Host ulong），其余count/bytes字段为u32整数0..UINT32_MAX；PoolBytes按selected target SIZE_MAX及P5预算核，无全局u32上限，所有Ns为u64十进制字符串；禁止负数、浮点、缺字段、未知字段。每个对象的人工输入字段依§15.4必填；表中derived_alias只在规范化记录出现；数组必须存在，空数组表示无该类实例。count/bytes的零表示无容量/禁用，不是无限；Ns零值按下表逐字段约束，AttachDelayNs=0表示无需附加等待；实际启用功能所依赖count/bytes须>=1，额外的未使用容量允许但仍计入峰值。所有count还须<=目标compiled profile limit；byte乘加在Host checked u64中完成后与SIZE_MAX、各C字段宽度和目标RAM预算比较，任一溢出拒绝OSCFG_BUDGET。不把溢出后饱和值当成功容量。

本PC批另有唯一**显式必填**Host-only `Catalog.CompiledModules:u32`，是`drivers/typed/core/diagnostics.c`的`g_modules[OS_CFG_COMPILED_MODULES]`物理slot quota，不是已注册模块数或ModuleId上界。demo `tests/platform_config/w25_demo/board/host/typed-demo.profile.json`与ICS `modules/boards/ics/ics-stm32h723zg/host/typed-base.profile.json`在同批由各自产品容量作者显式选择`"Catalog":{"CompiledModules":8}`；8非R5 test-only header继承值、默认fallback、五个bootstrap行/selected包数/四个ROM模板的推导值。ICS只迁输入，不因此宣称完整Stage通过。更大合法quota可保留未来slot，但仍受u32、checked `count×target stride`、内部critical预算及最终目标C约束；满后原注册返回`OS_NO_MEMORY`，不自动扩容。

| JSON对象与完整字段 | 约束、单位、MCU消费者与生成关系 |
|---|---|
| `Catalog`: `CompiledModules` | 显式必填单u32；P0与同代TargetAbi `CoreBootstrapModuleCount`实际C probe最低值核`quota>=min`，缺/非法/过小报OSCFG_BUDGET且旧CURRENT不变；P5唯一`core.compiled_modules`物理pool、P6唯一`OS_CFG_COMPILED_MODULES`宏及manifest同值。它不进FamilyCapacities/InputDefaults/wire SourceKey，也不走通用`ScalarSections`循环生成错误`OS_CFG_CATALOG_COMPILED_MODULES`。 |
| `Core`: `StaticDevices, DynamicDevices, PublishedPaths, Sessions, SessionsPerDevice, SessionsPerProcess, Views, BindingRefs, NamespaceCursors, EntriesPerCursor, InterfacesPerCursor, OwnerWaiters` | counts；静态数>=图中节点数，动态数覆盖USB动态节点；PublishedPaths=P为**每发布frame** device path加alias及动态child的最大数，P2核候选实际数≤P；SessionsPerDevice/Process<=Sessions；Views/BindingRefs是独立管理引用槽；cursor占`C*(cursor + E*entry + I*interface)`，I为每cursor接口总量，不是每entry数量；core02 registry/session/query/enum/owner等待池 |
| `Core`: `Requests, Subscriptions, ReliableRecipientsPerRequest, ReliableDeliveries, LossyEvents, ControlGuards, DispatchEventsPerRound, DispatchTimeNs, DispatcherStackBytes, DispatcherPriority, EngineStackBytes, EnginePriority, EngineStepsPerRound, EngineTimeNs, AllowedPriorityMax` | R/S/K/D/Q/G；D显式容量，保证任意R×K并存须D>=R*K，否则manifest标`allRecipientsGuaranteed:false`并按实际池准入；K>=1才能接纳completion；两轮次count>=1、两个TimeNs非零有限；两栈字节非零且满足选中目标的产品最小栈floor/对齐；实际.su/map/栈高水位留集中目标验证，两个线程priority在目标SCHED_PRIORITY_MIN..MAX并按持续负载证明不饥饿；AllowedPriorityMax仍仅为请求业务等级0..3，不能换算成NuttX线程priority；core05池及专用共享dispatcher/engine |
| `Resources`: `Nodes, Edges, Leases, Groups, ClaimsPerGroup, FaultRecords, Waiters` | core06 counts；Nodes=N是active、retained和staged全部frame并存的不同resource身份全局上限，stage在准入前核live identity union<=N；每frame node views<=N且F帧物理view槽为F*N。Edges=E是每frame edge-view上限，F帧为F*E；无GraphNodeViewsPerFrame/GraphEdgeViewsPerFrame第二可写数。每个group及fault均预留ClaimsPerGroup条lease/undo/retained账；FaultRecords>=Groups保证每个已接纳group失败可接管，Leases覆盖承诺同时claims；祖先闭包大于ClaimsPerGroup拒绝准入；waiters是资源排队槽 |
| `Services`: `Registrations, ConsumerRefs, CookieBytesPerService, Transitions, DiagnosticRecords` | core04注册/consumer深复制；Transitions首版必须1（含无外token cleanup）；cookie总字节=Registrations*CookieBytesPerService，不能仅计指针；DiagnosticRecords覆盖启用device/retired记录承诺，满不无限分配 |
| `Storage`: `Mounts, FsBytesPerMount` | core04唯一STORAGE manager及fs_typed_storage消费者；两个必填u32。Mounts=0要求FsBytesPerMount=0并禁用typed mount；启用Mounts>=1，覆盖BINDING/MOUNTED/UNBOUND_CLEANUP/FAULT全部占用槽，FsBytesPerMount>=启用FS实际每mount私有对象与cache最坏总和（含NXFFS单实例，不能只计指针）。每槽内嵌block inode/cleanup状态按compiled stride计算，不另填stride。Services.Registrations>=1且ConsumerRefs覆盖启动全部可挂Block/MTD；Services.CookieBytesPerService>=storage_cookie_header + Mounts*pin_record_stride（checked对齐），pins使用该cookie已有字节预算，不重复计。Core.Sessions/Views及设备配额须覆盖同时挂载的owned父引用；新增槽不生成第二Request池 |
| `Platform`: `SnapshotCount, SnapshotBytes, ParserBytes, Reports, ReportBytes, PublicationFrames, PreparedPlans, PlanBytes, SwitchTokens, InternalWorkspaceBytes, CpuCount, ClockSteps` | PublicationFrames=F包括active、stage、pinned retired的独占带epoch frame/map/path/state/graph/view槽；启用switch F>=2、Reports>=F、SnapshotCount>=2、SwitchTokens>=1。snapshot/report/plan byte字段各含其owned allocation/header/附件/索引/padding；不同canonical payload仍分别占SnapshotCount，report slot随owning frame退休到最后引用，不能因view共享省略。实际对象超上限拒绝；core02/03/platform01/02同存峰值相加；CpuCount>=实际核，ClockSteps>=所选最大steps |
| `DeviceManagementTimeoutNs` | 非0、有限，且不等UINT64_MAX；Ethernet/netdev等行政入口用checked(now+值)，超出deadline表示范围拒绝该次操作，不换成无限；不新增Ethernet wire字段 |
| `Devices[]`: `StableName, Sessions, Requests, RxEvents, ResultBytesPerRequest, DescriptorBytesPerRequest, CopyTxBytes` | StableName必须当前图存在且唯一，count/bytes为该实例子配额；Requests总和含内部转发/管理预留<=Core.Requests，Sessions同理；专业descriptor/result stride不足owner生成实际大小拒绝；CopyTxBytes固定byte池；family私有队列、结果、描述由此生成，不另扣第二个Request对象 |
| `Consoles[]`: `StableName, QueueCount, PacketBytes, PacketLeases, ReadDescriptions, WriteDescriptions, ShellWorkers, ShellCommands, ShellArgv, ShellLineBytes, PollWaiters, ShellInstances, ShellWorkerStackBytes, ShellWorkerPriority` | services01；StableName对应selected/enabled UART完整DeviceId；同UART唯一行，不建虚拟Console。ShellWorkers=0/1，只限同时Running；ShellInstances限Created至Release存活数。队列、lease、FD、poll、Shell instance/command、运行worker scratch/stack/kernel各由§15.4–15.5唯一池计；未启用Shell的相关字段为0；worker栈在内部RAM早期预建且Start复用。 |
| `UsbHosts[]`: `StableName, Devices, Interfaces, Endpoints, DescriptorBytes, DescriptorBytesPerDevice, QueuePerEndpoint, Requests, IsoRequests, IsoPacketsPerRequest, Ports, EnumerationTimeoutNs, AttachDelayNs, PeriodicBudgetNs` | USB Host owner N/I/E/B/Bd/Qe/Q/Qiso/P；E>=Ports（枚举EP0），B>=Bd>=标准device header18，Q>=1留枚举request，Qiso<=Q-1；每port descriptor头和EP0明确在上述E/B及预留request中计，不借class配额；iso结果=Qiso*P*owner result stride；时间非0有限，AttachDelay可0；PeriodicBudget按controller周期能力验证，非百分比猜测 |
| `UsbDevices[]`: `StableName, DescriptorBytes, Endpoints, Requests, QueuePerEndpoint, ControlTokens, SetupReports` | USB device owner B/E/Q/Qe/C/S；E>=1/Q>=1留EP0，数据最多Q-1；C/S启用class setup时>=1且S>=C以承诺每个token可靠报告；descriptor/result及payload pool分开计，计入对应Core request/delivery配额 |
| `Cameras[]`: `StableName, Frames, MaxStrideBytes, MaxHeight, HardwareCaptures, Consumers, CaptureRequests` | F/S/H/D/W/Q；F>=D>=1，W>=Q、Q<=对应Device.Requests；payload=F*align_up(S*H,平台规定alignment)，ready FIFO F，consumer FIFO W；stride/height还须覆盖所选mode；应用已lease帧仍计F |
| `Adcs[]`: `StableName, BatchRequests, BatchFrames, PeriodFrames, Periods, Channels, NativeStorageBytes, CaptureRawStrideBytes, RawAlignment, NormalizeRequired, PublicCodeBuffers` | ADC owner raw-layout容量：normalize标志0/1，alignment为非0的2次幂；channels/storage/stride均正且覆盖mode；BatchRequests=0则BatchFrames=0禁用finite，Periods=0则PeriodFrames=0禁用stream，至少启用一种；启用项frames为正，BatchRequests<=对应Device.Requests；CaptureRawStrideBytes>=raw布局返回stride，native宽度取owner能力。每个batch/period分别算capture=align_up(frames*CaptureRawStrideBytes,RawAlignment)、canonical=align_up(frames*Channels*NativeStorageBytes,RawAlignment)、public=frames*Channels*4。normalize=1时capture/canonical不重叠且两区相加；normalize=0只有owner确认标准布局同址可alias时取一块，不仅凭0标志假定。batch私有池乘BatchRequests、period私有池乘Periods，两种承诺同时启用则相加；public池以max(BatchFrames,PeriodFrames)*Channels*4为每槽上界乘PublicCodeBuffers，count覆盖同时承诺的public delivery；framework预留/prepare/cache，backend不分配；runtime raw需求超过Host上限配置阶段拒绝 |
| `Pools[]` | 平台内存服务选中时恰一项`{PoolBytes,MaxMappings,PoolClasses[]{BlockBytes,BlockCount,PlacementBackingId,PermittedPathIds}}`，未编入时空数组；只有这些数是产品内存池输入，report七表max与hook ID/数量由所选typed拓扑及有限目标catalog派生。`Platform.Reports`单独决定report保留数；详[platform01 §8/§10.3](../platform/01-memory-master-dma.md)。无`MaxHooks`、第二graph view quota或手填FMC数。 |
| `FamilyCapacities[]` | 严格具名variant：用户只给StableName、SelectorBindingId及该family对象，例如`SpiTarget:{MaxSegments,MaxWordsPerSegment}`；Host从已pin机器catalog唯一解析完整SourceKey，拒绝缺失、歧义或额外字段，不要求用户手填SourceKey/SourceRecordId。规范化项与manifest.fieldMap保存完整SourceKey/SourceFieldKey；详§15.3–15.4。 |

原TargetAbi registry增加SDK core `CONSTANT id=8/CoreBootstrapModuleCount`，由原probe编译既有TYPE `id=65632` owner头`diagnostics_layout.h`中的`OS_TYPED_BOOTSTRAP_MODULE_COUNT`取得，原`target-abi-v1.json`和`targetabi/produce.py`把core固定常量集从1..7同步扩至1..8，包native scalar `0x1000..0xffff`不受占用。`TargetAbiCatalogReader.Read`沿现有registry/layout/编译器/config/header provenance核该行；`ConfigPreflight.Read`在TargetAbi读完后读取同一必填Catalog标量，缺/重复/过小在P0报OSCFG_BUDGET，不在Host手写最低数5，返回只读`ConfigPreflightResult.CatalogCompiledModules`。`CanonicalPlatformCompiler`只把此已核uint传原唯一`ProductProfileCompiler.Compile`；其`Compiled.CompiledModules`从同一值在P6**恰一次**调用`Macro(header,"CompiledModules",value)`生成`OS_CFG_COMPILED_MODULES`，并在P5前把`fields["OS_CFG_COMPILED_MODULES"]`设为同值供现有countFormula evaluator。原TargetAbi POOL `id=196725/core.compiled_modules`的`profileFieldPath=Catalog.CompiledModules`/`countFormula=OS_CFG_COMPILED_MODULES`保留；P5用同代`struct typed_compiled_module`的真实stride/alignment计quota×stride和internal-critical峰值，不能按当前五行缩小物理数组。`ManifestWriter.Emit`从同一Compiled/poolLedger写`capacity.fieldMap`的Host-only行：`profilePath=Catalog.CompiledModules,sourceFieldKey=null,emissionConstant=OS_CFG_COMPILED_MODULES,owningPoolIds=[core.compiled_modules]`，并使count/physicalBytes/chargedBytes与header一致。`ProfileCapacityGenerator`/`productProfileCoreFields`不为此造family record、第二宏或手填计数表；P6仍只由原`generated/typed/product_profile.{h,c}`输出。

Devices/Consoles/USB/Camera的同名容量只有一个可写来源：profile别名或已选compiled事实按§15.4归一，不接受相互矛盾的二次输入。每个专业容量字段进入manifest的`capacity.fieldMap`时必须记录完整`SourceFieldKey=(SourceKey,FieldId)`、profilePath、生成常量和唯一owning pool；package record用自己的namespace bindingId，不能靠裸recordId区分。缺映射/receiver/公式的选中能力在P5失败。

Console装配在运行时按[services01 §3](../services/01-console-shell.md)以同一publication frame核UART Session Open/Device Ready/完整DeviceId+epoch+generation并pin，查该frame的Console容量；Host的StableName→DeviceId表只是构建投影，不能由旧Session单独凭DeviceId查询新代容量。Console Open要求UART冻结RX模式DELIMITED_PACKET、`1<=packet_queue_count<=QueueCount`及`packet_bytes==冻结rx_profile.max_packet_bytes<=PacketBytes`。同UART仅一个active/Closing Console，第二个拒绝；不同UART互不阻塞。成功才移交唯一Owned UART引用；失败不消耗。这里没有新公开ABI、wire/root字段，也不加入未批准的专业容量V2新字段。

`ResourceBudgets`只有gross `InternalCriticalBytes`物理上限；产品`Core.StaticDevices+DynamicDevices/Requests/Sessions/Resources`等由各自已选compiled模板实际存在的最大值（若有）、C字段/固定数组可表示范围与P5唯一物理ledger约束，不再与BSP自报Devices/Resources/Sessions/Requests四个软件上限比。canonicalBytes核自身`Platform.SnapshotBytes`/parser owned额度与u32 wire offset；reportRecords核所选七表envelope和索引宽度，不造`ConfigBytes/ReportRecords` target hardcap。P5按旧live+新required+stage及fixed BSS、worker/emergency栈、early KMM/padding/工作区逐唯一poolId汇总，和P0**gross** IC ceiling比较：固定项不先从ceiling扣一次再于ledger重复收费。ROM/外RAM各自独立布局，BootOnly未Ready外RAM不能垫IC；final map按真实物理window/section核，P0不等该map。

SDMMC卡与BLOCK动态pair每次占`Core.DynamicDevices`两slot、两条完整ID/descriptor（bit63动态Device域）、两条published path及实际alias额度；`Core.PublishedPaths`是**每frame**静态+现役动态最大路径数。dynamic interface index/entry、BindingRefs、NamespaceCursors/InterfacesPerCursor、Platform.PublicationFrames/Reports/SnapshotCount及retired old+new引用同时准入，F仍须满足原`F>=R+2`。card metadata 0/0/0来自selected SD factory，静态provider 0/0/0来自selected target export，均无专业typed接口但仍有Core基本Session/identity/Close容量；不能以零接口省掉node/path/metadata context。一个node的per-insertion context随所有引用该node的frame/Session/Request最后drain后**一次**retire，Busy留原frame reaper，不按frame重复收费或析构。未影响Session能否跨epoch承接新操作须逐旧pinned frame与新active行/依赖/transport/report核兼容，并为新Request/claim用当前execution epoch；不把旧Session/Request重写到新代。BootOnly空stage和SAFE_INTERNAL临时actual由既有`Reports>=PublicationFrames>=2`槽支付；同stage最终report attach前不把空slot算Ready，BootOnly未启动行只REGISTERED/INITIALIZING。

publication私有池公式由所选目标C `sizeof/alignment` catalog给出：`D=Core.StaticDevices+Core.DynamicDevices`、`P=Core.PublishedPaths`、`N=Resources.Nodes`、`E=Resources.Edges`，每frame上界为逐项checked对齐的`frame_header + D*(device_map+device_state) + P*path + N*graph_node_view + E*graph_edge_view + snapshot_view + stage字段/指针数组`；每frame至多N node views/E edge views，F帧物理预留F*N/F*E；跨frame稳定resource identity仅按live union最多N个独立实体另列且不可把F*N误作stable entities。每项stride/placement在`manifest.capacity.poolLedger`单列，`F*frame_stride`并入`InternalCriticalBytes`，不可藏在`SnapshotBytes`或重复计stable Device/Resource实体。ReportAcquire用现有report slot ref，DescriptorAcquire、cursor、lease分别用BindingRefs/NamespaceCursors/Resources账；没有第二套pin池。若R个retired frame仍被pin，下一次发布须有`F>=R+2`与相应free report/snapshot payload/组件槽；不足Busy/NoMemory，不覆盖或借外RAM。SoC固定emergency栈及实际落内部RAM的BSS/data/向量/诊断区按唯一物理site计入IC峰值；ROM代码/常量及ROM向量按自己的window与最终map单独核，不计入IC。板脚本和profile均不能减掉已选固定site。BootOnly与Ready分别一帧一报告，同一个core02 publisher提交。

`Core.DispatcherStackBytes`/`EngineStackBytes`各生成一块内部对齐caller栈；P5把两栈、NuttX线程TCB/group/env/文件关联、等待原语及已有pool同时计入内部峰值，P6在`product_profile.h/.c`及`manifest.capacity`记录每项owner/count/placement。`kthread_create_with_stack`只接收caller栈，额外对象仍由NuttX `kmm`分配；在core06 §11.1所定外RAM加入KMM/UMM之前建两线程并核实际内存地址/kmm高水位，超预算不发布Session Ready。Kconfig仅决定是否编译线程机制/目标上限，不写第二份产品栈/优先级容量。`Core.EngineStepsPerRound`/`EngineTimeNs`和既有dispatch预算只在动作边界让出，不能把TimeNs当成可抢占callback/backend的deadline。

FMC产品实际controller/target/timing/command数量由同一canonical FMC option aggregate的`targets.count`、`sdram_timings.count`、`async_timings.count`、`commands.count`及选中controller图导出，并与FMC owner的compiled hard caps核对；不新增第二份手填FMC计数。每个controller同时所需`target_count*sizeof(os_fmc_register_plan)`、共享归并scratch、命令游标与持久bank快照计入`Platform.InternalWorkspaceBytes`/专业family容量及`InternalCriticalBytes`，启动时内部工作区不足拒绝，不以外RAM未Ready前的heap兜底。

### 15.1 精确字节账与无重复峰值

generator使用所选target ABI的**私有实现layout catalog**（由同源C类型生成的sizeof/alignment事实；目标C编译static_assert校验），不可拿.NET对象大小计算MCU RAM。每个allocation有唯一pool ID、count、stride、alignment、payload bytes及placement；先分别checked align_up，再按同时存活关系相加。core Request对象只计一次；family result/descriptor扩展另计，USB/Capture预留只是Core.Requests的子配额，不再加第二R。retired对象尚有引用占同池，不允许从峰值删除。

`B1-CATALOG`首版统一选择**固定shape私有C对象+独立容量数组**：任何参加P5的`sizeof/offsetof`类型不得含`OS_CFG_*`决定长度的内嵌数组；产品profile仅决定另一个固定stride数组的元素数或独立byte span。SDK在Host P0前，用B0 pin的目标C compiler、resolved `.config`生成的既有基础`config.h`及各owner真实C私有头编译只读layout probe `.o`，无需运行目标程序、链接native archive或读P6生成头。probe专用`.nuttx_layout`段存版本化定宽数值行：endianness sentinel、pointerBits、u64Align、类型/字段numeric ID与`sizeof/_Alignof/offsetof/field sizeof`、每pool stride/align/placement；同代只读provenance sidecar记录TargetIdentity、模块TARGET/VERSION/规范来源、ABI/schema版本、目标compiler路径/版本/triple、实际ABI flags、config identity和numeric ID→C type/field名称。用pin工具链objcopy抽段，Host验证段/sidecar字段ID双射与本次选包/flags一致。布局缺项、工具链不能抽取、私有类型仍依P6容量头决定shape或与最终native编译`static_assert`不符，一律失败且不发布CURRENT；不以.NET对象大小、H723手填常量或其它板旧probe补足。P6 manifest记录同代layout ID及pool rows，native最终编译核`sizeof/_Alignof/offsetof`，链接map核真实物理容量。

每个已启用allocation site必须向TargetAbi交一条`{poolId,CType,ownerHeader,placement,profileFieldPath,countFormula,byteFormula}`；`s(T)=align_up(sizeof_target(T),alignof_target(T))`，byte span按1B单位checked。下表`E`是当前私有C已有类型，需把其定义迁到所列owner私有头供probe；`N`是首版必须实现的固定shape类型，没交真实头/row的owner不能启用。表列真实来源或明确待建头，不声称这些头已存在；每行占用在`manifest.capacity.poolLedger`有唯一poolId，snapshot/ReportBytes等已包含的owned部分不能重复加。

| owner固定C类型与目标私有头（现有C出处） | probe pool row；profile来源→唯一字节公式 |
|---|---|
| E `typed_registry_node/os_device_binding_ref/typed_gate_blocker`→`core/registry_layout.h`（device_registry.c）；E `os_unknown/os_interface_ref`→`core/session_layout.h`（device_session.c） | `core.registry.dynamic_nodes/core.binding_ref/core.blocker/core.session/core.view`；`DynamicDevices*s(node)+BindingRefs*(s(ref)+s(blocker))+Sessions*s(session)+Views*s(view)`；node只由Core.DynamicDevices计数，不保留registry.node别名；静态descriptor/epoch槽按各自物理site另计 |
| N `NamespaceCursor/NamespaceEntry/os_device_interface_info/OwnerWaitSlot`→`core/namespace_layout.h,config_owner_layout.h`及公开device.h | `core.cursor/entry/interface/owner_wait`；`NamespaceCursors*(s(cursor)+EntriesPerCursor*s(entry)+InterfacesPerCursor*s(interface))+OwnerWaiters*s(waiter)`；interface数是每cursor上限，非每entry |
| E `os_request/os_subscription/typed_subscription_event/os_control_call_guard`→`core/request_layout.h,control_guard_layout.h`（request.c/control_guard.c）；N `ReliableDeliverySlot`及pointer slot | `core.request/subscription/lossy_event/guard/receiver_ptr/delivery`；`Requests*s(request)+Subscriptions*s(subscription)+LossyEvents*s(event)+ControlGuards*s(guard)+Requests*ReliableRecipientsPerRequest*s(pointer)+ReliableDeliveries*s(delivery)`；两线程栈及NuttX额外对象单列internal rows |
| E `graph_node/graph_edge/os_resource_node_spec/os_resource_edge_spec`→`platform/resource_layout.h`（resource_graph.c/startup.c） | `res.entity`按跨active/retained/staged的不同身份全局最多N个稳定实体；每frame node/edge view各N/E，F帧物理槽分别F*N/F*E，另有真实并存的candidate/boot专用数组才另列。实体与view为不同物理owner，不按F*N重复收稳定实体；stage union>N返回NoMemory。 |
| E `os_resource_group/fault_record/os_resource_lease/ledger_entry`、N `ResourceWaitSlot`→`platform/resource_layout.h` | `res.group/fault/lease/group_ledger/fault_ledger/waiter`；`Groups*s(group)+FaultRecords*s(fault)+Leases*s(lease)+(Groups+FaultRecords)*ClaimsPerGroup*s(ledger)+Waiters*s(waiter)`；候选图排序`Resources.Nodes*(s(u16)+s(bool))`另列 |
| N `ServiceRecord/ConsumerRef/ServiceTransition/ServiceDiagnostic/storage_manager/fs_typed_storage`→`core/service_layout.h,services/storage_layout.h` | `svc.*/storage.*`；各`Registrations/ConsumerRefs/Transitions/DiagnosticRecords/Mounts*s(type)`，另`Registrations*CookieBytesPerService+Mounts*FsBytesPerMount`；cookie pin与已有Service池不重算 |
| E `os_platform_snapshot/alias_owner_index`→`config/snapshot_layout.h`（config_snapshot.c） | `plat.snapshot/header_alias/arena`；`SnapshotCount*s(snapshot)+Σ每代(aliasCount*s(index)+实际owned canonical/typed/list bytes)`，每代owned≤SnapshotBytes；PIN pair的ACTIVE/可选SLEEP descriptor及各自深复制pin数组属于同一snapshot-owned typed slice，按实际并存计，缺SLEEP不建view/数组且注册不永久pin初代；新接口epoch index/entry另见[core02 §9.1](../core/02-device-namespace.md)，计入每份SnapshotBytes |
| N `os_epoch_descriptor_interfaces/os_epoch_interface_entry`→`core/registry_epoch.h`（core02 §9.1） | `core.static_interface_index/entry`每候选`#enabledStaticDevices*s(index)+Σtemplate.count*s(entry)`，含在该份SnapshotBytes；`core.dynamic_interface_index/entry`独立内池`Core.DynamicDevices*s(index)+Core.DynamicDevices*max(selectedDynamicTemplate.count)*s(entry)`，不得借静态候选槽 |
| E `os_platform_report`及memory01七张公开record→`platform/report_layout.h`、公开memory.h（memory_report.c） | `plat.report/region/master/view/edge/cpu/reservation/path`；`Platform.Reports*(s(report)+Σ每张表count_i*s(record_i))`，每份≤ReportBytes；各count_i来自已选typed拓扑及显式有限runtime envelope，不由Pools手填 |
| E `pool_set/os_dma_buffer/os_typed_physical_block_owner`→`platform/dma_pool_layout.h`（dma_pool.c） | `memory.pool_set/block/physical_owner`；`Platform.Reports*s(pool_set)+Platform.Reports*(checked Σ selected Pools[].PoolClasses[].BlockCount)*s(os_dma_buffer)+(checked ΣBlockCount)*s(physical_owner)`；每物理块只有一个global owner，另加platform01 payload/boundary/reservation损耗 |
| E `os_typed_config_image`、N `PreparedPlan/SwitchToken`→`config/internal.h,platform/transition_layout.h`；u8 critical workspace | `plat.parser/plan/token/workspace`；`ParserBytes+PreparedPlans*PlanBytes+SwitchTokens*s(token)+InternalWorkspaceBytes`；ParserBytes/PlanBytes已经含各自owned header/array，不另加一次 |
| 每个已启用Device/family/Console/USB/Camera/ADC私有池→该owner的`*_layout.h` | `family.<owner>.<pool>`；各`Devices[]/FamilyCapacities[]/Consoles[]/UsbHosts[]/UsbDevices[]/Cameras[]/Adcs[]`的专业source field→固定C type/stride及payload公式必须逐row交付；Core Request/Session若已计标同poolId引用，不重复收费。缺完整row或公式该能力不得进入compiled catalog |

`plat.snapshot`、`plat.report`、`plat.parser/plan`及静态interface rows是对应`SnapshotBytes/ReportBytes/ParserBytes/PlanBytes`上限的**明细分解**，总峰值仍按下段的count×上限只计一次；动态interface独立池、resource、service及DMA metadata则单独相加。allocation账必须能从物理C数组/arena回溯至恰一poolId，不因同时列明细和总上限而双计。

现有C中必须在本批拆分的shape清单：`request.c:os_request.receivers[OS_CFG_CORE_RELIABLE_RECIPIENTS_PER_REQUEST]`改Request header持独立`Requests*ReliableRecipientsPerRequest`槽的起点/实际count；`resource_graph.c:os_resource_group.entries[OS_CFG_RESOURCES_NODES]`与fault内嵌group改固定header及group/fault各自`ClaimsPerGroup` ledger，entry保存原graph `node_index`以保持lookup/undo语义；`memory_report.c:os_platform_report`七张`OS_CFG_MEMORY_*`表改每report固定分区的独立数组，view指本报告分区；`dma_pool.c:pool_set.blocks[OS_CFG_MEMORY_POOL_BLOCKS]`改set header+独立block分区。拆分保留原生命周期、失败清理和未停硬件的账；静态零容量占位按链接map另记实际物理字节。`arch_critical.c`已有独立bytes，不能当shape内嵌字段。任何仍有profile count改变`sizeof`的已启用type在P0拒绝。

Memory desired/actual claim的reservation metadata上界由同一selected report envelope自动推导：`A=max(BootOnlyBase.Reservations,ReadyBase.Reservations)+DynamicMax.Reservations`、`P=本代canonical placementCount`，`MaxReservations=checked_u64(A+P*(A+1))`，再核memory01硬上限/目标预算；A包含真实旧actual rows，P项是可新增差集的保守容量，不把每个placement当成已发生actual。fieldMap关联所选actual envelope、`Placements[]`与同一报告槽，用户不填新quota。Host只生成desired及静态pool offset；common claim ledger按完整owner/purpose/BackingID分配差集，真实collector/report维持actual，Board不再另写物理占用算法。

七张报告表的单份`max_count`来自已选包实际typed拓扑行及明确版本化的BootOnly/Ready、dynamic-template有限runtime边界；缺行/无界拒绝包，stage超envelope拒绝而不部分发布。选中catalog导出完整唯一hook注册ID集合和provenance，`OS_CFG_MEMORY_HOOKS`为其精确基数（包括非DMA cache/execute hooks），不是`Pools[].MaxHooks`用户字段。pool block必须落入已选正向DMA_POOL窗口；placement的真实CPU/DMA转换地址核起址对齐/cacheline/boundary，`length_granule`只核实际请求长度，不约束BlockBytes为其倍数。详[platform01 §8/§10.3](../platform/01-memory-master-dma.md)。

`Platform.Reports`是唯一可写retained-report count；memory01 `max_retained_reports`是同值只读投影，P6唯一`OS_CFG_MEMORY_RETAINED_REPORTS=Platform.Reports`同时决定`g_reports/g_pools`；`OS_CFG_MEMORY_POOL_BLOCKS=checked Σ selected Pools[].PoolClasses[].BlockCount`。manifest.capacity.fieldMap分别登记`Platform.Reports→OS_CFG_MEMORY_RETAINED_REPORTS→plat.report/memory.pool_set→memory_report.c:g_reports/dma_pool.c:g_pools`与每个`Pools[i].PoolClasses[j].BlockCount→Σ→OS_CFG_MEMORY_POOL_BLOCKS→memory.block→独立block槽`；不增加第二可写同义字段。fixture `Reports=2`、两class count2+3时probe header stride固定，P5/P6/map须分别为report2、pool_set2、os_dma_buffer10，常量2和5；别名3/class数2当块数均拒绝。另以同H723工具链的Requests2→3、K=2对拍固定`sizeof(os_request)`、receiver槽4→6、P5字节、P6常量与link map；shape随count变化即失败，不发布CURRENT。已有§15.2数字仍只是其标明的假想32位fixture，不能冒充生产probe或板测。

P5的静态容量计算只是可早拒的provisional gate；对只有最终native link map能定extent的物理`.bss/.data`及其它selected site，`poolLedger`须保留原source/countFormula与`unresolved-final-gate`状态，不得写`Count=0`或零字节当预算PASS。本次唯一ELF/map final gate解析这些row、按实际placement只收费一次并核`InternalCriticalBytes`，缺row/超额在P9前失败。运行KMM对象的真实地址和高水位仍在core06启动/板上准入核，不由Host静态gate伪报。

switch峰值固定包含全部SnapshotCount*SnapshotBytes、Reports*ReportBytes、PublicationFrames*frame_stride、PreparedPlans*PlanBytes、ParserBytes、InternalWorkspaceBytes、服务transition/cookies、resource group及fault账、全部应用Session/Request/lease/cursor池与目标固定emergency区；没有可证明互斥的两个池不得取max。resource成功group与failure接管账在转移瞬间同时预留，不能因为终态只留一个就只算一个。Console payload槽和namespace snapshot不是同一池；它们与Request并存必须相加。F/Reports/SnapshotCount任一已被active/retired/candidate占满，拒绝新事务，不覆盖旧对象。

DMA/payload池唯一按platform01实际layout求和`Σ(class.block_bytes * class.block_count) + 未计入block_bytes的对齐/boundary尾部/保留损耗`，元数据独立登记；不得重算一次相同padding，也不得回到`Q*round_up(max_transfer,max(...))`近似。Host与MCU消费同一layout及可同时分配承诺，NoMemory/Unsupported分界仍由platform01拥有。

#### 15.1.1 SoC语义路线import与同对象TargetAbi probe

This specification fixes the private contract rather than delegating format choice to implementation. Owner is Host tooling/ModuleSdk TargetAbi; `PinSetting` field meaning remains [core07 PIN owner](../core/07-platform-resource-providers.md) and existing `SourceKey(0,1233)`. No new public C binding, CAPABILITY record, global SourceKey or provider kind is allocated. The semantic route catalog is Host/package-private, just like the current private Board array companion, and must not be advertised as runtime typed capability ABI.

`pin-signals.json` version1 is the generated descriptor of that one SoC native semantic route source, with exact fields:

```text
formatVersion:1
moduleTarget:<must match selected module>
siliconSelectionSymbol:<must match module.json exact selection>
packageName:<exact chip-package token supplied by selected SoC catalog>
routes[]:{ controller:<existing physical instance stable key>,
           signal:<family-owned semantic role token>,
           candidate:<package-local stable candidate name>,
           electricalProfile:<package-local named native profile>,
           header:<package-relative native file>,
           nativeMacro:<existing native route macro identifier>,
           profileHeader:<package-relative native file>,
           profileMacro:<native constant-expression profile adapter identifier>,
           packageGuard:<native macro proving this exact package route is legal> }
```

No copied numeric AF, pull/slew bit value or register address appears in this descriptor; native route/profile macros are generated from the route source's HAL/CMSIS symbol references. `controller`/`signal` refer to selected instance/family semantic metadata; string spelling is a package-author format, not an application resource selector. Each full `(module,version,silicon,package,controller,signal,candidate,electricalProfile)` is unique. References are canonical package paths and C identifiers checked before probe. Native `packageGuard` derives from the source's exact package/signal legality entry and primary evidence; missing required evidence rejects a newly advertised route. It cannot derive legality from STM32_NGPIO, HAL IS_GPIO_AF or a generic map's absence. The `.ioc` selected route provides concrete vendor-tool corroboration for migration, while primary tables govern general alternatives.

The native profile macro has a closed constant-expression expansion contract: given one native route macro, it emits the eight neutral `os_pin_setting` initializer members and an existing/native packed selection expression for the SoC provider. Its numeric mapping lives only in the SoC native implementation. Selected vendor HAL/CMSIS symbols and the sole SoC semantic route source supply function/physical route; a native electrical profile supplies the appropriate pull/drive/slew for the declared signal/component compatibility. No Host arithmetic decodes those words. A required electrical profile cannot be chosen from a name alone: Board binding checks its component electrical constraints against the profile's selected chip facts; absent support is Unsupported. Board may select another **named supported electrical profile** through the component/connection definition; it does not supply an AF or undocumented frequency grade. Profiles and component constraints are frozen package data, not hidden defaults guessed from family name.

Producer sorts full route identity tuples ordinally and assigns **probe-local** route ordinals1..N. Ordinals are only a join inside one pinned generation; they are never a persisted DeviceId/SourceKey/pin identity and need not survive package changes. Expected/provenance contain the complete ordered identity entries, native/profile header and macro references, exact package/silicon/config identity, and same-probe compiler/rsp/object/depfile closure.

The same `target_abi_probe.c/.o` emits `.nuttx_layout` and one `used,aligned(4)` private `.nuttx_pin_routes` object. Fixed target-endian v1 layout:

| Offset | u32 member |
|---:|---|
| 0 | magic `0x5452504e` (NPRT bytes in little endian) |
| 4 | version1 |
| 8 | headerBytes32 |
| 12 | routeCountN |
| 16 | stride36 |
| 20 | endianSentinel `0x01020304` |
| 24 | existing native nonzero SiliconPlatformId |
| 28 | reserved0 |
| 32+i*36 | routeOrdinal `i+1` |
| 36+i*36 .. 64+i*36 | existing eight `os_pin_setting` u32 members in SourceField order1..8 |

Target C assertions require `os_pin_setting` size32/alignment4/field widths4/offsets0..28, row size36, header32, values offset32 and total extent32+N*36 with no padding. Guard false/missing or an invalid macro fails before P0. Reader detects sentinel, verifies all header words/length/count/ordinal order and matches the complete selected expected/provenance route identity sequence, verifies reserved and each neutral field under the existing PIN schema, and constructs read-only Host route facts. Duplicate pin IDs **across different route candidates are legal**; duplicate identities/ordinal rows are not. A selected Board active group still forbids incompatible duplicate physical pins under existing provider sharing rules. The import sidecar does not author numeric values; section bytes do.

This intentionally replaces the fixed array262145/39-row restriction for **new SoC capability import only**. Old PIN v1 remains readable solely as a temporary migration path until selected FMC parity/legality is resolved; the normal path must not read both and merge choices. P6 produces its selected Board `os_pin_setting` array through existing canonical pair root2004/nested1235/list1233 projection, so no new runtime decoder is needed. The selected native header names the corresponding SoC native macro/profile expressions from the exact same route facts. Final firmware compilation cross-checks them; Host never reconstructs native GPIO expressions from neutral numbers.

P5峰值必须计入FMC不同immutable binding generation的old+candidate+retained controller/bank/timing/command记录，不按物理controller去重；计入core04 source-bound media-loss证据行及cookie disposition真实target stride，旧FAULT mount/FS bytes/父Session与新卡candidate/report并存；SD host内嵌recovery record/metadata pin纳现有SD/controller及coordinator layout。以上派生内部峰值不新增pool/线程/公开SDK旋钮。retained Session/Query/view/binding/report/graph/service等owner决定R，继续发布须 `PublicationFrames>=R+2`、`Reports>=PublicationFrames`；两个槽不保证A→B后旧Session保A期间仍可fresh Observe。所选包络需该进展才派生>=3，否则pending/Busy，不能rebase Session或临时扩池。详见[core02 §9.3](../core/02-device-namespace.md)、[SDMMC D.4.1](../drivers/sdmmc.md)、[FMC §9](../drivers/fmc-memory.md)。

### 15.2 完整小profile及确定生成算例

以下是容量编译器fixture完整输入，目标采用platform02 §12.3两设备SPI图，其target compiled max_requests与产品Requests均为2，每请求MaxSegments=1、MaxWordsPerSegment=16；608B wire布局不承载该内部容量，因此保持不变。Core私有layout为此fixture显式定义的假想32位catalog，包含两条各2048B的内部线程栈与每线程256B额外TCB/group/env/同步对象占位，并非当前真实sizeof或H723实测；禁用Console/USB/Camera且保留资源槽供运行使用。本fixture的SPI target专业variant为`SpiTarget{MaxSegments:1,MaxWordsPerSegment:16}`，用户不手写source身份；规范化后catalog解为`SourceKey(0,2103)`，字段为`SourceFieldKey(SourceKey(0,2103),2/3)`。它约束产品接纳上限，不修改硬件能力；只对真实存在的独立native段/word上限核，未定义更小硬件上限时按表示范围、descriptor/payload及调度预算核。两字段在manifest.capacity.fieldMap登记到SPI私有descriptor allocator及validator。

```json
{
 "SchemaVersion":1,
 "Core":{"StaticDevices":2,"DynamicDevices":0,"PublishedPaths":2,"Sessions":2,"SessionsPerDevice":2,"SessionsPerProcess":2,"Views":2,"BindingRefs":2,"NamespaceCursors":1,"EntriesPerCursor":2,"InterfacesPerCursor":2,"OwnerWaiters":1,"Requests":2,"Subscriptions":1,"ReliableRecipientsPerRequest":2,"ReliableDeliveries":4,"LossyEvents":2,"ControlGuards":1,"DispatchEventsPerRound":4,"DispatchTimeNs":"1000000","DispatcherStackBytes":2048,"DispatcherPriority":100,"EngineStackBytes":2048,"EnginePriority":100,"EngineStepsPerRound":4,"EngineTimeNs":"1000000","AllowedPriorityMax":3},
 "Resources":{"Nodes":2,"Edges":1,"Leases":2,"Groups":1,"ClaimsPerGroup":2,"FaultRecords":1,"Waiters":1},
 "Services":{"Registrations":0,"ConsumerRefs":0,"CookieBytesPerService":0,"Transitions":1,"DiagnosticRecords":2},
 "Storage":{"Mounts":0,"FsBytesPerMount":0},
 "Platform":{"SnapshotCount":2,"SnapshotBytes":768,"ParserBytes":256,"Reports":2,"ReportBytes":128,"PublicationFrames":2,"PreparedPlans":1,"PlanBytes":64,"SwitchTokens":1,"InternalWorkspaceBytes":256,"CpuCount":1,"ClockSteps":0},
 "DeviceManagementTimeoutNs":"1000000000",
 "Devices":[{"StableName":"fixture/spi0","Sessions":0,"Requests":0,"RxEvents":0,"ResultBytesPerRequest":0,"DescriptorBytesPerRequest":0,"CopyTxBytes":0},{"StableName":"fixture/spi0/target","Sessions":2,"Requests":2,"RxEvents":0,"ResultBytesPerRequest":64,"DescriptorBytesPerRequest":64,"CopyTxBytes":0}],
 "Consoles":[],"UsbHosts":[],"UsbDevices":[],"Cameras":[],"Adcs":[],"Pools":[],"FamilyCapacities":[{"StableName":"fixture/spi0/target","SelectorBindingId":268435969,"SpiTarget":{"MaxSegments":1,"MaxWordsPerSegment":16}}]
}
```

fixture私有stride固定：SPI私有segment_plan stride32B、target_queue_ref stride16B，各2个、共96B；device64/session96/view16/binding-ref24/cursor32/namespace-entry560/interface32/owner-wait32/request128/subscription64/delivery32/event32/guard32/switch-token128/service-transition128/diagnostic64；resource node64/edge16/lease32/group64/fault64/claim16/waiter32；publication frame header64、device map32、device state16、path32、graph node view16、graph edge view16、snapshot view16、stage元数据32，即每frame `64+2*(32+16)+2*32+2*16+1*16+16+32=320B`；每线程额外内核对象占位256，caller栈2048。全部8对齐，无额外pool header；snapshot768已包含608B canonical和160B owned索引/header，**每代**snapshot view由frame另计；report128/plan64同样含所有owned元数据。此SPI fixture无外RAM heap，不配置SoC emergency区，不能据此推断H723的emergency字节。生产catalog必须用目标NuttX真实layout及额外kmm峰值校验，不允许照搬这些fixture大小。

| 唯一allocation | 字节算例 |
|---|---:|
| device/session/view/binding-ref | 2*64 + 2*96 + 2*16 + 2*24 = 400 |
| cursor+其entry/interface数组、owner waiter | 1*(32+2*560+2*32)+1*32 = 1248 |
| R/S/D/Q/G | 2*128+1*64+4*32+2*32+1*32 = 544 |
| resource nodes/edge/leases/group/fault/双份claims/waiter | 2*64+1*16+2*32+64+64+(1+1)*2*16+32 = 432 |
| switch token + service transition + diagnostics | 128+128+2*64 = 384 |
| old/new snapshots、reports、plan、parser、critical workspace | 2*768+2*128+64+256+256 = 2368 |
| two publication frames（含map/path/state/graph/view/stage） | 2*320 = 640 |
| SPI result/descriptor扩展 | 2*64+2*64 = 256 |
| SPI segment plan与target queue ref | 2*32+2*16 = 96 |
| 两条内部caller栈及线程额外内核对象 | 2*(2048+256) = 4608 |
| **同时存活总计（全internal fixture）** | **10976** |

manifest.capacity记录以上10项完整pool明细、`peakInternalBytes:10976`、`reliableDeliveries:4`、`allRecipientsGuaranteed:true`及profile版本；不得只留总10976。目标cap InternalCriticalBytes设10976恰通过，10975拒绝；实际snapshot owned bytes>768或真实NuttX额外线程对象超过fixture预留亦拒绝。示例生成常量包括`OS_CFG_CORE_REQUESTS 2u`、`OS_CFG_CORE_RELIABLE_RECIPIENTS_PER_REQUEST 2u`、`OS_CFG_CORE_RELIABLE_DELIVERIES 4u`、`OS_CFG_CORE_NAMESPACE_CURSORS 1u`、`OS_CFG_CORE_PUBLISHED_PATHS 2u`、`OS_CFG_PLATFORM_PUBLICATION_FRAMES 2u`、`OS_CFG_CORE_DISPATCHER_STACK_BYTES 2048u`、`OS_CFG_CORE_ENGINE_STEPS_PER_ROUND 4u`、`OS_CFG_PLATFORM_SNAPSHOT_BYTES 768u`、`OS_CFG_DEVICE_MANAGEMENT_TIMEOUT_NS UINT64_C(1000000000)`；其余字段机械按对象路径PascalCase拆词转大写下划线同法输出，device/family数组按stableName生成带identity索引的const表，不把名字hash变ID。

Console的独立公式验收输入`QueueCount2,PacketBytes64,PacketLeases1,ReadDescriptions2,WriteDescriptions1,ShellWorkers1,ShellCommands1,ShellArgv4,ShellLineBytes64,PollWaiters1,ShellInstances2`产生6 payload槽/384B（不是仅queue的128B），另加poll slot、2份Shell instance/command表、1份运行worker argv/line/ls scratch、独立内部caller栈及目标NuttX kernel对象；ShellWorkerStackBytes/Priority取选中目标合法产品值；这是对启用Console产品的容量用例，不把未连UART的Console塞进上述SPI完整图。USB Host须覆盖Qiso*P结果+EP0预留，USB Device须覆盖EP0和setup token派发，Camera须覆盖F帧及W消费者；均以同catalog实际stride对拍。

验收固定：逐个删必填字段拒绝；按逐字段约束验收Ns：AttachDelayNs=0合法，DeviceManagementTimeoutNs、DispatchTimeNs、EngineTimeNs、EnumerationTimeoutNs、PeriodicBudgetNs为非零有限，其零/无限值拒绝；两线程栈/优先级/轮次数值及真实内部placement/额外kmm峰值通过；R或K改动同时改变MCU常量和manifest，D<R*K只在manifest明确不保证全并存并按D准入时合法；count*stride及峰值加法溢出拒绝；cursor arrays不漏interfaces；group/fault转移双份账已预留；Console额外lease/READ/Shell槽不提高queued限额；USB EP0不会被数据挤占；Camera applease不被覆盖；target ABI layout断言失败不得交付。这里只定义输入输出与未来验收，没有编译这些常量或执行测试。

HC-01实施验收拟落`tests/PlatformConfig.Tests/ProductProfileTests.cs`（必填/溢出/逐字段常量映射）、`CapacityLedgerTests.cs`（10976B示例及owner公式）、`IdentityHistoryTests.cs`和`DtbRoundtripTests.cs`沿既有路径。ADC补验收：normalize_required=1分别计两区，标准layout的0可alias，非标准0拒绝；runtime stride大于CaptureRawStrideBytes在Configure后、发布或新采集前拒绝；不声称Configure零硬件动作。manifest的`capacity.fieldMap`直接位于既有configuration-manifest.json，不新增产物basename或MCU加载格式。固定cleanup timer常量由core04拥有，不进入此schema，也没有CleanupRetryIntervalNs/Max人工输入。

### 15.3 非 wire 专业容量 catalog

`profileCapacityCatalog[]`沿用同一机器表：原23项2100–2117、2120–2124加平台metadata-only 2118/2119，精确25项，不另建catalog。后文device family/selector/PRIMARY/variant校验、family DTO/oneOf、private C emission只适用于原23项；两平台项无device selector，不生成family DTO或任何C struct，不进INPUT_DEFAULT/DEVICE_DEFAULT/DTB root，不新增平行Pools模型；仍参加同源Host诊断/fieldMap投影。


同一`SchemaReader`接受独立 `recordClass=profile_capacity`、字段 `classification=profile_capacity`；device-scoped record 可含固定 `os_abi_header` 和无指针 scalar/定长 record；平台2118/2119另含下述metadata LIST，但**不进入** `InputDefaults`、canonical root `device_defaults`、DTB option、`option_kind`、`optionsType` 或 `BindingCatalog.specialized`。机器表device-scoped `profileCapacityCatalog[]`项固定`{sourceKey:{namespaceBindingId,recordId},familyId,selectorBindingId,selectorWireRole,hostConnectionRole,profileVariant,fields[]}`；`fields[]` 有 `{fieldId,cType,hostType,unit,profilePath,zeroRule,poolIds[]}`。SchemaReader 验 source record/Class/字段 ID、每(familyId,selectorBindingId,selectorWireRole,hostConnectionRole,SourceKey)唯一、scalar 类型/范围、profilePath 唯一写入；HostProjection 生成 sealed typed DTO 和 strict tagged `oneOf` JSON schema；ProductProfileCompiler 只从该 catalog 归一 `FamilyCapacities[]`，不读自由 `Values`。用户项仅为`{StableName,SelectorBindingId,<唯一的家族具名对象>}`，由已pin catalog唯一解析后，规范化项固定为`{DeviceId,StableName,SelectorBindingId,SourceKey,<唯一的家族具名对象>}`，例如 `Crc:{Contexts:2}`，未知/额外字段及SourceKey解析缺失或歧义在P0/P2明确拒绝；`request_slots` 等跨 `Devices[]` alias 由同一 reader 注入，不在家族对象二次输入。C generator 输出 **私有只读** `generated/typed/product_profile.h/.c` 的每 DeviceId 容量表及总数宏、manifest.capacity.fieldMap；MCU 只按完整 DeviceId/epoch 查表，不读 JSON 或字符串。绝不为这类 record 分配第二 wire `optionsType`。

定位规则：选中规范图设备的 `family_id,binding_id,wire binding_role,hostConnectionRole` 必须与 catalog selector 匹配；Host `StableName` 只在构建期通过 identityMap 解析完整 DeviceId，不能当 MCU selector。基础 family binding `0x10000+family_id`，wire role 为 PRIMARY；CRC family27 用 `0x1001B=65563`、GPIO family5 用 `0x10005=65541`，由 shared family catalog 的数字规则登记 profile selector，**不是**新增 DTB `DEVICE_DEFAULT`，缺已编译对应 family/device selector 则 P2 拒绝。QSPI family13 用现有基础 `0x1000D=65549` 定位，既有 `os_qspi_options` 仍是其唯一 wire default。SPI target 使用正式专业 subbinding `0x10000201=268435969`（family2/local1）、wire PRIMARY，Host connectionRole=`SpiTarget`；SPI controller 基础 `0x10002=65538` 是另一个设备/身份，不能拿来定位 target 的容量。SPI target 的 `os_spi_target_connection` 仍是该 key 的唯一 DEVICE_DEFAULT；capacity record 只引用 selector key，不占它，也不把 Host role 写入 wire。

core/shared profile-only IDs 2100–2124 固定为`SourceKey(0,id)`；包自有profile capacity record固定为`SourceKey(该包已分配bindingId,localRecordId)`。record/ref/field判重和解析一律使用完整SourceKey/SourceFieldKey，device-scoped另加selector，不用裸recordId。所有新增 record 的 field 1 是 `os_abi_header`；其余字段在下表依声明次序编号，`uint32_t`，但明确的ns字段及`Pools[0].PoolBytes`为`uint64_t` / Host ulong，平台LIST不套scalar类型；PoolBytes按目标SIZE_MAX/P5核，无全局u32上限。首四个固定 C 声明由 `profileCapacityCatalog` 同源生成在 private header：

```c
typedef struct { os_abi_header abi; uint32_t context_slots, request_slots; } os_crc_capacity;
typedef struct { os_abi_header abi; uint32_t subscription_slots, edge_queue_depth; } os_gpio_capacity;
typedef struct { os_abi_header abi; uint32_t mapped_lease_slots, max_command_bytes; } os_qspi_capacity;
typedef struct { os_abi_header abi; uint32_t max_segments, max_words_per_segment; } os_spi_capacity;
```

它们各 16B/align4，目标 C 编译断言业务字段 offset 8/12；其余device-scoped record 长度/align由目标 C probe（平台metadata 2118/2119无C layout/probe），Host 不用 `sizeof` 猜。profile source身份是`SourceFieldKey=(SourceKey,FieldId)`；fieldMap和typed DTO、target probe保存该全键及selector binding/family/role。

§15.2的SPI输入是唯一完整fixture：用户项只有StableName、SelectorBindingId、SpiTarget；已pin catalog解析出规范化SourceKey(0,2103)，manifest.capacity.fieldMap逐项记录SourceFieldKey(SourceKey(0,2103),2)和SourceFieldKey(SourceKey(0,2103),3)，再关联同一个target DeviceId、常量、poolId与receiver。包自有capacity fixture同样用SourceKey(包bindingId,localRecordId)及完整SourceFieldKey逆映；旧target selector 65538拒绝。

Host `DeviceRef<SpiTarget>` 从已注册 `CreateSpiTarget` 取得，先核此 target 的 family2/`0x10000201`/PRIMARY/parent controller，查 identityMap 到 **同一个 target DeviceId**，再把`SourceFieldKey(SourceKey(0,2103),2/3)`写入该 DeviceId 的容量行。fixture 旧 `BindingId:65538` 只表示基础 SPI binding，不能再通过 target selector 校验。`os_spi_capabilities.max_segments/max_words_per_segment/max_requests` 在正式 SPI 页称 profile 上限，故**不能用它们反验 profile 自身**。P2 的独立 compiled facts 仅列真实存在的 controller/CS/adapter 限制（支持 word_bits/mode/片选时序、确有的原生段/word上限）；某字段原生无更小上限时，该字段只受其 `uint32_t` 可表示边界、checked `MaxSegments*Requests` descriptor pool/target ABI、`MaxWordsPerSegment*storage_bytes` selected path 可容纳单笔、总线最长原子占用/dispatcher期限预算约束，不虚构有限 `native_max_segments`。`max_requests` 若只是 Core.R 与队列 quota，也只按产品/core 预算核，不造硬件 cap。runtime `os_spi_capabilities` 最后报告实际可用的 `min(真实原生限若存在,产品限)`；catalog 分列 `compiledFactProvenance`（可无某上限）、`productQuota`、`runtimeReportedCap`，不能把后两者倒作前者证据。word_bits/mode/CS 仍按真实 native caps 验。

QSPI `mapped_lease_slots` 是所有选中 QSPI target 的总和 `Σ<=256`，单实例也不得超过；0 表示无可申请 mapped lease。`max_command_bytes` 必须分别不超过真实 `os_qspi_caps.maximum_transfer_bytes`、当前选中 execution/path 的可承载单笔长度和 platform01 实际 pool 单笔可容纳 payload；`UINT32_MAX` 只是字段表示上限，不是硬件能力或内存承诺。CRC/GPIO 没有硬件 max context/queue，只有产品和目标 RAM/ISR 响应预算，不伪造 caps。

平台metadata身份固定：`os_pool_capacity` SourceKey(0,2118)：f1=`abi:os_abi_header` derived自(0,5)，f2=`PoolBytes:uint64_t`/Host ulong，f3=`MaxMappings:uint32_t`，f4=`PoolClasses:LIST` ElementRecordRef=(0,2119)；`os_pool_class_capacity` SourceKey(0,2119)：f1=derived abi，f2=`BlockBytes:uint32_t`，f3=`BlockCount:uint32_t`，f4=`PlacementBackingId:uint32_t`，f5=`PermittedPathIds:LIST` ElementRecordRef=既有u32 primitive(0,10)。两recordClass及字段classification均为profile_capacity；同一schema reader和Host projection保留elementRecordRef，仅这两个字段允许LIST例外，不虚构native layout/probe。profilePath为`Pools[0].PoolBytes/MaxMappings/PoolClasses[j].BlockBytes/BlockCount/PlacementBackingId/PermittedPathIds`，使用完整SourceFieldKey。

PoolBytes全链路用ulong：`ProductMemoryProfile`用TryGetUInt64，post-probe compiler lowerer直接读取唯一Pools profile并以ulong传入既有ConfigContext/placement内部路径（无memory时零亦为ulong）；普通Board/product不另接收/透传PoolBytes。保留checked页对齐及offset/length、selected geometry校验；保留ProductProfileCompiler的PoolBytes例外及`PoolLayoutCompiler.Place(..., ulong poolBytesLimit)`，不得cast掩盖上游uint截断。PoolClasses解析前捕获原始输入j，随class穿过parser和placement确定性排序；fieldMap/diagnostics始终指原`Pools[0].PoolClasses[j]`，不能拿`PoolBlock.ClassIndex`放置序号当输入位置；PermittedPathIds排序后逐元素诊断同样回到原k。这只是Host provenance，不新增JSON/schema字段、SourceKey或runtime身份。

### 15.4 全 family source 字段

下表裸写的core编号2100–2124均表示`SourceKey(0,id)`，其字段均为`SourceFieldKey(SourceKey(0,id),fieldId)`；包自有记录用本包bindingId作namespace。下表只列device-scoped记录（平台2118/2119见§15.3），每行是一个 strict profile variant：`FamilyCapacities[]` 恰有对应具名对象，数字字段按显示次序从 field ID 2 开始；`B` 为 selector 基础 family binding `0x10000+familyId`，`ST` 为 SPI target `0x10000201`。全部字段 `uint32_t` 且 0=禁用相应可选能力/不分配，**选中 family 的必选操作所需字段必须正数**，不能以 0 让公开必选 API 成功空实现。`Devices[].Sessions/Requests/CopyTxBytes/ResultBytesPerRequest/DescriptorBytesPerRequest/RxEvents` 是公共 quota/byte pool alias，每设备必须也核 family 对应必选量；不在专业 variant 手填同义副本。时间字段仍沿 §15 的 u64 十进制字符串和原约束。表中的 owner record 是 generated/private profile-only，不加 public API。

| family/selector；SourceKey；variant 与按序业务字段 ID 2… | 验证来源、0 意义与派生（全部有机器 fieldMap） |
|---|---|
| CRC/27/B；2100 `Crc{Contexts}`，record `context_slots` 2、`request_slots` 3=唯一 `Devices.Requests` alias | incremental_supported 且选用增量时 Contexts>=1；one-shot-only 可0。CRC caps 无 max_contexts/max_requests；请求只占 Core.R 子配额。 |
| GPIO/5/B；2101 `Gpio{Subscriptions,EdgeQueueDepth}`，field2/3 | 选 edge 时两者>=1、ΣSubscriptions<=Core.Subscriptions；无 edge 时均0；队列是 per-line capture，不是 callback slot。 |
| QSPI/13/B；2102 `Qspi{MappedLeases,MaxCommandBytes}`，field2/3 | mapped 使用时 Leases>=1、Σ<=256；纯 indirect 可0；有 data command 则 MaxCommandBytes>=1且过真实 caps/path/pool 三关。controller/target/template/window/init 数从规范图/`os_qspi_options` 派生，不手填。 |
| SPI target/2/ST；2103 `SpiTarget{MaxSegments,MaxWordsPerSegment}`，field2/3 | 选中 target 两者>=1；有真实原生上界时分别<=该上界，无更小原生限制时按字段表示范围、descriptor/payload pool 和最长总线占用预算核；public caps 是最终产品可用输出，不反证输入。`Devices.Requests` 决定段 descriptor 实际条数。 |
| DAC/9/B；2104 `Dac{MaxFiniteFrames,PeriodSlots,FramesPerPeriod}`，field2/3/4 | finite 可禁 0；stream 关时 PeriodSlots=FramesPerPeriod=0，开时 PeriodSlots>=2、FramesPerPeriod>=1；channels 来自已选 config，native stride 来自 backend 已验证 format，不能人工填。 |
| UART/4/B；2105 `Uart{RxRingBytes,RxChunkSlots,RxChunkBytes,PacketPoolCount,MaxPacketBytes,MetadataReceiversMax}`，field2…7 | RAW 时 PacketPoolCount/MaxPacketBytes/MetadataReceiversMax=0；DELIMITED_PACKET 要 pool>=2、bytes>=terminator 长且<=独立 native max，metadata recipients 有确定上限；RX ring/chunk 启用时均正。UART `os_uart_rx_profile` 是 Open 的运行期选择，不能充当产品池的另一写源。 |
| CAN/1/B；2106 `Can{RxFramesPerSession,FilterSlots,TxReceiptSlots}`，field2/3/4 | 选中 CAN 三者按启用 RX/filter/TX 正数，<=独立 BSP message RAM/mailbox/queue 能力；`os_can_open_options.rx_queue_frames` 运行期<=产品 per-session 上限；message RAM 分区由 BSP 实有资源，不重抄成 Host bytes。 |
| I2C/3/B；2107 `I2c{MaxMessages,MaxBytesPerMessage}`，field2/3 | 必选 combined transfer 两者>=1；<=独立 controller native limits；单笔总 bytes 与选中 route/pool checked 验；不把 public caps 若已受 profile 截断者反作依据。 |
| MTD/12/B；2108 `Mtd{PageWorkSlots,MaxPageBytes}`，field2/3 | 有 program/erase 时均正，MaxPageBytes 覆盖真实 geometry 的最大工作页；只读目标可0；外接 package 专属 FTL/staging 另有该包 profile capacity record，不塞通用 Values。 |
| BLOCK/11/B；2109 `Block{MaxBlocksPerRequest,MappingSlots}`，field2/3 | 必选读写时均正，<=真实 geometry/caps；queue 上限就是 `Devices.Requests`，无第二队列手填数；forward parent 是共用 Request 的子配额。 |
| DISPLAY/20/B；2110 `Display{SurfaceSlots,MaxSurfaceBytes}`，field2/3 | 选中可 Acquire/Present 时均正，MaxSurfaceBytes 覆盖已选 mode 的 checked stride×height；实际内存 placement 看 ready backing。 |
| AUDIO/22/B；2111 `Audio{PeriodSlots,FramesPerPeriod}`，field2/3 | 选中方向的 stream 两者正、满足真实 min periods；format/channels/bytes per sample 从已选 config/真实 caps 导出，公共 `os_audio_caps.period_pool_count` 是产品投影结果，不能反证自己。 |
| ENTROPY/26/B；2112 `Entropy{MaxRequestBytes}`，field2 | 选中取随机 bytes 必须正，<=选中 route/真实源可单笔输出与 buffer pool；request count 只来自 Devices.Requests。startup timeout 用原 owner/default Ns，不把它误成容量。 |
| ETHERNET/15/B；2113 `Ethernet{TxPackets,RxPackets,MaxFrameBytes}`，field2/3/4 | 启用 netdev 三者正，TxPackets>=真实 Dtx、RxPackets>=真实 Drx，最大帧覆盖实际 MTU+L2（不含 FCS）；descriptor Dtx/Drx 来自 BSP 实际能力，不作为产品第二手填。 |
| SDMMC/10/B；2114 `Sdmmc{MetadataBytes,MediaEvents}`，field2/3 | 选中 host 两者正且 metadata 足以枚举已编译 SD profile；request count 来自 Devices，card 实际容量只能运行时枚举，不写 profile。 |
| SENSOR/23/B；2115 `Sensor{BatchFrames,EventSlots}`，field2/3 | 开 batch 时 BatchFrames>=1、<=真实 FIFO/最大32 channel 约束；event queue 若启用订阅须正；channels 取 selected sensor schema/caps。 |
| TIMER/6/B；2116 `Timer{EventSlots,CaptureSlots}`，field2/3 | one-shot/period 事件启用时 EventSlots>=1；capture 可选0；base/channel 数从选中图和实际 timer caps，不手填。 |
| RTC/24/B；2117 `Rtc{AlarmSlots}`，field2 | alarm 可选0，启用则正且受真实 channel 能力；calendar read/set 不依赖 alarm pool。 |
| PWM/7/B 与 WATCHDOG/25/B；无新增专业 numeric record | PWM base/channel 数由图和真 caps，单 base 最多一个 pending reload；WDT 每设备一个 state/owner，由选中图派生。两者仍生成 profile pool count path 和 receiver，不接纳空 `FamilyCapacities` 或隐藏可变 heap。 |
| ADC/8/B；2120 `Adc{BatchRequests,BatchFrames,PeriodFrames,Periods,Channels,NativeStorageBytes,CaptureRawStrideBytes,RawAlignment,NormalizeRequired,PublicCodeBuffers}` field2…11 | **唯一 alias** 为现有 `Adcs[]` 同名字段，不再出现 FamilyCapacities 变体。Channels 由选中 `os_adc_config` channel aggregate 导出，NativeStorageBytes/RawAlignment/NormalizeRequired 由真实已选 adapter/raw path 的声明及 Configure 后 raw-layout 证实，不能在 profile 人工另填相反值；`CaptureRawStrideBytes` 是产品接受的最大 stride，runtime 可小不可大。 |
| USB HOST/16/B；2121 `UsbHost{Devices,Interfaces,Endpoints,DescriptorBytes,DescriptorBytesPerDevice,QueuePerEndpoint,Requests,IsoRequests,IsoPacketsPerRequest,Ports,EnumerationTimeoutNs,AttachDelayNs,PeriodicBudgetNs}` field2…14 | 唯一 alias=`UsbHosts[]`；末三个 Ns 字段 `uint64_t`，其余 u32；Requests alias 为 Devices.Requests 的相同 SourceField 值，不二写；EP0 包在 E/Q。 |
| USB DEVICE/19/B；2122 `UsbDevice{DescriptorBytes,Endpoints,Requests,QueuePerEndpoint,ControlTokens,SetupReports}` field2…7 | 唯一 alias=`UsbDevices[]`；Requests 与 Devices.Requests 同身份；EP0 包在 E/Q。 |
| CAMERA/21/B；2123 `Camera{Frames,MaxStrideBytes,MaxHeight,HardwareCaptures,Consumers,CaptureRequests}` field2…7 | 唯一 alias=`Cameras[]`；CaptureRequests<=Devices.Requests，前者是其预留份额，不建第二 Request。 |
| FMC/14/B；无第二专业 numeric record | selected graph + `os_fmc_options.targets/sdram_timings/async_timings/commands.count` 派生并对已编译 hard limits；immutable old/new typeddefault 在 SnapshotBytes，现有 `g_plans/g_banks` 真 BSS 在 IC，各自唯一物理 owner 按§15.5.1计。 |

Console 是服务 profile variant（不改上面已批准 §C 的身份决定）：新增 `os_console_capacity` SourceKey(0,2124)、`recordClass=profile_capacity`，field1=`os_abi_header`，field2…10 顺序为既有 `Consoles[].QueueCount,PacketBytes,PacketLeases,ReadDescriptions,WriteDescriptions,ShellWorkers,ShellCommands,ShellArgv,ShellLineBytes`（均 u32），field11=`PollWaiters:uint32_t`；Shell扩展 field12…14 固定为 `ShellInstances,ShellWorkerStackBytes,ShellWorkerPriority`，细则唯一见services01 §8.6。`Consoles[].PollWaiters` 0 表示本 Console 不接纳 `poll` watcher（open/read/write 仍可）；启用 FD poll 必须正，全部 selected Console 的和 `OS_CFG_CONSOLES_POLL_WAITERS_TOTAL=ΣPollWaiters` checked 且 <=目标内存预算。对应私有 `console.poll_waiter` 的逻辑count=ΣPollWaiters；物理数组、唯一C type/header、target stride与placement只按§15.5同名row及实际 `g_console_poll_waiters[]` 记账，不在此定义第二shape。`console_poll_setup` 经已验证 UART DeviceId 查同代 Console capacity 行，在锁内预留一个 slot，仅保存调用者管理的 `pollfd *`、共享 open-description pin 与 generation；同一 description 可有多个 waiter，只受全 Console/每 Console quota 限制。满时返回当前 NuttX `poll setup` 资源不足的真实错误，不把它伪装成无限动态数组。`console_poll_teardown` 从该 slot 安全撤出并释放 pin；`dup` 共享 description，不复制 file/slot；Close 与 poll teardown 并发时保留 description 至最后 pin/drain，retired 旧代 slot 不供新配置重用。该 slot 不包含 `pollfd` 实体，也不为每 FD 另建重复 NuttX file 对象。fieldMap 必须记 `Consoles[].PollWaiters → SourceFieldKey(SourceKey(0,2124),11) → OS_CFG_CONSOLES_POLL_WAITERS_TOTAL → console.poll_waiter`，且 P5 计入旧新切换峰值。

`UsbHosts[].Requests` 与 `UsbDevices[].Requests` 改为 **generated derived_alias**，只从对应设备的 `Devices[].Requests`（同 StableName/DeviceId）填入 2121/2122 record，人工 profile 不再二次填写；旧 profile 双写迁移仅接受两个值完全相同并发出迁移诊断，正式 v3 新输入拒绝第二写。CRC `request_slots` 同理。ADC 的 `Channels,NativeStorageBytes,RawAlignment,NormalizeRequired` 也从已选 config/compiled adapter/path 事实导出，人工 v3 profile 只填其余六个产品预算字段；规范化后的只读 2120 record 仍含完整十字段。旧 profile 对这些重复字段只能进行相等校验迁移，不让人工数扩大或降低硬件事实。各专业 record 的 `abi` 不计作人工容量；`Adcs/UsbHosts/UsbDevices/Cameras` 的 StableName 是图选择键而非 C record 字段。ADC Configure 后 `get_raw_layout` 必须再次证实这些值和 stride 上界，不能让 Host 凭编译前事实假称 runtime 已证实；USB Host `Endpoints>=Ports`、`DescriptorBytes>=DescriptorBytesPerDevice>=18`、`Requests>=1`、`IsoRequests<Requests`、`QueuePerEndpoint>=1`；USB Device `Endpoints/Requests>=1`、`SetupReports>=ControlTokens` 且启用 class setup 时两者正；Camera `Frames>=HardwareCaptures>=1`、`Consumers>=CaptureRequests`、`CaptureRequests<=Devices.Requests`、mode 最大 stride/height 必须被产品值覆盖。ADC finite 的 `BatchRequests/BatchFrames` 同开同关、stream 的 `Periods/PeriodFrames` 同开同关，选中 ADC 至少一个 mode 启用；normalize=1 raw+canonical 分区、normalize=0 必须真实 raw-layout 证明 alias。

生成常量规则是机器 catalog 的 `emission` 字段，不靠字符串大写猜：每个家族 `OS_CFG_<FAMILY>_INSTANCES`=选中设备数；每个 poolId 生成指定 `OS_CFG_<FAMILY>_<POOL>_SLOTS` 或 `_BYTES`（manifest `poolId` 与宏一对一）；每设备限额只读 C table 以 DeviceId keyed 行承载，不给 StableName 造 hash macro。四个重点固定宏为 `OS_CFG_CRC_CONTEXT_SLOTS`、`OS_CFG_GPIO_SUBSCRIPTION_STATES`、`OS_CFG_GPIO_EDGE_QUEUE_SLOTS`、`OS_CFG_QSPI_MAPPED_LEASE_SLOTS`；SPI 为 `OS_CFG_SPI_MAX_SEGMENTS`/`OS_CFG_SPI_MAX_WORDS_PER_SEGMENT`（接纳全局最大值）及 `OS_CFG_SPI_SEGMENT_PLAN_SLOTS=ΣR_i*MaxSegments_i`（实体数）。Console 新宏见前段。其余 family 的逐池宏名与§15.5 poolId转换显式登记于 catalog 的 emission 表，缺映射 P5 失败；消费者只读 poolId 对应宏及 DeviceId 表，不读自由 `Values`。

未选择的任一 family：对应变体/数组不得出现，生成 `OS_CFG_<FAMILY>_INSTANCES 0`、专业池 count=0、无 backing；调用不存在的设备按公共类型/查找错误拒绝。**不把当前首板 H723 是否选择当全量 schema 的缩减理由。** 上表通用/包记录若某 owner 正式页尚无 precise native cap，P2 只能按明确 compiled catalog 字段与内存预算校验，缺 native fact 的可选 mode 不可声称支持；不得造一个“BSP 上限”恰好等于用户输入来通过验证。

### 15.5 逐池目标 C layout/receiver 合同

表中每个 `poolId` 是唯一物理 allocation owner。`i` 遍历同 family 已选中设备；`R_i/S_i` 分别是该设备 `Devices[].Requests/Sessions`；`F_i` 是 source 字段；`Σ` 均 checked u64 后核 `SIZE_MAX`/预算。`IC`=`InternalCritical`，在外部 RAM Ready 前也须可用；`PB`=platform01 已分配并选中 path 的 pool block backing，按物理 block+padding+reservation **只计一次**，专业行只对它作容量 reservation，不重新加相同 backing；`WS`=`Platform.InternalWorkspaceBytes` 中的具名定长 suballocation，也只计一次。所有记录型 stride/alignment 必须由目标 C 编译器 probe `sizeof(T),_Alignof(T)`，在各行固定的 private C header 声明并由生成 catalog 与静态断言锁定；Host `sizeof`、假想32位 fixture stride、`ResultBytesPerRequest` 猜大字节均不能替代。`uint8_t` byte pool 的 stride=1，但实际每对象 backing 按 selected path 的 cache/line/granule/boundary 求 `align_up`，不是用 Host 字节数组大小。所有 fixed metadata（即使当前未用）按目标布局 `IC`；大 payload 只有在对应 PB 实际 readiness/可达性证实后使用，启动必要的未 Ready RAM 不可拿 PB 垫付。

每行 receiver 是**唯一**准入/释放者；格式 `reserve → release`。其内部函数名为本次设计固定建议，落实时保持相同 owner/线性化点，不要求名字与现源码预存一致。`L` 代表保留到该时点：D=设备 Close/retired 引用全 drain，R=Request 硬件 quiesce、cache/copyback、terminal/callback 安全归还，A=应用显式 lease release，S=old/new snapshot 最后引用消失。切换候选账为同类池 `oldLive_i + newRequired_i`；只有事务在新发布前**证明** old 完全释放，才能按互斥窗口减去 old。Request、Subscription、resource lease、memory view 的公共实体只在 core/platform 池计一次，专业 record 内只保留引用/子配额；下表凡写 `quota` 不造第二实体。`Devices[].ResultBytesPerRequest/DescriptorBytesPerRequest/CopyTxBytes` 已是 owned 扩展/字节池，专业 row 可明确消费它们而不重加。

| poolId；count/bytes 公式 | 固定 C type/header；stride probe/placement | 唯一 receiver；L |
|---|---|---|
| `crc.context`；ΣContexts_i | `os_crc_context_slot` / `drivers/typed/crc/crc_internal.h`；probe/IC | `crc_begin → crc_release_context`；D/A（Closing 不释放未归还 context） |
| `crc.state_scratch`；Σ(Contexts_i+R_i)（增量 Update 可与 one-shot Compute 并存） | `os_crc_state_scratch` / `drivers/typed/crc/crc_internal.h`；probe/IC | `crc_update_or_compute_reserve → completion_quiesce`；R |
| `crc.request_ext`；ΣR_i；Core.R 仅 quota | `os_crc_request_ext` / `drivers/typed/crc/crc_internal.h`；probe/IC；result/descriptor 已由 Devices byte pool 承载时相应成员不得再建第二 blob | `crc_submit/compute → crc_terminal_release`；R |
| `gpio.line`；已选 GPIO line 数 | `os_gpio_line_state` / `drivers/typed/gpio/gpio_internal.h`；probe/IC | `gpio_open_line/default_install → last_close`；D |
| `gpio.filter`；ΣSubscriptions_i；Core.Subscription 仅 quota | `os_gpio_filter_state` / `drivers/typed/gpio/gpio_internal.h`；probe/IC | `gpio_subscribe_edge → os_subscription_close/release drain`；A/D |
| `gpio.edge_capture`；ΣEdgeQueueDepth_i | `os_gpio_edge_capture` / `drivers/typed/gpio/gpio_internal.h`；probe/IC | `gpio_backend_report_edge → gpio_worker_dequeue`；D；满 drop-new + lost/overflow，不复用旧 capture |
| `qspi.mapped_observer`；ΣMappedLeases_i<=256；公共 memory view/resource lease 仅引用 | `os_qspi_mapped_observer` / `drivers/typed/qspi/qspi_internal.h`；probe/IC | `qspi_acquire_mapped_view → qspi_release_mapped_view`；A/S，Close Timeout 保留 |
| `qspi.request_plan`；ΣR_i；不复制 Core.R | `os_qspi_owned_plan`（含标量 command、mapping/channel info）/ `drivers/typed/qspi/qspi_internal.h`；probe/IC | `qspi_execute/submit → quiesce/terminal`；R |
| `qspi.option_snapshot`；每一 old/new snapshot 实际已选 aggregate 的 `sizeof(os_qspi_options)+templates/windows/init indexes` checked aligned 总额；模板/窗口/count 只从 option 聚合派生 | `uint8_t` / `<stdint.h>`；target aggregate alignment/`Platform.SnapshotBytes` 的具名 slice | `platform_materialize_qspi_default → last snapshot pin release`；S；已含 SnapshotBytes，ledger 只列 slice，不额外加物理字节 |
| `qspi.option_scratch`；同时 prepared controller 的解析/selectedchannelinfo 最大 owned bytes 之和，old+new 同时准备则相加 | `uint8_t` / `<stdint.h>`；target private alignment/WS | `platform_prepare_qspi_options → publish/abort`；S；唯一属于 `Platform.InternalWorkspaceBytes`，不在 SnapshotBytes 重列 |
| `spi.segment_plan`；Σ(R_i*MaxSegments_i)，word upper bound 不扩大 descriptor 数；公共 Request 仅 quota | `os_spi_owned_segment`（含每段两方向 mapping 稳定信息）/ `drivers/typed/spi/spi_internal.h`；probe/IC | `spi_submit/transfer → quiesce/terminal`；R |
| `spi.target_queue_ref`；ΣR_i；只是排队引用，不复制 Request | `os_spi_queue_ref` / `drivers/typed/spi/spi_internal.h`；probe/IC | `spi_submit → dequeue/terminal`；R |
| `adc.batch_plan`；ΣBatchRequests_i | `os_adc_batch_slot` / `drivers/typed/adc/adc_internal.h`；probe/IC | `adc_capture/submit → full quiesce/terminal`；R |
| `adc.period`；ΣPeriods_i | `os_adc_period_slot`（含marker/state/lease索引，不含大 backing）/ `drivers/typed/adc/adc_internal.h`；probe/IC | `adc_start_stream → stop+last APP ReleasePeriod`；A/D |
| `adc.batch_raw`、`adc.period_raw`；分别 Σ `BatchRequests_i*align(BatchFrames_i*CaptureRawStrideBytes_i,RawAlignment_i)` 与 Σ `Periods_i*align(PeriodFrames_i*CaptureRawStrideBytes_i,RawAlignment_i)` | `uint8_t` / `<stdint.h>`；target selected capture path alignment/PB | `adc_capture/start_stream → quiesce+last lease`；R/A；normalize=1 与 canonical 分区独立保留 |
| `adc.batch_canonical`、`adc.period_canonical`；**仅 NormalizeRequired_i=1 的实例**分别 Σ`BatchRequests_i*align(BatchFrames_i*Channels_i*NativeStorageBytes_i,RawAlignment_i)` / Σ`Periods_i*align(PeriodFrames_i*Channels_i*NativeStorageBytes_i,RawAlignment_i)` | `uint8_t` / `<stdint.h>`；selected CPU path/PB；与 raw 不重叠的第二物理 allocation | `adc_normalize/decoder → terminal/last period lease`；R/A；normalize=1 raw+canonical 两个唯一 poolId 均计入峰值 |
| `adc.batch_canonical_view`、`adc.period_canonical_view`；**仅 NormalizeRequired_i=0 且 Configure 后 `get_raw_layout` 实证标准同址/同stride**；无 allocation count/bytes | 非物理 `aliasOf=adc.batch_raw` / `aliasOf=adc.period_raw`；无 C allocation type、无第二 target stride/placement | ADC decoder 持 raw backing 的同一引用至 terminal/ReleasePeriod；manifest alias row 只记录指向唯一 raw poolId，不输出第二物理 poolId、pool block、BSS 或重复 RAM 总额；条件不成立拒绝新配置/采集并恢复 |
| `adc.public_codes`；Σ `PublicCodeBuffers_i*max(BatchFrames_i,PeriodFrames_i)*Channels_i*4` | `int32_t` / `<stdint.h>`；target CPU path/PB | `adc_decode → batch terminal 或 ReleasePeriod`；R/A；同时 finite+stream 所需 buffer count 必须满足两承诺，不足拒绝 |
| `usb_host.device/interface/endpoint/port`；分别 ΣDevices_i/Interfaces_i/Endpoints_i/Ports_i | `os_usb_host_device_slot`/`interface_slot`/`endpoint_slot`/`port_slot` / `drivers/typed/usb-host/host_internal.h`；各 target probe/IC | `usb_host_enumerate/open_endpoint → detach/last child release`；D/A；EP0 已在 Endpoints 中 |
| `usb_host.endpoint_queue`；ΣEndpoints_i*QueuePerEndpoint_i | `os_usb_host_queue_ref` / `drivers/typed/usb-host/host_internal.h`；probe/IC | `usb_host_submit → terminal`；R；queue 仅 Request 引用，不新增 Request |
| `usb_host.descriptor`；ΣDescriptorBytes_i | `uint8_t` / `<stdint.h>`；byte stride/IC（枚举外存未 Ready 前必需） | `usb_host_enumerate → detach/last child`；D |
| `usb_host.iso_result`；ΣIsoRequests_i*IsoPacketsPerRequest_i；Requests/IsoRequests 均 Core.R 子配额 | `os_usb_iso_packet_result` / `include/nuttx/typed/usb-host.h`；target probe/IC | `usb_host_iso_submit → request_release`；R；无独立 ISO Request 对象 |
| `usb_host.request_plan`；ΣRequests_i；公共 R 引用 | `os_usb_host_owned_plan` / `drivers/typed/usb-host/host_internal.h`；probe/IC | `usb_host_submit → quiesce/terminal`；R |
| `usb_device.endpoint/queue`；ΣEndpoints_i / ΣEndpoints_i*QueuePerEndpoint_i | `os_usb_device_endpoint_slot`/`os_usb_device_queue_ref` / `drivers/typed/usb-device/device_internal.h`；target probe/IC | `usb_device_open_endpoint/submit → deactivate/terminal`；D/R；EP0 已含，不建第二 EP0 entity |
| `usb_device.descriptor`；ΣDescriptorBytes_i | `uint8_t` / `<stdint.h>`；byte stride/IC | `usb_device_bind_class → unbind/last child`；D；Bind 一次完整复制 |
| `usb_device.control_token/setup_report`；ΣControlTokens_i / ΣSetupReports_i | `os_usb_device_control_token`/`os_usb_device_setup_report_slot` / `drivers/typed/usb-device/device_internal.h`；target probe/IC | `usb_device_setup_ingress → class ack/stall+callback drain`；R/D；setup reliable delivery 只在 core 池计 |
| `usb_device.request_plan`；ΣRequests_i；Core.R 子配额 | `os_usb_device_owned_plan` / `drivers/typed/usb-device/device_internal.h`；probe/IC | `usb_device_submit → quiesce/terminal`；R |
| `camera.frame`；ΣFrames_i | `os_camera_frame_slot` / `drivers/typed/camera/camera_internal.h`；probe/IC | `camera_start → ReleaseFrame/last retire`；A/D；AppLeased 不回 Free |
| `camera.frame_payload`；Σ `Frames_i*align(MaxStrideBytes_i*MaxHeight_i,selected frame path alignment)`，**每帧先对齐** | `uint8_t` / `<stdint.h>`；selected DMA/cache path/PB | `camera_start/capture → ReleaseFrame`；A；NOPLAN 无隐藏 F+1 sink |
| `camera.ready_fifo/consumer_wait/capture_plan`；分别 ΣFrames_i/Consumers_i/HardwareCaptures_i | `os_camera_ready_ref`/`os_camera_consumer_wait`/`os_camera_capture_plan` / `drivers/typed/camera/camera_internal.h`；各 probe/IC | `camera_frame_complete/acquire/capture_submit → dequeue/wakeup/quiesce`；A/R；CaptureRequests 只是 Core.R quota |

上述多 type 同一行每种 type 都有独立 target probe 和独立 `poolId`（斜线分隔为同一公式组，manifest 中仍逐 ID 记录）；ADC `aliasOf` 行是**非分配引用**，不是第二个物理 poolId。§15.5/§15.5.1的私有 `os_*_slot/ref/plan/state` 类型除已经存在的公开 `os_usb_iso_packet_result`、`os_fmc_register_plan`、`os_fmc_init_command` 外，均为**拟新增**或待对拍当前局部私有实现的类型：只在表列 family owner header 定义一次；若当前 partial 源已有等价唯一真实类型，先按真实 type/header 改同一 catalog 与 probe，不并存两个“candidate/actual”池。USB 固定 owner 目录分别是 `drivers/typed/usb-host/host_internal.h`、`drivers/typed/usb-device/device_internal.h`，sensor 固定 `drivers/typed/sensor/sensor_internal.h`；FMC plan 公共定义在 `include/nuttx/typed/backend/fmc-memory.h`，现有 `struct fmc_bank/controller/os_memory_domain` 在 `fmc_core.c`，将其原样移至唯一 `fmc_internal.h` 后才能供跨工具 target probe。没有实际目标 C `sizeof/_Alignof` 与静态断言时不得使用候选名字自动通过 P5。`ProductProfileCompiler.ComputePools` 必须从 catalog 的 `countFormulaId` 求每一 row 的 CountPath/BytesPath，再与同代 C layout catalog 的 exact type probe 和 placement join；缺 count path、重复**物理** poolId、无 receiver 或未覆盖已选 owner 任一 row 均 P5 失败。`PoolLayoutCompiler.Place` 只放置 platform01 PB blocks，不自动生成任何 IC 私有池。ADC Configure 成功后、发布新配置/开始采集前取得 `get_raw_layout`；raw stride 超声明或 alias 条件失败时拒绝新配置发布与任何新采集，并按 ADC 既有控制恢复规则处理，**不声称 Configure 未执行硬件动作**。

#### 15.5.1 其余专业 owner 的 pool ledger

本表继续使用§15.5的 `Σ/R_i/S_i/IC/PB/WS/L` 定义。没有 `*_payload` 行的 family 如需 DMA/bounce，只能引用 platform01 已选 PB class（fieldMap 记录 class/path 和最大同时 reservation）；不能私自 malloc 或在任务栈生成大副本。每个选中 family 的 fixed per-device state 若已完全内嵌于 core `os_device`，其 catalog 的 `CountPath` 记 `alias:core.device` 并经 C offsetof 证明，不能又计一块独立 state；否则如下另列。这里明确选择独立 state，供目标 C owner 一致实施。

| poolId；count/bytes 公式 | 固定 C type/header；target probe/placement | 唯一 receiver；L |
|---|---|---|
| `dac.controller/stream/period`；Σselected DAC controllers / Σstream-enabled selected DAC / ΣPeriodSlots_i | `os_dac_controller_state`/`os_dac_stream_state`/`os_dac_period_slot` / `drivers/typed/dac/dac_internal.h`；逐 type probe/IC | `dac_open/start_waveform/acquire_period → last Close/Stop+lease release`；D/A。一个 period slot 包含 FREE/APP_FILL/QUEUED/HW marker/FIFO link，不另造相同 queue node。 |
| `dac.public_codes`；Σ`PeriodSlots_i*FramesPerPeriod_i*Channels_i*4`；finite另按同时 Requests 的 `MaxFiniteFrames_i*Channels_i*4` 预留 | `uint32_t` / `<stdint.h>`；selected CPU backing/PB | `dac_acquire_period/submit_waveform → consumed+quiesce`；A/R；period 与 finite 可同时活则相加，BORROW payload 不复制，COPY_TX 单列 Devices.CopyTxBytes。 |
| `dac.native_stage`；Σ`(PeriodSlots_i*FramesPerPeriod_i + R_i*MaxFiniteFrames_i)*native_frame_stride_i` checked aligned | `uint8_t` / `<stdint.h>`；selected DMA/cache path/PB | `dac_pack/prepare → hardware consumed/quiesce`；R/A；native stride 必须来自 backend 已验证 format 而非 Host 猜。 |
| `uart.transport_ring`；ΣRxRingBytes_i；`uart.rx_chunk` ΣRxChunkSlots_i | `uint8_t` / `<stdint.h>` selected RX path/PB；`os_uart_rx_chunk_slot` / `drivers/typed/uart/uart_internal.h` probe/IC | `uart_open_rx/produce → last ReleaseRx/Close`；A/D；ring 与 chunk lease metadata 是不同实体，AppLeased 不让 DMA wrap 覆盖。 |
| `uart.packet_payload/packet_slot`；Σ`PacketPoolCount_i*align(MaxPacketBytes_i,CPU pool alignment)` / ΣPacketPoolCount_i | `uint8_t` / `<stdint.h>` CPU PB；`os_uart_packet_slot` / `drivers/typed/uart/uart_internal.h` probe/IC | `uart_assembler_complete → ReleaseRx/AcquirePacket`；A/D；RAW 两者 count=0，packet pool 与 RX transport 是独立 backing。 |
| `uart.assembler/metadata_receipt`；Σselected DELIMITED_PACKET UART / Σ`PacketPoolCount_i*MetadataReceiversMax_i` | `os_uart_assembler_state`/`os_uart_packet_receipt` / `drivers/typed/uart/uart_internal.h`；逐 probe/IC | `uart_open_profile/complete_packet → Close / callback drain`；D/A；reliable metadata 可承诺 receiver 数，subscription 实体仍 core 计。TX owned result/COPY_TX 从 Devices 对应 bytes 池，不重列。 |
| `can.rx_frame`；Σ`S_i*RxFramesPerSession_i`；`can.filter` ΣFilterSlots_i | `os_can_rx_record`/`os_can_filter_slot` / `drivers/typed/can/can_internal.h`；逐 probe/IC | `can_receive/filter_add → dequeue/last filter Release`；A/D；open option queue 深度只能<=产品限额，未用 per-session 预留仍计峰值。 |
| `can.tx_receipt`；ΣTxReceiptSlots_i；`can.mailbox_marker` Σ真实 selected compiled mailbox 数（不让产品随意填） | `os_can_tx_receipt`/`os_can_mailbox_marker` / `drivers/typed/can/can_internal.h`；逐 probe/IC | `can_submit/backend_complete → terminal/quiesce`；R/D；FDCAN message RAM 由 BSP provider 唯一占用/报告，不在此 CPU 池复制。 |
| `i2c.message_desc`；Σ`R_i*MaxMessages_i`；`i2c.request_progress` ΣR_i | `os_i2c_owned_message`/`os_i2c_request_progress_slot` / `drivers/typed/i2c/i2c_internal.h`；逐 probe/IC | `i2c_submit/transfer → quiesce/terminal`；R；消息数组在 START 前完整复制/prepare，COPY_TX bytes 使用 Devices.CopyTxBytes，RX bounce PB 引用。 |
| `mtd.page_work`；Σ`PageWorkSlots_i*align(MaxPageBytes_i,selected path alignment)`；`mtd.stage` ΣPageWorkSlots_i | `uint8_t` / `<stdint.h>` selected page work PB；`os_mtd_stage_slot` / `drivers/typed/mtd/mtd_internal.h` probe/IC | `mtd_program/erase/read staged operation → sync/quiesce/terminal`；R；包特有 page/FTL 算法另由包同源 profile catalog 加具名 poolId/receiver，通用 MTD 不猜包 scratch。 |
| `block.scheduler_ref`；Σ`Devices.Requests_i`；`block.mapping` ΣMappingSlots_i | `os_block_queue_ref`/`os_block_mapping_slot` / `drivers/typed/block/block_internal.h`；逐 probe/IC | `block_submit/flush/discard → terminal/unmap`；R；ref 不复制 core Request，partition 共享介质 scheduler；forward parent 仍 core R 子配额。NorBlock FTL 属包 owner，不能藏在本 type 里。 |
| `display.surface/queue_ref`；ΣSurfaceSlots_i / ΣSurfaceSlots_i | `os_display_surface_slot`/`os_display_queue_ref` / `drivers/typed/display/display_internal.h`；逐 probe/IC | `display_acquire/present → surface idle+ReleaseSurface`；A/D；latch 完成不等 surface idle。 |
| `display.surface_payload`；Σ`SurfaceSlots_i*align(MaxSurfaceBytes_i,selected scanout path)` | `uint8_t` / `<stdint.h>` selected scanout PB | `display_acquire → ReleaseSurface`；A；实际 mode stride×height <=此上限，外存 Ready/scanout master 可达才允许该 mode。 |
| `audio.period/period_queue`；ΣPeriodSlots_i / ΣPeriodSlots_i | `os_audio_period_slot`/`os_audio_queue_ref` / `drivers/typed/audio/audio_internal.h`；逐 probe/IC | `audio_acquire/submit → period consumed或ReleasePeriod`；A/R；队列 ref 不复制 period。 |
| `audio.period_payload`；Σ`PeriodSlots_i*align(FramesPerPeriod_i*Channels_i*bytes_per_sample_i,selected path)` | `uint8_t` / `<stdint.h>` selected audio path/PB | `audio_acquire → consumed/quiesce/ReleasePeriod`；A/R；format/channel 从同代 config/caps 导出，未选择方向为0。 |
| `entropy.request_ext`；ΣR_i；`entropy.output_backing` 最大同时借用 bytes 不超过 Σ`R_i*MaxRequestBytes_i`，实际按平台 pool class reservation | `os_entropy_request_ext` / `drivers/typed/entropy/entropy_internal.h` probe/IC；`uint8_t` / `<stdint.h>` PB | `entropy_submit/get → health validated terminal/quiesce`；R；已失败 word 不发布有效 bytes，公共 Request 只 quota。 |
| `ethernet.packet_slot`；Σ(TxPackets_i+RxPackets_i)；`ethernet.ready_ref` ΣRxPackets_i | `os_net_packet_slot`/`os_net_ready_ref` / `drivers/typed/ethernet/net_internal.h`；逐 probe/IC | `net_acquire_tx/report_rx → TX terminal/ReleasePacket`；A/R；RX AppLease 不覆盖。 |
| `ethernet.packet_payload`；Σ`(TxPackets_i+RxPackets_i)*align(MaxFrameBytes_i,selected DMA/cache path)` | `uint8_t` / `<stdint.h>` PB | `net_acquire_tx/receive → TX terminal/ReleasePacket`；A/R；Dtx/Drx backend descriptor 归 BSP 真实 pool/report，`TxPackets>=Dtx`,`RxPackets>=Drx`；netdev 栈复制 buffer 是现有 NuttX pool，不在本行藏另一份。 |
| `sdmmc.metadata`；ΣMetadataBytes_i；`sdmmc.media_event` ΣMediaEvents_i | `uint8_t` / `<stdint.h>` IC；`os_sdmmc_media_event_slot` / `drivers/typed/sdmmc/sdmmc_internal.h` probe/IC | `sdmmc_probe/card_event → final enumeration/delivery`；D/R；动态卡身份占 core dynamic device 池，host Request 仍 Devices quota。 |
| `sensor.batch`；Σ`R_i*BatchFrames_i`；`sensor.event` ΣEventSlots_i | `os_sensor_sample_record`/`os_sensor_event_slot` / `drivers/typed/sensor/sensor_internal.h`；逐 probe/IC | `sensor_submit/sample/report → terminal/event drain`；R/D；channel 数由 selected config/caps 核，<=32。 |
| `timer.event/capture`；ΣEventSlots_i / ΣCaptureSlots_i | `os_timer_event_slot`/`os_timer_capture_slot` / `drivers/typed/timer/timer_internal.h`；逐 probe/IC | `timer_arm/report_capture → dispatch/drain`；D/R；base/channel 取图/真 caps，公共 Request/Subscription 不复制。 |
| `rtc.alarm`；ΣAlarmSlots_i | `os_rtc_alarm_slot` / `drivers/typed/rtc/rtc_internal.h`；probe/IC | `rtc_set_alarm → fired/cancel+quiesce`；R/D；calendar 查询无需 alarm slot。 |
| `pwm.base/channel`；选中规范图唯一 base/channel 数；`pwm.reload` 每 base 一个 pending reload | `os_pwm_base_state`/`os_pwm_channel_state`/`os_pwm_reload_slot` / `drivers/typed/pwm/pwm_internal.h`；逐 probe/IC | `pwm_open/configure/reload → last Close/边界完成`；D/R；图与真 channel 映射唯一，不要新数值输入。 |
| `watchdog.state`；选中 watchdog 实例数 | `os_watchdog_state_slot` / `drivers/typed/watchdog/watchdog_internal.h`；probe/IC | `watchdog_open/system handoff → safe stop/last Close`；D；不可停 Running owner 未安全交接不得回收；无 Request 型操作，不造 quota。 |
| `fmc.plan_bss`；**实际链接数组** `g_plans[NONZERO(OS_CFG_FMC_BANKS)]`，count=`max(1,OS_CFG_FMC_BANKS)`；若 FMC module 完全不链接则0 | `os_fmc_register_plan` / `include/nuttx/typed/backend/fmc-memory.h`；真实 target `sizeof/_Alignof` probe（现静态断言 sizeof208），BSS/IC | `os_typed_fmc_initialize/merge_shared_plans → 下次安全复用`；BSS 直到系统退出不释放；`g_plan_busy` 串行复用，不能把同一块另记 `fmc.merge_scratch` WS。 |
| `fmc.bank_bss`；实际 `g_banks[NONZERO(OS_CFG_FMC_BANKS)]`；count 同上，P5/Load 还须核 `oldLiveBanks+newTargetBanks<=OS_CFG_FMC_BANKS`（启用时） | `struct fmc_bank` 当前声明于 `drivers/typed/fmc/fmc_core.c`；为唯一 layout catalog 将**该定义原样移至** `drivers/typed/fmc/fmc_internal.h` 并在目标 C probe，BSS/IC | `os_typed_fmc_controller_attach → discard/最后 epoch 引用 drain`；可变 actual state、command_cursor、target 引用长期由 FMC runtime 修改，绝非 frozen snapshot；旧 bank 未释放时新 bank 仍需另外空槽，满则拒绝新 attach。 |
| `fmc.controller_bss/domain_bss`；实际 `g_controllers[NONZERO(OS_CFG_FMC_CONTROLLERS)]` / `g_domains[NONZERO(OS_CFG_FMC_OBSERVER_SESSIONS)]`，物理 count 各按 NONZERO；准入需 `oldLiveControllers+newControllers<=OS_CFG_FMC_CONTROLLERS` | `struct fmc_controller`/`struct os_memory_domain` 当前位于 `fmc_core.c`，同样原样移至唯一 `drivers/typed/fmc/fmc_internal.h` 后逐 type target probe；BSS/IC | `controller_attach/memory_domain_open → discard/Release`；D/A；数组物理占用按链接 count 常驻，observer quota 不复制 core Session。 |
| `fmc.fixed_bss`；实际 `g_command` 一份、`g_plan_busy` 一份、`g_fmc_lock` 一份 | `os_fmc_init_command` / `include/nuttx/typed/backend/fmc-memory.h`、`bool` / `<stdbool.h>`、`mutex_t` / `<nuttx/mutex.h>`；各真实 target probe/BSS/IC | FMC 模块静态初始化→系统退出；不是每次事务新 scratch，也不随 snapshot 切换释放。 |
| `fmc.option_snapshot`；每代实际 `os_fmc_options` aggregate及 targets/timings/sequences/commands 已物化字节 | `os_fmc_options`/`os_fmc_target_desc`/`os_sdram_timing`/`os_fmc_async_timing`/`os_fmc_init_sequence` 来自 `include/nuttx/typed/fmc.h`，`os_fmc_init_command` 来自 `include/nuttx/typed/backend/fmc-memory.h`；各 count 从同一 span，逐 type 目标 C probe、checked aggregate alignment，`Platform.SnapshotBytes` 唯一具名 slice | `platform_materialize_fmc_default → last snapshot pin release`；S；只读选项/target default 在 snapshot，bank runtime/plan BSS 均不在其中。 |
| `console.record`；selected Consoles数（有本服务时`OS_CFG_CONSOLES_COUNT`） | 实际`g_console_records[]`的`struct os_console` / `drivers/typed/services/private.h`；目标C probe/BSS/IC | `os_console_open_uart → os_console_release`，Close/FD/Shell/ref未归零不回收；一个Console记录只计一次。 |
| `console.packet_slots`；Σ`(QueueCount_i+PacketLeases_i+ReadDescriptions_i+ShellWorkers_i)` | 实际`g_console_slots[]`的`struct os_console_packet_lease` / 同一`private.h`；目标C probe/BSS/IC | 单个slot在copying/queued/app lease/FD cursor/Shell处理之间复用，至最后lease/cursor归还；这是唯一packet metadata数组，不另分配queue_ref/lease/read_cursor/worker四套metadata。UART ReleaseRx失败若由slot留`source_lease`，该slot继续占用直到安全归还；若实现引入独立retained storage须另列真实pool。 |
| `console.payload`；Σ`(QueueCount_i+PacketLeases_i+ReadDescriptions_i+ShellWorkers_i)*align_up(PacketBytes_i,OS_CFG_CONSOLES_PAYLOAD_ALIGNMENT)` | 实际`g_console_payload[]`的aligned `uint8_t` / `console.c`；alignment来自所选目标C catalog，BSS/IC | 每slot一份bytes，`console_rx_copy → last packet lease/FD cursor/Shell drain`；queued限额仍仅QueueCount，额外slot不扩大queue。 |
| `console.fd_desc`；Σ`(ReadDescriptions_i+WriteDescriptions_i)` | 实际`g_console_fd_descs[]`的`struct os_console_fd_desc` / `private.h`；目标C probe/BSS/IC | `create_stdio_fd → last shared description close`；dup共享description与partial cursor，不复制slot。 |
| `console.poll_waiter`；ΣPollWaiters_i | 实际`g_console_poll_waiters[]`的`struct os_console_poll_waiter` / `private.h`；目标C probe/BSS/IC | `poll setup → teardown`，保留description pin；`pollfd`实体不复制。 |
| `console.lock`；启用本服务时一份 | 实际`g_console_lock`的`spinlock_t` / `private.h`；目标C probe/BSS/IC | 全局服务锁，静态初始化至服务退出；不按Console实例倍增。 |
| `shell.instance`、`shell.command_slots`；分别 ΣShellInstances_i / Σ`ShellInstances_i*ShellCommands_i` | `os_shell_record`/`os_shell_command_slot` / **唯一拟新增** `drivers/typed/services/shell_internal.h`；逐 probe/IC | `os_shell_create → os_shell_release`；Created/Closed 未 Release 仍占；内置 ls 占每 Shell 一个 command slot，Register 不超过其上限 |
| `shell.worker_control/argv/line/ls_scratch`；分别 ΣShellWorkers_i / Σ`ShellWorkers_i*ShellArgv_i` / Σ`ShellWorkers_i*ShellLineBytes_i` bytes / ΣShellWorkers_i | `os_shell_worker_control`/`os_shell_argv_slot`/`os_shell_scratch` / 同唯一 `drivers/typed/services/shell_internal.h` 逐 probe/IC；line `uint8_t`/`<stdint.h>` IC | boot 预建 worker → 系统退出删除；Start bind→Close drain unbind/park；只有一个 Running 的实际 scratch/argv，而不是每 Created Shell 一份。fixture 的 ls 560+256+128 不作目标 stride |
| `shell.worker_stack/kernel`；分别 Σ`ShellWorkers_i*align(ShellWorkerStackBytes_i,targetStackAlign_i)` bytes / ΣShellWorkers_i 个真实 NuttX 线程附加对象总上界 | 静态 aligned `uint8_t`/`<stdint.h>` caller stack IC；TCB/group/env/file/wait object 按目标 NuttX 对应 C type、实际 KMM delta catalog，IC | core06 early internal-heap `kthread_create_with_stack` → 完整系统退出 drain/delete；Start 不创建线程或改 KMM placement；细则见services01 §8.6 |

| `console.fd_inode`；Console软件FD服务被选中且链接时一份 | 实际`console_fd.c:g_console_fd_inode`的`struct inode` / `<nuttx/fs/fs.h>`；目标C probe、mutable data/IC | 服务初始化→最后软件FD/服务安全释放；单个静态软件inode，不按description或Console实例复制。`g_console_fd_ops`是const operations表，按最终map的ROM/rodata类别单列，不按IC inode或Console实例重复收费。 |
| `shell.fixed`；Shell服务被选中且链接时固定六个物理site | 实际`shell.c:g_shell_lock`(`mutex_t`)、`g_shell_start/g_shell_exit_hold`(各`sem_t`)、`g_shell_workers_created/g_shell_workers_active`(各`bool`)、`g_shell_worker_count`(`uint32_t`)；各用目标C真实type/声明probe，BSS/data/IC | boot parked worker建立→完整停止；这些是一个服务级固定同步/状态组，不按ShellInstances或ShellWorkers倍增。 |
上述行按当前实际物理`g_console_*`数组唯一计费；当前`console.c`在模块已链接时对某些零count数组使用`CONSOLE_ALLOC(0)=1`结构占位，TargetAbi/最终map应按实际链接bytes单列，循环/逻辑容量仍为0。为probe将类型从当前`private.h`原样移到唯一`console_internal.h`可以，但不得同时保留两份定义或虚构四套metadata。

SDK的唯一selected-service物理site inventory须将`console.fd_inode`和`shell.fixed`上述实际symbol/type与其余§15.5服务row一并交TargetAbi、P5 poolLedger及最终map；选中而缺site/重复poolId即失败，不再由本页维护第二份独立实际布局。Core的`g_console_admissions[]`属于Core选中owner inventory，不能再计入Console。

Console九个原字段仍沿本页§15的唯一表，`PollWaiters` 与services01 §8.6三字段分别增加 poll slot、Created Shell/worker 预算，不改变 packet bytes/queue 间的别名关系。生成器须逐项在 manifest.poolLedger 记录 `poolId,owner,sourceFields,countFormulaId,typeHeader,typeName,targetStride,targetAlign,placement,receiver,lifetime,oldLive,newRequired,bytes`，IC 求和加 PB 的 **真实物理 class/backing** 求和，WS 只按唯一 slice 计。缺单项即编译失败，不能用“专业池由实现者补充”跳过。

### 15.6 容量、mode、切换与最低验收

`board.cs`/typeddefault 选择功能/mode、连接和真实编译 adapter；profile 只定产品同时预留数；BSP compiled catalog/真实 backend caps 限硬件。这三者的关系按 P2（选中目标与 native cap）→P5（产品 typed 容量、layout、峰值）→MCU configure/open 二次验证，绝不从运行 `os_*_capabilities` 的**产品投影值**绕回来证明输入。未编译 mode 或无真实 native cap 明确拒绝，不改选 PIO/软件 CRC/临时 heap。未选择 family 的 typed API 对缺设备按公共查找/类型错误拒绝，所有其池 count=0；0 的可选容量在 API 准入时返回既有 Unsupported/NoMemory 语义，不发生静默 fallback。

`typeddefault` 在 publish 前 eager 物化所有选中专业 default aggregate、typed view、索引和 owned 附件；实物进入对应 `Platform.SnapshotBytes` 的目标 C layout账。切换先停受影响设备的 source、Request、Subscription、lease，保持不可安全归还的旧引用；候选新 profile 的每个池按表算 `oldLive+newRequired`。**总峰值**还必须同一时点相加 `SnapshotCount*SnapshotBytes + Reports*ReportBytes + PublicationFrames*frame_stride + PreparedPlans*PlanBytes + ParserBytes + InternalWorkspaceBytes`、core/resource/service/professional全部 IC 池、Console/Shell 内部栈和真实 NuttX TCB/group/env/file/wait object、以及SoC固定emergency栈和实际落IC的BSS/data/向量/诊断site；ROM code/constant/向量按ROM窗口独立核；不存在已证明互斥则不取 max。Publication frame 的 frame_stride 按正式 tooling §15 已定目标 C 公式，含 `P=Core.PublishedPaths` 的 path/map/state/graph/view/stage，对外只 pin 同一 frame，**不**塞入 SnapshotBytes 或复制 stable Device/Resource；`Reports>=PublicationFrames=F`。有 R 个 retired frame 仍被 pin 时再发布需 `F>=R+2`，并有同数可用 report、snapshot payload 与组件槽；report pin、旧 PB/ADC/Camera/QSPI payload 引用都进入 `oldLive`，不能只保留专业 metadata。SoC emergency 真实 placement/链接布局由 target catalog+link map 给出，是不可由 board/profile 削减的 IC 固定项；不能拿 PB 未 Ready 的外 RAM 充 IC。P5 超 `InternalCriticalBytes` 拒绝发布，MCU load 再按真实物理地址/高水位核。若确实无法暂停 XIP/正在占用的 mapped view，旧代继续占槽并按 QSPI owner Busy/Unsupported 阻止切换，不能凭表内“预算够”强停。

ADC `get_raw_layout` 必须在 Configure 成功后、publish 新配置/任何新采集前取得；raw stride 超 profile、normalize=0 不满足真正 canonical alias 或 target PB 无适配时拒绝新配置发布和采集，按 ADC owner 的原控制恢复语义处理，恢复不成保留真实故障状态。此路径**只保证零新采集**，不宣称 Configure 零硬件动作。

最低机器验收只覆盖会破坏此合同的交界：选中core与包capacity字段的`SourceFieldKey`唯一/可逆、strict variant与selector拒绝歧义及旧SPI错误selector；逐pool的目标C layout/manifest/静态断言和oldLive+newRequired峰值对拍；SPI只按真实native限、QSPI mapped lease总数及command真实三重上限、ADC Configure后raw-layout/alias拒绝；Shell两Created一Running与预建worker复用。生成、目标编译、.su/map与板上栈高水位属于后续集中大节点验收，本节不要求先测完才允许实施源码。


### 通用器件包的完整交付

包机制适用于以后按需加入的器件，参考[源码索引](../implementation/04-migration-inventory.md)，不要求本次迁移全部历史驱动。每个选中包交付schema生成Host Add/options/typed角色、native唯一实现、注册导出、CMake依赖和配置fixture；未选包不链接不分配资源，选中缺包则拒绝。源码范围、初始化/卸载和消费者责任归[迁移契约](../implementation/03-driver-consumer-migration.md)。


### Storage容量接收与公式

`Storage.Mounts`和`Storage.FsBytesPerMount`由同一product-profile reader投影为`OS_CFG_STORAGE_MOUNTS`、`OS_CFG_STORAGE_FS_BYTES_PER_MOUNT`，fieldMap分别指向`fs_typed_storage`槽表和每mount FS allocator；不是board.cs用户选项、不是wire字段。Mounts>0时峰值增量为`align_up(sizeof(storage_manager),A) + Mounts*(align_up(sizeof(fs_typed_storage),A) + align_up(FsBytesPerMount,A))`；fs_typed_storage实际stride包含其内嵌inode、gate、错误与cleanup工作项。manager常量ops/table为只读code/rodata单列ROM，不充作RAM池。cookie header+Mounts*pin stride从既有Services每服务cookie配额接收；Services总公式已经计其字节，不能再次加Storage峰值。注册metadata及静态consumer深复制仍由Services池计，source graph为已有pin引用不复制第二图。

FsBytesPerMount覆盖所有同时保留FS私有对象/cache的峰值，FS原heap分配在typed模式改从该slot预算allocator获取并在commit归还；不包含已经单列的typed Session/Request和器件FTL scratch，避免双计。失败/cleanup占slot直至安全释放，不能绕预算保留heap孤儿。disabled Storage为0时manager/槽/pin专用增量为0，上述完整SPI fixture峰值10976B不变。NXFFS同时最多1 mount由gate约束，不能把其单实例全局内存另放账外。

新增容量验收：Mounts=2、FsBytesPerMount=1024，使用验收catalog的manager64/slot256/header32/pin16且A=8时Storage私有增量=2624B，Services.CookieBytesPerService至少64B；此处64B仍只计Services一次。实际target stride不同必须按真实catalog重新生成，不套用fixture常量。Mounts=0且FsBytes非0、cookie63、slot池满、FS申请超过1024均明确拒绝；销毁失败保slot，不追加无预算context。


Source-package首构建catalog语义：本文生成前的compiled/binding/target catalog表示由选中包声明和resolved Kconfig确定的计划编入集合，不是已完成链接证明。包缺声明在Host拒绝；已声明但源码缺实现/ABI不符由后续编译链接拒绝；运行catalog只来自最终固件。权威时序与preconfig路径契约见[模块§2.1](../implementation/05-module-packages.md)。
