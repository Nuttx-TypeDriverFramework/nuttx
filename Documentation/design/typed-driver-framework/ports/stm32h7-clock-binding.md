# STM32H7 SoC clock binding适配示例

Contract version：1.0。状态：适配示例，非通用clock API或已批准的板级配置。

本页仅定义厂商BSP包内部一类SoC私有binding的组织方式，下面PLL字段及C#示例不是普通board.cs需要填写的公开面，具体H7型号、silicon revision、供电与数据手册范围由所选SoC适配验证。Common framework不读取本页PLL/VCO/寄存器字段，不把H7特性当作所有芯片能力；公共目标与provider接口归[core07](../core/07-platform-resource-providers.md)，decoder/config寿命归[core03](../core/03-bsp-porting.md)。

## 1. 分层和私有类型

`C# selected clock program → post-probe resolution → NativeStartup early artifact 或 FrameworkTransaction private attachment → SoC HAL/LL → actual Observe`。Board主要声明器件、source、pins、启用实例和目标频率；SoC driver计算和验证实际PLL约束与寄存器计划。目标输出按logical output ID引用，只有本私有记录映射到H7内部PLL输出。

示例binding ID固定 `0x80010001`、schema major1/minor0，仅这个已编译SoC decoder消费。ID以完整catalog查找，不从其位模式推导未知厂商算法。仅FrameworkTransaction-owned时对应option_kind为PORT_PRIVATE；H723 PLL1 NativeStartup 由 ST Host 按本 schema 在两种普通启动来源下都生成编译期 C 宏，供 ST 原生时钟驱动执行。外部 DTB 省略启动 PLL 编程字段，Load 后只观察既有输出。板包仅选择该方案和板级参数；Host C#源的私有属性由这个binding转换到下列完整scalar记录，DTB不是原C结构dump。人工配置只有board.cs，不另要求人工DTS。

```c
typedef struct {
  uint32_t logical_output_id;
  uint32_t hardware_pll_instance;
  uint32_t hardware_output;
  uint32_t divider;
} os_stm32h7_private_output;

typedef struct {
  os_abi_header abi;
  uint32_t source_selector;
  uint32_t pll_instance;
  uint32_t input_divider_m;
  uint32_t multiplier_n;
  uint32_t fractional_numerator;
  uint32_t fractional_enabled;
  uint32_t output_first;
  uint32_t output_count;
  uint32_t silicon_profile_id;
  uint32_t reserved;
} os_stm32h7_private_clock_options;
```

hardware_output在本binding中P=0、Q=1、R=2；这些编码不出现在common output描述。output_first/count引用本binding自己的私有output数组；decoder验证完整extent与logical ID，不把public数组位置当hardware selector。silicon_profile_id指已编译的选定芯片能力表，包含该revision真实的M/N/分频、VCO、电源/Flash延时等约束，不由board复写第二份参数范围。

具体合法数值按选定型号的SoC binding固定，不能从“H7”名字推定所有子系列相同。这里不虚构某板频率/寄存器范围，也不提供通过错误范围强制写入的fallback。

## 2. 解码、prepare与apply

FrameworkTransaction-owned binding注册core03的os_soc_clock_binding_ops。H723 PLL1例外唯一见[core03 §1.2](../core/03-bsp-porting.md)：现有reset clock入口消费同一C#生成program一次，之后CPU/PLL1P/Q只Observe。Decode只读取已验证option identity/extent，生成deep-owned private payload，不改clock或OptionBytes。snapshot持config附件，provider prepare在common goal/output约束内验证私有设置并计算SoC私有prepared plan；plan持config直到真实quiesce后release。

SoC prepared plan携带实际寄存器序列、供电/Flash等待和切换顺序，但common只持opaque os_clock_prepared_plan并调用provider apply/observe，不自行算PLL。architecture hook在内部安全上下文运行；BSP/HAL不能把函数返回当作clock ready，必须observe真实输出频率和就绪。

启动应用与运行应用的能力分开。需要复位或工厂配置才能改变的设置在运行前preflight拒绝，返回Unsupported及该binding具名requires-boot原因；OS不自动写OptionBytes，不暗中重启。运行安全可用的目标才能进入平台switch和依赖闭包停机流程。

## 3. 无PLL固定clock的合法接入

另一个合法provider可以完全没有PLL/VCO：芯片或boot已给定输出，driver只报告固定rate、always-on和Observe能力。公共ops.prepare/apply可为NULL且caps明确不支持改频，框架不调用它们，也不要求假成功stub。Acquire/Release只管理逻辑lease，最后lease归还不关闭物理always-on输出。

Host目标记录可引用该输出并声明期望rate；启动核对actual与tolerance后使用。运行候选要求不支持的变化在任何硬件动作前拒绝。多个PLL或任意时钟拓扑则由其自己的SoC binding处理，同样不改变common结构或算法。

## 4. Host私有DTO与公开package投影

