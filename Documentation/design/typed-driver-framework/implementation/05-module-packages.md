# 静态模块、树外包与STM32H723首目标

> 客户工程当前只交付 UART。下文涉及的独立 W25Qxx 包、PC 样板和 hosted MTD 测试均已退出当前源码树，对应路径、命令和验证结果仅供回顾原阶段。

Contract version：1.0。设计候选，未实施、构建或测试。模块是构建期选择、依赖与发行单元，不是动态下载插件；MCU仍为C接口及静态链接。公共36模块的API/ownership不因源文件树外放置而变化。

## 1. 范围与模块分类

本次交付为核心framework、Host配置及生成器、模块SDK与树外接入、通用FS/socket/console内部桥、唯一首目标`ics-stm32h723zg`所需arch/SoC/board支持。历史驱动和其它芯片以后按实际需求迁移；不承诺将全部旧drivers/arch/boards适配，不以全历史文件或所有defconfig数量作为验收分母。W25Qxx/NorBlock用于完整树外包接入参考，选用时按本文及03迁移其native实现；不能假称已实现，也不要求批量迁其它型号。

所有新增厂商 SoC/BSP 包在各自已 pin 固件库版本下提供私有 typed 配置到 native 初始化字段的确定投影；字段名称、层级和枚举语义尽量与该库一致，差异在包内说明且验证。包输入仍归既有专业 schema/单一 `.def` 与 Board C# 事实 owner，不增一份人工映射表；Host P6 从同一已验证图生成 canonical C/DTB 和受控的厂商 C 初始化器。对只有配置表或函数参数的厂商库照其真实形式接入，不要求仿造 HAL struct。模块版本 pin 变更后重新检查字段映射与目标编译，公共 API 不按厂商扩字段。见[Host §1.1](../tooling/01-host-platform-config-compiler.md#11-厂商配置字段对齐与单源生成)。

| 模块种类 | 放置与职责 | 依赖/裁剪规则 |
|---|---|---|
| kernel/core | 核心仓`kernel/ sched/ mm/ libs/ include/`及`drivers/typed/core,providers,platform`等实际既有/拟议目录 | 调度、内存、ABI、registry/request为基础必需；同一发行模块可以含多个内部目录，不为每个.c造包；不可任意卸载 |
| arch CPU | 核心仓所选`arch/arm/src/common`及Cortex-M公共启动/异常/IRQ/ABI支持 | 首目标只选真实依赖；公共CPU代码不随旧boards删除；硬件无关接口不绑定H723 |
| SoC support | 树外`modules/soc/st/stm32/h7/`，含native、Host binding、schema与包配置 | STM32H723所需寄存器/HAL/provider/backend实现；依赖arch和SDK，不能复制framework DMA/cache/policy |
| board | 树外`modules/boards/ics/ics-stm32h723zg/` | 唯一板包，连接、启动胶水、clock/pin/linker/内存事实及其配置；依赖SoC；每个固件恰好一个Board |
| driver | 树外`modules/drivers/w25qxx/`、`nor-block/`及以后按需包 | 依赖SDK和声明的parent接口角色；独立于特定board/厂商HAL；选中才链接及分配资源 |
| filesystem/network | 核心仓现有`fs/ net/`可作为可选静态模块，树外扩展同协议 | FS算法/网络栈和普通file/socket保持；启用storage时必须包含03私有桥，不把树外化变为硬件FD兼容借口 |
| services | 核心`drivers/typed/services/`或树外服务包 | console/storage manager等按启用服务选入；core04永久服务注册与固定生命周期不变 |
| Host tools | 核心`tools/platform-config,PlatformConfigSdk,PlatformConfigSchema`；包自带host/schema | PC .NET10运行，生成canonical C/DTB/catalog；不把C#带到MCU |
| application | 树外应用根项目，包含CMakeLists、board.cs、profile、native源码和版本锁定记录 | 引用SDK/Host包，C#选择Board或DIY精确chip/硬件；OS_CONFIG选软件，模块闭包由声明派生；不反向包含内核私有结构 |

“一切皆模块”指上述所有层有明确依赖和可选边界，不要求所有目录迁出核心、不允许随意卸载基础core，也不新增进程级插件加载器。固定核心层不能关掉其依赖仍宣称API可用。模块缺失在配置/链接明确失败，运行缺能力沿原Unsupported规则。

## 2. SDK与CMake package合同

SDK发行名`NuttxSDK`，版本与framework ABI/schema版本同时记录，目标namespace为`NuttxSDK::`。导出`Typed`（公开C typed头/ABI要求）、`Backend`（受支持backend/provider头，依赖Typed）、`HostTools`（PC生成工具定位与版本元数据）、`CoreSource`（受控核心源码/构建入口位置）。它们是版本化SDK目标/接口，不是当前内核进程的“对象实例”。NuttX核心源码及构建脚本作为该SDK受控source component提供；kernel归档依resolved config在应用build目录生成，禁止拿其它board的预编译kernel静态库冒充通用SDK。

SDK使用CMake标准`install(TARGETS ... EXPORT ...)`、`install(EXPORT ... NAMESPACE NuttxSDK:: ...)`、`configure_package_config_file`和`write_basic_package_version_file`生成可迁移安装包。源码树构建也可通过`export(EXPORT ... FILE ...)`产生build-tree targets与对应build-tree Config；两种Config不能混用硬编码原源码绝对路径。依赖方使用`find_package(NuttxSDK 1 CONFIG REQUIRED)`；Config校验实际ABI/schema兼容范围，不仅比较任意major。

SDK构建期拟议接口（由`NuttxSDKModules.cmake`实现，**不是现有CMake内置函数**）：

