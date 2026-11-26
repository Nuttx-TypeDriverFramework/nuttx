# STM32 板级设备树如何选芯片、写接线和校验

## 当前 PC 实现如何找到一块板的硬件

从板的 [devicetree/board.cs](../../../../../modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs) 沿 `STM32H723ZGT6.Chip` 可以追到 ST 包内的具体声明。

```text
modules/
  ST/soc/stm32/h7/devicetree/
    STM32H7/
      STM32H7.cs                    系列共有资源
      STM32H723/
        STM32H723.cs                H723 型号差异、CPU 及路线
        STM32H723VGT6.cs            VGT6，LQFP100
        STM32H723ZGT6.cs            ZGT6，LQFP144
    vendor/                        ST 发布的两份封装 XML 与许可
  ICS/boards/ics-stm32h723zg/devicetree/
    board.cs                       ZGT6 在该板的时钟、引脚、DMA 和中断接线
```

H7 的 Host 项目直接编译上述 C#。型号继承系列资源，料号绑定型号与独立封装数据。两个料号都有 USART1，PA9 在 VG 为物理 68 脚，在 ZG 为 101 脚。PG11 仅在 ZG 引出，为 126 脚。给 VG 板引用 PG11 会在执行声明时报告所选料号与封装。[系列定义](../../../../../modules/ST/soc/stm32/h7/devicetree/STM32H7/STM32H7.cs) · [型号定义](../../../../../modules/ST/soc/stm32/h7/devicetree/STM32H7/STM32H723/STM32H723.cs) · [ZG 料号](../../../../../modules/ST/soc/stm32/h7/devicetree/STM32H7/STM32H723/STM32H723ZGT6.cs)

SoC 的 `module.json` 用 `hostProject` 定位编译项目，用 `deviceTreeRoot` 定位硬件声明目录。板清单的 `deviceTreeAuthor` 指向自己的入口。CMake 从注册的包分别解析这三个路径，跟踪各层 C#、封装 XML、项目文件和板的 Host 实现。输入变化时重新执行板声明并冻结新结果。板清单的 `hostProject` 和 `platformExporter` 指定实现 `IBoardPlatformExporter` 的项目与类型，`boardHeader` 和 `deviceTreeOutputs` 指定内核所用的板头与作者产物。项目和设备树目录之外的源码在 `hostSourceRoots` 声明，修改这些输入会重新生成并编译选中的包。[构建依赖](../../../../tools/CSConfig/selected-board.cmake)

## 声明多个 UART 并选择控制台

`BoardDeviceTree.Uarts` 接收板上的串口声明，`Console` 选择其中一个已启用的物理实例。`BoardUart` 分别持有引脚、收发方式、HAL 线路配置、DMA 路线、NVIC 优先级和容量。两路独立使用同一份产品默认容量。完整示例可以直接通过 .NET 执行。[可运行示例](examples/h723-uart/board.cs) · [实际板作者](../../../../../modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs)

```csharp
var auxiliary = new BoardUart(transport)
{
    Instance = chip.USART6, Tx = chip.PC6, Rx = chip.PC7,
    Path = "/dev/uart1", Line = Line(460800),
    RxIdleAfterOneFrame = true,
    RxAllowBounce = useDma, TxAllowBounce = useDma,
    RxRingBytes = 512, // 仅此端口扩大接收环
    Dma = new(Rx: chip.DMA1.Stream2, Tx: chip.DMA1.Stream3)
};

// BoardDeviceTree 初始化器中的选择
Console = chip.USART1,
Uarts = [primary, auxiliary]
```

| 实例 | 设备路径 | TX / RX | 串口参数 | DMA1 候选 RX / TX |
|---|---|---|---|---|
| USART1，控制台 | `/dev/uart0` | PA9 / PA10，AF7 | 921600，8N1 | Stream0 / Stream1 |
| USART6，演示接线 | `/dev/uart1` | PC6 / PC7，AF7 | 460800，8N1 | Stream2 / Stream3 |

两路默认分别使用 IRQ 收发。示例晶振为 8 MHz，PLL 配置产生 550 MHz SYSCLK、275 MHz HCLK，两个 APB 均为 137.5 MHz。USART1 和 USART6 共用一组 RCC 时钟选择器。USART6 的 PC6/PC7 经过封装和复用表校验，实际 PCB 连接待实板确认。[封装引脚](../../../../../modules/ST/soc/stm32/h7/devicetree/vendor/STM32H723/STM32H723ZGTx.xml) · [串口引脚复用](../../../../../modules/ST/soc/stm32/h7/devicetree/STM32H7/Stm32H7UartRoute.cs) · [H723 AF 表](../../../../../modules/ST/soc/stm32/h7/devicetree/STM32H7/STM32H723/H723PinAfData.cs)

