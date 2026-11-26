# 实施交付入口与模块集成顺序

> 客户工程当前只交付 UART。下文涉及的独立 W25Qxx 包、PC 样板和 hosted MTD 测试均已退出当前源码树，对应路径、命令和验证结果仅供回顾原阶段。

Contract version：1.0。手动PC/Host最小节点与N1 Windows hosted真C Core+UART PIO软件节点分别有限范围独立PASS；早期PC产物限一次C#强类型声明到STM32 HAL `pre-native candidate` C、字段映射及诊断，N1覆盖Open/枚举、Request/callback、公开释放屏障及单槽复用。R5 W25真实Core/SPI/MTD/W25 hosted 72 TU七进程PASS；R6共享Core的N1 Core+UART 57 TU及N-SPI Core+SPI 64 TU新身份必要回归均PASS；该hosted C节点最终独立整体review已APPROVE0（P0–P3全0）。PC W25 Host R17另以24命令runner真实exit0：78份生成输出检查、Schema/SDK/CLI/测试Board/W25五Host项目和demo file-app编译、ARM TargetAbi、单W25Q32JV的CLI/直接file-app canonical C/DTB/P7 Stage、defaults/三claim/Catalog/source-map及原有限负例通过。本有限PC Host节点最终独立review已APPROVE0（P0–P3全0）。N2 H723 HAL IRQ仅设计批准；完整P0–P9、ICS产品Board/完整Stage、native adapter link/CMake、真实NuttX VFS、MCU栈/RAM map、外部HEAP拒绝负例、DMA、动态switch、产品固件和板测仍未验证。新Cortex-M7配置的同代TargetAbi probe、一次CLI Stage及原assert_stage均PASS；9文件同SHA短路径副本上的单份`diagnostics.c` ARM目标`-c` exit0，depfile确认新P6与ARMv7-M IRQ头，nm核`g_modules` 128 B，原atomic宏重定义warning留存。该有界复验未重跑R17的直接file-app Stage及有限负例，也不证明P9/固件/板。36 模块仍为唯一接口/行为 owner；[系统大纲](../00-system-outline.md)解释模块关系，[模块与树外包合同](05-module-packages.md)拥有 SDK 及构建接入。

**当前交接状态：PC最小节点、有限Core+UART/Core+SPI/树外W25 hosted C gate，以及测试Board单W25的PC Host R17 Stage gate均有独立PASS证据。** N1 用test-only同源fixture、真实Core/UART C状态机、worker/dispatcher和hosted OS port验证GenericOpen/Query、Request、回调、公开WaitCallbacks释放屏障与单槽复用；软件backend注入的TC/静止只证明C合同，复现入口为`nuttx/tests/typed/core_uart/run.ps1`。C节点最终独立整体review已APPROVE0（P0–P3全0）；R17只标`STAGED`且未发布CURRENT。本有限PC Host节点最终独立review已APPROVE0（P0–P3全0）。N2 H723 HAL IRQ仅设计批准，ICS真实Board/完整Host Stage、P9、native link、固件与板测各自待证；旧单项审查和下方总体阶段表保留历史/规划含义，不限制已执行的有限节点。

Host authoring验收必须覆盖：SDK→SoC→Board→产品真实独立程序集的public/protected typed factory与composition；C#唯一精确chip/package及外接器件声明先于native configure/probe，callback只执行一次；精确芯片CPU事实经唯一resolver选公共arch模块/兼容工具链并派生内部Kconfig架构/芯片符号，Kconfig人工输入只管OS软件并验证派生能力；同.o SoC route/constraint事实与Board single wiring的neutral/native parity；NativeStartupearly artifact单一reset执行及immutable后期Observe；全资源固定/选择/共享IRQ/clock/DMA/power等合法性，实际HAL/LL prepared-buffer/marker/quiesce错误映射。保留RCA CRC/Timer/GPIOedge/CANfilter运行输入、SPI identities、SD独立metadata/retained容量及FS数据保护。精确合同见Host/core/platform/family owner，本页不再另定义API。未执行验收不得写PASS。

## 1. 总体范围与当前节点

