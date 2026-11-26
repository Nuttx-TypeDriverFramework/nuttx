# 设备树如何决定正式 CSConfig 的硬件输入

状态为设计稿。目标是让一次板级声明同时决定原生硬件绑定和 OS 软件配置的硬件约束。下面的类型、配置步骤和验收用例描述待实现行为。

## 谁发布、谁消费

| 顺序 | 发布者 → 读者 | 输入与输出 |
|---|---|---|
| 1. 解析工程 | 工程注册表 → CMake | 按工程已选的 kernel、apps、modules 的 ID 和准确版本，以及 board.module/name/config、features 解析本地安装。ICS 的配置为 `ics-stm32h723zg:typed-base`。由选中板清单的 `deviceTreeAuthor` 和已解析的 SoC 依赖找到 Host 入口。 |
| 2. 执行设备树 | CMake 调用板 Host → 构建目录 | 首次配置或硬件声明输入变化时执行一次板与产品声明。板包选择完整料号、接线与默认配置，产品选择启用的端点及收发模式，SoC 包提供架构、能力和合法路由。Host 对编译前可知的身份、成员、线路、模式和资源做校验，将结果冻结到既有设计的结构化中间文件 `hardware-declaration.json`。 |
| 3. 分别投影 | 同一冻结结果 → native 和 CSConfig | SoC/Board 的 native 投影保留符号绑定，供后续 P6 生成。正式 CSConfig 在独立进程中反序列化同一文件，得到只读 typed 对象，导入架构/芯片事实和启用端点的需求。用户无需再次选择架构、芯片或 UART 收发模式。 |
| 4. 求值与发布 | 正式 CSConfig → CMake、C 编译器、编辑器 | 载入已选软件定义、板基线与显式软件输入，经现有规则求值和硬件需求校验。完整配置一次发布同代 `.config` 与 `include/nuttx/config.h`。CMake 从该 `.config` 读取 `CONFIG_*` 选择源文件，C 编译读取该头；CLI/WPF 展示相同有效值与理由。 |
| 5. 验证原生结果 | 目标工具链 → 后续绑定与构建 | 用刚得到的配置 probe 原生数值与布局，再对冻结声明做确定性绑定及 P6 生成。P6 从验证后的同代模型按软件选择生成需要的 `DT_*` 头、C 表或外部 DTB；probe 只读本次基础配置及包原生头。发现型号、路由、ABI 或 adapter 不匹配则停止；全程不回调板作者改选硬件。 |

构建目录内的文件解决 Host 与编辑器分进程、分次启动的问题。该生成文件至少带格式版本、所选包/板配置身份、从芯片对象直接取得的完整料号及封装、架构/core/ISA、芯片能力、启用实例及各方向的实际选择与来源（包相对路径和字段）。对同一设备保留具名路由引用。软件需求由这些字段和版本固定的驱动规则推出；其中没有第二套可编辑的 OS 开关。读者核对版本、身份和必需字段。CMake 跟踪所选清单、Host/芯片数据、板与产品输入、软件描述和用户配置；本次配置失败即停止，不能沿用上次成功目录里的头去编译本次选择。

## 板作者写什么，CSConfig 收到什么

正常板作者给出 `Uarts = [primary, auxiliary]` 与 `Console = chip.USART1`。以下展示仅将第一路 TX 改为 DMA 时的源码修改。其余接线沿用板声明。[完整示例](examples/h723-uart/board.cs)

```csharp
// 在 BoardDeviceTree 初始化器里选择这两路。
Uarts = [primary with { TxTransport = UartTransport.Dma }, auxiliary],
Console = chip.USART1
```

冻结结果的 `uarts` 含 USART1 与 USART6 两行，USART1 的 TX 路线为 DMA1.Stream1，USART6 的 RX、TX 保持 IRQ。`early.consoleInstance` 指明控制台。CSConfig 遍历所有已启用实例的传输方式，任一方向使用 DMA 即要求启用 `CONFIG_OS_DMA`。