SoC Host 集中声明每个普通端口的默认容量。单口默认 RX 环为 256 B，分成 4 个 64 B 槽，包池为 2 × 64 B，复制发送区为 128 B。两路默认配置合计预留 512 B 的 RX 环、256 B 的包载荷和 256 B 的复制发送区。上例仅将 USART6 的 RX 环增至 512 B，因此两路 RX 环合计 768 B、12 个槽。Host 会校验覆盖后的环至少容纳两个完整槽，槽边界须满足 H723 的缓存行对齐要求。[串口默认容量](../../../../../modules/ST/soc/stm32/h7/host/UartDefaults.cs)

注册工程生成的 `board-tree/hardware-declaration.json` 在每个 `uarts[].capacities` 下列出全部生效值。`board-tree/generated/typed/ics_h723_uart_selected.h` 中的 `DT_ICS_H723_UART_TOTAL_*` 给出启用端口各存储池的字节数或槽数。总 RAM 还包括各槽控制结构、框架、栈和对齐空间，核对本次 ARM 链接生成的 `nuttx.map`。DMA 中转池单独由 `BouncePool` 声明，当前双 DMA 产品另预留 2 × 128 B。

冻结模型为每个已启用实例保存独立的设备 ID、路径、HAL 选项和资源引用。改变声明顺序会改变生成表的顺序，物理实例的身份保持稳定。将次路的 `Enabled` 设为 `false` 会移除该节点；关闭当前控制台需要同时选择另一个启用实例。普通 UART/USART 使用 DMA1/2，由所选封装限制可用引脚。LPUART1 的时钟与 BDMA 需要专门适配。

## 外接器件与终端服务

单独的器件包可设计为持有一个 typed UART，向应用提供自己的设备路径，例如 `/dev/demo0`。该设计需要实际的器件驱动和独占收发契约。上面的可运行示例发布两路 UART。终端输入和子器件协议属于各自的服务。[Console 所有权](../services/01-console-shell.md)

## 厂商包怎样维护

系列目录定义具名 typed 引用及其资源种类。独立的能力关系确定哪些组合可用。每个型号从经证实的共同基线开始，组合该型号差异。add 增加有证据的事实，disable 明确撤销，override 替换同一事实的取值并记录依据。覆盖缺少原项或同层差异互相矛盾时报包数据错误。未被基线或显式差异启用的能力均按不可用处理。兄弟型号分别组合公共事实，不互相继承。封装数据只限定此料号实际引出的信号；型号上的实例、pin 对应 AF 路由与板上接线各有自己的事实来源。

以下是厂商包维护伪码。add、disable、override 表示包数据操作，字段的来源由包版本固定。

```text
H7.目录 = 汇集已收录型号的 typed 名称、资源种类及稳定身份
H7.共同基线 = 对适用型号均有证据的公共事实
H723 = 组合(H7.共同基线, H723 专属事实表)
    add(本型号特有实例及其 clock / IRQ / DMA 关系, 型号来源行)
    disable(仅指定修订禁用的模式, 适用修订与勘误条目)
    override(与基线不同的限制, 核实值, 型号来源行)
H723VGT6 = 精确料号(H723, LQFP100, 导入 VGTx 封装表)
H723ZGT6 = 精确料号(H723, LQFP144, 导入 ZGTx 封装表)
H723VGT6.引出(PA11) = 70       // 导入结果
H723ZGT6.引出(PA11) = 103
H723ZGT6.引出(PG11) = 126       // VGT6 封装表没有 PG11
有效模式 = 所选型号及封装允许的路线 ∩ 适用修订的勘误限制 ∩ 已支持的驱动模式
```

例如，假设另一个型号对某实例多一个模式，只在该型号上 add；若某硅修订禁止该模式，以相应条件 disable；分频上限有差异则 override 对应上限。以上操作示例没有给 STM32H733 指定任何实际外设、数量或差异。真实差异必须引用该型号资料和适用修订。封装不能用来猜测硅修订，若所选模式依赖修订且修订未知，只有在全部可能修订上均合法才可接受。H723 两封装的数据出处及物理脚号导入规则见 [Host 规范第 4 节](01-host-platform-config-compiler.md#4-一次声明派生native构建与确定性绑定)。

## PC 执行时的判定与输出

| 声明或条件 | 预期判定 |
|---|---|
| ZGT6，USART1、PA9 TX、PA10 RX | 校验实例、封装引出、信号方向/AF、时钟、速率、模式与活动资源后方可输出。 |
| VGT6，引用 chip.PG11 | C# 可识别 GPIO 类型。PC 报精确料号、LQFP100、未引出 PG11 及板字段位置。 |
| 将另一颗 chip 的 PA9 传给本板 UART | 即使两边都叫 PA9，也因所属 chip 不同而拒绝。 |
| 型号缺实例、模式未支持或命中适用勘误 | 报出完整料号、资源、模式和对应规则。 |
| PLL 或 kernel clock 超限、活动收发共用独占 stream、活动外设争用 pin 或共享 IRQ 设置不相容 | 报冲突的字段、请求值和允许范围或另一持有者。 |

Host 对一次声明先校验再发布。任一错误均返回非零，诊断写明板文件及字段，本次不发布生成文件；调用构建必须终止，禁止读旧输出继续。上一次成功的输出可以保留供追溯。此处描述的是验收合同，未执行示例、生成固件或验证实板。