```cmake
nuttx_sdk_register_module(
  TARGET <namespaced-module> KIND <SOC|BOARD|DRIVER|FS|NET|SERVICE>
  METADATA <canonical-absolute-module.json>
  VERSION <semver> PACKAGE_CONFIG <absolute-Config.cmake>
  SDK_ABI <major> SCHEMA_ABI <major>
  SOURCE_DIR <absolute-package-source> NATIVE_TARGET <namespaced-native-target>
  DEPENDS <module-targets...>
  [HOST_PROJECT <absolute-csproj>] [SCHEMA_DIR <absolute-schema-dir>]
  [HOST_SHAPE_SOURCE <canonical-absolute-SoC-.def>]
  [KCONFIG <absolute-Kconfig>]
  [SOC_SELECTION_KCONFIG <absolute-file>] [SOC_ALIAS_KCONFIG <absolute-file>]
  [SOC_SELECTION_SYMBOL <Kconfig-symbol>]
  [SOC_SOURCE_ROOT <absolute-chip-root>] [SOC_INCLUDE_ROOT <absolute-include>]
  [ARCH_ID <arch>] [CHIP_ID <chip>]
  [BOARD_CONFIG_ROOT <absolute-configs>] [LINKER_DIR <absolute-scripts>]
  [TOOLCHAIN_FILE <absolute-cmake>])
nuttx_add_firmware(NAME <target> PLATFORM <C#-source>
  OS_CONFIG <OS-software-settings> PROFILE <product-profile.json>
  SOURCES <application-C-sources...>)
```

register_module仅建立一个IMPORTED INTERFACE描述目标和受控元数据，不add_subdirectory编译、不跑Host、不注册运行设备。同TARGET重复且同版本/同来源幂等，版本或来源冲突FATAL_ERROR；kind/必需字段/路径存在性/SDK约束在接纳时检查。依赖只能是已find_package取得的具名模块；拒绝环和多个board，不靠filesystem glob自动链接所有包。源码、Host项目、schema均来自同一包版本，未启用native模块不进入固件；声明前所引用Host包的shape可先生成以提供identity-only类型，不等同选择全部硬件。

nuttx_add_firmware每个应用bootstrap build tree只允许一个固件；多固件使用独立build目录。首版用标准`ExternalProject_Add`建立独立NuttX子构建，应用根为`project(... LANGUAGES NONE)`，不把现有核心作为add_subdirectory嵌入应用根。子构建SOURCE_DIR是SDK CoreSource目录，BINARY_DIR是应用build中的`kernel/`；核心原CMAKE_SOURCE_DIR/BINARY_DIR、Kconfig生成、nuttx_context、startup/linker和最终`nuttx` executable均在该子构建保持一致。外层NAME是管理custom target，最终ELF唯一owner是子构建nuttx；不另定义第二个firmware ELF，也不混用其它build的生成头。

helper先按[Host §4](../tooling/01-host-platform-config-compiler.md)编译/单次运行C# declaration，冻结硬件identity/器件/endpoint，再解析其board/modules native依赖集合，生成受控selected-modules CMake输入，携带已解析包Config/source路径与版本。它将由唯一声明派生的board路径、兼容toolchain、用户OS_CONFIG、源码、冻结declaration及derived manifest传给子构建；这些路径不是另一个用户hardware选择；路径参数按CMake list语义转义，不传shell拼接命令。子构建再次find_package同一确定来源并核对版本，先接Kconfig和Host生成、再按拓扑add_subdirectory各native SOURCE_DIR到唯一binary目录，检查NATIVE_TARGET存在。`NuttxBuild::Config`由子构建提供给native库，包含本固件生成配置/include与ABI编译参数；find_package登记阶段不得读取未生成.config。依赖变化触发子构建重新configure，不能ExternalProject stamp命中而忽略新的schema/module输入。

子构建在nuttx_context就绪后使用现有`nuttx_add_external_library(target MODE KERNEL)`接入SoC/Board/driver内核native库；NATIVE_TARGET若为ALIAS，先解析为实际非IMPORTED STATIC目标再调用，禁止对alias改属性。应用源沿应用构建入口，生成catalog/glue由唯一core boot引用，全部最终进入同一nuttx；不得在外层调用依赖nuttx_context的内部函数。现有BOARD_CONFIG/NUTTX_EXTRA_BOARD_DIRS/EXTERNAL_NUTTX_APPS_DIR可复用；新module manifest hook需按此方案实施，今天没有可工作的nuttx_add_firmware。禁止把find_package成功描述成内核已可导入的静态SDK。kernel本身仍按resolved config编译，不发行跨board通用kernel二进制。

外层无需C/ASM编译器；`CMAKE_TOOLCHAIN_FILE`由helper显式传入子configure，子project第一次启用C/ASM前生效。精确芯片包给出CPU架构/core/ISA及硬件能力，Board包**必须**提供可迁移的默认`TOOLCHAIN_FILE`；唯一resolver按芯片事实和公共arch模块兼容约束核该默认工具链，应用可显式指定兼容工具链替代默认。float ABI、endianness模式及ABI flags属构建策略，不可仅凭芯片名称直接定死；选中工具链/策略须同时满足芯片CPU/ABI、arch实现、OS及全部已选native依赖，并与TargetAbi probe/最终编译参数一致。即使应用显式指定工具链，Board默认文件仍是包注册必需字段。不先探测Host compiler再修改。CI记录子构建真实工具链/配置及最终ELF身份。

### 2.1 元数据来源与子构建首轮配置

所有模块字段由包作者的唯一module声明源生成Config调用与manifest投影，不由target名字猜package名字。VERSION为该包发行版本，PACKAGE_CONFIG为当前Config的真实绝对路径；SOURCE_DIR及其余目录经REAL_PATH归一并记录原安装prefix。SDK_ABI/SCHEMA_ABI为包声明需要的兼容major，精确版本/能力由同源catalog声明核对。module identity是TARGET，native identity是NATIVE_TARGET；重复identity只有version、canonical Config/source与ABI及全部已声明元数据（包括三个Kconfig路径和显式SOC_SELECTION_SYMBOL）相等才幂等，否则拒绝。子构建使用记录的Config路径重新加载，不重新宽搜索其它checkout；native目标在单固件子构建内唯一，不让同源码从核心和树外各编一次。

