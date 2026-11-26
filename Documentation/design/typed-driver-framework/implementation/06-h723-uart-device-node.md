# H723 BuiltIn UART 多实例驱动与验收

ICS STM32H723ZG 产品在同一映像中启用 USART1 与 USART6。板作者选择外设和资源，ST 包根据启用节点实例化驱动，typed 内核向应用发布设备。以下记录当前交付边界和先前单口版本的历史依据。

## BuiltIn 串口多实例的生产要求

同一映像可以启用多个硬件 USART。板描述给每个启用节点声明独立路径、设备身份、线路参数、TX/RX 引脚、中断和收发资源，并指定一个早期控制台。Host 逐个匹配 SoC 支持的外设，生成紧凑的启用节点表、平台图和容量行。修改路径、声明顺序或设备 ID 不应改变其他节点的绑定。硬件能力由芯片数据描述；板包声明实例时不需要复制驱动原型。

| 归属 | 多实例约束 |
|---|---|
| Host 与图 | 路径或 descriptor 重复、相同控制器被重复启用、两个节点独占同一引脚或 DMA stream 都应在构建时定位到冲突节点。共享的上游时钟和 DMA bus master 可以引用同一资源。禁用的普通节点不发布设备，也不占 UART 的运行时容量。 |
| ST 驱动 | 每个启用节点绑定自己的 USART 基址、RCC 控制、IRQ、DMA 请求与 stream。每个实例拥有独立 HAL handle、收发状态、异步工作项、IRQ 回调上下文与 DMA token。普通端口初始化或关闭仅触及本端口。早期轮询输出交接只发生在指定控制台上。 |
| typed 框架 | 注册按 device ID/descriptor 绑定 adapter。产品容量由同一组启用节点生成。每个端口的 RX ring、TX 请求及复制区、事件和配置配额，应在任意合法节点顺序下保持隔离。共享 dispatcher 或工作队列须将每次完成、取消、释放投递给原端口和原会话。 |
| 启动与关闭 | 每个启用节点分别经过资源验证、HAL 初始化及读回，再对应用发布就绪状态。首次打开相同线路配置可以复用启动状态。关闭 A 或取消 A 的请求时，B 已打开的会话、IRQ、DMA、缓存和在途请求须继续正常工作。 |

验收应使用**同一份 BuiltIn ELF、两套不同物理 USART 以及两个同时打开的会话**。分别给两端注入可区分的输入和输出，核对两个寄存器组、独立 IRQ/DMA 及各自收到的数据和完成事件。在 B 会话保持打开时关闭 A，然后通过 B 完成一轮新的收发。另核一份禁用普通节点的构建及资源碰撞拒绝。芯片模型与实板证据分别记录。

### 当前双端口配置与验证

| 启用节点 | 信号与默认线路 | 传输资源 |
|---|---|---|
| `/dev/uart0`（早期控制台） | USART1，PA9/PA10，921600 bit/s | 默认 IRQ 收发，DMA1 stream 0/1 分别用于 RX/TX |
| `/dev/uart1` | USART6，PC6/PC7，460800 bit/s | 默认 IRQ 收发，DMA1 stream 2/3 分别用于 RX/TX |

ST 包从配套 HAL/CMSIS 为十路 UART/USART 和十六条 DMA stream 生成 `host/GeneratedHal.g.cs`。Host 用其中的 IRQ、收发 DMA 请求号和 APB 时钟组校验板声明、生成平台图。BuiltIn 启动头 `stm32h723_serial_source.h` 从同一数据生成实例映射，固件据此选择外设、IRQ、DMA 请求、门控和复位所用的厂商符号。RX 关闭 DMA FIFO，TX 启用 FIFO，两种方向的 HAL 初始化字段由 ST 包同时投影给 Host 和固件。[ST 包生成入口](../../../../../modules/ST/soc/stm32/h7/host/README.md)

ST 根据启用的 `st,stm32h723-uart` 节点实例化同一套驱动。每个端口持有自己的运行状态、RX/TX DMA token、工作项和 IRQ 上下文。产品根据各个端口的容量生成共享池的分区，typed UART 按 descriptor 路由 RX 进度，并验证 TX request 的 descriptor。启动时各端口分别完成资源验证与 HAL 初始化，应用打开生成的节点路径。

