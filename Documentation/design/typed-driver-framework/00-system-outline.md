# 系统大纲与模块权威清单

Contract version：1.0。状态：H723 VGT6/ZGT6 封装设计已独立复核；手动 PC/Host 最小节点独立 PASS，限 C# 一次声明到 `pre-native candidate` HAL C/字段映射/诊断。Core+UART、Core+SPI及树外W25Qxx经真实Core/SPI/MTD/W25 C链的有限Windows hosted软件gate独立PASS：W25 R5为72 TU/七进程，R6 N1为57 TU、N-SPI为64 TU且两项回归runner/exe exit0；该C节点最终独立整体review已APPROVE0（P0–P3全0）。PC W25 Host R17另以24命令整条runner exit0，覆盖78份生成输出检查、五Host项目/demo file-app编译、ARM TargetAbi，以及测试Board的单W25Q32JV经SPI target→W25的CLI/直接file-app canonical C/DTB/P7 Stage、三claim/Catalog/source-map和有限负例；Stage不发布CURRENT。本有限PC Host节点最终独立review已APPROVE0（P0–P3全0）。ICS目标板保持STM32H723ZGT6，R17 demo不代表ICS PCB；VGT6是独立DIY示例。N2 H723 HAL IRQ仅设计批准，源码/板级未验证；真实NuttX VFS、MCU栈/RAM map、外部HEAP拒绝负例、DMA、动态switch、P9/native link、CMake/固件/板、完整ICS Stage仍待各自证据。新Cortex-M7配置的同代TargetAbi probe、一次CLI Stage及原assert_stage均PASS；9文件同SHA短路径副本上的单份`diagnostics.c` ARM目标`-c` exit0，depfile确认新P6与ARMv7-M IRQ头，nm核`g_modules` 128 B，原atomic宏重定义warning留存。该有界复验未重跑R17的直接file-app Stage及有限负例，也不证明P9/固件/板。先读[人读版与伪代码](01-usage-walkthrough.md)，精确 API 及 ownership 仍归各模块。

## 1. 最终系统：应用选择静态模块