以下仅为SoC私有schema生成DTO。public SDK factory跨程序集机制唯一见[Host §9.2](../tooling/01-host-platform-config-compiler.md)：生成 Stm32h7PrivateClockOptions 实现 `IClockProgramInput.Write(ClockProgramWriter)`，用SDK创建的typed field descriptors写UInt32/Boolean/UInt32Fact/Records；SDK同步复制冻结，不保留callback/CLR对象。SoC的 `Stm32h723ClockPrograms.Create(Stm32h7PrivateClockOptions):ClockProgram` 通过ChipAuthoringContext.ClockProgram取得sealed program，不能派生ClockProgram或调用SDK internal ctor。native数值合法性post-probe验证，factory不重跑。

```csharp
using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Packaging;
namespace Nuttx.PlatformConfig.Stm32h7;
public enum Stm32h7HardwareOutput : uint { P = 0, Q = 1, R = 2 }
public sealed class Stm32h7PrivateOutput : IConfigRecord
{
    public Stm32h7PrivateOutput();
    public ClockOutputId LogicalOutputId { get; set; }
    public uint HardwarePllInstance { get; set; }
    public Stm32h7HardwareOutput HardwareOutput { get; set; }
    public uint Divider { get; set; }
    // generated Fields 对上述四字段逐一生成 ConfigMember；无手工ID。
}
public sealed class Stm32h7PrivateClockOptions : IBindingOptions<PlatformProvider>, IClockProgramInput
{
    public Stm32h7PrivateClockOptions();
    public void Write(ClockProgramWriter writer);
    public uint BindingId { get; } // 0x80010001
    public ContractVersion Schema { get; } // 1.0
    public uint SourceSelector { get; set; }
    public uint PllInstance { get; set; }
    public uint InputDividerM { get; set; }
    public uint MultiplierN { get; set; }
    public uint FractionalNumerator { get; set; }
    public bool FractionalEnabled { get; set; }
    public IReadOnlyList<Stm32h7PrivateOutput> Outputs { get; set; }
    public uint SiliconProfileId { get; set; }
    // generated Fields 对可写属性逐一生成 ConfigMember。
}
```

Board选 `chip.Clocks.Pll1.UseProgram(chip.Clocks.Programs.SelectedBoot)` 一次，FMC连接既定PLL1Q与 `ClockGoal.Exact(chip.Clocks.Pll1Q)`、BootOnly gate/mux；program是实际PLL1 controller的NativeStartup owner，不attach/replay到FMC。Exact引用选中program与Board source解析出的非零期望值，非actual getter。真正无PLL/fixed源无需program和假apply。普通产品只调用Board具名endpoint Enable，既不AddClock也不AttachClockPrivate。Compiler内部私有附件只用于真正FrameworkTransaction-owned节点，不能凭equal Hz替换compiled immutable early-program完整identity/values。

## 5. 私有binding生成、求解与恢复实施契约

本页文件均为拟议实施落点；STM32H7 私有 clock schema、`Stm32h7ClockValidator.cs`、HAL reader、宏规则与芯片专属生成器归 SoC 包 `modules/ST/soc/stm32/h7/host/`，工具代码放其 `tools/`，生成 DTO 放包内 `generated/`。通用 `nuttx/tools/PlatformConfigSchema` 只拥有芯片中立的 schema reader/投影机制，通过所选包的 schema 输入工作，不增加 H7 分支。validator 读取同包芯片 profile 事实并实现 Host 纯计算。MCU decoder 与 prepared plan 在所选 STM32H7 port 私有目录实现，通过 core03 现有注册接口加入。选用哪一个实际芯片 profile 必须由目标 BSP 事实固定，缺少该 profile 时 OSCFG_TARGET_MISMATCH，不能选最宽的 H7 假想范围。

profile事实拥有source频率集合及容差、合法M/N/分频集合、fraction分母/位宽、PLL输入/VCO/output范围、输出映射、供电/Flash等待约束、boot/runtime能力mask、最大ready时间、safe hook要求和errata版本；这些来自已选芯片适配的一份事实源。Host生成库只读镜像事实，MCU编译同份事实，不要求board.cs填写这些字段。具名profile应由BSP库选择绑定私有选项；私有数值仅由该厂商schema/具名program/component事实拥有。

Host private校验及MCU prepare按以下顺序，无歧义选择：

1. 查完整binding/schema/silicon profile身份；分别核对SourceSelector存在于source编号域且profile允许该source连接所选PllInstance；仅要求每个Output.HardwarePllInstance等于options.PllInstance，并且每个logical output恰对应一个受支持硬件输出；重复logical ID或同PLL硬件输出冲突拒绝。
2. 检查所有整数在profile允许集合，M、Divider非0；fraction关闭时numerator必须0，开启时numerator小于profile分母且该PLL支持fraction。禁用字段不能保留随机值。
3. 用checked整数有理数计算`input = sourceHz / M`、`vco = sourceHz × (N × fractionDenominator + numerator) / (M × fractionDenominator)`、`output = vco / Divider`；关闭fraction时仍令numerator0。比较约束用约分后的交叉乘法，不先整数除法截断，不用double舍入证明Exact；中间超计算器宽度时用Host BigInteger/MCU有界约分checked算法，不能wrap。
4. 校验input/VCO/output范围和common每个goal的Hz/tolerance；同一PLL所有输出一起验证，不为一个新输出破坏另一个consumer。私有字段显式给定时**不自动搜索替代M/N/P**；与目标不符给对应field的OSCFG_UNSUPPORTED_RATE/平台CLOCK_RANGE。普通产品若选择具名频率profile，profile自身必须已确定这些私有参数；这不引入无约束搜索器。
5. 计算电源/Flash等待、安全源切换、PLL disable/config/enable/ready/output switch的私有plan。运行要求复位/OptionBytes/不可逆数据破坏时Prepare返回Unsupported，禁止写硬件。计划尺寸和最坏执行时间超过manifest预算时拒绝；没有safe internal hook同样拒绝。