BuiltIn 由 Host 按启用节点的声明顺序生成 `g_stm32h723_uart_nodes`。当前板包中，每一行直接指向该端口的 ST 串口配置和产品容量，并记录平台图的设备行号及 UART 默认配置行号。早期控制台也直接指向板作者选中的串口配置。交换声明顺序、切换控制台或禁用普通端口后，重新生成会同步调整这些引用。若独立板包以不同顺序提供容量表，ST 在该行设备 ID 不同时，按设备 ID 取其实际容量行，并用实际配额划分收包报告空间。设备 ID、descriptor 和路径可以独立选取，无需用它们计算数组下标。

启动时，ST 逐行绑定实例。typed 内核按两个行号在本次已封存的快照中取出设备及其已解析的主默认配置，检查范围、所属设备、绑定类型和角色。ST 再核对设备身份、路径、兼容字符串、容量归属、物理串口和线路参数。行号越界或指向另一台设备会使注册失败。后端注册和 HAL 初始化都核对绑定时的快照。时钟、引脚、中断及 DMA 继续经过各自的资源验证，应用照常通过 `/dev` 路径打开设备。

### 收发模式与资源合同

- TX 在取得通道、准备映射或启动后端时失败，框架在请求引擎中清理已取得的资源，并向发送者返回原错误。硬件已开始访问借用缓冲时，超时触发停止，发送者要等硬件静止后才能取回缓冲。DMA 完成还需等待 UART 的 TC，才可报告线路发送成功。
- 接收端只把确认有效的前缀交给应用。PE、FE 或 NE 与 RDR 字符同时到达时，驱动读走该字符并报告错误。分隔符模式丢弃损坏的包，直到下一个完好的分隔符恢复。DMA 无法定位损坏字符时，舍弃当前槽中不确定的字节。已被应用领取的槽始终归应用所有，直到归还。
- 两个默认端口均显式选择一帧空闲交付短块。8N1 在 921600、460800 bit/s 下对应向上取整的 11、22 µs。设置 `rx_idle_us=0` 时关闭空闲切块，短尾可留至满槽或停止接收。RAW 短块携带 `IDLE_END`，并发出 `RX_IDLE` 通知；分隔符模式继续等待完整终止符。
- IRQ 与 DMA 使用硬件 IDLE。PIO 每次最多从 16 字节 FIFO 取 16 字节，按每个 tick 最多到达 8 个字符预算，另一半留给调度延迟。板的 10 ms tick 和 8N1 配置给出 8000 bit/s 上限，测试档可选 4800。PIO 需在后续轮询确认 FIFO 为空且距离最后读数已有一帧，两个轮询之间的短间隙可能合并。
- ST DMA 完成中断可就地切换到已准备的下一槽。到达初始计划末端后，驱动按 descriptor 和接收代向框架领取额外的预备槽，继续使用原 DMA 通道。分配映射与缓存维护在任务侧完成，中断侧记录进度、唤醒 typed 引擎。没有可接续槽时才归还已接纳的槽并结束整代，由外设 FIFO 缓冲下一代启动前到达的字节。输入超出容量时，用缺槽或 ORE 的真实结果报告损失。[UART 后端合同](../drivers/uart.md)
- 板按方向选择直传或允许中转。直传依实际 DMA master 和板发布的窗口判定；无合适映射就返回错误。选用中转的产品需给出块数和块大小，块用尽返回资源不足。默认双 IRQ、DMA 软件是否编入、某个方向真正选用 DMA，是可分别核对的三个配置事实。

### BuiltIn 节点直接绑定的验收

双 IRQ 和双向 DMA 两份 ARM 固件分别在 Cortex-M7 指令模型中从复位运行到应用返回 0。两路同时收发，USART6 在 USART1 关闭前已收到下一帧的首字节 `S`，关闭后继续收到余下字节并完整回显 `Service-B63`。DMA 映像还核对了接收缓冲地址及剩余计数在关闭前后相同。实板时序、DMA 与缓存一致性仍待实测（历史运行归档：`Temp/uart-bind-check/base/model.log` · `Temp/uart-bind-check/dma/model.log`）。

