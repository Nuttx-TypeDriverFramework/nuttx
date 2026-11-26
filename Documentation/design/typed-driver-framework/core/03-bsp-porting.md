# BSP接入、typed backend与architecture critical hooks

Contract version：1.0。状态：产品设计候选，尚未批准实施。

## 1. 职责与唯一接口权威

本模块拥有BSP启动接入、SoC clock私有binding解码和architecture critical-hook注册/执行契约。每family的完整backend ops、计划/完成结构与注册方法由其专业文档拥有；provider lease归core06，专业provider ops由[core07](07-platform-resource-providers.md)拥有；memory/cache报告与hooks由[platform01](../platform/01-memory-master-dma.md)拥有；候选description和切换token由[platform02](../platform/02-device-tree-dynamic-config.md)拥有。此处不定义void* Execute或第二份DMA/cache/clock策略。

BSP职责是报告真实resources/能力、转发专业硬件操作、可靠观察进度/quiesce与执行必要errata。framework负责Session、Request、可靠callback、资源调度、buffer/cache/bounce策略和回滚。薄不等于忽略硬件完成语义；HAL成功只代表其真实阶段。

分层为 `Common framework → SoC driver/binding → Board BSP → HAL/LL/hardware`。通用层描述clock目标与可观察能力，SoC driver知道实际PLL、VCO、电气、寄存器和厂商约束；Board BSP注册真实实例、资源与report并薄转发。固定或boot/factory配置clock不要求存在PLL，更不要求提供虚假的apply/disable成功stub。

所有厂商和外设均以应用只调用专业typed API、Board包声明真实接线及板级事实为边界；SoC/BSP适配优先直接调用所选厂商已pin的HAL/SDK函数完成硬件配置、传输及观测，缺少合适HAL接口时优先使用该厂商LL/CMSIS。只有明确的功能缺口、资源所有权或时序/完成语义冲突，才在对应芯片私有实现中直接操作硬件，并记录冲突和保留的完成/静止证据；不能把相同寄存器逻辑移入另一wrapper充作库调用。此规则不引入通用HAL接口，也不转移framework的DMA映射/cache/quiesce、Request生命周期或OS IRQ调度所有权。

