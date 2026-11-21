# STM32 板级设备树如何选芯片、写接线和校验

本页定义下一版 PC 端 C# 编写接口。示例沿用 ICS 的时钟、串口和缓冲配置，展示拟议写法。现有构建使用板包自己的 board.cs。本文与文档目录中的示例均属于设计交付。

## 板作者只选一次完整料号

```csharp
var chip = ST.STM32.STM32H7.STM32H723.STM32H723ZGT6.Chip;
return BoardDeviceTree.Define(args, chip, board =>
{
    // 接线节选。完整示例还配置时钟、DMA、中断和串口参数。
    var consoleUart = board.Uart.Use(chip.USART1);
    consoleUart.Tx = chip.PA9;
    consoleUart.Rx = chip.PA10;
});
```

从左到右是厂商、产品线、系列、型号和完整订货料号。末尾的 Chip 值携带当前料号身份。独立 DIY 板可选择同级 STM32H723VGT6.Chip。完整料号的静态目录预先提供只读 Chip、外设、GPIO 和 DMA 资源引用。chip.USART1、chip.PA9 和 chip.DMA1.Stream0 均取自所选目录。每个资源引用同时保留所属 chip 身份和系列资源身份。C# 类型区分 UART 实例、GPIO 引脚和 DMA 路线，IDE 可以显示整个系列的具名成员。能补全一个成员只说明系列目录收录了它。是否适用于这次配置由 PC 在执行 board.cs 时裁决。

BoardDeviceTree.Define 在本次回调内提供独立的板配置草稿。board.Uart.Use(chip.USART1) 和 board.Uart.Use(chip.USART2) 各返回一个板内配置对象，分别记录其引脚、波特率、收发方式、DMA 候选和 NVIC 优先级。Use 引用芯片已有的控制器；同一板重复占用同一控制器应报冲突。回调结束即冻结，硬件启动顺序由依赖关系决定。

## 同一块示意板的两路 UART

[完整 board.cs](examples/h723-uart/board.cs) 只选一次 ZGT6，沿用 8 MHz HSE 与 PLL1，推导 SYSCLK 550 MHz、HCLK 275 MHz、PCLK1/PCLK2 各 137.5 MHz。两个 kernel 时钟虽然频率相同，选择器分别取自各自的时钟域。两路均为 IRQ 收发；USART1 保留板上既有的 DMA 候选与优先级，IRQ 模式下不占 stream 或启用 DMA IRQ。USART2 无须填写 DMA 路线。每实例沿用产品 UART 容量默认，按两个活动实例分别计入预算；RAW 接收不创建分隔符包池，Console 的队列与包大小按已有服务容量规则核对。

| 板内用途 | UART 与接线（MCU 侧） | 唯一收发消费者 |
|---|---|---|
| 板控制台 | /dev/uart0，USART1 TX=PA9 (#101)、RX=PA10 (#102)，PCLK2、USART1_IRQn、921600 | Console 接管 typed UART Session。RX 按 LF 交完整包给标准输入，TX 承接标准输出。 |
| 外接示例器件 | /dev/uart1，USART2 TX=PA2 (#36)、RX=PA3 (#37)，PCLK1、USART2_IRQn、115200 | DemoUartChip 的 native 驱动独占消费此 parent 的 RX chunk，并经同一 parent 提交 TX。器件向应用发布自己的 /dev/demo0。 |

ZGT6 封装的实际信号见 [ST 引脚 XML](../../../../../modules/soc/st/stm32/h7/host/source/STM32H723ZGTx.xml)，两个独立 IRQ 和 APB 总线地址见 [H723 CMSIS](../../../../../modules/soc/st/stm32/h7/hal/CMSIS/Device/ST/STM32H7xx/Include/stm32h723xx.h)，两个 UART 的 kernel mux 见 [HAL RCC](../../../../../modules/soc/st/stm32/h7/hal/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_rcc_ex.h)。现有 ICS 板级 Host 入口声明 USART1。USART2 是目标设计，其板外 TX/RX 连线仅作示意，不能据此宣称 ICS PCB、Host 生成或固件已支持第二路。

Attach 的接收者即器件唯一的 typed UART parent。new DemoUartChip() 只在 PC 上创建一个外接器件实例描述，包含该器件类型身份；它不创建 UART 控制器，也不操作引脚。DemoUartChip 为虚构器件，本文仅定义其挂接与独占收发关系。真正生成需要已选器件包提供 native 驱动和接口，缺失时按下面的失败合同退出。

应用侧示意（待 native 服务及器件发布后）：

```c
puts("ready");                         // stdout → Console → USART1
device = GenericOpen("/dev/demo0", …); // 通过器件自己的接口使用，USART2 由驱动持有
```

控制台内部使用 typed UART，stdio 由 Console 服务提供。应用消费终端或子器件，不再打开父 UART 竞争 RX/TX。详见 [Console 所有权](../services/01-console-shell.md)。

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