交换节点顺序并把 USART6 设为控制台后，早期 UART、正式初始化、路径和收包来源均跟随板声明。另一次固件构建禁用 USART6，模型只初始化并打开 USART1。保留原声明顺序、只改控制台的 Host 用例也核实控制台可指向第 2 条串口记录（历史运行归档：`Temp/uart-bind-check/swapped/model.log` · `Temp/uart-bind-check/disabled/model.log` · `Temp/uart-bind-check/console-second.log`）。

在双 IRQ 映像上，独立调换两行容量并赋予不同配额后，两端口各自取得正确行并完成收发。缺失或重复容量行在注册端口资源前被拒绝。另有六个负例覆盖两个行号越界、指到邻口及后续阶段传入其他快照，均在相应的资源注册、后端注册或 HAL 初始化前返回错误（历史运行归档：`Temp/uart-bind-check/base/capacity.log` · `Temp/uart-bind-check/base/negative.log`）。

### 收发整改的软件验收

默认双 IRQ 产品与独立安装的 H723 测试板包都已从复位执行到示例返回 0。两份映像各自同时打开两路，分别收到原端口的回调和数据；关闭 USART1 后，原 USART6 会话仍能收发新数据。测试板将该会话命名为 `/dev/lab-uart`。CSConfig 的 IRQ 默认、显式编入 DMA 以及仅次口 TX 选择 DMA 三种配置与各自内核输入、编译源一致（历史运行归档：`Temp/h723-uart-remediation/irq/dual-irq.log` · `Temp/h723-uart-remediation/lab/review-board-model.log` · `Temp/h723-uart-remediation/review-published-configs.log`）。

同一收包专项映像中，USART6 在 460800、921600 bit/s 的模型中分别收到连续 645、1285 字节，数据次序正确。测试同时从 USART1 IRQ 会话收到独立数据，并复核此前持有的 DMA lease。PIO 在 4800 bit/s 收到连续 145 字节，关闭时结算额外 3 字节。另验坏终止符、跨槽 CRLF、零空闲切块、ORE 恢复、DMA 映射拒绝及之后的成功发送。模型执行真实固件指令，根据所选 UART、FIFO 与 DMA 寄存器模拟外部行为。实板吞吐、PCB、电气参数、缓存一致性与栈高水位仍待测量（历史运行归档：`Temp/h723-uart-remediation/review.md`）。

### 整改前双 IRQ 样板的执行记录

同一份 ARM ELF 的指令仿真同时打开并订阅两个端口。两会话并存时，各端发出自己的横幅并收到各自的 RX 通知，USART1 随后回显 `Console-A27`。关闭 USART1 后，应用从原 USART6 会话依次读出并回显先前已到的 `Service-live-18` 和关闭后新到的 `Service-B63`。回调和 RX lease 均对应原端口，两路输出互不混入，示例返回 0。这次收发使用 IRQ。PC6/PC7 的实际 PCB 连线与电气收发仍待实测（历史运行归档：`Temp/h723-current-design-audit/dual-irq-control.log`）。

在同一映像的专项指令测试中，四个 DMA 中断分别命中对应 RX/TX token 和工作项上下文，对端 USART 的 CR3 保持原值。降序容量测试在模型内重排容量行并调用实际注册代码，核对两组 TX 请求、复制区、订阅槽和诊断槽的地址及配额。该证据覆盖路由和内存隔离；DMA 线路上的实际字节传输仍待板测（历史运行归档：`Temp/h723-multi-uart/dma-isolation.log` · `Temp/h723-multi-uart/descending-pools.log`）。

## H723 复位入口与串口配置

当前 ARM 固件支持 BuiltIn。NuttX 的 ARMv7-M 公共向量表提供初始 MSP 和 Thumb 入口 `start`。公共入口重载 MSP、清 LR，直接跳转至 ST 的 `__start(void)`。ST 首先屏蔽可屏蔽中断，在首次压栈或 RAM 初始化前完成供电握手，再进入 C 启动，配置 CPU、IRQ 控制器和 PLL。启动早期 UART 前，ST 校验内置串口记录。loader 应以特权 Thread/MSP、已屏蔽中断交接，停止外设和 DMA，并满足[CPU 与缓存交接条件](../ports/stm32h7-clock-binding.md)。