每个厂商包的私有 Host typed 配置 DTO 应按其已 pin 固件库真实配置输入尽量对齐字段名称、嵌套、单位及枚举语义；目标库可以采用 struct、表或函数参数，不假定 STM32 HAL 风格。其 private adapter 从同一已验证配置图得到 native 初始化输入并实际 Observe，公共 family 合同不引入某一家字段。公共协议速率等目标由对应 owner 保留；分频、timing、共享 RAM/路由等 native 字段由包按已选事实 checked 派生，不能与应用输入双写。handle 的 Instance/State/Lock/DMA 指针/回调等执行状态属于 native context，不成为 board.cs 配置项。精确编译库版本、字段来源和转换规则随包 pin；Host 生成的厂商 C 初始化器与现有 canonical C/DTB 同源，C struct 内存布局不充当二进制 ABI。规范见[Host §1.1](../tooling/01-host-platform-config-compiler.md#11-厂商配置字段对齐与单源生成)，H7 示例见[port §7](../ports/stm32h7-clock-binding.md#7-厂商字段对齐示例)。H723 编译期 MPU、FPU 与缓存策略见 [port §8](../ports/stm32h7-clock-binding.md#8-h723-复位时的-mpufpu-与缓存)。

### 1.0 BSP实例导出与Host生成边界

厂商BSP维护者只在其库内声明实际可用的具名实例、家族/角色、支持能力及已存在的typed adapter入口。例如UART实例支持异步UART、可选LIN与哪些传输模式；支持LIN的事实不等于公共UART字节接口已实现LIN协议，未交付对应专业binding时Host选择LIN仍Unsupported。实例数量由这些声明计数，不另外手写“几路”后又维护另一清单。包内机器输入仅须为这些真实具名实例提供StableName、现有binding与专业typed schema的SourceKey/SourceField引用；类型、单位、必要性仍由原schema拥有。薄实例/事实输入的私有文件形状由API/Host/SDK实施者协同决定，不另建通用SocSilicon/CpuFact/PeripheralFact事实DSL，也不复制module.json中的adapter/Kconfig身份。原生地址与数值复用已pin目标编译器/TargetAbi通道读取，逻辑CPU index等已批准typed值可直接声明；未编入的绑定或未完成专业wiring不导出Host Add工厂。RCC/UART/SPI寄存器地址、bit mask、HAL handle与IRQ实现继续由厂商C库私有拥有，不重新抄到C#描述库。

P0目标身份/预算不要求BSP另报Devices、Resources、Sessions、Requests、ReportRecords或ConfigBytes六个软件hardcap。Host从早期C# ChipSelection/Board声明及其derived SoC/Board module pin、精确芯片profile与已pin专业typed事实取得静态身份/期望silicon；BoardRevision可为明确unknown、已pin静态生产约束或可读ID预期规则，Host不冒充板上读取。内部关键RAM的gross ceiling由已选BootOnly内部backing窗口与linker MEMORY交集去物理别名后求，固定BSS/worker/emergency栈/早期KMM在Host唯一P5 ledger逐项计而不从ceiling预减；最终map和运行BSP actual分别验证布局与芯片/Ready。权威投影与manifest evidence见[Host §3/§15](../tooling/01-host-platform-config-compiler.md)。

SoC native HAL数值/语义route关系、Board PCB wiring及专业schema各有唯一owner；C#声明是硬件选择权威。schema generator合成只读Host目标实例/能力manifest和C注册catalog；能力常量、family/role和binding版本不能在C#、C各维护一份。实际运行值仍由BSP Observe报告，不由静态manifest代替。声明中的adapter符号必须由C编译器/linker按精确类型解析，不能把Host字符串拼成函数名或让配置输入提供函数指针。

```c
/* BSP内部生成注册catalog，不是wire ABI或应用API。 */
typedef struct {
  const char *stable_name;
  os_family_id family_id;
  uint32_t binding_id;
  uint32_t role;
  os_result (*register_instance)(os_descriptor_id descriptor);
} os_bsp_instance_export;
```

register_instance是厂商必须实现的精确C适配入口：仅将该真实实例的ops/context通过既有family/backend或provider注册API绑定descriptor，不启动外设，不建立第二生命周期。返回失败遵循既有注册错误；无已编译入口则产品链接失败/Host目标能力不支持，生成器不凭声明实现HAL驱动。其private context直接引用库内真实HAL/LL实例，不从board.cs取得寄存器地址。

生成初始化胶水在既有os_bsp_boot_ops.register_providers/register_family_backends中按拓扑调用所选catalog入口，descriptor取同代生成identityMap，核对family/binding/role；未启用实例不注册。输入DTB只选择已编译实例，不解析动态符号或函数名。C/DTB静态字段中的register_base/register_length如果保留，仅由厂商已有库事实生成/核对，Host可不携带并由该适配入口使用私有事实；板配置DTO不得开放setter或要求复制地址。普通Host只运行配置编译器，不执行目标C库/真实BSP初始化。

SoC语义native来源采用包内封闭 `.def`：SOC_VARIANT定义精确vendor define/model/package关系，SOC_PAD/SOC_INSTANCE及资源port/output、合法signal/pad/profile行定义其精确成员关系，数值只引用HAL/CMSIS；Host importer固定格式唯一见[Host §4/§15.1.1](../tooling/01-host-platform-config-compiler.md)。Board只在C#选择实际PCB pin、part、source及IRQ/DMA等允许资源；生成neutral pin与native selection同代。旧Board39宏及optionTemplate手填pin表仅迁移输入，完成parity后移除或改生成alias，不能作为运行fallback。HAL AF编码范围不等于signal/package legality；actual provider/driver是否Ready始终Observe。

### 1.0.1 外接驱动包与组合实例

外接包复用相同schema/catalog/registry，不要求由BSP预置实例。每个接入包交付：固定版本的连接/参数schema及稳定binding身份；同源生成Host typed options/Add工厂；精确typed的C注册adapter声明及对应native源/构建目标；能力/依赖规则及停止/重配约束。Host项目引用先提供包定义；早期C#声明选精确chip/Board/器件并冻结，唯一resolver据芯片CPU事实选公共arch模块/兼容工具链并派生本固件内部ARCH/CHIP及binding/native宏集合，再与仅供人工选择OS软件并验证派生能力的resolved Kconfig及实际probe核对；运行board.cs不下载插件、不动态加载目标代码。包可被不同厂商BSP共享，业务依赖只接受专业typed引用，例如W25接SPI target，NOR block适配接MTD，不包含厂商RCC地址或HAL类型。

BSP实例导出表仍用于固定控制器。应用创建的外接实例由生成胶水根据同一normalized graph为每节点生成对包已声明adapter的直接typed调用（实现和类型随后由编译链接核验），传入生成descriptor、完整parent device身份与同源typed配置；不是把可变父依赖塞进BSP固定无参context，也不是增加通用void* Execute或动态反射工厂。具体W25/NOR block签名及内部FORWARDED=4执行契约见各family页；两者compiled binding固定为逻辑转发，不注册虚假的物理DMA能力，父typed API链在SPI层才取得实际DMA计划；缺失符号在链接失败，包/版本不在目标catalog时Host先拒绝。

注册按控制器→SPI target→MTD→block依赖拓扑建立，不等于硬件Ready；真实Activate/识别/能力核对成功后才发布子节点Ready。父资源及Session依赖由core06同一图管理；停止/重配逆序先freeze/flush block消费者、quiesce MTD操作，再归还SPI请求/lease及停控制器。任一步失败保留该节点与完整父依赖，旧generation引用不重新绑定；不在包内部另建生命周期或身份树。生成的每个包实例也受产品Devices/Resources/Requests预算约束。

## 1.1 SoC clock私有binding解码接口

```c
typedef struct os_clock_private_payload os_clock_private_payload;
typedef struct os_clock_private_config os_clock_private_config;
typedef struct {
  os_abi_header abi;
  uint32_t binding_id;
  uint16_t schema_major;
  uint16_t schema_minor;
  uint32_t source_byte_length;
  uint32_t source_default_index;
} os_clock_private_config_info;
typedef struct {
  os_abi_header abi;
  os_result (*decode)(void *context,
                      const os_platform_binding_options *options,
                      os_clock_private_payload **out);
  os_result (*destroy)(void *context, os_clock_private_payload *payload);
} os_soc_clock_binding_ops;

os_result os_soc_clock_binding_register(uint32_t binding_id,
                                        uint16_t schema_major,
                                        uint16_t schema_minor,
                                        const os_soc_clock_binding_ops *ops,
                                        void *context);
os_result os_clock_private_config_decode(const os_platform_binding_options *options,
                                         os_clock_private_config **out);
os_result os_clock_private_config_acquire(const os_clock_private_config *config,
                                          os_clock_private_config **out);
os_result os_clock_private_config_get_info(const os_clock_private_config *config,
                                           os_clock_private_config_info *out);
os_result os_clock_private_config_get_payload(const os_clock_private_config *config,
                                              uint32_t expected_binding_id,
                                              const os_clock_private_payload **out);
os_result os_clock_private_config_release(os_clock_private_config *config);
```

options身份/字节extent和snapshot getter由platform02拥有。PRIVATE binding ID最高bit为1，但framework只按完整catalog ID匹配已编译decoder，不拆位猜厂商；ID/major重复注册ConfigConflict。表/context永久有效，Normalize只调用与catalog版本兼容的decoder。decode无硬件副作用，将所有私有字段深复制到SoC受控pool；出错out=NULL，不保留调用者buffer。

Load成功的snapshot持有config附件及compiled binding引用；config只持独立深复制payload和来源metadata，不反向持snapshot/options，避免自持环。decode完成后input options可Release；provider prepared plan通过Acquire持config到quiesce与ReleasePlan后，snapshot关闭不会使plan参数悬空。最后config引用释放才destroy私有payload；Destroy失败保留受控引用并报告失败，不能释放还被driver使用的池块。

get_payload仅SoC driver内部调用，expected_binding_id不符TypeMismatch，输出typed opaque payload借用到该config引用结束；framework不读取、memcpy或执行其中的PLL/vendor字段。epoch一致性由外层snapshot/prepare source_epoch检查，payload本身不冒充actual report。config info提供来源binding/schema/default/实际输入长度，保留可追述性而不暴露厂商参数到common ABI。

仅FrameworkTransaction-owned的core07 provider.prepare消费neutral goal、logical outputs与该私有config，返回opaque os_clock_prepared_plan；寄存器参数/频率求解在SoC driver。没有private选项的fixed provider不注册decoder，只报告Caps/Observe；不可运行改变的目标在硬件前Unsupported（或具名requires-boot detail），OS不负责写OptionBytes或工厂设置。

## 1.2 NativeStartup与普通provider activation的分界

本文S表示customer根目录下modules/ST/soc/stm32/h7，B表示modules/ICS/boards/ics-stm32h723zg；与NuttX根同级。

以下启动执行合同由本页独占，Host程序/reference/factory签名唯一在[Host §2/§9.2](../tooling/01-host-platform-config-compiler.md)。声明与probe在PC无硬件动作；生成后的MCU reset例外先执行build-owned early program，然后Load仍是纯数据验证。

**批准的启动合同。** H723 启动 PLL1 属于 NativeStartup。板作者在 board.cs 选择 ST 包提供的时钟方案和板上实际参数（例如晶振）；ST 的 Host 生成器验证选定料号及工作点，将唯一解析结果生成为 C 宏。BuiltIn 和 ExternalDtb 均须生成这些宏并随固件编译。ST 的原生复位时钟驱动在普通配置可读之前消费宏，执行一次供电、Flash 和时钟的有序切换并读回。若使用常量结构或 [Host §7](../tooling/01-host-platform-config-compiler.md) 定义的生成 C 单元，其初始化值引用同一头中的宏。板包只作硬件选择和接线，通用 Host 调度所选包的生成器；寄存器编码、HAL/LL 调用和硬件步骤归 ST。

普通静态描述、外部启动 DTB、额外导出的 DTB 和运行中候选均省略此启动 PLL 程序及其私有编程参数。普通设备仍可引用既有 CPU、PLL1P/Q 和总线时钟输出；普通平台加载后由 provider 读取已建立的状态。FMC 等消费者申请资源时不会重放该程序。改变启动 PLL 需重新生成并编译固件。两种模式的最小介质引导及流程示例见[启动来源设计](../tooling/03-device-tree-to-csconfig.md)。

### 1.2.1 执行owner与phase

NativeClockProgramDescriptor has a package-private, generated immutable ownership field `ExecutionOwner = NativeStartup | FrameworkTransaction`, from the sole SoC semantic/program catalog, plus its physical clock-controller/output identities. ClockProgram exposes a read-only `ExecutionOwner:ClockProgramExecutionOwner` for package diagnostics; `ClockProgramExecutionOwner` has those two names. The app cannot set it. Existing ClockChangePhase BootOnly/Runtime applies only to real framework changes at a framework-owned node; it cannot upgrade a NativeStartup program to a live transaction. An ordinary immutable provider has no program requirement. No extra canonical C clock field or public provider ABI is needed for this Host/native build ownership distinction.

For selected H723:

- PLL1 source/M/N/P/Q/R/fraction/range/voltage/Flash preparation and CPU root selection belong to **one NativeStartup program** selected in C# via Pll1.UseProgram. The program's required CPU/bootstrap outputs keep it in the build even when all optional FMC endpoints are disabled. CPU startup is not discovered only from FMC dependency expansion.
- Source HSE nominal/tolerance/startup is the Board mounted-source fact. SoC HAL numeric constants and primary model constraints come from the probe. Current Board hardcoded PLL macros and board_clock_init authored values are migration inputs only; after migration they are generated aliases/consumers of the P6 artifact, not another source defining different numbers.
- PLL1P/CPU and PLL1Q share that physical early owner. Later logical output providers read actual source/dividers/ready state and validate expected state, with SELF_STARTED/ALWAYS_ON/FIXED_RATE and no later prepare/apply/release plan for the shared PLL. The fixed property is **fixed in the running epoch**, not physically unprogrammable silicon.
- FMC ClockInput can choose the already established PLL1Q output, with a BootOnly FMC gate/mux operation owned by the FMC clock provider. Its native implementation must verify the expected parent and cannot program/restart PLL1 through HAL_RCCEx_PeriphCLKConfig or any other shortcut. Acquiring that source creates/retains a logical reference and Observe requirement only.
- Other chips/programs genuinely owned by framework Boot/Runtime keep their existing prepare/apply/Observe/safe-hook behavior. A truly immutable fixed/self-started chip needs no ClockProgram at all.

### 1.2.2 生成依赖与唯一reset执行

The order is early C# declaration → native constants/layout/constraint probe → deterministic program resolution using the selected Board source → P6 generation of the early artifact → native compile/link → reset/native startup. The probe never needs the selected generated early clock artifact. Probe headers must separate immutable SoC/HAL ABI/constraint exports from Board selection-derived clock values; former Board.h/PLL frequency probe rows become symbolic selected-program outputs resolved after probe or generated aliases consumed only by firmware. A probe depfile containing the P6 early program/profile header is rejected. No fake frequency is inserted to break a cycle.

Current source trace is explicit: `S/native/chip/stm32_start.c::__start` establishes its internal reset stack, clears BSS/copies data and optional RAM functions, then calls stm32_clockconfig (:265). `stm32_rcc.c` calls stm32_board_clockconfig for the selected custom path; current `B/native/board/src/board_clock_init.c` implements it. This existing early call becomes the **single consumer** of the generated native-startup program. It does not first execute old hardcoded setup and then execute another HAL/SystemInit plan. Selected typed rcc_enableperipherals paths must not initialize optional providers outside their later graph owner.

The early executor's contract is concrete: internal initialized stack/data and internal-safe code only; no heap, scheduler task, external RAM, typed provider transaction or HAL global initialization assumed. It validates/uses selected immutable device/source constraints, establishes a safe initial source and necessary voltage/Flash latency in the required order, applies the resolved HAL/native program once, waits using a reset-safe monotonic/polling source that remains valid with interrupts masked, and reads back actual source/dividers/ready before proceeding. It neither configures a second SysTick nor changes NuttX priority grouping through HAL_Init. HAL timeout calls that require a not-yet-running OS tick cannot be used unadapted. Exact native polling/timeout implementation is the SoC startup adapter's existing primitive/primary-spec responsibility; the stage has no borrowed ordinary-worker deadline. Failure enters the existing early fatal path before starting ordinary drivers; it cannot return success with an unverified CPU clock.

P6's expected program/output data also feeds later provider verification/report and the normal clock goals. It is the same selected program identity, not independent arithmetic in Board macros and later C# goals. The hardware's actual readback remains separate evidence. Existing early startup stack/Flash/voltage limits are explicit integration/stack gates; no large HAL configuration temporary is placed on that early stack. Prepared HAL/native data belongs to generated/static bounded storage.

### 1.2.3 Symbolic输出、disabled FMC与重启边界

`ClockGoal.Exact(Pll1Q)` is a typed symbolic reference to **the selected NativeStartup program's resolved Q output**. Resolution uses the selected C# source/divider program, Board HSE fact and probed HAL/SoC arithmetic constraints, with checked integer/rational arithmetic and exact representability. It yields nonzero desired_hz/tolerance0 before canonical generation. It is not a getter of measured clock state and does not reject the reference merely because PLL silicon is programmable. A source with neither a fixed declared rate nor a selected resolvable program output is Unsupported; no guessed boot value is substituted. For fractional/non-exact output the selected profile must use the explicit supported tolerance rather than claiming Exact.

Disabled FMC removes its target/resources/leases, but CPU/root source and native-startup program remain because CPU startup requires them independently. No FMC register/gate/pin/reset operation is necessary to establish PLL1P CPU state. Enabling FMC later verifies/leases existing PLL1Q and performs only its own permitted operations.

A runtime candidate that changes this early-owned program/source/CPU output returns the existing reboot-required/Unsupported result **before any live write**, even if a generic HAL API could make the change. It performs no automatic reset and exposes no new live CPU reclocking feature. An identical program candidate can reuse its immutable source after actual Observe match. A different program for a future firmware build changes the generated early artifact and must pass normal native/static resource limits before boot. This closes the selected boundary without narrowing other chips' genuine runtime clock capabilities.

NativeStartup program data is build-owned and is not emitted as a later executable clock-private attachment. Runtime-targeted compilation must match the full compiled early-program identity/values from the selected firmware catalog, not only equal output Hz; a differing declared program is reboot-required. At MCU Load a private programming attachment targeting a compiled immutable startup-clock owner is Unsupported, while ordinary fixed goal/source mismatch is independently rejected by the existing immutable clock rules. Identical expected goals can be loaded and observed without a program/apply. Thus an input cannot sneak a different PLL program through equal-rate metadata, and no new MCU wire field is required to authorize execution that does not exist.

### 1.2.4 薄BSP与实际HAL副作用

The native BSP layer contains per-instance HAL handles and small translation/observation code, not another authored graph. **Ordinary FrameworkTransaction/driver activation** clock/pin/reset/power/IRQ writes execute under the existing provider transaction and correct owner; peripheral backend config/start/stop forwards validated plans. **NativeStartup** is the explicit separate reset phase in 本页§1.2: its one executor consumes the generated build artifact before providers/Load and does not use an ordinary provider transaction. Later CPU/PLL providers only verify that established state. Real HAL status/readback maps to actual outcomes, not `HAL_OK => framework Ready`; native marker/context lifetime still survives abort/late IRQ until drain.

Specific side effects found in the actual library determine these restrictions:

- `HAL_Init` changes priority grouping and calls HAL_InitTick; its default tick configures SysTick. The selected NuttX startup/timebase/priority grouping remains the single owner. Do not add HAL_Init/DeInit or CMSIS SystemInit/startup assembly to each typed device or Board late hook. Vendor SystemCoreClock variables/update helpers must have one owner/bridge, not duplicate definitions alongside NuttX state.
- HAL_GetTick is weak and HAL timeout loops use it. Selected adapter supplies the required bridge to the existing NuttX monotonic timebase, without enabling a second SysTick or relying on a masked tick interrupt. HAL_Delay/timeout behavior is checked for the permitted calling context; a clock-critical masked region cannot assume an interrupt-driven HAL tick advances. Existing absolute framework deadlines still bound the operation; an unsigned HAL millisecond counter does not become the new deadline authority.
- HAL_RCCEx_PeriphCLKConfig can reconfigure shared PLL2/PLL3, and its RTC source path explicitly resets the backup domain. It is called only by the Clock owner with the actual full affected closure and a prepared masked configuration. An ordinary peripheral init/MSP cannot rewrite global shared PLL or erase backup state. Runtime-incompatible/unsafe changes fail preflight; HAL's broader function is not blanket permission.
- HAL_SDRAM_Init invokes MSP and configures control/timing before marking its handle Ready; explicit power-up commands/refresh, actual hardware/MPU checks and memory-plan publication still follow. The selected FMC adapter uses LL configuration functions where that avoids MSP redoing provider-owned resources; it uses actual HAL/LL commands under the FMC lifecycle, not the original `MX_FMC_Init`/MSP's independent clock+pin setup. No fake MSP path is used as readiness evidence.
- HAL_SD_Init/InitCard owns card protocol/enumeration; the existing typed SD-host backend contract is lower-level command/data execution. Do not wrap HAL_SD_Init and simultaneously run the generic MMC/SD protocol engine. Reuse HAL/LL controller primitives at the correct layer or explicitly integrate one owner; never have two card enumerators/FD stacks. HAL FDCAN/ETH/UART callback entry points similarly feed the typed backend ingress/marker, not application callbacks.

Generated selected CMake/probe must bind the actual SoC device define (`STM32H723xx`), selected HAL configuration/features and one canonical CMSIS header root. Both CMSIS/Include and CMSIS/Core/Include contain versions; include order is pinned and must not mix them accidentally. The current selected native CMake was not found to compile these supplied HAL files, so presence here proves source input availability, not integration/link success. 这仅说明输入可用，不能当作native integration/link或实际板测完成。

## 2. 启动注册接口

```c
typedef struct {
  os_abi_header abi;
  os_result (*initialize_internal_memory)(void *context);
  os_result (*register_providers)(void *context);
  os_result (*register_family_backends)(void *context);
  os_result (*initialize_boot_external_memory)(void *context,
                                               os_descriptor_id target,
                                               os_deadline deadline);
} os_bsp_boot_ops;

os_result os_bsp_register_boot_ops(const os_bsp_boot_ops *ops, void *context);
```

单个产品只有一组boot ops。注册在设备启动前，ops/header兼容且所有必需指针有效，表/代码在ROM或永久internal memory，context保活到关机，不运行卸载。重复注册ConfigConflict，启动后替换Busy。无外部RAM产品允许initialize_boot_external_memory=NULL；调用未提供能力返回Unsupported，不伪造Ready。三项基础方法必需。

initialize_internal_memory只建立SoC/board已知内部placement，不访问未ready外存。register_providers注册编译支持的typed clock/reset/pin/IRQ/DMA/power等；register_family_backends注册family ops与descriptor绑定，不启动所有设备。 在Boot首次publication前，这一注册只在core02唯一registration window读取候选frame的完整identity与借用snapshot作校验，窗口内保存所需options须由专业owner取得自己的pin；不能查active-only DescriptorAcquire或伪epoch1。Board/SoC只按选中compiled实例转发既有专业register，不在这里调用HAL/configure或另建BSP bootstrap阶段。它们不malloc应用bounce，不调用应用callback、不修改新旧description。外部memory初始化由同一启动协调器按依赖调用，成功仍要收集actual report确认Ready并发布allocator屏障。

操作表为本地kernel结构，不是DTB/wire格式；pointer只指向编译进镜像的函数和永久实例。受控loader只能实例化这些binding，不能加载机器代码或让DT指定任意函数地址。

## 3. 各family backend责任模板

每family公开自己的os_x_backend_ops与os_x_backend_register，具名专业plan/result指针，没有通用无类型payload。实现者依下表映射实际厂商能力，不改变上层API：

| 层/步骤 | backend真实责任 | framework责任 |
|---|---|---|
| describe/caps | 报告实际controller支持、模式、长度/width、完成/停止能力 | 验证能力与调用参数，不用空成功补齐 |
| configure | 应用准备好的专业设置，报告实际结果 | 配置owner、资源lease、desired/observed校验 |
| start | 消费已准备计划与marker，按硬件顺序启动 | buffer映射、期限、资源预留与唯一Request |
| IRQ/progress | marker对应slot/descriptor、实际进度与状态 | 可靠terminal关联、cache/copy和dispatcher |
| request_stop | 发起停止，不宣称HAL abort等于idle | 进入Stopping并保留所有依赖 |
| quiesce/actual | 确认硬件/IRQ/descriptor不再访问，提供可靠进度 | 完成ownership与lease回收，发布终态 |
| shutdown | 只释放此实例可停的硬件状态 | 关闭屏障/回调排空/共享父资源引用 |

CAN要关联每个发送slot；UART要区分DMA消费与线路TC；SPI/I²C要保留事务原子性及实际有效RX；block/MTD要报告介质/持久化边界；USB/packet/stream/frame要说明buffer归还点。专业lower签名完整定义在对应driver文档，实施时不能凭此表自行发明另一组接口。

## 4. safe critical计划与注册

外部RAM/CPU clock/XIP等切换不能只靠停止driver。以下architecture hook是唯一入口，只有平台配置/PM协调器在依赖闭包已停后调用；BSP/family不得旁路执行。

```c
typedef struct {
  os_device_id target;
  uint32_t operation;
  uint32_t reserved;
  os_fmc_register_plan fmc_plan;
  os_mapped_memory_options mapped_options;
} os_arch_memory_step;

typedef struct {
  os_abi_header abi;
  os_epoch source_epoch;
  uint32_t cpu_mask;
  uint32_t flags;
  os_clock_prepared_plan *const *clocks;
  uint32_t clock_count;
  const os_arch_memory_step *memories;
  uint32_t memory_count;
  const os_resource_key *dependency_resources;
  uint32_t dependency_count;
  os_deadline deadline;
} os_arch_critical_plan;

typedef struct {
  os_abi_header abi;
  os_result result;
  uint32_t last_completed_stage;
  uint32_t memory_valid;
  uint32_t cpus_restored;
  uint32_t reserved;
} os_arch_critical_result;

typedef struct {
  os_abi_header abi;
  os_result (*preflight)(void *context, const os_arch_critical_plan *plan);
  os_result (*execute)(void *context, const os_arch_critical_plan *plan,
                       os_arch_critical_result *out);
} os_arch_critical_ops;

os_result os_arch_critical_register(const os_arch_critical_ops *ops,
                                    void *context);
os_result os_arch_critical_preflight(const os_arch_critical_plan *plan);
os_result os_arch_critical_execute(const os_arch_critical_plan *plan,
                                   os_arch_critical_result *out);
```

os_fmc_register_plan与os_mapped_memory_options分别引用[FMC](../drivers/fmc-memory.md)、[QSPI](../drivers/qspi-ospi.md)唯一专业定义；不复制geometry/timing。memory step的operation固定FMC_RETIME1、QSPI_REMAP2、FMC_RETENTION_ENTER3、FMC_RETENTION_LEAVE4；无效kind/unused成员非0拒绝。clock flags和plan flags首版为0。cpu_mask每bit表示已报告的CPU master核ID；不得凭mask创建不存在CPU。

os_clock_prepared_plan引用core07唯一opaque执行计划；critical hook只执行已prepare成功的计划，不读取或重新计算PLL/VCO/分频寄存器。neutral goal、logical output和SoC private config的引用由该plan持有；公开`os_arch_critical_preflight/execute`的source_epoch必须为已发布的非零现役代。Boot CORE_CLOCKS的source0仅由[core06 §11.1](06-resource-startup-pm.md)的私有BootBegin transition validator授权，Platform private preflight/execute接收同一candidate snapshot和临时SAFE_INTERNAL actual report、重复核token后复用本节计划/内部workspace/SoC hook；公共API的非零guard与active ReportAcquire不放宽。SoC hook须显式支持经私有token验证的epoch0，不能假造非零epoch。所有计划的私有执行storage与依赖由SoC prepare保证可在安全内部上下文使用；不是将外部snapshot中的pointer交给正在停外存的CPU。memory steps同样从专业provider计划生成。

## 5. preflight、内部执行与停机屏障

注册表/代码/context必须位于不受切换影响的internal ROM/RAM，永久有效；无hook明确Unsupported。Preflight不改硬件，验证当前epoch、CPU集合、controller支持、安全时钟路径、old/new配置、父资源闭包及retention/XIP能力。

framework将整个critical plan、prepared-plan handle数组与mapped_options涉及的专业参数深复制/解析进有界internal工作区；SoC driver保证opaque clock plan的内部可达storage/代码也位于不受影响存储。代码、stack、vector与必要IRQ路径不能依赖受影响external memory。仅外层plan地址internal不够，全部可达参数存储和context必须验证。没有安全容量或不能解析依赖返回NoMemory/Unsupported，不在任务栈放巨大临时对象。进入execute的transition worker及其整条返回调用链也必须在不受影响的内部存储；不能从外部stack调用后以“函数返回”方式跳回仍停用的RAM或XIP。

调用execute前平台协调器已阻止新操作、quiesce相关Request/映射与callback，并完成storage/network/heap-placement检查。Hook执行CPU rendezvous：所有受影响CPU停止外存读写/取指，在内部上下文确认ack；失败不得继续换clock。Cache维护通过platform01 hooks按各CPU/cache domain执行，不能BSP另建cache owner。

阶段编码：RENDEZVOUS1、CACHE_SYNC2、RETENTION_ENTER3、CLOCK_APPLY4、MEMORY_RETIME5、VIEWS_RESTORE6、RETENTION_LEAVE7、CPU_RELEASE8。FMC流程不重复cold init，保持geometry/base；QSPI流程先安全停止取指/prefetch，恢复映射后维护I-cache/ordering；两类operation不使用无类型opcode寄存器脚本。实际clock必须观察确认后才计算/应用下一步memory时序；若与预计算候选不符，退出为失败并进入受控恢复，不将超范围参数硬写。

execute调用同步返回，期间不malloc、不发用户callback，不等待需要该外存或dispatcher的工作。必要watchdog喂狗与monotonic timebase由安全内部路径维持；无法维持返回Unsupported。deadline用于安全阶段期限，超时仍不能提前归还critical工作区/释放CPU依赖；只在安全停止/恢复点返回真实结果。

## 6. 失败、恢复与结果语义

preflight失败out unchanged，无硬件副作用。execute开始后out.result为实际阶段结果，last_completed_stage标明已完成边界；memory_valid/cpus_restored为0或1，未知不能填1。execute方法返回与out.result一致，不把“hook已返回”冒充恢复成功。初始化后没有handler支持某memory step返回Unsupported。

Hook在可恢复情况下仅返回到已验证的内部transition worker，平台switch再依据last_completed_stage实施专业逆序恢复、重采集actual report并由core02同frame发布状态；恢复失败必须保留受影响父资源、memory backing与Failed/Unavailable。原external调用栈/代码只有确认memory/view有效且CPU恢复后才可以继续；否则不得返回原调用者。若基础code/stack所在内存或CPU执行无法恢复，留在安全内部fatal recovery路径执行产品boot profile的reboot/halt，不返回虚假Ready；不能释放对象掩盖故障。此处的计划内critical内部worker不自动覆盖**突发**system RAM失效。突发入口、`bsp_typed_fatal_memory_loss(os_backing_id,os_epoch,uint32_t) noreturn`的SoC/Board owner、无坏栈汇编trampoline或内部IRQ安全栈、MSP/PSP/vector/多核/内部emergency区及H723 reset/halt验证，唯一按[core06 §11.1](06-resource-startup-pm.md)执行；本页不另设第二fatal publisher。

CORE BSP detail0x0200..0x02FF：ALREADY_REGISTERED0x0201、HOOK_MISSING0x0202、UNSAFE_EXECUTION_PLACEMENT0x0203、RENDEZVOUS_FAILED0x0204、ACTUAL_CLOCK_MISMATCH0x0205、CRITICAL_MEMORY_INVALID0x0206。专业controller错误仍用其domain/detail，禁止直接把HAL数值当全局code。

## 7. 实施落点、预算与验收

拟定header：`include/nuttx/typed/bsp.h`、`include/nuttx/typed/backend/arch_critical.h`及`include/nuttx/typed/backend/soc_clock_binding.h`；实现：`drivers/typed/core/bsp_port.c`、`arch_critical.c`；family ops在其header owner文件；arch/board实现已编译的typed adapter和安全内部执行入口。报告/cache hook只使用platform01唯一API。

预算固定boot ops数1、critical ops数1、CPU上限与clock/memory/dependency计划容量；critical工作区internal预留，禁用retention/XIP重配不链接对应实现。验收：重复/运行替换注册拒绝；HAL start/stop真实阶段翻译；无hook拒绝；全部critical参数/context内部可用；CPU rendezvous失败不改clock；self-refresh保持数据；XIP无外存执行依赖；watchdog/timebase可维护；actual clock不符不发布；恢复失败保留父资源并如实报告；工作区/栈峰值符合预算。

## 8. BSP施工分解、注册账本与所有入口路径

既有`arch/arm/src/stm32h7/stm32_rcc.c`及型号专用RCC文件、`stm32_dma.c`、`stm32_fmc.c`、`stm32_irq.c`是实际寄存器/芯片操作衔接点；拟增`modules/ST/soc/stm32/h7/h723/native/typed/`下的对应adapter，board的现有`src/`仅选择真实实例并提供实际板参数。禁止把现有void初始化返回值转换为无条件成功：adapter必须补实际Ready/idle/timeout观察。vendor库仅受typed plan驱动，协议/资源/报告策略仍在framework。公共框架不包含PLL/VCO或特定厂商寄存器字段。

`bsp_port.c`内部保存固定boot ops槽、critical ops槽、按binding ID排序的decoder表、不可变实例catalog引用、注册冻结标志；`soc_clock_binding.c`（拟增同core目录）保存config slot的引用数、binding/schema/source metadata、payload和destroy失败标志。注册锁保护表和冻结，config锁保护引用；decode/destroy/preflight/execute均不在锁内运行。config最后引用先转Destroying，成功才归还slot，失败转故障保留，由同worker重试，不可把仍有payload的slot重复分配。

| 入口/回调 | 调用链与副作用 | 拒绝及保留 |
|---|---|---|
| bsp_register_boot_ops | 校验永久表/必需指针→唯一槽登记 | 重复ConfigConflict，启动后Busy；无硬件动作 |
| initialize_internal_memory | internal静态工作区/placement→early report | 不访问external；失败中止依赖启动 |
| register_providers/register_family_backends | 同源catalog→descriptor核对→专业register | 只登记；部分成功保留boot账本，不二次重复注册 |
| initialize_boot_external_memory | core06引导闭包→FMC唯一初始化流程 | 成功仍待actual/report/allocator发布 |
| soc_clock_binding_register | binding/schema核对→decoder表登记 | 重复ConfigConflict，冻结后Busy |
| private_config_decode | 核对options owner→reserve slot→decoder深复制→提交 | out=NULL，解码失败清理本次资源，不持options |
| config_acquire/get_info/get_payload | slot引用/只读metadata/核对binding后借用 | binding错TypeMismatch；不运行硬件 |
| config_release | 引用减一；最后引用调用destroy | destroy失败保存payload和受控引用，不丢失 |
| arch_critical_register | 唯一永久ops登记及内部placement核对 | 无安全放置Unsupported；重复ConfigConflict |
| arch_critical_preflight | 复制安全工作区→核对epoch/依赖/CPU/能力 | 纯验证；失败不改变CPU/内存状态 |
| arch_critical_execute | 安全worker→rendezvous→阶段账→观察→恢复/释放CPU | 失败仍保留工作区和父依赖直到安全收口 |

BSP实例catalog、Host capability manifest从同一导出声明生成；运行register逐条核对descriptor的family/binding/role，而非相信数组位置。第一次启动前完成注册冻结，常规Open不得触发注册。受控平台事务增加描述实例仅调用已经编译的adapter并遵守对应家族允许范围，不意味着可替换永久boot/critical/decoder表。能力缺失明确Unsupported或链接错误，不生成空adapter。

### 8.1 critical阶段账与跨核责任

critical工作区保存深复制公共plan、SoC持有的内部可达prepared计划引用、old/new目标引用、每CPU ack位、完成阶段位、first error和restore error；容量来自生成profile，进入停核之前一次预留。preflight验证调用链、返回地址、栈、vector、必要IRQ、timebase/watchdog和所有可达上下文均不在影响内存。普通caller只向内部worker交任务，不在外部栈直接执行停外存函数。

```
execute:
  acquire valid platform transaction; verify preflight source epoch
  rendezvous each affected CPU onto internal context; collect all ack
  if any ack missing: release acknowledged CPUs safely; return before hardware change
  memory service synchronizes D-cache on each actual CPU domain
  enter retention as needed; apply prepared clock; observe actual outputs
  apply compatible memory timing; restore address/MPU views; leave retention
  perform required instruction synchronization for executable mappings
  release CPUs only after memory_valid and views verified
failure after hardware change:
  remain internal; use recorded stages to run typed restore and observe
  preserve dependencies until restore proven; fatal profile if execution memory lost
```

rendezvous不在资源锁内等待；remote CPU不得等待已被本worker冻结的dispatcher。cache范围和CPU集合由platform01确定，hook只执行真实原语。对XIP恢复必须获得所有取指核I-cache/指令屏障确认；DMA普通数据路径不执行此项。失败在CACHE_SYNC前后均按实际阶段报告，不以“函数返回”证明CPU已经释放。未完成CPU ack不写clock；clock已改变但memory恢复失败则留在internal fatal recovery，禁止返回外部调用栈。

验收分别注入注册冲突、decode池耗尽、destroy失败、remote ack超时、cache同步失败、actual clock不符、retention退出失败。前四种未开始硬件改变的场景必须证明clock写次数0或payload仍在；后面失败必须证明旧/新actual如实记录、依赖未被误释放、原external执行没有提前恢复。验证属于待实施规格，未运行板测。


树外source包按[模块§2.1](../implementation/05-module-packages.md)先声明catalog及Kconfig/Host生成，再编译native和链接验证导出；不能先要求静态库存在而让native等待Host头。编译前catalog是计划，运行catalog才对应已链接实例，二者证据边界不得混同。