`B1-CATALOG`固定上述**唯一作者输入**为随包版本发布的`module.json` v1。包发布工具只从它生成Package Config中的`nuttx_sdk_register_module(...)`、selected manifest投影、Host typed包索引及C注册glue输入；作者不得另写一份同义CMake参数。B0登记函数新增`METADATA <canonical-absolute-module.json>`，与全部原字段一起参与重复注册相等性、父/子pin核对及configure依赖。声明中的路径相对包根，生成build-tree/install-tree Config时分别解析并由B0 REAL_PATH核实；`PACKAGE_CONFIG`由实际生成Config确定，不作为可移植JSON输入。顶层键精确为`formatVersion:1,target,kind,version,sdkAbi,schemaAbi,sourceDir,nativeTarget,depends[],hostProject?,schemaDir,kconfig?,bindings[]`；`depends[]`元素只接受上述对象形式，空数组合法；当前尚未发布包无需旧格式兼容。SOC必需附`socSelectionKconfig,socAliasKconfig,socSelectionSymbol,socSourceRoot,socIncludeRoot,archId,chipId,hostShapeSource`，其中`hostShapeSource`是包相对唯一`.def`路径；BOARD必需附`boardConfigRoot,linkerDir,toolchainFile`，必需性和唯一SOC依赖仍按本节。publisher从该SoC字段生成Config调用的`HOST_SHAPE_SOURCE`正规化绝对路径，登记函数与`METADATA`指向的同版JSON核相等，并纳入重复注册、父/子pin和configure依赖；Host compiler importer读取同一个已pin路径，并生成供SoC/Board程序集使用的封闭typed descriptor数据，不把路径/字符串lookup暴露为普通authoring SDK API。缺字段、路径不存在、越出包根或两处不一致则在声明前拒绝，不允许第二条shape路径。每个`bindings[]`项固定`bindingId:u32,familyId:u32,bindingRole:u32,optionKind:u32,schemaMajor:u16,schemaMinor:u16,inputRoot:{namespaceBindingId:u32,recordId:u32},parentFamilyId:u32,parentBindingRole:u32,parentConnectionRole:<generated Host token|null>,connectionRecord:<SourceKey|null>,adapterHeader:<package-relative path>,adapterSymbol:<C identifier>,adapterSignature:<BSP_FIXED_V1|EXTERNAL_PARENT_OPTIONS_V1>,kconfigSymbol:<symbol|null>,capacityRoots:SourceKey[]`。这些只登记身份、来源、连接和编入条件；专业能力、单位、几何、寄存器、预算字段只在包的专业schema/native事实源写一次。`adapterHeader`中的真实C prototype是唯一签名，生成glue按声明的封闭调用形态直接引用，编译/链接核对；不能把JSON字符串当运行函数指针。

`bindings[]`仅另允许可选`executionRoute:"FORWARDED"`：省略表示原物理route；显式值只对有`parentFamilyId`及`EXTERNAL_PARENT_OPTIONS_V1`的MTD逻辑binding合法，未知值/组合在`ModuleSdk/module_metadata.py`与`PlatformConfigSchema/PackageModuleReader.cs`拒绝。已选产品的source projection producer及后续`platform-config/BindingCatalogEmitter.cs`从同一pin把它投影为`os_platform_binding_entry.flags`的生成bit0 `OS_PLATFORM_BINDING_FLAG_FORWARDED`；fixture只薄转发该compiled row，不另写flag。MTD family按该bit冻结route，不能从`resume`函数指针推断；这个包字段不向Host作者提供第四种SPI传输方式，PIO/IRQ/DMA仍归物理target配置。

```json
{"formatVersion":1,"target":"W25Qxx::Driver","kind":"DRIVER","version":"1.0.0","sdkAbi":1,"schemaAbi":1,"sourceDir":"native","nativeTarget":"W25Qxx::Native","depends":[],"hostProject":"host/W25Qxx.Host.csproj","schemaDir":"schema","bindings":[{"bindingId":268438529,"familyId":12,"bindingRole":1,"optionKind":2,"schemaMajor":1,"schemaMinor":0,"inputRoot":{"namespaceBindingId":268438529,"recordId":1},"parentFamilyId":2,"parentBindingRole":1,"parentConnectionRole":"SpiTarget","connectionRecord":{"namespaceBindingId":268438529,"recordId":2},"adapterHeader":"include/w25qxx_adapter.h","adapterSymbol":"w25qxx_register_instance","adapterSignature":"EXTERNAL_PARENT_OPTIONS_V1","executionRoute":"FORWARDED","kconfigSymbol":null,"capacityRoots":[]}]}
```

下一PC批的W25包在**此同一module pin**实际交付`host/W25Qxx.Host.csproj`，只依赖中立`PlatformConfigSdk`和包生成options/projection，不引用ST/Board或目标native库。其唯一`schema/w25qxx_options.h`的受限`OS_PACKAGE_OPTIONS_FIELDS(X)`、型号宏和core imported ABI，经同一ModuleSdk通用producer在包发布时预生成Host只读`W25QxxOptions`，selected阶段只在build outdir生成C extension与`product_host_projection.json`并核包内预生成代码同源；W25 Model字段/16B ABI等只在包生成结果与P0核过的projection出现，中立SDK消费值桥不写死W25。当前`PackageFactsReader`/`TargetAbiCatalogReader`要求每个已选包有`schema/target-instances.json`及`schema/target-abi-inventory.json`，故由同版`module.json`发布生成W25的owner/version相同且`instances[]/facts[]/memoryHooks[]/rows[]`为空、`complete:true`的两份清单，并纳入原TargetAbi provenance；空清单不产生W25静态实例、物理SPI能力或PCB事实。ModuleSdk product producer仍只支持core加一个选中外部DRIVER，缺/第二包明确失败，不从另一包复制root或接口。

包Host投影根部除既有`schemaHeader`路径，再由同一selected producer写`schemaHeaderSha256`，记录这次实际读取的`schema/w25qxx_options.h`字节SHA-256；两者组成该生成物的普通来源闭包。P0沿原文件hash helper核当前头与所存值相等，不等或缺文件即拒旧投影进入Stage、旧CURRENT不变；直接Stage不能因未重跑producer而绕过。此字段不写入`module.json`或pack JSON，不是签名/防伪，也不增加第二C parser或W25目标布局probe；头变更只由原producer再生build outdir同代投影。