芯片包将完整料号显式映射为 NuttX 型号键 `STM32H723ZG`。H723 的架构投影含 `CONFIG_ARCH="arm"`、`CONFIG_ARCH_ARM=y`、`CONFIG_ARCH_FAMILY="armv7-m"`、`CONFIG_ARCH_CHIP="stm32h7"`、`CONFIG_ARCH_CHIP_STM32H7=y`、`CONFIG_ARCH_CHIP_STM32H723ZG=y`。核类型给出 `CONFIG_ARCH_CORTEXM7=y`，现有架构规则随之选中 `CONFIG_ARCH_ARMV7M=y` 和 `CONFIG_ARM_THUMB=y`。ISA 字段记录 Armv7E-M；本树使用上述 ARMv7-M 公共实现符号。板身份投影为 `CONFIG_ARCH_BOARD_ICS_STM32H723ZG=y`。这些映射由对应包与架构定义共同提供，通用配置引擎无需认识 STM32 型号。

```csharp
// native 投影：以同一 enabledUart 输出选中实例、引脚及收发模式
DT_ICS_H723_UART_INSTANCE          = USART1;
DT_ICS_H723_UART_RX_TRANSPORT_MODE = OS_TRANSPORT_MODE_IRQ;
DT_ICS_H723_UART_TX_TRANSPORT_MODE = OS_TRANSPORT_MODE_DMA;

// 软件投影：伪 API，分别表示只读事实、需求以及显式输入
var hardware = ReadFrozenDeclaration(buildDirectory, selectedProject);
ImportDerivedSymbols(hardware.Part, hardware.Core, hardware.Isa);
foreach (var uart in hardware.EnabledUarts) {
    Require(CONFIG_OS_UART, uart.Source);
    foreach (var direction in uart.Transfers.Where(t => t.Mode == Dma)) {
        CheckSupportedDmaRoute(hardware, uart.Instance, direction);
        Require(CONFIG_OS_DMA, direction.Source);
    }
}
var effective = Evaluate(selectedSoftwareDefinitions, baseline, userValues);
ValidateHardwareRequirements(effective, userValues);  // 显式关闭或依赖无法满足即报错
PublishCompleteConfig(effective);
```

`Require` 记录带字段来源的启用理由，交给本次求值。在 IRQ/IRQ 下，SoC 有 DMA1、DMA2，板上也可以预留 stream，但 UART 没有 DMA 需求。无其它要求、默认关闭且用户未启用时，`CONFIG_OS_DMA=n`。改为 IRQ/DMA 后，TX 要求 `CONFIG_OS_DMA=y`，RX 仍为 IRQ。若用户显式 `CONFIG_OS_DMA=n`，提示“USART1.TxTransport=Dma（board.cs）需要 CONFIG_OS_DMA=y；产品显式值为 n”，拒绝本次配置。若该方向缺可用路由或已选驱动没有对应后端，报出料号、实例、方向、路由及所缺能力；不得自动改用 IRQ。硬件只声明具备某外设时，不自动要求编入对应驱动。普通软件选项（如调试日志）继续由软件菜单、默认值、显式编辑和已有依赖规则决定。

## 存档、撤回和重开

架构/型号属于只读派生值（derived），使用 v4 现有 `origin=computed` 表示，禁止作为人工选择写入 `userValue`。遇到旧输入试图指定相冲突的芯片或架构时报告冲突字段及迁移原因。`CONFIG_OS_DMA` 是软件项，允许 `userValue`，它的 `effectiveValue` 由当次求值得到；由硬件要求启用时用 `origin=rule`，在 `reasons` 中以规则或板字段的相对来源记录各个生效原因，`inputs` 只记录实际读取的配置符号。显式关闭与硬件硬需求冲突只阻止这次发布，普通软件规则仍按其原有语义执行。

将 TX 改回 IRQ 后，去掉 USART1 TX 这一条理由；其他端点还需要 DMA 时继续启用，最后一个要求撤回后恢复原用户选择或默认值。用户原先显式启用的 DMA 会继续启用。WPF、CLI 和 CMake 必须经过同一个求值入口。

v4 打开时按已保存包 ID 和准确版本重建，再核对板配置和 `project.definitionId`。沿用现有定义身份机制：把规范化的冻结硬件输入及投影规则版本纳入定义输入，保留已选配置定义和板基线。规范化输入采用与机器路径无关的字段与稳定次序。有效模式由 IRQ 改为 DMA 会改变定义身份；普通软件编辑只影响用户配置。打开与新身份不同的旧 v4 文件时报告定义不匹配，按现有只读快照处理，不能把旧有效值导入新工程。比较撤回行为时应在新配置定义下求值；重开同定义文件只恢复显式输入，重新计算 effective、origin 与 reasons。

