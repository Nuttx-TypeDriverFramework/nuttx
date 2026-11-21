# 外设从哪里来，怎样配置，运行时怎样用

本次厂商字段对齐及 H723 两封装设计已通过独立设计复核；用户已授权先实施手动运行的 PC/Host 最小节点：一个可执行程序读取一次 C# 强类型脚本声明，生成可审阅的 STM32 HAL 初始化 C 文本。现有 ICS Board 仍选 STM32H723ZGT6；STM32H723VGT6 是独立 DIY 示例。源码实施与生成/测试结果须另据实际证据记录。

芯片包提供这颗芯片的合法能力和调用厂商库的方法；Board库只写一次实际PCB接线、器件及默认方案；应用选择要用的外设、填写业务参数；操作系统在单片机上执行初始化，确认可用后交给应用。下面沿这条完整链路说明。

**以下代码仍为“伪代码／设计效果”，不能据此认为现有 SDK 已编译或实板已验证。** 本批不接 CMake、不编译生成 C 或固件，也不做板测；完整 P0–P9 留在后续生产链。精确接口及规则见[Host配置规范](tooling/01-host-platform-config-compiler.md)、[运行API](core/02-device-namespace.md)与各专业模块；本页只解释用法。

## 芯片包、Board和应用各写什么

**芯片包作者**负责“这个厂商完整订货料号对应的芯片能做什么”。例如哪些引脚能接FMC、串口有哪些时钟来源、DMA能访问哪些内存，以及怎样通过现有HAL/LL库执行操作。完整料号在包内显式关联系列、die、封装及相应能力；用户不靠拼接型号/封装名称选型，包也不猜后缀。不同型号不能借用一张“大概都有”的外设表。ICS 的 `STM32H723ZGT6` 来自现有 `.ioc` 设计输入，尚不证明量产实物完整料号已核验；独立 DIY 示例选择 `STM32H723VGT6`，不改变 ICS Board。芯片包的技术接入方法见[Host规范](tooling/01-host-platform-config-compiler.md)和[BSP规范](core/03-bsp-porting.md)。

**伪代码／表达包内组织效果，并非新增公开SDK函数：** 同系列共用已核实的控制器实现、校验规则和公共资源事实；各型号只补自己的实例与差异，完整料号再限定封装成员，Board最后接实际PCB。下面的“组合”只在包作者内部，不是让Board/应用按字符串查控制器。

```text
H7公共定义 = 共用控制器版本实现 + 校验规则 + 已核公共事实块
型号A = 组合(H7公共定义) + 本型号真实实例/clock/IRQ/DMA差异
型号B = 组合(H7公共定义) + 另一型号真实实例/资源差异
完整料号 STM32H723VGT6 = H723公共定义 + LQFP100专属bondout
完整料号 STM32H723ZGT6 = H723公共定义 + LQFP144专属bondout
系列提供具名 typed 引用；PC 按选定完整料号核实实例与封装引脚
```

每个型号从已核实的共同基线组合自己的差异；未明确启用的能力不可用。系列补全、完整料号和 PC 验证的合同及板级示例见 [STM32 设备树编写规范](tooling/02-stm32-device-tree-authoring.md)。