包头继续以`OS_W25QXX_MODEL_W25Q32JV=1u`为唯一型号值，并用通用`OS_PACKAGE_ENUM_VALUES(X)`给出本包唯一`X(2u,W25Q32JV,OS_W25QXX_MODEL_W25Q32JV)`：field2必须是已选root的ENUM，producer核值唯一/可表达，只解析受限field/enum清单与简单u32字面量宏，不扫描`OS_W25QXX_*`前缀或解释任意C表达式。中立ModuleSdk按已选`moduleTarget`受限合法形状派生包C#名称（本包`W25Qxx::Driver→W25Qxx`），据同一header/module生成`product_host_projection.allowedValues`、`W25QxxModel`、`W25QxxOptions`、`W25Qxx.Add`及只读`GeneratedPackageBinding`；无法命名或超出本批单root/单u32 enum能力明确Unsupported，不加W25分支。包开发/发布时用此通用模板**预生成**`host/Generated{modulePrefix}Options.g.cs`（本包为`host/GeneratedW25QxxOptions.g.cs`）并固定编入Host项目；正常selected阶段只核包内预生成DTO/projection与当次pin/header所推预期相等，生成输出仅写build outdir，不回写包源或借全局MSBuild路径。描述值只携SDK公开的module/version/binding/family/role/root与`typeof(MtdDevice)`/`typeof(SpiTarget)`，adapter/route/connection/interface从P0所选事实取；精确record/Run重载及effective role规则仍归[Host §9](../tooling/01-host-platform-config-compiler.md)。

测试Board在`nuttx/tests/platform_config/w25_demo/board/module.json`同样声明自己的`hostProject:"host/PcW25DemoBoard.Host.csproj"`及唯一所选SoC依赖；它的SPI1/CS可编译事实、目标probe和`board.cs`均归测试Board，不能把ICS现板接线当作正例。该同一`board.cs`的两条直引分别核该Board与W25的`module root+hostProject`；通用`SelectedManifestReader.VerifyOpenedPlatform`只逐项核**实际**直引、允许中立SDK项目，不要求全部selected module都直引。具体file-app路径/API和Stage证据界限唯一见[Host §5](../tooling/01-host-platform-config-compiler.md)，CS九字段及私有原生边界见[SPI §9.1](../drivers/spi.md)。此处不增加另一包发现、项目解析或生成发布系统。

普通PC Host file-app的非AOT入口属性由[Host §5](../tooling/01-host-platform-config-compiler.md)唯一规定；它不改变`module.json.hostProject`、包Host项目、选中pin或本节的模块构建合同。

上述W25两份空清单仍分别满足现有`PackageFactsReader`和`TargetAbiCatalogReader`各自的必需字段形状；空内容及owner/version由同一包元数据生成，不由Host demo手写另一张W25型号/几何表。W25的16B目标C布局目前由包头`_Static_assert`与同源Host投影声明为**待目标编译核实**的布局承诺；本批实际TargetAbi小probe只编译测试Board的SPI/CS私有事实头，不会因为W25 inventory `rows[]`为空就编译`w25qxx_options.h`。W25布局的目标C编译/链接仍在后续gate，空清单或Stage不能代替native adapter链接、HAL执行或板级接线。

示例数值`268438529=0x10000c01`为已分配W25 MTD绑定，`NorBlock::Driver`固定`0x10000b01`（BLOCK=11/PRIMARY=1，父MTD=12/PRIMARY=1/Host `MtdDevice`），不得遇冲突另选ID；重复binding ID不同来源/版本/签名直接拒绝。W25父引用的wire family为`OS_FAMILY_SPI=2`、wire role为PRIMARY=1，Host连接角色`SpiTarget`由同源typed factory及SPI target `0x10000201`专业connection default判定，不存在`SPI_TARGET` family。两包分别直接调用专业owner的`w25qxx_register_instance(os_descriptor_id,os_device_id,const os_w25qxx_options *)`与`nor_block_register_instance(os_descriptor_id,os_device_id,const os_nor_block_options *)`；Host不执行目标C库。H723 SOC同一声明交本节三Kconfig文件/selector/source/include及身份，实际controller、CS与内存事实仍归其专业schema/native；BOARD只交自身路径和唯一SOC依赖。`depends[]`唯一格式为对象`{target,package,version}`：target是已登记module target，package是实际CMake Config package名，version为`find_dependency(package version CONFIG REQUIRED)`的**最低可接受版本**，不是exact；Board对SoC的例子是`{target:"NuttxModule::Stm32H7Soc",package:"Stm32H7Soc",version:"1.0.0"}`。当前两包尚未发布，直接升级此唯一输入格式与reader/Config生成器，不保留字符串依赖解析、迁移诊断或Config反解析。publisher从该表生成标准依赖查找与注册，manifest记录声明的minimum及实际解析版本、canonical Config/module路径，parent/child按B0 pin核真实来源；不从target拆package名。示例空数组表示父SPI连接在board.cs运行配置构图时校验，`NuttxSDK::Typed`另由native目标正常链接，不能冒充module依赖。

SoC-only `module.json.hostShapeSource`指包内唯一 `.def`，与hostProject/schemaDir/native adapter同版；SOC_VARIANT以厂商完整订货料号为选型键，显式关联series/die/package/flash/temperature及所支持CPU事实，SOC_PAD、SOC_INSTANCE、资源port/output与语义route rows定义identity-only shape及精确membership，数值引用实际HAL/CMSIS。不靠拆订货号后缀猜事实；HAL `STM32H723xx`仅是共用编译define，不能代替完整料号。该精确芯片包还须同源声明CPU架构/core/ISA/硬件能力及所支持构建策略范围；复用既有包元数据与目标事实通道，不另加通用硬件DSL。SDK/publisher先产生shape供C#编译，不依赖.config/Board constructor/P6。早期C# ChipSelection及Board/组件/Enable声明派生公共架构模块、native模块、exact device define和隐藏instance/backend flags，之后才核用户OS软件配置/构建策略并做TargetAbi probe。Host P0/P1接已冻结声明和核实facts，不再执行Board/product callback；NativeStartupearly artifact在P6产生，不进入pre-P0 probe depfile。完整顺序、格式与合法跨程序集factory唯一见[Host §4/§9.2/§15.1.1](../tooling/01-host-platform-config-compiler.md)。