总体设计交付包含核心framework、Host C#配置与生成器、静态模块SDK/树外接入、普通FS/socket/console内部typed桥，以及唯一首目标`ics-stm32h723zg`所需CPU架构、SoC和Board模块。N1/Core+UART、N-SPI与W25的当前PASS限各自有限Windows hosted真C软件链，不把test-only fixture当产品Host生成或H723硬件证据；N2 H723 HAL IRQ另按设计实施并验收。首板源基线为`D:/Project/ics_out_of_tree_in_reg_mode/ics_out_of_tree_in_reg_mode/nuttx/boards/ics-stm32h723zg`，不替成NUCLEO。其它芯片/历史驱动以后选用什么迁什么，不建立全历史驱动/defconfig必过矩阵。

W25Qxx已作为树外包接入有限hosted Core/SPI/MTD软件链，测试Board的包Host `Add`也在R17完成单W25 Stage；ICS产品Host Stage、NorBlock及其FTL、文件系统和板级接线仍按后续选包与完整验收交付。核心FS/socket桥必须完成；选择的器件/服务须连同直接消费者形成闭环。普通file/socket FD保留，硬件接口typed化不因树外包回退旧FD。

## 2. 唯一源码与构建owner

| 类别 | existing入口 / proposed位置 | 实施要求 |
|---|---|---|
| 核心typed | `include/nuttx/typed/`、`drivers/typed/core,providers,platform`及family目录（proposed） | 公共C ABI、registry/request、资源/DMA唯一owner；核心库在配置特定NuttX子构建内生成 |
| NuttX现有构建 | 根`CMakeLists.txt`、`cmake/nuttx_add_library.cmake`、BOARD_CONFIG与NUTTX_EXTRA_BOARD_DIRS | 外层SDK bootstrap用ExternalProject隔离子构建；不把依赖全局目录的内核简单add_subdirectory当SDK。唯一nuttx target拥有最终ELF/config |
| SDK package | `tools/ModuleSdk/`（proposed） | Config/Version、exported targets、NuttxSDKModules helper与CoreSource组件；标准显式prefix可独立使用，默认不写用户registry |
| CPU/SoC | CPU公共部分保留架构模块；树外`modules/ST/soc/stm32/h7/`及`h723/` | 原arch内厂商代码为迁出来源，不是第二份运行owner；H723实际IRQ/DMA/clock/register binding归SoC |
| board | 树外`modules/ICS/boards/ics-stm32h723zg/` | 从实际用户板源组织native/Host/config/linker；只选一个Board，移除核心历史boards引用前先确保所需依赖迁出 |
| 器件/组合包 | 树外`modules/drivers/w25qxx/`、`nor-block/`等按需 | native唯一源码、host/schema同版本、SDK typed依赖；旧源可作迁移参考，不双编译 |
| FS/net/services | 现有fs/net和拟议typed服务 | 按03完成通用私有桥，启用FS选配adapter；应用普通文件/socket不改为硬件访问 |
| 应用 | 树外根CMake、board.cs、profile与C源码 | 选择包、真实接线及唯一配置；Host图不手写重复寄存器事实 |

现有Make入口兼容工作只针对仍支持的核心构建路径，不为所有历史board新增双构建承诺；本次树外包正式集成入口为CMake。每个源码编译单元、注册导出、IRQ和资源有唯一owner。生成注册表由实际boot调用，直接引用选中包导出，避免archive裁剪；不全局whole-archive所有模块。

Host工具核心位置为`tools/platform-config/`、`tools/PlatformConfigSdk/`、`tools/PlatformConfigSchema/`；SoC和driver的Host/schema在各树外包中，不能复制一份到通用SDK。profile来源、容量公式与输出恒按Host §15；Make/CMake或Host源码不能另外硬编码池容量。配置生成失败不能继续使用旧header/C/DTB。

## 3. 分批交接

| 批次 | 必交内容 | 证据边界 |
|---|---|---|
| B0 核心ABI与SDK骨架 | 公共头、导出SDK targets/Config、Host schema基础、application bootstrap | M-C01、MOD-01；不是注册路径变量就算SDK |
| B1 核心与Host | registry/Session/Request/provider与配置生成、预算/报告、可选模块依赖 | 对应M/INT静态与Host计划分别记录；未执行NOT_RUN |
| B2 H723首目标 | 公共CPU依赖、树外SoC与用户Board包、唯一完整配置/链接、旧板清理清单 | MOD-02/03/04；晶振pin/linker事实取实际板源，未板测不写运行通过 |
| B3 通用OS桥与所选模块 | FS/socket/console桥；应用选用的SPI/W25/FtlRmw等包和consumer闭包 | MOD-05、相应M/MIG；未选历史驱动无批量迁移义务 |
| B4 发行与按需扩展入口 | 可迁移SDK、包Host/native/schema、应用样例与输入身份清单 | 选中模块配置→object→最终链接证据，版本/来源可追溯；后续其它芯片按新模块任务进入 |