## 同一声明可生成宏、静态 C 表及可动态加载的 DTB

PC 侧 CSConfig 直接消费冻结的结构化声明。完成目标 probe 与 P6 后，Host 从同一规范模型按用途投影以下原生产物。

| 产物 | 消费时机 | 用法 |
|---|---|---|
| `DT_*` C 宏 | C 预处理与编译 | 内置启动时由生成宏初始化完整设备树的静态 C 表；BuiltIn 和 ExternalDtb 均必须把启动 PLL 的 C 宏编入固件，ST 原生启动驱动消费同一组宏。 |
| `const` C 描述结构与数组 | 链接进固件，普通启动时加载 | 选择内置启动时，`os_platform_description_load_static` 从普通设备完整表建立只读快照。驱动对允许动态修改的字段从当前快照读取。 |
| 独立 `.dtb` | 启动时按需装载，或运行时提交候选 | 使用 FDT v17 容器和项目 binding/schema 表示普通设备、连线和时钟输出引用；启动 PLL 程序、振荡源选择及其私有编程参数只保留在固件端。由 `os_platform_description_load_dtb` 按字段解码到受控快照空间，文件不含 C 指针或结构体 padding。编码和切换约束见[平台设备树规范](../platform/02-device-tree-dynamic-config.md)。 |

### 开发者选择普通启动来源

正式 CSConfig 为产品开发者提供一个互斥选择和两个独立开关。以下名称表示拟定的软件选项。它们是产品软件输入，WPF 和 CLI 保存到同一 v4 产品文件；只改这些值不改变硬件定义身份。

| 软件选择 | 首次默认 | 生成与运行效果 |
|---|---|---|
| 普通启动来源 `BootSource = BuiltIn / ExternalDtb` | `BuiltIn` | 内置时链接完整静态表。外部时生成配套独立 DTB，编入 DTB loader 和从指定位置读文件或分区的能力；默认不链接完整静态表。 |
| 额外导出独立 DTB `ExportDtb` | 关 | 内置启动也可单独交付同源 DTB。外部启动已要求生成 DTB，关闭额外导出不会取消该必需产物；单独导出对当前固件的运行能力没有要求。 |
| 运行中接受新 DTB `RuntimeReload` | 关 | 开启时要求编入 DTB loader、快照空间和切换事务，提供候选字节的产品入口也须可用。可搭配任一启动来源；开启本项不要求当前构建额外导出 DTB。 |

外部启动的位置由产品软件配置选定，例如已安装的板级引导存储分区或引导文件系统上的产品路径。如果前级已交付可直接读取的 DTB 字节或所在内存已可访问，固件直接读取。若存储介质上电后尚不可读，只把读取此 DTB 必需的控制器、引脚、时钟门和读取后端编入最小引导；按文件路径读取时才需相应的文件系统。普通应用设备仍由成功装载的设备树激活。配置时拒绝缺少读取后端或必须先加载同一 DTB 才能访问的路径。部署时将本次生成的 DTB 写入所选位置。MCU 读取失败、格式错误、超预算或 binding 不匹配时，默认报告具体来源和错误，保留早期诊断并停止普通设备激活。产品若要求自动回落，须显式选择该策略并随固件交付已验证的完整内置基线，按正常切换恢复条件确认可安全启动该基线。

```text
PC / CMake configure
  声明阶段：硬件输入过期时运行一次板 Host；否则读取已有冻结声明
  生成阶段：读取 product.csconfig（首次缺省用内置）；CLI 显式编辑与 WPF 一样参与求值
  验证软件依赖、目标 probe 和绑定；M = 本代已验证模型
  ST Host 从 M 的启动时钟选择生成 PLL 的 C 宏；两种模式都把宏与 ST 原生启动驱动编入固件
  普通模型 = M 的普通设备、连线、资源及已建立的时钟输出引用
  若 BootSource == BuiltIn 或显式回落，生成普通模型的静态 C 表
  若 BootSource == ExternalDtb 或 ExportDtb，将普通模型编码为 DTB，省略启动 PLL 编程字段
  若外部 DTB 所在介质尚不可访问，编入该介质的最小读取依赖
  按有效配置选源：外部启动或 RuntimeReload 编入 loader；仅 RuntimeReload 编入运行时切换入口
  WPF/CLI 保存新选择 → 下次 configure/生成重新求值并按选择重发；硬件输入相同则复用声明

MCU / 每次复位
  执行芯片要求的早期供电与 RAM 安全步骤；ST 时钟驱动按编译期 PLL 宏设置并读回启动时钟
  若 BootSource == BuiltIn：snapshot = load_static(普通设备静态表)
  否则：
      若 DTB 字节尚不可读：初始化访问该位置所需的最小介质路径
      snapshot = load_dtb(从约定位置获得的普通设备描述)
  CPU/总线 provider 观察既有时钟；普通设备按资源引用取得所需时钟
  成功后从 snapshot 激活普通设备；失败按配置的启动失败策略处理
```