旧Board39 recordArrays/固定array262145仅迁移parity输入，不再为正式pin选择权威；SoC .def→generated pin-signals.json/shape→同.o NPRT数值route catalog与Board单一C# wiring生成neutral/native选择。不能同时merge旧固定列表作fallback。SourceKey/compiled projection/snapshot仍归platform02，多接口模板归core02；缺真实adapter在生成/最终link明确失败，Kconfig不能通过另一个硬件开关取消已声明设备。

SOC必须提供HOST_SHAPE_SOURCE、SOC_SELECTION_KCONFIG、SOC_ALIAS_KCONFIG、SOC_SELECTION_SYMBOL、KCONFIG、SOC_SOURCE_ROOT、SOC_INCLUDE_ROOT、ARCH_ID、CHIP_ID；HOST_SHAPE_SOURCE及三个SOC选择字段只允许KIND SOC，其它kind提供时拒绝。BOARD必须提供KCONFIG、BOARD_CONFIG_ROOT、LINKER_DIR、TOOLCHAIN_FILE且依赖恰好一个SOC；用户显式兼容工具链不取消此注册要求。无额外Kconfig项的driver可省KCONFIG；其编译声明仍在catalog。地址/IRQ/能力等芯片事实不放这些路径字段，仍归包唯一schema/native事实源。

架构来源的映射也由上述**唯一module resolver**负责，既有`archId`/`chipId`/SOC selection字段是精确芯片包事实的登记与Kconfig投影字段，不能由Board或OS_CONFIG反推芯片。包作者在同版SoC精确描述/目标事实中给出实际CPU拓扑（core身份及其ISA/硬件扩展能力），其`archId`须与这些事实及所依赖的公共arch模块一致；H723的已选精确descriptor是首个输入。先冻结C#所选精确vendor/model/package，再pin该芯片的SoC版本和CPU事实，再解析公共arch模块与全部native依赖，再确定兼容工具链及合法ABI策略，最后生成内部`ARCH`/`ARCH_CHIP`/型号和backend Kconfig投影与selected manifest。公共arch模块拥有CPU启动/上下文切换等目标代码；Host C#只选模块和生成事实投影，不执行或复制CPU启动代码。芯片包不为未支持的ISA/core/扩展填默认值；未来多CPU包须逐CPU记录真实拓扑并由其arch实现明确支持，当前H723验收不扩大硬件范围。

resolver对每条边核对：所选精确芯片的CPU事实↔公共arch实现支持范围、SoC native↔arch/ABI/工具链、Board/linker↔芯片封装与内存、driver依赖↔已编入backend、OS软件功能↔派生硬件能力。显式工具链或ABI策略可以覆盖默认建议，但必须落在所有依赖交集内；float ABI和endianness编译模式等不能当作芯片身份选择器。缺事实、多个不相容候选、工具链triple/flags或OS_CONFIG冲突时在probe前拒绝并报告来源；olddefconfig后还须核派生Kconfig符号与实际结果相等，不能以其结果反向修正C#选择。目标C layout probe及最终编译继续核同一compiler/flags/ABI。以上使用既有包声明/typed芯片事实及resolver，不增第二架构resolver或通用硬件DSL。

核心唯一module resolver首构建顺序如下；不要求人工BOARD/MODULES/型号defconfig，也不允许graph→Kconfig→probe→callback固定点：

1. 恢复固定版本Host项目/包定义，shape exporter只读SoC .def literal身份/专业schema，生成精确model/package成员。普通包引用只代表可用。
2. 编译并执行C#一次：Board静态Chip或DIY descriptor.Create选择唯一精确vendor/model/package，Board wiring/外接部件及产品Enable记录literal/symbolic字段；生成hardware-declaration.json并冻结，禁止native数值getter决定后来更多硬件。
3. 同一resolver从该declaration和精确芯片CPU事实pin公共arch实现、真实SoC/Board/driver/protocol依赖及兼容工具链，产生selected-modules、内部ARCH/CHIP/native hidden宏及路径投影；核用户OS_CONFIG软件service和对硬件能力的要求，兼容才olddefconfig。旧OS_CONFIG/defconfig若手填相反ARCH/CHIP，配置前按两处来源报冲突与迁移诊断，不静默改写；选中符号只作generated projection和相等检查，不是第二手填来源。
4. 在基础config.h/正确HAL/CMSIS include/target compiler下probe shape/route/native facts与layout，核完整expected/provenance；不依赖P6 selected pins/early clock头。确定性绑定frozen声明并P0–P8，不重新调用C#，P8返回同代absolute generation及expected CURRENT token。
5. 子构建native CMake只消费该receipt，实际编译选中源码/直接typed注册glue及NativeStartupearly artifact，链接唯一nuttx ELF。final map/物理池预算核完才P9比较CURRENT token并原子commit；未编入adapter/ABI错拒绝，不以find_package/Host成功冒充link或Ready。

唯一NuttX子构建仍提供NuttxBuild::Config、公共arch路径与native接入，四核心Kconfig插槽保留，硬件selector值来自C#精确relation投影；没有另一个SoC resolver或第二ELF。

所选NativeStartup的early_clock_program.h/.c及selected native pin header必须来自同一P8 receipt generation，子构建显式编译early .c并向唯一reset入口提供.h；hardware-declaration冻结intermediate也随同代产物保存。完整required-file集合唯一见[Host §7](../tooling/01-host-platform-config-compiler.md)，不得旧固定文件计数漏收。

CMake构建中间过程不重新解析`CURRENT`：Stage成功只是`STAGED`，不代表固件构建成功；native链接/map失败或token失配时旧CURRENT保持完整。只有最终P9 Commit成功才向上层报告`COMMITTED`及完整build成功；提交后清理失败仅作diagnostic。P5对需最终map确定的native BSS/data pool row保留unresolved状态，不能以Count0冒充预算PASS；运行KMM地址/高水位仍属core06启动准入。