这一算法以source/profile事实为输入；8MHz、M8、N100、fraction关闭、P2得到50MHz只是§4完整fixture的数学输出。该fixture须在验收包中显式声明input1MHz、VCO100MHz、P50MHz均被fixture范围接受；不得命名为某一真实H7已验证profile，真实profile可以拒绝相同组合。输出private block为48字节header record加1条16字节output，共64字节，字段如下（所有数值十进制）：

| 私有record字段 | fixture输出 |
|---|---|
| abi_size / abi_major / abi_minor | 48 / 1 / 0 |
| source_selector / pll_instance / input_divider_m / multiplier_n | 1 / 1 / 8 / 100 |
| fractional_numerator / fractional_enabled | 0 / 0 |
| output_first / output_count | 48 / 1 |
| silicon_profile_id / reserved | 1 / 0 |
| output[0]: logical_output_id / hardware_pll_instance / hardware_output / divider | 201 / 1 / 0 / 2 |

这里output_first按本页既有定义为**相对option block首字节的byte offset**，不是root clock_outputs下标；长度64符合8对齐。DTB的options子节点按platform02 codec发语义Outputs列表，不发48/1布局字段；decode重建同一64B canonical block。Fixture中provider自动映射为device1/descriptor1（仅有demo-board/platform节点），clock_node200附件映射到其PORT_PRIVATE default；不从旧示例中的任何手写provider数字推导。

Decode只深复制这64B中的有效语义到受控SoC config并校验，不持snapshot反向引用。Prepare acquire config引用并保存old observed state、候选步骤和对应inverse步骤；release_plan归还该引用。Apply由platform02唯一coordinator在真实STOPPED后调用，内部hook逐步执行并记录已完成step，observe完成前不公开Ready。失败按已完成步骤逆序撤销，再按old目标恢复稳定输出并重新Observe；“写回寄存器旧值”不是恢复完成，PLL ready、频率、Flash等待及timebase连续都必须确认。恢复不能确认时报告RESTORE_FAILED，仍由platform02发布真实Failed/Unavailable状态；SoC不自行更改epoch或打开namespace gate。

所有Host公开成员验收：Stm32h7PrivateOutput的ctor/4个可写字段及Fields token、Stm32h7PrivateClockOptions的ctor/只读BindingId与Schema/7个scalar输入和Outputs及对应Fields，均生成正确源field map；ConfigContext.CreateOptions/Field/AttachClockPrivate成功与错误Owner/ID/类型用Host公共矩阵验证。枚举P/Q/R之外数值拒绝，bool只能0/1，Outputs不允许重复/越界，嵌套来源可追溯。每个typed字段的C/DTB/Host roundtrip与64B fixture对拍是实施验收；真实profile另外需要准确型号/revision/供电/器件与HAL版本的频率和恢复证据，不能由本fixture替代。

不同编号域验收固定：fixture profile新增source selector2（8MHz），允许边source2→PLL1，输入SourceSelector2/PllInstance1/Output.HardwarePllInstance1及原M8/N100/P2必须得到50MHz并通过，不能因为2≠1拒绝。source99不存在、profile无source2→PLL2连接边、options.PllInstance1而某output.HardwarePllInstance2分别拒绝，并定位SourceSelector、PllInstance、Outputs[i].HardwarePllInstance。SourceSelector与PLL数字相同并不能代替连接关系验证。此扩展是能力fixture，不声明真实H7源编号。
## 6. H723实际vendor输入、路由依据与待核迁移事实

本文S表示customer根目录下modules/ST/soc/stm32/h7，B表示modules/ICS/boards/ics-stm32h723zg。

选中实际库位置为 `modules/ST/soc/stm32/h7/hal/STM32H7xx_HAL_Driver`、`hal/CMSIS`，相对customer根目录；不是“缺厂家库”或把旧NuttX pinmap当全芯片事实。以下为输入/设计依据，非实际PCB/运行频率/联编证明。HAL数值和SoC语义关系不复制到Board C#，完整route importer见Host §15.1.1，执行phase见core03 §1.2。

Source identity evidence: local `STM32H7xx_HAL_Driver/Src/stm32h7xx_hal.c:52-59` declares version1.11.5, but local Release_Notes.html:43 latest heading is1.11.3. Do not label the entire supplied tree a verified uniform Cube release. Existing selected-file/depfile provenance must pin the actual headers/sources used. Three inspected SHA256 anchors are hal.c `E5DC7A87E2B8085454B87BE9050A7B735432B576B229D54A2AC32952E865F185`, device stm32h723xx.h `A3E892D7988B3A025F92E8AFA39EEC29F62131DC1E16E94849D4D374313A2D33`, and rcc_ex.h `F451450AD29EDFCE514A0BF0451B806529ABEC8A91AA9432A0316C5C2AA4A4F5`. No new pack-hash/security mechanism is proposed; this is normal current-input provenance.