初次配置可全程使用 CLI 默认值或显式覆盖，无需打开 WPF。桌面编辑器保存后的用户配置是 CMake 生成阶段的依赖；无关软件编辑不触发板作者再次执行。实际链接表、loader、切换入口和外部文件都按当前代的选择消费，切换为内置且未请求导出时，交付清单也撤下上一次的 DTB。

### 外部二进制格式与运行中切换

**格式选择。** 产品没有兼容 Linux binding、Linux DTB 或既有 DTB 文件的要求。当前建议沿用已有 FDT v17 容器：Host 已有读写器，目标侧已有解码器，普通启动或提交候选只解析一次，驱动随后访问已验证的 typed 快照。属性名、节点结构和复制入 arena 会占空间，是否值得替换取决于目标板实测。

| 候选 | 在 MCU 上如何访问 | 成本与适用条件 |
|---|---|---|
| FDT v17 + 项目 binding | 校验并解码一次，释放输入缓冲区 | 复用现有链路；启动成本含节点遍历、端序转换和快照分配。 |
| 私有定宽索引表 + 相对 offset | 可解码为相同快照；若需直接映射，先逐表校验范围、对齐、引用、版本和端序，运行中保持整块只读且有效 | 适合已知表结构、频繁按索引访问或有只读 XIP 的产品。直接映射会让当前及尚有引用的旧代长期占用原始 backing；外部文件存储本身不保证可映射。 |
| 私有 TLV | 逐条解码，一般仍需建立索引或快照 | 适合可选字段多、要求跳过未知字段的协议；引入新的编解码器和版本规则，记录标签及长度也有开销。 |
| 原生 C struct 内存镜像 | 仅在固件内使用同一目标 ABI 的链接对象 | 适合作为内置表；编译器布局、指针和字节序使直接 dump 不适合独立发布的外部格式。 |

若需改格式，先对相同 H723 设备集及预计最大产品测量外部文件字节数、固件解码器增量 Flash、解析时间（含存储 I/O 与单独解码）、解析峰值 RAM、稳态快照 RAM 和双代切换峰值。产品若有任一启动时间或容量预算被突破，再用同一负载验证定宽表能否满足该预算，同时核对格式版本诊断和切换时 backing 寿命；无需为旧 DTB 增加兼容层。更换外部编码仍复用同一规范模型、binding 校验及切换事务。当前没有这些实测数据，本设计只选择一条外部格式实施路线。

复位阶段所需的安全时钟、内部栈和内存、读取外部 DTB 所依赖的设备以及必须先工作的早期控制台均用内置配置启动。普通启动阶段可加载 DTB 并激活候选。运行中的切换仅适用于允许重配置的字段，例如 UART 模式切换还须当前固件同时具备目标传输后端、资源与容量。外部 DTB 无法补入未编译的 DMA 驱动、改变 `CONFIG_OS_DMA` 或替换支撑当前代码、栈或堆的内存。

```text
候选 = load_dtb(bytes)                  // 解码并校验；尚无硬件动作
核对板/芯片、已编译 binding、能力、容量、阶段及全部受影响共享资源
switch_begin(owner, 候选)               // 以下步骤由现有切换事务执行
    暂停受影响设备接单；停止外设 DMA 请求，待 DMA 完成或中止并确认空闲（含环形 RX）
    屏蔽并同步 IRQ，排空请求和回调，归还缓冲区及需更换的资源 lease
    应用新配置，观察硬件就绪后再发布新快照
    预检失败 → 保留当前配置
    执行中失败 → 恢复并核实旧硬件；无法恢复则标记受影响设备不可用并报告部分失败
switch_wait → 检查终态结果
```