ST 在进入 `nx_start` 前初始化一次 IRQ 控制器。当前 fork 的 `nx_start` 在 `clock_initialize` 后解除中断屏蔽。公共 `start` 保留进入时的 VTOR。ST 调用 `irq_initialize` 后由 `up_irqinitialize` 将 VTOR 写为应用公共向量表。在此之前 NMI 和 HardFault 跟随复位或 loader 留下的 VTOR。若 VTOR 已指向应用，它们将进入公共 `exception_common`；idle TCB 建立前，公共异常处理路径可能无法保留原始故障现场。

公共 `start` 使用 r0 装载 MSP。当前固件没有通过复位参数传递 DTB 的约定。选择 ExternalDtb 时 ARM 构建报错，PC 仍可导出 FDT v17。先前专用向量固件的 r0/r1 交接和双 DTB 指令仿真仅对应当时的 ELF（历史运行归档：`Temp/h723-runtime-dt/README.md`）。

板平台将内置记录投影到 typed 快照中的 TX/RX 引脚、USART 中断优先级、初始线参数和双向传输模式。板声明定义逻辑资源及容量，ST 代码按记录配置实际引脚、DMA stream、请求和 IRQ 等级。

## 历史：先前的 USART1 单节点实现



板作者在 `board.cs` 中声明 USART1、引脚、时钟、DMA、IRQ 与产品路径。ST 的 `H723GraphEmitter` 从冻结声明筛选启用节点，验证位置及 compatible，生成平台图与 `g_stm32h723_uart_nodes`。当前产品要求唯一早期控制台 USART1；禁用该控制台或启用不匹配的 UART 时，Host 报配置错误。这个产品的验证覆盖一个可用 USART1。

| 时点 | 执行方及可观察结果 |
|---|---|
| 设备注册 | 公共 typed 注册逻辑从启用节点所在快照读取路径、别名和 descriptor。ST 按生成节点绑定资源 provider 和 UART backend。板 C 保留公共板启动与 CPU、内存职责，UART 路径及资源绑定由生成器交付。 |
| 设备资源就绪后 | 协调器执行设备资源动作并验证结果，然后调用 `os_generated_nodes_initialize`。ST 读取该节点的默认线路参数，交出早期轮询控制台，调用 `HAL_UART_Init` 并读回波特率。成功后协调器继续 BootReady 发布。 |
| 应用首次 open | 应用从既有注册路径获取 UART。请求与启动线路配置相同时，驱动返回先前读回的实际值。会话请求其他支持的波特率时，驱动按请求重配。 |

Zephyr 的对应机制是 `DT_INST_FOREACH_STATUS_OKAY(STM32_UART_INIT)`，由 `DEVICE_DT_INST_DEFINE` 绑定实例配置、驱动 API 和初始化函数；其初始化阶段为 `PRE_KERNEL_1`。本固件沿用 typed 的资源验证和 BootReady 发布顺序。两者的对照点是从启用节点生成实例，以及在应用访问前完成硬件初始化。

默认与路径变体的两份 BuiltIn ELF 分别发布 `/dev/uart0` 与 `/dev/service-uart`。在指令仿真中，两者都在 BootReady 发布前完成一次 `HAL_UART_Init`，应用随后打开生成路径、查询 UART 接口并订阅事件，执行到首次发送入口。BRR 分别为 149 和 298。该结果覆盖启动和首次打开，板上回显仍需实测（历史运行归档：`Temp/h723-common-vectors/README.md`）。

### 首板运行期职责与配置入口