SoC .def/shape exporter、Board/product/component/Host包lock、声明intermediate及其derived选择、声明源、Config/Version、canonical package路径、SOC_SELECTION_KCONFIG/SOC_ALIAS_KCONFIG/KCONFIG三个文件及SOC_SELECTION_SYMBOL、defconfig、toolchain/linker、schema/Host项目、platform/profile及SDK版本全部登记外层configure依赖与子构建configure依赖；输入变化重写manifest并触发ExternalProject configure及其后生成/编译/链接步骤，不能仅依旧stamp跳过。源码改动由native目标正常编译依赖处理。该hook和resolver由核心SDK集成owner实现，SoC/Board包只交事实，不在包中再造第二resolver。

### 2.2 ARM SoC选择投影合同（DC-K01 / DC-K02）

本节为AR01实施所需的正式设计修订范围：DC-K01拥有四核心插槽/三包入口，DC-K02拥有显式SOC_SELECTION_SYMBOL及结果验证。讨论与审查记录外置，本文只保留最终合同；不以此设计修订宣称配置或构建已通过。

三个文件路径从包同一声明源进入Config、target property、selected manifest的对应`NUTTX_SELECTED_<i>_*`、父/子pin核对和重配置依赖；均为该pin包中正规化的绝对现存文件并绑定版本。SOC_SELECTION_SYMBOL为合法Kconfig符号名（不含CONFIG_前缀），不得从CHIP_ID或文件名猜测；CHIP_ID按Kconfig字符串规则校验/转义，selector按符号规则校验后输出。CMake安装片段及C#所选variant relation派生的内部ARCH/CHIP隐藏值映射；Kconfig/olddefconfig仅核这些派生值及OS依赖相容，不重新提供架构、芯片、型号或器件人工选择。

当前只对已由芯片事实解析出的ARM首目标，在核心`arch/arm/Kconfig`建立下列稳定唯一标记区间。普通/Make模式读取原区间内容；模块模式只在build tree投影中替换，核心原文件不被每次configure改写。模块模式的顶层架构选择与下述ARM MCU choice都必须接受resolver的派生值且不得向用户提供第二次人工选择；保留原Kconfig语法/choice只为现有native依赖兼容。其它架构将来按实际arch模块提供对应投影入口，不把ARM四插槽当通用CPU拓扑。

| 核心区间 | 位置及包含范围 | 模块投影替换内容 |
|---|---|---|
| NUTTX_MODULE_SOC_SELECTION | ARM MCU choice的prompt之后、endchoice之前；包含旧default及全部vendor choice成员 | `source "<SOC_SELECTION_KCONFIG>"` |
| NUTTX_MODULE_SOC_ALIASES | 上述endchoice之后、公共CPU config之前；包含隐藏vendor alias | `source "<SOC_ALIAS_KCONFIG>"` |
| NUTTX_MODULE_SOC_CHIP_DEFAULTS | 只覆盖`config ARCH_CHIP`内部旧vendor default行；保留该config的string头和后续公共配置 | `default "<CHIP_ID>" if <SOC_SELECTION_SYMBOL>`，仍是原config内部属性 |
| NUTTX_MODULE_SOC_OPTIONS | 公共CPU Kconfig source列表之后、`endif # ARCH_ARM`之前；包含全部历史vendor source及`arch/arm/src/common/stm32/Kconfig` | `source "<KCONFIG>"` |

四区间须各出现一次且次序/语法位置正确；缺失、重复、错位或无对应架构插槽FATAL_ERROR。三个包文件各source一次，公共CPU定义/source和ARCH_CHIP头保持原样；不按stm32h7字符串、旧source路径或文件尾append替换。

SOC_SELECTION_KCONFIG只定义SOC_SELECTION_SYMBOL这一个ARM MCU choice成员，并保留该SoC所需公共CPU/架构能力select；不能再定义型号或select第二choice成员。SOC_ALIAS_KCONFIG仅定义所需隐藏vendor别名，不重定义公共CPU符号；没有alias时交付空文件。KCONFIG只保留该SoC所需hidden capability/native compatibility及真实OS软件功能，不重定义selector/alias或ARCH_CHIP默认；型号/instance/外接driver由C#声明派生隐藏投影，不能留prompt/default让用户再选。types/select/depends只解析这些投影与OS兼容性。

B2前四区间仍保留旧vendor内容供普通模式，模块投影完整替为唯一pin SoC，两模式各只有一个有效vendor owner。B2移除历史厂商产品代码与四区间旧内容，保留空插槽和公共CPU/OS内容；H723随后仅模块模式可用。旧模式调用/解析路径不变，但不宣称已删除的核心H723配置仍可构建。模块模式若在区间外发现旧vendor selector/alias/default/source，须在olddefconfig前拒绝，不容许双owner。

解析前校验唯一Board→SoC、三个包文件、四插槽及符号格式；selection文件必须定义且只定义声明的一个choice成员，alias/options不得重定义它。olddefconfig后核SOC_SELECTION_SYMBOL=y、ARM MCU choice其它成员非y、CONFIG_ARCH_CHIP=CHIP_ID及ARCH_ID一致；H723 fixture额外核ARCH_CHIP_STM32H723ZG=y。重复selector、第二成员或结果冲突均配置失败，不以静默丢选项继续Host/native。

### 2.3 H723 SoC包入口与验证计划

首包ARCH_ID=arm、CHIP_ID=stm32h7、SOC_SELECTION_SYMBOL=ARCH_CHIP_STM32H7。下面是SoC Config内的字段片段，`_soc_prefix`为依赖find_package前保存的该包安装prefix；其余必填VERSION/PACKAGE_CONFIG/ABI/SOURCE_DIR/NATIVE_TARGET等按§2，不是可省略字段：

```cmake
ARCH_ID arm
CHIP_ID stm32h7
HOST_SHAPE_SOURCE "${_soc_prefix}/share/nuttx/modules/soc/st/stm32/h7/host/h723.def"
SOC_SELECTION_SYMBOL ARCH_CHIP_STM32H7
SOC_SELECTION_KCONFIG "${_soc_prefix}/share/nuttx/modules/soc/st/stm32/h7/kconfig/selection.Kconfig"
SOC_ALIAS_KCONFIG "${_soc_prefix}/share/nuttx/modules/soc/st/stm32/h7/kconfig/aliases.Kconfig"
KCONFIG "${_soc_prefix}/share/nuttx/modules/soc/st/stm32/h7/kconfig/options.Kconfig"
```