## 当前边界与实施验收

已选择工程的 H723 PC 流程在 `CSConfig` 进程内直接编译并加载实际板包硬件模型，读取其中的精确料号、架构、容量、可用外设和 UART 模式。芯片资料的组合顺序和构建依赖见[板级设备树](02-stm32-device-tree-authoring.md)。[进程内设备树加载器](../../../../tools/CSConfig/Runtime/BoardTreeLoader.cs)

当前 H723 的 BuiltIn 固件使用 ST 生成的启动配置和只读串口记录。PC 可单独导出 FDT v17 的 `board.dtb`，根绑定为 `nuttx,platform-hardware-v1`。当前 ARM 公共复位入口使用 r0 装载 MSP，ExternalDtb 的 loader 交接留待独立实现。先前专用向量版本曾验证 DTB 串口记录的复位传入和解码，其结果按旧 ELF 保存。[H723 启动交接](../implementation/06-h723-uart-device-node.md#h723-复位入口与串口配置) · [PC 导出实现](../../../../tools/CSConfig/Runtime/PlatformArtifacts.cs)

以下为历史预览产物的组织方式，用于识别迁移前的板端生成责任。板 Host 冻结的 `vendorHal` 记录字段名与选项，例如 `uart.Init.StopBits = UART_STOPBITS_1`、`dma.rx.Init.Request = DMA_REQUEST_USART1_RX`。BuiltIn 发布器输出合并头 `stm32h7_config.h`、`product_profile.h` 与纯 `const` 平台描述 `platform_description.c`。External 的 `board.dtb` 保存逻辑字段及选项，实例以符号名保存。FDT 容器的结构块偏移仅供解析文件使用。早期时钟切换、Flash 等待周期和轮询发送的硬件步骤仍由 STM32 原生代码执行（历史归档记录：`Temp/h723-hal-devicetree-preview/README.md`）。

| 待执行验收 | 可观察结果 |
|---|---|
| 对相同已选工程配置一次，再分别打开 CLI、WPF | 板作者在此次 configure 中只运行一次；两读者消费同一冻结结果，均显示同一只读型号、核与架构符号。 |
| 比较 IRQ/IRQ 和 IRQ/DMA，分别显式关闭 DMA、移除 TX 路由 | 成功例的 DT 宏、理由和 OS 宏按上例变化；两种负例各自定位到实际冲突，构建不消费旧输出。 |
| 撤掉一个及最后一个 DMA 使用者，切换无关软件选项 | 其余有效理由、人工选择和默认值按前述规则恢复；无关软件编辑不触发硬件改选。 |
| 使用相同包跨目录重开 v4，再用不同定义或缺失包重开 | 前者复算得到相同配置且不依赖原安装目录；后者列明不匹配身份或缺包并提供快照。 |
| 用正式完整模型配置两次原生构建 | 对比同代 `.config`、`config.h` 和 CMake 实际选入的源文件，验证开关、原生代码和 DT 模式一致。局部头不能通过此项。 |
| 首次无界面配置，WPF 保存为外部启动，再用 CLI 改回内置并勾选独立导出 | 三次均复用相同硬件声明；依次得到仅内置完整表、外部 DTB + loader、内置完整表 + 导出的 DTB。三次均含相同的启动 PLL C 宏，实际编译依赖可追到 ST 原生驱动；逐属性解码两份独立 DTB，均无启动 PLL 程序和参数。 |
| 外部启动缺文件，再给内置启动单独开启运行时加载 | 前者停止普通激活并保留诊断；后者能从内置表启动并通过入口接受候选 DTB，无需当前构建额外导出文件。 |
| 分别加载同源 C 表与 DTB，再提交缺 DMA 后端的候选、允许的运行时变更及启动专用字段变更 | 两条加载路径得到等价的普通设备快照；两条路径都不通过快照重放启动 PLL。缺后端和越阶段变更拒绝，合法变更须完成排空、实际观察与发布。H723 示例尚无动态热切换验证结果。 |

上表列出整体设计的验收条件。当前 PC 已验证的生成范围见本节开头；MCU 启动、运行时重载、时序与收发仍须各自在目标上验收。