每批独立架构/基础review，集中集成节点核交付证据；完整套件和板测按用户决定执行。设计允许修订但须走§6。build/link证据只覆盖当前选择的目标与模块；禁止Unsupported桩替代选中实现、禁用需要的驱动来制造绿构建。缺工具链为NOT_BUILT；硬件NOT_RUN不阻本次编译级状态，也不等于运行正确。

## 4. 通用迁移与资源

[03](03-driver-consumer-migration.md)的SPI/I2C/MTD/MMCSD/CAN recipe按选包应用，FS/storage manager MIG-07完整保留；[04](04-migration-inventory.md)是源码导航，不是强制迁移清单。私有VFS block_operations只供FS，无应用硬件FD；永久STORAGE manager启动注册一次，运行mount使用有界池。

关闭/取消必须排空真实硬件/父请求及callback后归还buffer，失败保留dirty和依赖；runtime error保partial progress，不把超时映射完整成功。树外逻辑包只转发CPU buffer，实际物理层唯一DMA/cache/bounce。固定池与worker/FS cache/transition计入Host profile，无无界堆或每器件新增线程。

## 5. 完成状态

DESIGN表示36合同+模块包/桥设计获独立review并批准；BUILD表示选择的核心、H723和应用包在有效完整配置compile/link；HOST/RUNTIME/BOARD是实际执行才有的独立证据；RELEASE表示SDK/包/schema/工具版本一致。不能互相替代。本页不提供各批PASS数字，须查对应实施与验证记录。

硬件无执行时DMA/cache/时序/持久性/性能和运行资源峰值未证实，允许报告选中目标编译级完成；不强制每个历史芯片实板/仿真。实际板源码未来迁出/删除按05具名清单和依赖顺序执行，本轮未删除源码。

## 6. 实施中的设计问题与变更决策

详细设计允许根据真实实施问题修订，不是永不可变。发现接口矛盾、现有芯片无法表达、资源/生命周期冲突或验收不可实现时，实施agent先记录具体冲突、源路径与复现场景、受影响owner/API兼容性、资源/持久性和验收影响，暂停依赖该决策的实现；不依赖该问题的工作可继续。

设计专家agent提出可实现方案及权衡并给出具名技术决策，随后由**不同agent**独立review。影响用户需求、范围或已定产品取舍的变更由用户决定；常规实现细节沿已批准合同自行处理，不增加用户审批环节。不得让实现者先改代码再倒推文档，不得用口头讨论替换正式接口。

决策经review零问题后，由唯一正式写者同步受影响owner正文、API索引、同源schema/生成契约、迁移与配置覆盖矩阵及验收；完成一致性检查并保留变更ID到修订范围的映射，实施agent再按更新后的规范继续。设计专家、实现、独立review与测试角色分离，原四角色闸保持；若设计变更触及需用户决定事项，在批准前不恢复依赖实现。

临时讨论/备选/审查与具名决策记录放本轮Temp工作目录，正式规范只保存最终合同和必要变更ID引用，不能把审查报告粘进模块正文。实施交接需记录变更ID、最终合同版本、影响的driver/config与后续验证状态；MOD-06检查记录与正式规范对应。修订规范不等于实现或构建通过，后续仍按选中模块MOD验收补受影响编译链接证据。