各厂商 SoC/BSP 包的私有 Host typed 配置尽量沿用其已 pin 固件库的配置字段、层级和枚举语义；完整生产流程由同一已验证图生成 canonical C/DTB 与厂商 native 初始化数据。早期手动 PC 节点输出标明 `pre-native candidate` 的可读 C；R17所选demo经真实ARM TargetAbi后已生成并对拍canonical C/DTB的Stage代，P9发布和native链接仍待后续验证。公共 family API 与 `nuttx/tools` 保持芯片中立；ST 的 HAL reader、宏规则和生成器在 `modules/ST/soc/stm32/h7/host/tools`。精确规则见[Host §1.1](tooling/01-host-platform-config-compiler.md#11-厂商配置字段对齐与单源生成)，H7 是实际头文件示例，不限制其它厂商采用各自的 struct、表或函数参数形式。

核心保留操作系统基础能力；CPU架构、芯片、板、器件、文件系统、网络、服务和工具各有清楚的模块边界。应用用Host C#唯一选择精确芯片/封装、Board和所用外设/外接器件；所选芯片事实给出CPU架构、core、ISA和硬件能力，唯一module resolver据此选择公共架构模块、SoC/Board/native闭包及兼容工具链，并派生内部Kconfig架构/芯片符号。Kconfig人工输入只选OS软件且核对派生能力，Host归一化唯一规范设备图；MCU编译成一个静态链接固件。模块化不表示动态插件，不表示可以任意卸载kernel。

**当前 Board 目标是用户现有的 ICS STM32H723ZGT6 板**，板源基线为`D:/Project/ics_out_of_tree_in_reg_mode/ics_out_of_tree_in_reg_mode/nuttx/boards/ics-stm32h723zg`；VGT6/LQFP100 仅作为独立 DIY Host 料号示例。H743、F1/F2/F4 及其它板是未来按需扩展，不在本次批量移植。Core+UART、N-SPI和W25已完成有限Windows hosted C软件验证，测试Board的W25 Host Stage另经R17通过；N2 H723 HAL IRQ及ICS生产板链另验。完整产品SDK/模块接入、通用FS/socket桥及其余器件迁移仍按总体设计分别验收。

**模块依赖图：所有箭头只表示 consumer → provider，不表示生成或目录包含。** Board只依赖实际板载器件模块，应用另接器件不强制写进Board包。

```mermaid
flowchart TB
  App[Application] --> SDK[版本化C SDK]
  App --> Board[ICS H723 Board]
  App --> Extra[应用增配Driver]
  App --> FS[Filesystem]
  App --> Net[Network]
  App --> Service[Services]
  Board --> SoC[H723 SoC]
  Board --> Onboard[实际板载Driver]
  SoC --> Arch[公共CPU Architecture]
  SoC --> SDK
  Arch --> Core[Kernel / typed Core]
  Extra --> SDK
  Onboard --> SDK
  FS --> Bridge[通用typed内部桥]
  Net --> Bridge
  Service --> Bridge
  Bridge --> Core
  SDK --> Core
```

**Host构建数据流：箭头只表示输入/产物传递，不表示模块依赖。**

```mermaid
flowchart LR
  Shape[固定引用包的identity-only shape] --> Cs[C#一次声明: Chip + Board PCB + Enable]
  Cs --> Decl[冻结typed declaration]
  Decl --> Config[派生模块与native hidden宏 + OS兼容配置]
  Config --> Probe[同目标HAL/CMSIS事实与layout probe]
  Probe --> Resolve[确定性绑定 不重跑callback]
  Decl --> Resolve
  Resolve --> Gen[canonical C/DTB + native pins + early clock artifact]
  Gen --> Link[唯一native ELF与map]
  Link --> Reset[reset NativeStartup一次执行]
  Reset --> Load[Load纯验证 后续provider apply/Observe]
```




### 1.1 芯片厂商与板卡厂商是两条独立关系

ST是芯片厂商，ICS/正点原子/野火/DIY是板卡提供方；板依赖具体芯片描述，不放到ST芯片目录里。如下层级中ST、STM32、板厂商名称首先是组织名称，模块依赖可组成DAG，只有存在可复用payload且需要独立版本/依赖/发行时才成为CMake package，不能为了每级目录造一个空库。

**组织树：箭头只表示命名包含/变体；它不表示链接依赖。** 各板对H723的依赖见上方consumer→provider图，不在此混画。

```mermaid
flowchart LR
  ST[ST] --> STM[STM32]
  STM --> F1[F1 未来]
  STM --> F2[F2 未来]
  STM --> F4[F4 未来]
  STM --> H7[H7共享机制]
  H7 --> H723[H723精确芯片描述
本次]
  H7 --> H743[H743精确芯片描述
未来]
  ICS[ICS板厂商] --> ICS723[ics-stm32h723zg
本次唯一板包]
  ATK[正点原子] --> ATK723[其H723板
未来按需]
  FIRE[野火] --> FIRE723[其H723板
未来按需]
  DIY[DIY] --> DIY723[自制H723板
未来按需]
```

拟议目录：`modules/ST/soc/stm32/h7/`保存H7共有算法/描述，`h7/h723/`保存本次精确变体；未来`h7/h743/`、`stm32/f1/`等按需加入。`modules/ICS/boards/ics-stm32h723zg/`保存用户板包；其它板厂商在`modules/<package>/boards/<board>/`各自独立。不是把ICS板归入ST模块，也不是把H723作为H743删几个字段的默认子集。

### 1.2 Host C#复用公共机制，芯片事实独立精确

H7可以复用寄存器协议规则、算法、字段结构和验证器；H723与H743各自提供真实外设实例、地址、clock/IRQ/DMA映射、memory/master及能力。板只补晶振、实际接线/供电/封装选择和板载器件，不重复芯片寄存器事实。相同字段必须来自同一描述源，公共部分不能默认所有变体能力相同。

同系列芯片共用专业驱动公共API；经事实证明控制器版本相同的native实现、校验规则和公共事实块可在SoC包中组合复用，包作者无需逐型号抄写全量表。共享C#定义helper或共同基类也可用于组织这些已核共同部分；兄弟型号不互相继承成能力超集。每个精确型号仍显式列出真实实例与clock/IRQ/DMA/pin等差异，每个厂商完整料号再映射其封装可用成员，PC 校验只接受该完整料号的有效集合；不从系列名猜测实例数量。“某型号CAN控制器数量不同”仅是说明机制的假例，并非H723/H743已核硬件事实。

精确类型/factory在[Host §2/§4/§9.2](tooling/01-host-platform-config-compiler.md)。Board静态Chip成员选厂商完整订货料号入口 `ST.STM32.STM32H7.STM32H723.STM32H723ZGT6.Chip`，其descriptor通过public PlatformDraft.UseChip/context factories组合SDK sealed对象；包内显式映射系列/die/封装等事实与HAL编译条件，不能用HAL共用define充当完整料号或猜后缀。该料号有现存板工程`.ioc`记录，尚不证明ICS板量产实物已核验完整后缀。Board wrapper只组合endpoint，不能继承sealed identity或调用其他程序集internal ctor。完整生产流程的产品使用生成的 `IcsH723Config.Run(args,identity,Configure)`，不再选一次H723，也不按probe后的数值重跑callback；这不是当前手动预览节点已实现的命令。独立 DIY 可 `PlatformConfig.Run` + VGT6 精确 descriptor.Create(draft)，仍须以实际生成的 C# API 为准。

SoC 分层 C# 设备树是精确variant/pad/instance/route关系源，HAL/CMSIS是numeric/API源，Board C#是PCB/part/source选择源；生成shape/JSON/native/neutral均为派生表示，只有一张resolved图。H723 两封装的完整 bondout 取自[固定版本 ST 官方 pin XML 和 DS13313](tooling/01-host-platform-config-compiler.md#4-一次声明派生native构建与确定性绑定)，不是手抄的家族引脚并集：VGT6/LQFP100 没有 `PG11`，ZGT6/LQFP144 的物理 `#103` 是 `PA11`。类复用不允许H7超集默认存在，系列目录可补全具名 typed 引用，PC 按完整料号核实使用的资源。MCU只执行native C及数据，不执行Host继承或反射。

### 1.3 核心arch保留什么，厂商代码迁出什么

Architecture模块保留ISA/ABI、CPU启动公共流程、context切换、exception、通用cache primitive等CPU机制。ST RCC/PLL、外设寄存器、芯片IRQ映射、DMA路由与外设backend归SoC包；板级clock输入、pin连接、linker实际布局及初始化组合归Board包。实施终态必须将核心arch内历史ST F1/F4/H7及其它厂商芯片产品实现迁出或移除，但先提取H723及公共CPU实际依赖，不能按目录名连CPU基础设施一起删除。其它历史boards产品目录须在引用清理后从核心移除，首支持板及H723芯片实现完整迁树外；核心最终不保留厂商芯片/board产品副本，历史参考保存到核心发行之外；实际用户外树板源迁出核对前保留。具体删除/迁出清单和顺序归[模块规范](implementation/05-module-packages.md)。当前授权的 PC 预览节点不包含这批源码迁移或删除。

芯片包的精确CPU事实与构建策略分开：core/ISA/实际硬件单元是事实；float ABI、endianness编译模式及ABI flags是所选工具链、公共架构模块和OS支持范围内的策略。resolver须验证完整依赖闭包、工具链与OS配置的兼容性，不能把一种策略硬写成芯片物理属性。首板H723仍按现有ARM路径落地；公共合同不得假定未来非ST芯片或多CPU目标都只有一个CPU/core，也不要求本轮实现这些目标。

### 1.4 应用如何获得内核和模块

`find_package(... CONFIG)`解析SDK及包的版本化目标；可用显式`CMAKE_PREFIX_PATH`或包DIR，可选本机CMake registry便利索引。发现不代表启用，CMake包登记不等于MCU设备注册。早期C#唯一声明Board/chip/所用硬件并冻结、派生native依赖和hidden宏后，SDK bootstrap启动隔离NuttX子构建；该子构建拥有唯一Kconfig/生成头和最终ELF。Host生成可达注册表显式引用所选native导出，core启动再注册typed实例。 ARM模块首轮Kconfig装配按[模块§2.2–2.3](implementation/05-module-packages.md)的DC-K01/DC-K02合同：四个核心插槽接三个包文件及C#所选硬件派生的隐藏selector映射；这里只导航，不重复字段或Kconfig规则。

路径负责定位Device，Session/Request/lease规则保持现有owner。普通文件/网络socket FD保留，硬件操作使用typed API；模块选用不能退回旧硬件FD。Host明确PIO/IRQ/DMA，只有实际物理传输层负责DMA/cache，不因树外包多一层而重复映射。完整CMake例和SDK合同见[05](implementation/05-module-packages.md)。

## 2. 单一权威规则

公共类型/全局状态编码/ABI归core01；Device身份/接口和配置权限归core02；backend注册与porting归core03；运行兼容/诊断归core04；Request/事件状态机归core05；provider lease/启动/PM归core06；clock/reset/pin/IRQ/DMA/power/regulator专业provider API与clock schema归core07。平台memory报告、cache/DMA映射归platform01；设备树canonical schema与动态switch归platform02。每个family只定义自己的参数、detail与专业payload，引用共同契约。

同一事实只允许一个编写源或一个schema加受控生成消费。SoC互连事实、board实际RAM/linker与实际MPU/cache各有来源，通过归一化合成运行报告；DTS不能凭空造master/RAM，BSP不能重新制定应用策略。driver和family不能各自定义第二套Request、allocator/cache owner、clock启停表。

## 3. 模块manifest、依赖与阶段

“基础必需”表示任何启用此设备模型的产品都采用相同契约，不要求每个镜像有动态堆或全部服务。“按实例启用”表示能力模型有规范，仅实际产品实例/用途才链接代码和分配RAM。

| 模块/API或类型权威 | 文件 | 必需性 | 主要依赖 | 阶段 |
|---|---|---|---|---|
| 公共C ABI、os_result/ID/deadline/完成头 | [core01](core/01-c-api-contract.md) | 基础必需 | 无family依赖 | A |
| registry、Device/Session、配置owner | [core02](core/02-device-namespace.md) | 基础必需 | core01/platform02 | A-B |
| BSP typed binding注册与porting | [core03](core/03-bsp-porting.md) | 基础必需 | core01/core02/core06/platform01 | B |
| FD兼容、诊断、SDK版本清单 | [core04](core/04-runtime-compat-diagnostics.md) | 基础必需 | core01/02/05/06、平台报告 | A-E |
| Request/Subscription/lease状态机 | [core05](core/05-request-event-lifecycle.md) | 基础必需 | core01/core02 | A-B |
| providers、启动/失败回滚、PM | [core06](core/06-resource-startup-pm.md) | 基础必需 | core01/02/platform02 | B |
| typed clock/reset/pin/IRQ/DMA/power/regulator | [core07](core/07-platform-resource-providers.md) | 按实际provider启用 | core01/03/06/platform01/02 | B |
| memory/master/CPU view、mapping与DMA | [platform01](platform/01-memory-master-dma.md) | 按实际memory/DMA能力裁剪 | core01/05/06 | B-C |
| canonical DT schema、typed C/DTB、switch | [platform02](platform/02-device-tree-dynamic-config.md) | 配置权威必需；重配按支持能力 | core01/02/05/06/platform01 | B |
| CAN/CAN FD帧与终态事件 | [CAN](drivers/can.md) | 按实例启用 | core01/02/05/06 | D |
| SPI transaction | [SPI](drivers/spi.md) | 按实例启用 | core01/02/05/06/platform01 | C |
| I²C messages | [I2C](drivers/i2c.md) | 按实例启用 | core01/02/05/06/platform01 | D |
| UART字节、RX lease与线路完成 | [UART](drivers/uart.md) | 按实例启用 | core01/02/05/06/platform01 | C |
| GPIO line与edge | [GPIO](drivers/gpio.md) | 按实例启用 | core01/02/05/06 | D |
| Timer/alarm | [Timer](drivers/timer.md) | 按实例启用 | core01/02/05/06 | D |
| PWM waveform | [PWM](drivers/pwm.md) | 按实例启用 | core01/02/05/06 | D |
| ADC sample/stream | [ADC](drivers/adc.md) | 按实例启用 | core01/02/05/06/platform01 | D |
| DAC value/waveform | [DAC](drivers/dac.md) | 按实例启用 | core01/02/05/06/platform01 | D |
| SD/MMC host、枚举与介质 | [SDMMC](drivers/sdmmc.md) | 按实例启用 | core01/02/05/06/platform01/block | C-D |
| Block geometry/progress/persistence | [Block](drivers/block.md) | 按实例启用 | core01/02/05/06 | D |
| MTD erase/program/bad-block | [MTD](drivers/mtd.md) | 按实例启用 | core01/02/05/06/platform01 | D |
| NIC packet/link，socket服务内部接口 | [Ethernet](drivers/ethernet.md) | 按实例启用 | core01/02/05/06/platform01 | D |
| USB host与动态拓扑 | [USB Host](drivers/usb-host.md) | 按实例启用 | core01/02/05/06/platform01 | D |
| USB device endpoint/class | [USB Device](drivers/usb-device.md) | 按实例启用 | core01/02/05/06/platform01 | D |
| Display surface/present | [Display](drivers/display.md) | 按实例启用 | core01/02/05/06/platform01 | D |
| Camera sensor/capture/frame | [Camera](drivers/camera.md) | 按实例启用 | core01/02/05/06/platform01/i2c | D |
| Audio period/stream | [Audio](drivers/audio.md) | 按实例启用 | core01/02/05/06/platform01 | D |
| Sensor物理量与batch | [Sensors](drivers/sensors.md) | 按实例启用 | core01/02/05/06/spi或i2c | D |
| RTC calendar与backup/alarm | [RTC](drivers/rtc.md) | 按实例启用 | core01/02/05/06 | D |
| Watchdog不可停/window约束 | [Watchdog](drivers/watchdog.md) | 按实例启用 | core01/02/05/06 | D |
| Entropy/RNG bytes与健康状态 | [Entropy](drivers/entropy.md) | 按实例启用 | core01/02/05/06 | D |
| CRC算法/context与结果 | [CRC](drivers/crc.md) | 按实例启用 | core01/02/05/06/platform01 | D |
| FMC banks/外部RAM/retention | [FMC Memory](drivers/fmc-memory.md) | 按实例启用 | core01/02/05/06/platform01/02 | B-D |
| QSPI/OSPI transaction/mapped/XIP | [QSPI OSPI](drivers/qspi-ospi.md) | 按实例启用 | core01/02/05/06/platform01/02 | D |
| Console软件FD/整包Shell | [Console Shell](services/01-console-shell.md) | 按服务启用 | core01/02/04/05/UART | C-D |
| Host C#配置编译与能力验证 | [Host Compiler](tooling/01-host-platform-config-compiler.md) | 配置编写必需，运行于PC | canonical schema/provider/family/SoC bindings | A-B |

平台内部descriptor/master/routing/region等定义由对应平台模块拥有；typed Session与专业参数/result/detail由对应driver模块拥有。生成owner manifest应能定位每个类型/函数唯一文件，不能只按引用次数猜定义权威。

## 4. 全局行为与迁移终态

公开C方法分三类：同步方法返回专业terminal且结束借用；Submit只表示接纳，专业completion可靠一次；Wait/GetResult成功表示取得终态而非硬件成功。WaitCallbacks成功才归还context，Release需要terminal+callback drain。Close成功包括硬件静止、回调排空及已发应用lease归还。详尽状态与参数规则只在core01/05定义。

唯一人工输入为.NET10 Host C#配置程序和SoC/board类库；DTS仅可作为受控生成中间，不能手改成第二配置源。Host执行与最终validator独立，最终描述总要核对能力/预算/版本。MCU data Load无硬件副作用；Activate是串行switch transaction，先停共享依赖闭包，应用新配置、收集实际报告、原子发布，失败恢复必须如实确认。external RAM/XIP涉及CPUheap/stack/code，不以drain driver Request假装可以停机；不支持安全切换则Busy/Unsupported，geometry/placement首版运行期固定。

最终所有硬件消费者使用typed核心，包括应用、console服务内部UART、FS内部block/MTD与协议栈controller。普通file/socket以及非硬件PAL基础FD保持。分阶段内部回归可并存旧实现，但最终不保留硬件POSIX兼容层或第二套配置/中断owner。

## 5. 实施阶段与验收边界

公共header构建顺序为types/状态编码 → Device/Request/provider接口 → canonical平台schema与专业参数 → typed backend接口；内部函数可通过具名forward declaration解除编译依赖，不复制结构定义。实现依赖顺序为registry/provider基础 → DT loader/report规范化 → lifecycle/runtime-service参与者 → 启动与switch协调器 → family upper/backend → 应用/FS/network/console消费者迁移。平台切换和registry互相调用不意味着两份publisher；其唯一入口以core02/core04/platform02分权契约为准。

实施按Ponytail full的产品尺度取最小完整方案：复用现有层/接口，保持架构清楚、API好用、扩展自然、BSP适配省事，不为未要求的假想场景增加平行抽象或航天级认证流程。正常流程正确性、互操作、单片机资源/性能、DMA/cache、生命周期与数据完整性仍须落实，真实外部输入边界和防数据丢失的错误处理不可剪掉。测试集中在大的集成节点，套件与实板由用户决定；设计审阅、源码审核、目标构建、套件和板证据分别如实记录，未执行的不写PASS。

每个模块的拟header/实现路径在模块末尾“实施落点”定义。交付单元必须包含该模块公开header、typed backend header、framework逻辑、启用的arch/board适配和验收探针；不只创建SDK头文件就宣布完成。核心ABI与生成schema先冻结，专业能力按产品选型启用，依赖缺失在构建/Load拒绝而不是运行空成功。

A冻结模型/API与消费者清单和HostSDK schema；B建立Host compiler/数据Loader/registry/providers/report/启动与switch；C用H7 UART/SPI/SD证明direct/bounce/PIO、callback、ownership与整包Shell；D完成产品所需专业家族；E删除旧硬件入口并验证裁剪/资源/性能。本文为总体设计规范；PC最小节点以及Core+UART、Core+SPI、W25有限hosted C软件gate分别独立PASS（W25 R5七进程，N1/SPI R6回归），C节点最终独立整体review已APPROVE0（P0–P3全0）。PC W25 Host R17另在测试Board单器件范围完成canonical C/DTB Stage与原有限负例整条runner PASS；本有限PC Host节点最终独立review已APPROVE0（P0–P3全0）；P9和真实NuttX/MCU/板行为仍待实际证据，N2 H723 HAL IRQ仅设计批准。

测试需对照具体模块验收表：host证明ABI/状态机/规范化与错误语义；H7板证明DMA可达/cache/IRQ/FIFO/clock/外部RAM与真实终态。预算和具体board参数在首板选定后冻结，核心API与状态不能因board未定悬空。

## 6. 家族配置输入与canonical投影导航

25个家族的专业ROOT、嵌套字段、明确NONE及runtime-only决定唯一见[platform02 §3.5.2](platform/02-device-tree-dynamic-config.md)；精确结构/validator/factory recipe归各driver owner。CAN使用单一 `os_can_default_options` 聚合初始config与Session open队列；UART使用既有唯一聚合。Timer没有board默认Arm/deadline；CRC接口profile为NONE，Compute/Submit/Begin显式给算法profile，只有Begin创建incremental context。USB枚举endpoint、GPIO订阅、RTC校时/alarm及所有buffer/lease/request都保持运行输入。

普通GenericOpen先完整验证并物化每个接口的必要profile/附件，首次设备配置只由原owner初始化/配置事务安装；后续Session只建立自己的状态。接口profile与连接/transport附件不同，NONE不免除编译能力、父连接、资源及容量要求；Generic flags与专业flags翻译及SD raw-host显式owner要求见[core02](core/02-device-namespace.md)和各family owner。不为统一外观给每个运行record创造默认root、getter或聚合。