| Public neutral meaning | Actual native vendor types/functions/macros inspected | SoC-private Host/native lowering decision |
|---|---|---|
| Clock output/source/goal/phase and shared closure | `RCC_OscInitTypeDef/RCC_PLLInitTypeDef/RCC_ClkInitTypeDef`; `RCC_PeriphCLKInitTypeDef`, `RCC_PLL2InitTypeDef/RCC_PLL3InitTypeDef`; HAL_RCC_OscConfig/ClockConfig and HAL_RCCEx_PeriphCLKConfig/GetPeriphCLKFreq. | Existing private clock schema/ClockProgram maps to these native fields/symbols. HAL PLL/voltage/Flash details stay private; Host checks exported facts without executing target HAL. FrameworkTransaction performs its actual checks in native prepare/Observe; NativeStartup has [core03 §1.2](../core/03-bsp-porting.md)'s reset executor/readback followed by immutable Observe, never a second prepare/apply. |
| Per-peripheral selectable source | rcc_ex.h:1419-1464 and .c:804-880/1411+: FMC HCLK/PLL1Q/PLL2R/CLKP; SDMMC PLL1Q/PLL2R; FDCAN HSE/PLL1Q/PLL2Q under selected device conditions. | Typed ClockOutput candidates are generated only after resolving the selected STM32H723xx conditionals. Native maps exact chosen source to RCC_FMCCLKSOURCE_*/RCC_SDMMCCLKSOURCE_*/RCC_FDCANCLKSOURCE_*; Board supplies no mux register bits. No frequency number is inferred just because a source enum exists. |
| Shared mux/PLL resources | `RCC_PeriphCLKInitTypeDef` has grouped Spi123/Spi45/Spi6, Usart16/Usart234578/Lpuart1, I2c123(5)/I2c4 and ADC/SDMMC/FMC/FDCAN fields. | SoC catalog explicitly maps each logical sink to its **same physical shared selector/program group**. Two UARTs on Usart234578 cannot request different physical mux sources by receiving duplicate provider objects. PLL changes include all outputs/consumers in the affected closure. Prepared programs stage only the intended masks/fields, not an uncontrolled whole RCC init call. |
| Pin/alternate/electrical setup | `GPIO_InitTypeDef{Pin,Mode,Pull,Speed,Alternate}`, HAL_GPIO_Init, CMSIS GPIO_TypeDef; GPIO_AF11_ETH/GPIO_AF12_FMC and other vendor symbols. | SoC route source references these symbols once; generated HAL initializer uses real GPIOx/pin mask/mode/AF/speed from selected route/profile. Board only chooses semantic signal→ChipPin/profile. HAL IS_GPIO_AF(AF)<=15 is an encoding check, not complete signal/pad/package proof. |
| IRQ priority/CPU/native route | HAL_NVIC_SetPriority reads current grouping and calls NVIC_EncodePriority; CMSIS IRQn_Type; stm32h723xx.h:216 has __NVIC_PRIO_BITS=4. | Keep core07 logical priority0-highest; selected architecture adapter translates/validates against existing NuttX priority grouping/ISR ingress rules. A HAL field or 4-bit width is not permission to accept all16 logical values for every handler. NuttX owns vector install/critical sections, provider owns mask/drain. |
| FMC controller/timing/commands | `FMC_SDRAM_InitTypeDef/FMC_SDRAM_TimingTypeDef/FMC_SDRAM_CommandTypeDef`; HAL_SDRAM_Init/SendCommand/ProgramRefreshRate and LL FMC_SDRAM_Init/Timing_Init. | FMC owner computes real cycles/commands from part timing and actual clock, then native maps bank/width/CAS/clock-period/timing fields to HAL/LL. These are private native structs, not C# public hardware fields or wire memory dumps. HAL's State READY means controller API state, not full SDRAM initialization/report/allocator admission. |
| DMA execution, priority and callbacks | `DMA_InitTypeDef`, HAL_DMA_Init/Start_IT/Abort_IT/IRQHandler; DMAMUX request symbols; MDMA has its own init/request model. | Native context binds allocated real engine/stream/request and transfers only platform-prepared buffers. Engine priority differs from interrupt priority and scheduler priority. Abort return alone is not always terminal; callbacks/actual hardware state must satisfy the framework's existing stop/marker contract. |
| CAN/UART/SPI/I2C/ADC/SD/ETH professional configuration | FDCAN_InitTypeDef; UART_InitTypeDef; SPI_InitTypeDef; I2C_InitTypeDef.Timing; ADC_InitTypeDef/channel config; SD_InitTypeDef alias SDMMC_InitTypeDef; ETH_InitTypeDef/descriptors and actual HAL callbacks. | Professional options stay owner-defined. SoC private knobs reflect these real APIs, including CAN timing/message-RAM allocation, UART prescalers, SPI division, I2C encoded timing, ADC trigger/sample/calibration, SD IDMA versus external DMA and ETH descriptor placement. Do not expose every HAL field as a new common user option or pretend HAL solves missing board/timing facts. |
| Memory/cache visibility | CMSIS core_cm7.h cache-line and SCB_Clean/Invalidate/CleanInvalidate by-address functions; HAL/CMSIS MPU types. | One platform cache/memory owner chooses validated maintenance or noncacheable/coherent policy. Native forwarding must not clean/invalidate a second time. These helpers do not prove SDMMC/ETH/DMA master reachability or initialized external RAM. |