本轮正式设计变更记录（2026-10-14）：`B1-D1` 专用共享engine/dispatcher、产品六字段及内部heap/线程生命周期，规范落点core05、core06与tooling §15；`B1-D2` FMC具名mask、refresh caps/全bank求解、SoC整组预检及容量，规范落点drivers/fmc-memory、tooling §15与API索引；`B1-PUB` 单一core02 frame/epoch发布、BootOnly/Ready两次真实提交、报告silicon身份与全宽product身份、Host F/P容量、inode claim错误、不可逆addregion及内部fatal边界，规范落点core02、core03、core06、platform01/02、tooling、API索引。本轮专家决策经不同agent独立终审APPROVE后由唯一正式写者同步；相关schema/C头/Host/SoC/FS实现、构建/套件/板测仍待独立交付证据，不能把设计批准当成B1功能完成。实现者须按B1-PUB更新现有`registry_epoch.c`、`memory_report.c`、`resource_graph.c`、`startup.c`、`fs_typed_namespace.c`、Host profile/target catalog和H723安全入口，不得沿用独立report active swap、候选epoch伪值或把inode搜索错误当空路径。

本轮随后独立批准并正式同步的窄合同：`B1-D2-MASK`仅固定FMC同controller逻辑bank_id 0..31到u32 mask bit的映射、DELAY零mask、Host/MCU命令验证及SoC私有编码，落drivers/fmc-memory §3/§8、tooling §10；`B1-CONSOLE-C`仅固定Consoles StableName为被移交UART、同代frame/Session checked admission、成功后唯一Owned引用移交、同UART独占和packet/queue上限，落services/01-console-shell §2/§3、tooling §15。两项设计独立review均APPROVE；FMC Host/schema/MCU/SoC与Console Host/core/UART/service代码及测试仍未因文档同步而完成。专业容量V2.1–V2.4、PollWaiters等未获本批批准，实施不得从候选长表提前引用。

`B1-CATALOG`（2026-10-14）经不同专家静态终审BC01–BC05全CLOSED并由唯一正式写者同步本规范：唯一`module.json`/fixed W25-Nor binding与preconfig→olddefconfig→目标C layout probe→Host→native/link顺序在[模块§2.1](05-module-packages.md)；四Host镜像/多接口来源、TargetAbi固定shape与单源Reports/PoolClasses账在[Host§3/§15.1](../tooling/01-host-platform-config-compiler.md)及[platform01§8](../platform/01-memory-master-dma.md)；SourceKey全链、shared import真实record/field行、38条ROOT/NESTED/WIRE与eager typed getter在[platform02§3.5](../platform/02-device-tree-dynamic-config.md)；每候选epoch从ROM compiled模板派生静态descriptor/interface slice、动态独立池及旧epoch保活在[core02§9.1](../core/02-device-namespace.md)。[API索引](../API-INDEX.md)只导航私有入口。此批准是**设计**，`module.json` reader/生成Config、B0 METADATA登记、SourceKey投影/Host调用方/C-DTB codec、TargetAbi probe/私有C shape拆分、接口ROM/registry、所有typed materializer/getter、H723/W25/Nor生产接线与相应构建/测试/板测均需实施者交真实证据，不能写PASS。

实施适配的必到调用面：`tools/ModuleSdk/NuttxSDKModules.cmake`、selected manifest/preconfig与各包Config生成；`tools/PlatformConfigSchema/{SchemaReader,HostProjection,CanonicalLayout,CanonicalProjection,ProjectionGenerator}.cs`及fixed `abi.schema.json.records`/包专业schema；`tools/PlatformConfigSdk/{SourceCatalog,ConfigTypes,ConfigField,ConfigContext,GeneratedRecords}.cs`和所有直接消费者；`tools/platform-config/{CanonicalProjector,CanonicalScalarEncoder,CEmitter,DtbEmitter,source-map/manifest publisher}`；`cmake/nuttx_generate_headers.cmake`和目标C compiler probe/最终layout断言；`drivers/typed/config/{config_validate,config_snapshot,internal}`与provider/ADC/FMC/QSPI/SPI/W25/Nor default owner；`drivers/typed/core/{internal,device_registry,device_session,registry_epoch}`及Host-generated boot glue；`drivers/typed/core/request.c`、`drivers/typed/platform/{resource_graph,memory_report,dma_pool}.c`的固定shape迁移和每个已启用专业pool owner。所有选中输入/default root须按platform02分类生成codec/validator/materializer/getter并以C与DTB同例对拍；新静态descriptor revision/rollback、两接口同Session、报告2与pool blocks2+3、同目标compiler Requests2→3布局/预算/最终map列为验收。尚未批准的其它capacityV3/DMA候选不得夹入本批合同。