| 谁负责 | 当前节点使用的接口与数据 |
|---|---|
| ST 芯片包 | CPU 时钟与常开供电域 provider 通过 SoC 驱动观察启动 PLL 的实际状态、输出频率和就绪条件。CPU 时钟提供固定频率和 Observe 能力；CPU 供电只接受 ON。当前运行期不会重写启动 PLL。ST 端负责读取 VTOR、处理 MPU/cache 属性和维护操作；USART 的引脚、时钟门、中断和寄存器操作归所选 ST UART 实现。 |
| ICS 板包 | 在 boot glue 把产品的 CPU 时钟资源、输出、供电域 ID 绑定到芯片 provider。critical hook 核对执行代码、栈、向量表是否落入本板链接区及事务截止期。板内存报告保留所选 Flash/AXI 窗口、实际 heap/stack reservation、CPU 与 DMA 的地址视图、所选传输路线，结合 ST 报告的缓存模式、行宽和维护 hook 发布给框架。 |
| typed 内核 / 产品配置 | 启动时校验所选静态普通设备图，按产品资源 ID 创建并注册实例。UART 打开后根据会话与已加载资源执行收发。产品启动源、是否有外部读取后端，以及是否准许运行中提交候选是不同选择。 |

BuiltIn 的 `os_generated_platform_boot` 通过生成的平台快照入口加载 ST Host 输出的静态图。目标以该快照注册节点；板上的启动策略、设备图和产品容量均来自本次构建选中的输入。PC 导出的外部 DTB 和当前 ARM 构建的支持范围见下文的[复位入口与串口配置](#h723-复位入口与串口配置)。

### 首板事实与单一 C 配置

唯一物理端口是已有 ICS Board `board.h` 的 USART1：TX=`GPIO_USART1_TX_2`=PA9/AF7，RX=`GPIO_USART1_RX_2`=PA10/AF7。旧 `typed-base` 配置记录921600 bit/s、8 data bits、无parity、1 stop bit、无RTS/CTS或RS485，USART1编入而 legacy USART1 serial/console owner关闭。此为 Board/旧配置的**初始产品选择**，不证明板外连接器或本次实际kernel clock；H723私有BSP须从RCC已选源/实际分频核可实现波特率及误差，Observe真实值。板clock gate/Pin provider与USART1 IRQ由同一选中资源闭包获得，HAL不能私自建立第二clock/pin/IRQ owner。按[BSP通用厂商库选择规则](../core/03-bsp-porting.md#1-职责与唯一接口权威)，本节点HAL_UART取本地固定版本的line/init及PIO原语；IRQ标志、使能、清除、数据及USART DMA请求等HAL中断入口不适用的操作优先使用同一厂商LL/CMSIS现成接口。`UART_InitTypeDef`、HAL handle、寄存器及AF编码不进入Core或规范C配置。**唯一SoC私有USART1 IRQ handler**处理RXNE/TXE/TC/error及nativeDMA停止/残量/回调，不调用`HAL_UART_IRQHandler`或HAL UART abort：其DMAR error分支会清请求位但不停止NuttX DMA，TOIDLE+DMAR还无条件解引用HAL `hdmarx`，不能把HAL回调当quiesce。BSP只接HAL_UART实际使用的有限源、私有conf/MSP/tick，不调用第二HAL_Init/SystemInit；目标编译/链接用函数section裁剪并核未用HAL DMA调用不入ELF，若仍缺真实符号须另行核单owner，**不加假stub**。

ICS 板包提供硬件声明和产品容量，ST Host 的 `H723GraphEmitter` 生成 `platform-description.c`。注册工程另发布早期时钟、CPU 策略及内置串口配置。原生构建以选中工程的输入编译这些产物。

生成的平台图含设备与 provider、路径、默认线路配置、资源、收发模式和启动动作。公共 `drivers/typed/config/devicetree_bindings.c` 根据快照发布实例并关联 backend。生成的驱动节点行提供对应 descriptor 和资源 ID；两者由同一份冻结声明派生。

产品 `product_profile.h/c` 定义容量：为**实际链接的Core/UART/platform/provider**所有 `OS_CFG_*` 接收者给出具名上界与对应 `os_cfg_*` 只读表（至少设备、UART、Request/Session/dispatch/RX chunk/ring/packet/receipt/输出池）；未链接的专业族不造可用设备容量。每条表的count/stride与宏由目标 C `sizeof/_Alignof`静态断言和同次链接map核对，所有 option/default offset和总长由原 `os_platform` Load/validator核，因manual模式无Host P5/P7，不能声称P5预算或C/DTB等价PASS。缺宏、数组/容量不一致、ROM profile/typed slot缺失必须在目标编译/Load拒绝，不能空表骗过注册；RAM/.su/map仍须以真实目标布局单列。该bundle之外的旧Kconfig串口参数不再是第二份运行配置。

| 配置字段/单位 | 本节点值或约束 | 唯一owner/来源 |
|---|---|---|
| 芯片、Device/path | STM32H723ZGT6/ICS Board、USART1 UART/PRIMARY，一条`/dev/uart0`；DeviceId/descriptorId固定在本C图且唯一，不能由路径推物理控制器 | 所选 Board/SoC 身份、生成的静态图；BSP核实际silicon及USART1 instance。 |
| clock、pin、IRQ资源 | PA9 TX/PA10 RX AF7；实际USART1 kernel source/Hz、IRQ线与优先级须来自Board/SoC provider事实与Observe；不能因base地址存在假设时钟Ready | Board物理接线、H723私有clock/pin/IRQ provider；C图仅引用合法resource IDs/claims。 |
| `os_uart_config` | baudrate=921600 bit/s；data_bits=8；parity=NONE；stop_half_bits=2(1bit)；flow_control=NONE；rs485_mode=OFF；DE前/后ns=0；rx_idle_us=0；ABI/保留字有效，actual波特率另核 | 唯一`os_uart_default_options.initial_line`；Kconfig保留编入/legacy owner约束，旧`CONFIG_USART1_BAUD/BITS/...`不能成为第二运行配置作者。 |
| 默认 `os_uart_open_options` | `RAW_CHUNK`、delimiter NONE、packet最大字节0/池0；产品选ring256B、chunk64B，4个chunk位，满足ring≥2×chunk且整除。显式另选`DELIMITED_PACKET`时只支持CR/LF/CRLF、所选max≤64B、packet池2；产品容量 `OS_CFG_UART_METADATA_RECEIPTS_TOTAL=8` 覆盖2 packet×4 receiver，先关闭旧独占Session再Open | 同一C default与typed profile容量；`uart/packet.c`唯一组包，Shell本ELF不选择/不解析物理UART模式。 |
| TX/RX传输方式 | 首ELF两方向**显式IRQ**；PIO/IRQ/DMA backend路径均编入，但每方向仅按其C transport policy选定的mode/path执行。当前通用RX在PIO/单channelDMA每轮只交一个free chunk，IRQ可多slot；无可用槽按原语义停/丢，不伪报未交槽quiesce。不存在真实能力/内存/通道/缓存方案则Unsupported/资源错误，不改走另一模式 | 同一C policy；UART framework `transport.c`/`tx.c`按mode分支，BSP仅报告并执行所选 H723 路线。 |
| DMA与内存 | 仅USART1 DMA12 RX、TX两真实route；补DMA bus master、AXI/SRAM可达视图、route/channel provider及目标内存/池账。产品配置 `OS_CFG_MEMORY_MAPPINGS=5`、`OS_CFG_MEMORY_HOOKS=1`、产品宏 `OS_CFG_UART_RX_ALIGNMENT=32`（值来自H723 BSP cacheline事实；Core未定义时保守1），ring256B/chunk64B/offset经静态断言不共cacheline。当前policy `allowBounce=0`、bounce pool0只选direct AXI，不宣称bounce已启用；保留原框架bounce能力。DTCM不因CPU可见而推为DMA可达；clean/invalidate及实际RX chunk独占由现有typed mapping与H723 cache hook核 | H723 BSP report/目标编译事实，框架DMA mapping唯一owner；NuttX `stm32_dma.c/h`是DMA1/2/DMAMUX唯一channel owner，**不调用HAL_DMA Init/Start/Abort**。 |
| runtime实际状态 | Session、Request、RX lease、callback/context、configured epoch及实际RX/TX前缀由运行报告决定；不是持久配置 | Core/UART与HAL_UART+NuttX DMA的私有adapter。 |

### 首板执行与所有权

设备注册通过同一 compiled UART binding/default/profile及 `os_uart_backend_register`；Boot取得资源并由实际 `describe/configure/Observe` 后发布READY。现有 ICS defconfig 已指定 `CONFIG_INIT_ENTRYPOINT="ics_app_main"`；NuttX `nx_bringup` 先执行 `board_late_initialize()`，再spawn该 init 入口。**集成owner提供并编入唯一 `int ics_app_main(int argc,char *argv[])`** 作为本节点应用源，Board late init仍只调用 `os_generated_platform_boot`，不另起重复任务。`ics_app_main` 按真实C签名初始化 `os_device_open_options{abi,flags=0,deadline}` 和 `os_unknown *unknown`，调用 `os_device_open("/dev/uart0",&options,&unknown)`；先以 `os_unknown_query_interface(unknown,&OS_INTERFACE_UART,1,0,&os_interface_ref*)` 核同一interface并立即 `os_interface_ref_release`，再用现有 `os_unknown_query_uart(unknown,&os_uart_session*)` 取得**typed view**，绝不把 `os_interface_ref*` 强转成UART Session。此后 `os_uart_subscribe`（RX/ERROR/STATE事件）→ 发送一次固定banner并核 `os_uart_progress` → 有界 `os_uart_receive` 循环取得RAW lease/`os_uart_rx_get_view`/按已收有效bytes回显/`os_uart_release_rx`。事件callback只复制小metadata/唤醒，绝不在dispatcher同步Wait或持lease等待；timeout、stop或错误走同一关闭路径：停止新操作、Cancel已接纳Request、Drain与WaitCallbacks/Release、关闭/释放Subscription，用 `os_device_close(unknown,deadline)` 关闭同一个Session，成功后依次 `os_uart_release(uart)`、`os_unknown_release(unknown)`；Close超时保留全部引用交worker重试，不释放未静止上下文。这样ELF含一个从真实NuttX init可达的API消费者，不只链接符号；无串口输入时超时也可收口。普通GenericOpen使用已验证默认line，不能夺配置权；显式owner才能Configure。TX成功须最后bit已出、UART TC及需要时DE归还；DMA TC或HAL_OK都不足以Terminal。RX backend只交有序字节、静止槽与错误；RAW_CHUNK交有效lease，DELIMITED_PACKET由现有framework assembler等待完整terminator、Shell仅可在服务层消费完整packet。取消/Close超时保留硬件访问、buffer、callback和parent资源引用，直到真实quiesce/归还；不因HAL abort返回即释放。本节点不启用Shell/TTY/termios，也不改变基础scheduler、file/socket合同。

HAL_UART只负责line/init及PIO原语；唯一typed USART1 adapter拥有USART1 IRQ并直接处理IRQ与DMA相关USART状态，DMA传输用已有NuttX `stm32_dmachannel/dmasetup/dmastart/dmastop/dmaresidual` 与typed prepared mapping，不调用HAL_DMA Init/Start/Abort取得相同stream/IRQ。DMA completion之后仍由USART1 TC、RX槽静止与已知prefix/错误报告结算；Cache hook读取实际MPU/cache mode和32B cacheline。SPI/W25与旧USART1 serial不能并占USART1/DMAMUX/Pin/clock。

#### DMA_ROUTE 沿原资源组的接线

现 `resource_graph.c:os_dma_resource_group_get_channel` 恒返回Unsupported，`os_dma_resource_lease_get_channel` 仅有公开声明；仅补BSP路径而不补此处会让UART DMA永远不能接纳。**集成owner在现有resource graph/provider中**登记一种芯片中立DMA_ROUTE provider，ABI从同一core schema生成到 `include/nuttx/typed/backend/dma-route.h`，最小形状为：

```c
typedef struct os_dma_route_backend_ops {
  os_abi_header abi;
  os_result (*reserve)(void *context, const os_dma_route_options *selected,
                       uint32_t constraint_index, os_epoch epoch,
                       os_dma_channel_info *out_info, void **out_token);
  os_result (*observe_idle)(void *context, void *token, bool *out_idle);
  os_result (*release)(void *context, void *token);
} os_dma_route_backend_ops;
os_result os_dma_route_provider_register(os_resource_id channel_group,
    const os_dma_route_backend_ops *ops, void *context);
```

`reserve`仅成功时交付一个属于该group的opaque token与完整channel info；`observe_idle`只读实际静止，`release`仅在idle后归还物理channel。provider按同一snapshot的binding6 `os_dma_route_options`、transport path及claim.constraint_index核group/path/master/route/方向、允许channel ID列表和reservation约束；BSP用唯一NuttX `stm32_dmachannel`取得空闲stream、`stm32_dmafree`归还，TX/RX并存不得抢同一channel。Core仍由原 `os_resource_group_acquire`/`stage_entity_attach`/`os_typed_provider_stage_acquire` 和 ledger保存每个group的唯一token/selected info，不加第二DMA manager或BSP旁路；`os_resource_lease_acquire`是同一group的单claim包装。

本批另须补 `drivers/typed/config/config_snapshot.c:os_typed_transport_get` 的**同一已选策略**接线：DMA时用policy的真实 `path_id` 取当代report path及snapshot binding6 route，核path/group/master/route/方向相同；本H723 USART1 RX、TX各只发布一个有界合法channel的route，故仅这两route返回`constraint_index=0`并交原group claim。其它path、多个channel选择或无同代route明确Unsupported/ConfigConflict，不按0猜channel、不自动改IRQ/PIO。此函数不分配物理channel；真正选择只在上述resource group/provider一次完成。

`os_dma_resource_group_get_channel(group,channel_group,&out)` 与 `os_dma_resource_lease_get_channel(lease,&out)` **只读已获得的lease**，不重新分配：核group/lease仍活、group ID、epoch和caller初始化的out ABI，成功复制完整 `os_dma_channel_info{abi,epoch,channel_group,channel_id,master_id,path_id,route_id,reservation_id}`。UART `transport.c`/`tx.c`随后逐项对拍epoch/path/master/route；不能仅返回channel_id或伪造通道。adapter可私有映射逻辑channel_id到 `DMA_HANDLE`，公共ABI不存指针。Cancel/Close先停USART DMA请求与真实channel；BSP在现有 `stm32_dma.c/h` 为**已取得的同一DMA_HANDLE**提供只读 `stm32_dma_is_idle`，实际读stream EN为0才是硬件静止证据之一，`stm32_dmastop`清EN请求本身不够。provider `observe_idle` 还须同代callback退出、UART RX slot/TX marker不再被访问并核已知残量；然后完成并释放mapping及callback，最后走原 `os_resource_group_release`反序归还channel。任一静止条件失败/timeout保留group/token/frame与buffer，不让另一TX/RX取得同一物理channel。当前首ELF选择IRQ只决定默认使用路径，**不**为DMA_ROUTE空桩豁免此本批实现和目标编译验证。

### 首板实施界面与验收

ST 包的 `native/chip/typed/stm32h7_uart_typed.c` 管理 USART1 的初始化和会话硬件，ST UART provider 负责时钟、引脚、IRQ 和 DMA 绑定。ICS 板包维护物理内存报告、启动检查和产品容量。公共 typed 代码负责启动阶段、资源验证和实例发布。

现有 ICS `typed-base.ld` 把FLASH起点设`0x08001000`并保留前4KiB，`.vectors`位于该应用区，NuttX启动后设置VTOR指向`_vectors`。本节点**保留**此链接与保留区，交付可由调试器或匹配bootloader跳转执行的 ARM 应用ELF；无本仓可验证的ICS bootloader交接证据，不宣称上电独立启动，不改写`0x08000000..0x08000fff`。最终集中门仅一次构建原 child `nuttx` ELF/map：核ELF entry/vector、唯一HAL_UART与stm32_dma owner、Core/UART/public符号、生成图、默认配置及 profile 身份、目标ABI与map/RAM/stack资源账；无legacy第二USART1 owner。PIO/IRQ/DMA与RAW/DELIMITED的定点软件验证分开报告；本次ELF静态编译/链接不证明真板波形、DMA可达的实际运行、bootloader跳转或业务通信，板验收需另一次同板同日志证据。