示例SoC `module.json.hostShapeSource`对应包相对`host/h723.def`，由publisher解析为上面的`HOST_SHAPE_SOURCE`；路径只是拟议安装布局，实际同版文件及pin仍须核对。三个Kconfig文件与shape/native/host/schema同版发行：selection迁入原H7 family choice；aliases迁入隐藏ARCH_CHIP_STM32；options只迁H723必需H7/STM32 common功能及ARCH_CHIP_STM32H723ZG型号，不照搬未选旧型号。Board配置只给OS软件默认；C# descriptor的 `.def` variant relation派生ARCH_CHIP_STM32H7/ARCH_CHIP_STM32H723ZG=y与STM32H723xx、ARCH_CHIP="stm32h7"等隐藏native投影。用户不再在typed-base/defconfig独立选型号；actual数值仍据同代SoC/HAL facts。

MOD-02补充验收计划：B2后四空插槽的ARM fixture只接H723包，解析后family/alias/CHIP_ID/型号和依赖成立；B2前无manifest旧模式boot/nsh选择与原结果一致。负例覆盖缺任一入口/插槽、重复/错位、区间外vendor残留、第二selector、selection不含声明符号、Board选H723但结果非y、CHIP_ID冲突。静态检查与获授权后的Kconfig运行结果分开记录；本合同当前不提供PASS数字。

## 3. 可落地的包与应用示例

SDK导出骨架使用标准CMake（proposed）：

```cmake
add_library(nuttx_typed_sdk INTERFACE)
set_target_properties(nuttx_typed_sdk PROPERTIES EXPORT_NAME Typed)
target_include_directories(nuttx_typed_sdk INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)
install(TARGETS nuttx_typed_sdk EXPORT NuttxSDKTargets)
install(EXPORT NuttxSDKTargets NAMESPACE NuttxSDK::
  DESTINATION lib/cmake/NuttxSDK)
# Config.cmake、Version.cmake、headers、受控core源码及helper另作为SDK发行内容安装。
```

W25QxxConfig.cmake是§2.1同一module.json的受控生成投影，module TARGET唯一为W25Qxx::Driver；下例字段不是另一份人工声明，也不增加替代alias。生成时METADATA解析并经REAL_PATH核实为该包同版module.json的canonical绝对路径，参与既有身份/pin/依赖核对。Config使用标准依赖查找并调用SDK拟议注册接口；`@PACKAGE_INIT@`由configure_package_config_file展开，包安装时source/host/schema必须一同发行，不能指回开发者磁盘：

```cmake
@PACKAGE_INIT@
set(_w25_package_prefix "${PACKAGE_PREFIX_DIR}")
include(CMakeFindDependencyMacro)
find_dependency(NuttxSDK 1 CONFIG REQUIRED)
nuttx_sdk_register_module(TARGET W25Qxx::Driver KIND DRIVER
  METADATA "${_w25_package_prefix}/share/nuttx/modules/w25qxx/module.json"
  VERSION "1.0.0" PACKAGE_CONFIG "${CMAKE_CURRENT_LIST_FILE}"
  SDK_ABI 1 SCHEMA_ABI 1
  SOURCE_DIR "${_w25_package_prefix}/share/nuttx/modules/w25qxx/native"
  NATIVE_TARGET W25Qxx::Native
  HOST_PROJECT "${_w25_package_prefix}/share/nuttx/modules/w25qxx/host/W25Qxx.Host.csproj"
  SCHEMA_DIR "${_w25_package_prefix}/share/nuttx/modules/w25qxx/schema")
unset(_w25_package_prefix)
```

native/CMakeLists.txt在firmware配置生成后才执行，实际目标完全使用标准CMake：

```cmake
add_library(w25qxx_native STATIC w25qxx_typed.c)
add_library(W25Qxx::Native ALIAS w25qxx_native)
target_link_libraries(w25qxx_native PUBLIC NuttxSDK::Typed
  PRIVATE NuttxSDK::Backend NuttxBuild::Config)
```

W25的运行父依赖是SPI target，写在该包唯一schema与platform Add连接中；`DEPENDS`只用于必须共同编译的模块，不把每个SPI实例变成CMake target。W25 native不include board内部头、不直接取HAL handle。Board Config按同样规则find_dependency其SoC包，注册`NuttxModule::IcsH723Board`且KIND BOARD，声明config/linker目录；SoC包注册其native和Host binding依赖。NorBlock包同理，使用MtdDevice角色而不依赖W25型号。

应用根示例：

```cmake
cmake_minimum_required(VERSION 3.20)
project(IcsFirmware LANGUAGES NONE)
find_package(NuttxSDK 1 CONFIG REQUIRED)
nuttx_add_firmware(NAME firmware
  PLATFORM "${CMAKE_CURRENT_SOURCE_DIR}/board.cs"
  OS_CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/os.config"
  PROFILE "${CMAKE_CURRENT_SOURCE_DIR}/product-profile.json"
  SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/main.c")
```

Board/SoC/W25/Nor等native包由board.cs引用及声明产生的closure解析；不再由上例find_package列表或BOARD/MODULES手填决定硬件。OS_CONFIG及profile为软件设置/容量，不承载第二PCB或型号来源。生成应用注册代码显式引用包`w25qxx_register_instance`/`nor_block_register_instance`等owner定义导出，使静态库按实际引用进入最终链接；CMake register_module只登记包，MCU runtime注册在core03/06启动流程消费生成catalog之后进行。没有运行下载/动态库装载或从配置加载函数地址。

配置调用示例（路径为安装布局示例，未执行）：`cmake -S app -B build/h723 -DCMAKE_TOOLCHAIN_FILE=<board-package>/toolchains/arm.cmake -DCMAKE_PREFIX_PATH=<sdk-prefix>;<board-prefix>;<driver-prefix>`。列表作为shell单个参数传递；或分别设置`NuttxSDK_DIR`、`IcsH723Board_DIR`、`W25Qxx_DIR`、`NorBlock_DIR`指向Config目录。外层helper把toolchain显式传给子构建，其首次启用C/ASM前生效；板包核对target/ABI匹配。