物理脚号不是 GPIO 名。ST 官方固定版本的 [VGTx](https://github.com/STMicroelectronics/STM32_open_pin_data/blob/7d1f1514ed5583ec5007ad91236b4e1d377295b1/mcu/STM32H723VGTx.xml) 与 [ZGTx](https://github.com/STMicroelectronics/STM32_open_pin_data/blob/7d1f1514ed5583ec5007ad91236b4e1d377295b1/mcu/STM32H723ZGTx.xml) pin XML 全量提供两封装数据，[DS13313 Table 7](https://www.st.com/resource/en/datasheet/dm00701028.pdf) 可独立核对这些例子：100 脚 VGT6 根本没有物理 `#103`，却有 `PA11`（物理 `#70`）；144 脚 ZGT6 的物理 `#103` 才是 `PA11`，另有 `PG11`（`#126`）。VGT6 不引出 `PG11`，系列目录仍可提示 `chip.PG11`；使用它时 PC 执行 board.cs 必须报告 VGT6 封装未引出该脚。脚号 103 的越界则在包内数据导入时拒绝，不给应用新增数字脚号 API。信号/AF 合法性和实际 PCB 接线还须另核。

**Board作者**负责“这块PCB实际上怎样接”。他固定芯片和封装、板载SDRAM等器件、接线及供电，并为外设声明一套完整可行的默认方案。时钟来源、中断设置、DMA通路和复位顺序是这套方案的一部分；不需要的资源就不凭空增加。只有确实允许产品调整的选择，才公开给应用。

芯片包内部的 typed 配置尽可能沿用它所用厂商库的字段名和层级。例如本地 H7 HAL 的 UART `Init.BaudRate/WordLength/Parity`、SPI `Init.CLKPolarity/CLKPhase/BaudRatePrescaler`。这样同一份已验证 C# 配置图能直接投影成具名 C 初始化字段，也能生成原有 canonical C/DTB。应用仍填波特率、SPI `FrequencyGoal` 等业务目标；板内接线写一次，HAL 分频和共享资源值由包推导并校验。其他厂商包也遵循字段对齐原则，按各自真实固件库输入形式适配；不要求应用写寄存器地址、AF 数字或重复的 HAL timing 字段。完整规则见[Host §1.1](tooling/01-host-platform-config-compiler.md#11-厂商配置字段对齐与单源生成)。

首个手动 PC 节点先看得见结果：脚本一次写入完整、强类型的 HAL `Init` 值，Host 给出逐字段来源及 `pre-native candidate` C 预览。此时不再同时写另一套 baud/bitrate/频率目标，以免两处互相矛盾；上段业务目标推导是后续完整生产流程从同一配置源扩展的合同。预览可能仍待核 USART1 时钟来源、可达 921600 波特率、native adapter 和 canonical 字段身份，诊断须写 pending；它不是可直接烧录或宣布 Ready 的初始化程序。ST 的 HAL 读取和生成器放在 ST 模块 `modules/soc/st/stm32/h7/host/tools`，通用 `nuttx/tools` 只放芯片中立的部分。具体手动命令以源码完成后的实际入口为准。

**伪代码／设计效果：Board的一次定义。**

```text
chip = ST.STM32.STM32H7.STM32H723.STM32H723ZGT6.Chip
Fmc = chip.Fmc1.BindSdram(实际PCB引脚集合, SDRAM器件, 已核电气描述) // 既定typed工厂的表达效果
Fmc.UseClock(板上选定的合法时钟输出)
DebugUart = 从chip上实际存在的具名UART成员连接TX/RX、供电及资源
DebugUart.UseInterrupt(合法默认中断设置)
DebugUart.UseDma(实际可用的收发通路及相应中断设置)
对外公开 Fmc.Sdram1、DebugUart 和允许调整的业务选项
```

Board 从同一个只读 chip 获取具名资源，如 chip.USART1、chip.PA9 和 chip.PA10。UART 板级示例用 board.Uart.Use 分别配置两路，USART1 供 Console 使用，USART2 连接示例器件，详见 [完整 board.cs](tooling/examples/h723-uart/board.cs)。PC 检查控制器、封装引出、信号路由、时钟、DMA 与中断设置；板上接线和器件时序另由 Board 作者确认。详见 [H723 适配说明](ports/stm32h7-clock-binding.md)。

**应用作者**拿到Board已经公开的具名外设，只写业务用途。Board选过的芯片不再重复选择，资源依赖也不让每个应用重新拼一遍。

**伪代码／设计效果：运行在电脑上的C#配置程序。**

```csharp
IcsH723Config.Run(args, productIdentity, board =>
{
    board.Fmc.Sdram1.Enable(new MemoryUseOptions(UseForHeap: true));
    board.DebugUart.Enable(波特率、收包规则、明确的收发方式);
    board.Flash.Enable(这个产品需要的存储用途);
});
```

这里只能使用Board实际公开、有底层实现的成员。容量来自唯一的产品容量配置，不再把同一个内存池大小传一遍。中断等设置若允许产品调整，也必须留在Board公开的合法范围内。没有合法方案就报到对应配置位置，不能悄悄降频、换DMA路线或改成PIO。

## 电脑上的配置怎样变成单片机动作

C#负责选择厂家、型号、封装、外设和W25、SD插槽、显示屏等外接器件。芯片包说明CPU架构、core、ISA和真实硬件能力；配置工具据此选择公共架构代码及兼容工具链，生成内部Kconfig架构/芯片符号。人只在OS_CONFIG/Kconfig选择调度、文件系统、网络、调试等软件功能；若旧配置手填了相反架构，工具报出冲突和迁移位置，不暗中覆盖。float ABI、endianness等构建选项还须经芯片、架构模块、工具链和OS共同核对。选择一个W25部件会带出真正需要的驱动依赖，不必再到Kconfig勾一次同一硬件。缺少所请求的FAT等软件功能时，报告缺少该功能。

```mermaid
flowchart LR
  A[C#声明一次芯片、接线和用途] --> B[由芯片CPU事实选架构模块和工具链并核对OS软件]
  B --> C[核实厂家库事实和目标数据布局]
  C --> D[生成同一份C/DTB与底层初始化数据]
  D --> E[MCU启动、执行、读回实际状态]
  E --> F[确认Ready后运行时使用]
```

C#声明只运行一次；后续核实厂家库数值时，不重跑应用代码来改选硬件。Enable在电脑上只记录期望，既不启动收发，也不表示SDRAM已可用。

单片机复位时，CPU所需的早期时钟方案由唯一入口执行一次；随后FMC使用已建立的输出，不再重配CPU时钟。读取生成描述本身不操作硬件。操作系统再按依赖关系执行外设所需的供电、复位、时钟、引脚和中断等步骤，读回实际结果，确认可用后才发布Ready。厂商函数返回成功不能单独代表这整条链路完成。

## 驱动作者怎样把W25接成文件系统

W25驱动只处理Flash命令、忙状态和真实容量，通过typed SPI接口收发，不自己拿HAL句柄、再做一遍DMA和缓存处理。存储适配层继续把它接成Block，文件系统通过内部桥提供普通文件FD。

**伪代码／设计效果：同一条存储链。**

```text
Board实际SPI接线和片选 -> SPI target -> W25驱动提供MTD
MTD -> NorBlock适配 -> Block -> 文件系统挂载 -> 普通文件读写
W25传输 -> 父SPI请求 -> 实际SPI层唯一处理DMA映射与缓存
停止时: 先文件系统写回/冻结，再等待Block、MTD、SPI安全结束
```

写回失败要保留缓存和依赖。真实拔卡可以在确认停止访问后发布移除，但这不等于写回成功：旧FD不会自动接到新卡，也不能为了完成卸载而丢掉dirty数据。详细规则见[存储迁移](implementation/03-driver-consumer-migration.md)。

## MCU上的应用怎样使用，何时能收回数据

这是运行时的C接口，与电脑端C#配置是两个阶段。`/dev`路径和`ls`用于发现设备，Open后查询专业接口，再调用它支持的操作。CAN默认没有接收过滤器就不接收匹配帧，所以接收前要显式添加过滤器。

**MCU C伪代码／设计效果：**

```text
unknown = GenericOpen("/dev/can0", 合法共享或显式配置owner参数)
can = QueryCAN(unknown)
filter = CAN.AddFilter(can, 实际需要的ID和掩码)
subscription = CAN.Subscribe(can, 接收事件, callback, context)
request = CAN.Submit(can, frame, deadline等参数, completion, context)
等待请求终态，检查实际结果；Submit成功只表示接纳
结束使用时:
  停订阅并等待回调结束，移除和释放filter
  Close Session，等待请求、硬件访问、回调及应用持有的数据安全归还
  按各自规则Release Request、订阅和Owned接口引用
```

CRC算法参数、Timer启动时刻和捕获选项、GPIO边沿订阅，也由明确的运行操作提供；Host配置不会替应用自动执行这些动作。

底层在启动前先预留请求和结果存储，由平台核实buffer是否适合实际DMA并完成准备。BSP只把准备好的地址、长度和配置交给HAL/LL；中断只记下真实进度或错误，不直接调用应用。工作线程确认传输结束、硬件不会再访问buffer，完成必要缓存处理和复制，**先归还普通调用者buffer的借用、DMA映射及相关资源，再发布唯一终态结果**。此时应用可安全复用那个普通buffer。

回调可能晚于终态，回调context要等回调结束才能归还。如果收到的是packet、period或result的**数据lease**，它的底层存储仍保留到相应Return/Release，不能因另一个请求终态就提前释放。取消或Close超时也不能强行释放硬件仍可能访问的数据。

运行重配同样要先停止并等待完整共享依赖安全结束，再修改、读回和发布实际状态。早启动时钟、不可停资源或仍承载heap/code/stack的内存不支持的修改，必须在写硬件之前拒绝。本段是后续 MCU 运行合同，当前授权的最小 PC 节点仍在实施中。