External read-only `D:/Project/ics_out_of_tree_in_reg_mode/ics_out_of_tree_in_reg_mode/nuttx/boards/ics-stm32h723zg/src/cubeProject/cubemx.ioc` states CPN STM32H723ZGT6, Name STM32H723ZGTx, package LQFP144. `.ioc` and `Core/Src/fmc.c/eth.c` corroborate PA4/PA5 FMC and PB11 ETH_TX_EN, while PG11 is SDMMC2_D2. [ST DS13313 Rev5](https://www.st.com/resource/en/datasheet/stm32h723zg.pdf) independently resolves those chip/package legality questions. The older generic map cannot overrule them. Project files remain historical configuration evidence, not PCB measurements or universal chip capability tables.

Known project inconsistency must be resolved against real part/clock facts before selecting a final profile: IOC:190 says SDRAM internal banks2 while fmc.c:51 says4; IOC:637 says PLL1 VCI range0 while main.c:266 says range1. Do not combine both versions or copy whichever value passes a build. Native HAL version and release notes also disagree as noted above. The new Board/SoC single author sources must record the adjudicated actual values and generate all projections from them.

HAL/CMSIS alone cannot determine exhaustive pad/package AF legality, PCB nets/component population, SDRAM timing grade, PHY/transceiver straps, I2C rise/fall assumptions, analog reference/frontend, electrical margins, or every master/view/reachability edge. The public exact-chip datasheet is available and already used; matching [RM0468](https://www.st.com/resource/en/reference_manual/rm0468-stm32h723733-stm32h725735-and-stm32h730-value-line-advanced-armbased-32bit-mcus-stmicroelectronics.pdf) and silicon errata must be consulted for remaining clock/bus/DMA facts, not requested from the user as if inaccessible. Private board/part/revision facts that cannot be established from present project/schematic inputs are explicit required inputs. Complete CubeMX MCU database/pack metadata was not found under the supplied HAL tree; the external selected `.ioc` is not that full database. These boundaries do not prevent completing the generic architecture, but do prevent falsely advertising an unverified selected hardware profile as ready.

精确route结论：[ST DS13313 Rev5，2025-05](https://www.st.com/resource/en/datasheet/stm32h723zg.pdf) Table7印刷页60/63/69与Table8页72支持LQFP144 PA4/PA5→FMC_D8/D9 AF12、PB11→ETH_RMII_TX_EN、PG11→SDMMC2_D2。原CubeMX .ioc:394/396与Core/Src/fmc.c亦选PA4/PA5、GPIO_AF12_FMC。不得因旧generic map缺项拒绝这些已知route或擅换PE11/PE12。PC2_C/PC3_C需精确pad switch/alias约束；AF常量<=15检查不能证明封装signal合法。PCB/PHY/part-grade及上述银行数/VCI冲突仍是待核迁移输入，不阻止规范完整，也不允许伪称真实硬件profile已验证。

## 7. 厂商字段对齐示例

本节是所选 H7 HAL 头文件的**完整生产流程设计映射示例**，不是已生成的源码、已验证的板级实例或普通应用 API。当前获授权的手动 PC 节点按[Host §1.1](../tooling/01-host-platform-config-compiler.md#11-厂商配置字段对齐与单源生成)先从同一 C# 声明的完整 typed `Init` 输出 `pre-native candidate`，暂不执行下述 goal 推导、native probe 或 canonical 发布。跨厂商规范也见 Host §1.1。实际本地证据均在相对 customer 根的 `modules/ST/soc/stm32/h7/hal/STM32H7xx_HAL_Driver/Inc/`：`stm32h7xx_hal_uart.h:46-97`、`stm32h7xx_hal_spi.h:45-130`、`stm32h7xx_hal_fdcan.h:57-148`。选中包须 pin 实际被编译的头文件/源及版本，不能从已有不一致的 HAL release 注记猜测整个目录统一版本。

| 已选 HAL 输入 | 包内 Host typed 字段与来源 | 同图生成到 private native C；公共语义例外 |
|---|---|---|
| `UART_InitTypeDef` 的 `BaudRate,WordLength,StopBits,Parity,Mode,HwFlowCtl,OverSampling,OneBitSampling,ClockPrescaler` | 包内 `Stm32H7UartInit` 按 `Init` 层级同名；`WordLength/StopBits/Parity/HwFlowCtl/OverSampling/OneBitSampling/ClockPrescaler` 是封闭 typed 值。`BaudRate` 来源于公共 `os_uart_default_options.initial_line.baudrate`，`WordLength` 只由同一个 `initial_line.data_bits/parity` 按下表派生，`Mode` 来源于启用的收发能力和板上 TX/RX 接线。运行时 Configure 用相同规则，不暴露独立 `Init.WordLength` setter。 | `UART_HandleTypeDef.Init` 逐字段生成；typed token 转为该 pin HAL 的 `UART_*` 宏。`UART_WORDLENGTH_7B/8B/9B` 实在 `stm32h7xx_hal_uart_ex.h:71-73`；其他示例宏在 uart.h:381-459。`Instance`、DMA/状态/Lock 在 uart.h:222+ 的 handle 中，由 native 实例和运行时拥有。 |
| `SPI_InitTypeDef` 的 `Mode,Direction,DataSize,CLKPolarity,CLKPhase,NSS,BaudRatePrescaler,FirstBit` | 包内 `Stm32H7SpiInit` 保留这些原字段名。已选 target 的 mode 给出 `CLKPolarity/CLKPhase`，目标 `FrequencyGoal` 与已选 SPI kernel clock checked 导出 `BaudRatePrescaler`；`NSS` 从 Board 的具名 CS 接线与控制器能力选出；其余按已选 SPI 传输方案。DTO enum 不接受裸宏整数。 | `SPI_HandleTypeDef.Init` 指定成员；`SPI_MODE_MASTER`、`SPI_DIRECTION_2LINES`、`SPI_DATASIZE_8BIT`、`SPI_POLARITY_LOW`、`SPI_PHASE_1EDGE`、`SPI_NSS_SOFT`、`SPI_BAUDRATEPRESCALER_8`、`SPI_FIRSTBIT_MSB` 均在 spi.h:297-404。其余 `SPI_InitTypeDef` 字段须由同一包/owner 明确默认、派生或作为合法 typed 选择并完整校验，不凭 C 零初始化碰运气。 |
| `FDCAN_InitTypeDef` 的 `FrameFormat,Mode,NominalPrescaler,NominalSyncJumpWidth,NominalTimeSeg1,NominalTimeSeg2,DataPrescaler,DataSyncJumpWidth,DataTimeSeg1,DataTimeSeg2,MessageRAMOffset,StdFiltersNbr,ExtFiltersNbr,TxFifoQueueElmtsNbr,TxFifoQueueMode,TxElmtSize` | 包内 `Stm32H7FdcanInit` 保留 `Init` 原名/层级。公共 nominal/data bitrate 与采样目标、已选 clock 算出 nominal/data 两组共八个 timing 字段并 checked 验误差；单一 controller/provider owner 为所有已选实例分配 32-bit word 为单位的 `MessageRAMOffset` 与下列完整分区。容量来自已选产品需求及编入能力。真正受支持的 `FrameFormat/Mode/TxFifoQueueMode/TxElmtSize` 用 typed enum。 | `FDCAN_HandleTypeDef.Init` 按字段生成；`FDCAN_FRAME_CLASSIC`、`FDCAN_MODE_NORMAL`、`FDCAN_TX_FIFO_OPERATION`、`FDCAN_DATA_BYTES_8` 在 fdcan.h:845-943。`AutoRetransmission/TransmitPause/ProtocolException` 及其余 FIFO/buffer 字段也须由 owner 同图确定。不能让应用同时填 bitrate 和 `NominalPrescaler`，或同时填总过滤容量和重复的 `StdFiltersNbr`。 |

FDCAN 的 `MessageRAMOffset` 是相对 SRAMCAN 起点的 **32-bit word offset**，不是字节地址。所选 `stm32h7xx_hal_fdcan.c:6096-6161` 先加标准过滤器每项 1 word、扩展过滤器每项 2 words，然后顺序加 RX FIFO0、RX FIFO1、dedicated RX buffers、TX event FIFO 每项 2 words、dedicated TX buffers、TX FIFO/queue。`RxFifo0ElmtSize/RxFifo1ElmtSize/RxBufferSize/TxElmtSize` 在此 HAL 的乘法中已经是**含 element header 的 word stride**；例如 `FDCAN_DATA_BYTES_8` 在头文件 :928 的编码是 `4U`，即每个 8-byte payload element 共 4 words，不是 8 bytes 也不能再额外加 header。对每个已选实例，单一 owner 用 checked unsigned arithmetic 按下式求半开 word 区间：

```text
start_words = Init.MessageRAMOffset
used_words = Init.StdFiltersNbr + 2*Init.ExtFiltersNbr
           + Init.RxFifo0ElmtsNbr*Init.RxFifo0ElmtSize
           + Init.RxFifo1ElmtsNbr*Init.RxFifo1ElmtSize
           + Init.RxBuffersNbr*Init.RxBufferSize
           + 2*Init.TxEventsNbr
           + (Init.TxBuffersNbr + Init.TxFifoQueueElmtsNbr)*Init.TxElmtSize
end_words_exclusive = start_words + used_words
interval = [start_words, end_words_exclusive)
```

上述项及顺序与 `stm32h7xx_hal_fdcan.c:6102-6159` 一致；空分区占 0。验证每个 count、非空分区的 element-size token 和 `TxBuffersNbr+TxFifoQueueElmtsNbr` 的 HAL 限制，核 `end_words_exclusive*4` 不超过按**精确已选芯片/编译库**核定的 SRAMCAN 可用 byte extent，所有已选实例区间两两不交，并与同一 canonical 消息 RAM 容量/资源 claim 一致；缺可用 extent 事实即拒绝，不能只靠 HAL 对单个 handle 的末地址检查。HAL 的 `FDCAN_MESSAGE_RAM_SIZE` 宏在该源码 :233 出现，但这里不把它直接当 H723 板已验证的 SRAMCAN 容量。

验收用**假设可用 extent 至少 61 words 的纯计算 fixture**，各 element size 均选此 HAL 的 `FDCAN_DATA_BYTES_8`（stride=4 words），不代表 ICS 实板布局：实例 A offset=0，标准过滤器2、扩展1、RX FIFO0 四项、TX event 两项、TX FIFO 两项，其余0，`used=2+2+4*4+2*2+2*4=32`，区间 `[0,32)`；实例 B offset=32，标准1、扩展2、RX FIFO1 三项、dedicated RX buffer 一项、dedicated TX buffer 一项、TX queue 一项，其余0，`used=1+2*2+3*4+1*4+1*4+1*4=29`，区间 `[32,61)`。验收对拍两个实例的逐分区起点、总 end、canonical capacity claim；若 B offset=31、extent<61 words、任一 count/stride 非法或另一实例分区增长导致相交，必须在发布前拒绝，不能静默挪偏移。

UART 的公共 `data_bits` 是用户数据位数，HAL `WordLength` 是**包括可选校验位**的帧宽；HAL uart.h:66-77 明确校验占最高位，uart_ex.h:769-801 的接收 mask 再证实这一点。已选芯片真正支持、公共 family 允许并通过 Board/后端能力检查时，唯一转换表如下；`Parity` 同时映射 NONE/EVEN/ODD。不可实现组合拒绝，不把公开 data bits 直接转成同数字的 HAL `WordLength`。

| 公共 `data_bits` / `parity` | 私有 `Init.WordLength` / `Init.Parity` | 用户数据位 |
|---|---|---|
| 7 / NONE | `UART_WORDLENGTH_7B` / `UART_PARITY_NONE` | 7N |
| 7 / EVEN 或 ODD | `UART_WORDLENGTH_8B` / 对应 `UART_PARITY_EVEN` 或 `UART_PARITY_ODD` | 7E/7O |
| 8 / NONE | `UART_WORDLENGTH_8B` / `UART_PARITY_NONE` | 8N |
| 8 / EVEN 或 ODD | `UART_WORDLENGTH_9B` / 对应 `UART_PARITY_EVEN` 或 `UART_PARITY_ODD` | 8E/8O |

以下首先是**概念伪代码**，不是声明现有 SDK 有 `UartOptions.BaudRate` 属性或 `Enable` 的该签名。准确的公共 source 是 [UART owner](../drivers/uart.md) 的 `os_uart_default_options.initial_line.baudrate/data_bits/parity/stop_half_bits`；Host 具名 DTO 由这一 schema 生成。目标值仅说明投影关系，不承诺某块板的时钟可达到；括号中的 enum token 属设计的 SoC 包 typed 值，目标 C 宏由实际头文件解析：

```text
board.DebugUart 的初始线参数（概念表达）
  → os_uart_default_options.initial_line { baudrate = 115200,
      data_bits = 8, parity = NONE, stop_half_bits = 2, ... }
  → normalized Stm32H7UartInit.Init { BaudRate = 115200,
      WordLength = Bits8, StopBits = One, Parity = None,
      Mode = TxRx, HwFlowCtl = None, OverSampling = X16,
      OneBitSampling = Disabled, ClockPrescaler = Div1 }
  → generated private C: .Init = { .BaudRate = 115200U,
      .WordLength = UART_WORDLENGTH_8B, .StopBits = UART_STOPBITS_1,
      .Parity = UART_PARITY_NONE, .Mode = UART_MODE_TX_RX,
      .HwFlowCtl = UART_HWCONTROL_NONE, .OverSampling = UART_OVERSAMPLING_16,
      .OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE,
      .ClockPrescaler = UART_PRESCALER_DIV1 }
  → existing canonical UART initial_line fields / DTB projection from that same normalized graph
```

```text
SPI target FrequencyGoal + selected kernel clock + Board CS route
  → Stm32H7SpiInit.Init.CLKPolarity/CLKPhase/NSS/BaudRatePrescaler
  → generated private C designated members: .CLKPolarity = SPI_POLARITY_LOW,
      .CLKPhase = SPI_PHASE_1EDGE, .NSS = SPI_NSS_SOFT,
      .BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8
CAN nominal/data bitrate + selected clock + message RAM allocator
  → Stm32H7FdcanInit.Init.NominalPrescaler/.../MessageRAMOffset/StdFiltersNbr
  → generated private C designated members: .FrameFormat = FDCAN_FRAME_CLASSIC,
      .Mode = FDCAN_MODE_NORMAL, .NominalPrescaler = <checked derived integer>,
      .MessageRAMOffset = <checked allocated 32-bit word offset>,
      .TxFifoQueueMode = FDCAN_TX_FIFO_OPERATION
```

后两段仅展示被讨论的成员；真实生成器必须输出完整且验证过的 `SPI_InitTypeDef`/`FDCAN_InitTypeDef` 初始化计划及现有 canonical 字段，不能把片段当可直接编译的完整配置。`<...>` 是设计占位符，不是 C 语法。field map 对每一成员记录来源为用户 typed 字段、Board 已定事实、SoC 包事实、checked derivation 或共享 allocator，并连接到 canonical SourceFieldKey 和 C 成员；同一物理选择只有一个作者。HAL C struct 的内存布局从不作为 DTB/二进制 ABI。

## 8. H723 复位时的 MPU、FPU 与缓存

ICS H723 的 `board.cs` 用 ST 包的 `H723CpuStartup` 声明 CPU 启动策略。冻结声明中的 `cpu.*` 字段生成 `stm32h723_cpu.h`。两种 PC 导出共用这份头文件。当前 BuiltIn 固件使用 NuttX 公共向量和 `start`，由 ST 的 `__start(void)` 完成无栈供电握手并进入 C 启动。修改策略要求重新编译固件。外置 DTB 中仅保留运行时需要的设备配置。

ICS STM32H723ZGT6 使用片内 LDO。复位入口在第一次写 SRAM 前读取 PWR_CR3。该料号的 CMSIS 头将位 2 定义为 SCUEN。位值为 1 时，保留其他位，提交 LDO 并读回 CR3。前级已锁定配置时直接检查读到的值。只有 `(CR3 & PWR_SUPPLY_CONFIG_MASK) == PWR_LDO_SUPPLY` 且 CSR1.ACTVOSRDY 置位才允许进入 C。选择不符时停在 `stm32h723_supply_mismatch`，就绪等待耗尽时停在 `stm32h723_supply_timeout`。两处均可由调试器在无栈阶段定位。[ST RM0468 §6.4.1](https://www.st.com/resource/en/reference_manual/dm00603761-stm32h723733-stm32h725735-and-stm32h730-value-line-advanced-armbased-32bit-mcus-stmicroelectronics.pdf) · [H723 设备头](../../../../../modules/ST/soc/stm32/h7/hal/CMSIS/Device/ST/STM32H7xx/Include/stm32h723xx.h) · [配套 HAL 供电选择检查](../../../../../modules/ST/soc/stm32/h7/hal/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_pwr_ex.c)

H723 的 CMSIS 设备 ID 为 `0x483`。它的 A、Z 修订沿用复位或前级配置的 AXI SRAM 读并发度，H723 Host 及启动代码均不请求写 `AXI_TARG7_FN_MOD`。随包 CMSIS 模板把这项写入限定在设备 ID `0x450` 的旧修订。[H723 勘误 ES0491](https://www.st.com/resource/en/errata_sheet/es0491-stm32h72xx73xx-device-errata-stmicroelectronics.pdf) · [ES0392 §2.2.10 适用型号与修订](https://www.st.com/resource/en/errata_sheet/dm00368411-stm32h742xig-and-stm32h743xig-device-limitations-stmicroelectronics.pdf)

| 板级选择 | H723 启动行为及构建约束 |
|---|---|
| `Mpu = PrivilegedDefault` | 通过 NuttX 的 MPU reset helper 清除各 region，再执行 `mpu_control(true, false, true)`。MPU_CTRL 为 5，特权代码使用默认内存映射，HardFault 和 NMI 使用默认映射。此板使用 flat 内核。 |
| `Mpu = Disabled` | 复用已编入的 MPU reset helper，清除 region 并保持 MPU_CTRL 为 0。如果内核未编入 MPU 支持，入口要求 loader 已关闭 MPU。 |
| `Fpu = DoubleHardFloat` | 在 IRQ 初始化前调用 `arm_fpuconfig()`，同步屏障后进入后续初始化。NuttX 负责 CP10/CP11、FPCA 和任务浮点上下文。构建须同时具备 ARCH_FPU、ARCH_DPFPU、双精度指令与 hard-float 调用约定。 |
| `Fpu = Software` | 采用 NuttX 无浮点上下文的构建和编译器软件浮点 ABI；入口沿用复位态的 CP10/CP11。 |
| `EnableICache`、`EnableDCache` | 分别调用 NuttX 的 I-cache、D-cache 初始化，启动选择须与 ARMV7M_ICACHE、ARMV7M_DCACHE 一致；实际数据缓存策略仍由当前构建和硬件状态决定。 |

默认板启用特权默认映射、双精度 hard-float 及 I-cache、D-cache。外部 loader 按复位条件交接：特权 Thread 模式、有效 MSP、I-cache 与 D-cache 已关闭、脏数据已写回，可屏蔽中断已屏蔽，DMA 已停止。入口代码、栈及其在 MPU reset 前访问的内存必须可达；软件浮点入口需要复位态的 FPU。板包和 ST 包复用 NuttX 的架构函数，板级声明无需填写 MPU region 或缓存行大小。

复位入口在清 BSS 之前读取 SCB_CCR。任一缓存仍启用时，入口停在调试符号 `stm32h723_cpu_handoff_error`；软件浮点配置也检查 CPACR.CP10/11、CONTROL.FPCA 和 FPCCR.LSPACT。没有 MPU reset helper 的构建检查 MPU_CTRL.ENABLE。停机保留现场寄存器，可用调试器定位 loader 违反的交接条件。