用户可显式选择CMake user package registry：SDK生成build-tree Config/targets后，在该构建中设`CMAKE_EXPORT_PACKAGE_REGISTRY=ON`并显式设置CMP0090为NEW，再`export(PACKAGE NuttxSDK)`；其它包同理。这是开发机便利索引，不复制安装包、不保证版本唯一、不是CI唯一依赖来源。默认不写registry；可复现CI显式prefix并禁用package registries，记录每个解析Config的绝对来源、版本、toolchain及SDK身份。找到了错误版本/ABI须配置失败，不能从另一目录静默回退。

## 4. 单源Host/schema/native接线

每个包唯一编写schema/binding身份、型号/options与角色连接，生成Host C# Add/options、native配置投影和compiled capability/catalog；C定义公开函数仍归36 owner。Board C#声明一次实际SPI/I2C/内存接线；产品board.cs仅用具名endpoint/公开connector的typed包调用选择业务功能，唯一normalizer产生canonical C/DTB/identity/manifest，CMake只传包依赖与生成输入，不再手写设备图/寄存器表。

Host源码/程序集与native需要同一包版本及ABI，缺native/缺schema/版本不符均拒绝。SoC寄存器能力只在SoC包，board线序只在board包，器件协议只在driver包；公共SDK不复制这些事实。共享buffer/DMA/cache仍唯一归framework，树外driver按03转发规则消费typed Session。

## 5. H723基线与历史boards迁出

首目标已由用户指定为现存`D:/Project/ics_out_of_tree_in_reg_mode/ics_out_of_tree_in_reg_mode/nuttx/boards/ics-stm32h723zg`；不得替换为nucleo-h723zg。该源目录现有boot/multiple_link/multiple_link_publish/nativeaot/nativeaot_publish/nsh/XA163X配置作为迁出输入，不表示每个旧配置都已兼容新SDK。首个typed-base取所需实际初始化/链接及Host事实，所有晶振、引脚、内存和外设能力从实际板源与所选产品配置核定，未知值不能用Nucleo参数补齐。

后续实施的必达终态为：**核心仓与核心发行不保留任何历史board或厂商芯片产品实现**，H723所需实现也在树外SoC/Board包；核心仅保留公共CPU架构与通用OS/模块机制。仅提供这个H723外部board包作为首支持目标。步骤为：列当前boards产品源→先将H723实际板源完整保留并组织外部包→把通用board挂点/扩展Kconfig/CMake入口保留为核心机制→切所有核心引用到外部包→H723完整配置编译链接通过→再移除核心历史boards产品实现/菜单/构建引用。不是先递归删除boards目录；每个保留/迁出/删除项必须具名清单。

`arch/arm/src/common`、Cortex-M启动/IRQ/上下文/内存初始化及H723实际SoC依赖不得被误当boards删除；SoC实现迁包后每个编译单元只保留一个构建owner，不同时留核心副本和外部副本。核心arch内ST F1/F2/F4/H7及其它历史厂商芯片产品实现必须在H723依赖迁入SoC包、公共CPU机制保留且引用清理后从核心移除；需要保存的历史实现参考放核心发行之外，不留核心副本；不要求为无需求芯片迁移。现有外树实际`ics-stm32h723zg`源不得直接删除；迁包核对期间保留其原文件及客户专用打包/NativeAOT引用，本文不授权修改产品打包协议或密钥材料。本轮不移动/删除任何板或驱动源码。

## 6. 交付与验收范围

MOD-01：SDK install-tree和build-tree Config/targets有效；显式prefix可独立解析，无registry也能构建；默认不写用户registry。MOD-02：树外SoC/唯一H723 board/driver/native与Host schema在应用根组装，缺依赖/重复board/ABI不符/环拒绝。MOD-03：选中包注册导出在完整固件链接中保留，未选包不占对象/静态池，源码只有一个owner。MOD-04：H723树外迁出及核心全部历史board/厂商芯片产品实现与引用清理、公共CPU arch保留证明；历史参考仅在核心发行之外。MOD-05：03的通用FS/socket/console桥接口及所选存储包能够联编，file/socket边界不退回硬件FD。MOD-06：实施设计问题按01 §6完成讨论、专家决策、不同agent独立review与正式唯一规范同步，需求/范围取舍变动由用户决定。

上述验收是计划，当前NOT_RUN。本次实施编译级交付须对选中核心与H723/按需包提供真实配置→对象→最终链接证据；缺工具链NOT_BUILT未完成该选中目标，未选历史driver不是待迁移欠账。硬件行为/性能/资源峰值未运行标NOT_RUN，不能用编译成功替代。原专业Host/模拟/板测试计划保持，但不新增每个历史芯片必须实板/仿真门槛。


标准CMake机制参考：[Config packages及exported targets](https://cmake.org/cmake/help/latest/manual/cmake-packages.7.html)、[ExternalProject](https://cmake.org/cmake/help/latest/module/ExternalProject.html)、[export与用户registry](https://cmake.org/cmake/help/latest/command/export.html)、[CMP0090](https://cmake.org/cmake/help/latest/policy/CMP0090.html)。本文nuttx_sdk_register_module/nuttx_add_firmware为拟议SDK helper，不是这些文档自带API。首版不依赖CMake 3.24 WHOLE_ARCHIVE表达式，采用可达C注册表直接引用选择导出。


### 5.1 typed-base与原客户产品打包边界

实际板顶层CMake的非ICS_BOOT路径会查BinMake.exe并接nuttx_post/PackResource/NativeAOT客户打包；新Board包不能直接include该顶层入口。其native CMake只提取硬件初始化、公共启动衔接、真实linker和板连接所需源，typed-base首次configure/build只产唯一nuttx ELF及常规SDK选定产物，不查找BinMake、不读取PackResource、不执行客户签名/加密/NativeAOT发布步骤。

原客户产品构建继续在原集成入口持有上述post-build流程，之后按产品需要消费明确的SDK固件产物；协议、密钥材料与原文件保持不变，不由通用Board包搬运或修改。客户产品入口可额外要求其工具，但它不是SDK/Board依赖。MOD-02须检查无客户apps/BinMake路径的typed-base独立配置可完成编译链接；原产品打包兼容另列产品任务，不冒称本轮验证。
