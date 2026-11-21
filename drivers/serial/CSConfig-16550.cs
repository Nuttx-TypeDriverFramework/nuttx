using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial;

internal sealed class Serial16550Menu : Menu
{
    public enum Value16550SerialConsole { Uart0SerialConsole, Uart1SerialConsole, Uart2SerialConsole, Uart3SerialConsole, NoSerialConsole }
    public Config<bool> Value16550Polling { get; private set; } = null!;
    public Config<bool> Value16550SerialDisableReordering { get; private set; } = null!;
    public Config<bool> Value16550Uart0 { get; private set; } = null!;
    public Config<Hex> Value16550Uart0Base { get; private set; } = null!;
    public Config<int> Value16550Uart0Clock { get; private set; } = null!;
    public Config<string> Value16550Uart0ClockName { get; private set; } = null!;
    public Config<int> Value16550Uart0Irq { get; private set; } = null!;
    public Config<int> Value16550Uart0Baud { get; private set; } = null!;
    public Config<int> Value16550Uart0Parity { get; private set; } = null!;
    public Config<int> Value16550Uart0Bits { get; private set; } = null!;
    public Config<int> Value16550Uart02stop { get; private set; } = null!;
    public Config<int> Value16550Uart0RxTrigger { get; private set; } = null!;
    public Config<int> Value16550Uart0Rxbufsize { get; private set; } = null!;
    public Config<int> Value16550Uart0Txbufsize { get; private set; } = null!;
    public Config<bool> Value16550Uart0Iflowcontrol { get; private set; } = null!;
    public Config<bool> Value16550Uart0Oflowcontrol { get; private set; } = null!;
    public Config<bool> Value16550Uart0Dma { get; private set; } = null!;
    public Config<int> Value16550Uart0DmaTx { get; private set; } = null!;
    public Config<int> Value16550Uart0DmaRx { get; private set; } = null!;
    public Config<int> Value16550Uart0DmaRxbufsize { get; private set; } = null!;
    public Config<int> Value16550Uart0DmaRxtimeout { get; private set; } = null!;
    public Config<bool> Value16550Uart1 { get; private set; } = null!;
    public Config<Hex> Value16550Uart1Base { get; private set; } = null!;
    public Config<int> Value16550Uart1Clock { get; private set; } = null!;
    public Config<string> Value16550Uart1ClockName { get; private set; } = null!;
    public Config<int> Value16550Uart1Irq { get; private set; } = null!;
    public Config<int> Value16550Uart1Baud { get; private set; } = null!;
    public Config<int> Value16550Uart1Parity { get; private set; } = null!;
    public Config<int> Value16550Uart1Bits { get; private set; } = null!;
    public Config<int> Value16550Uart12stop { get; private set; } = null!;
    public Config<int> Value16550Uart1RxTrigger { get; private set; } = null!;
    public Config<int> Value16550Uart1Rxbufsize { get; private set; } = null!;
    public Config<int> Value16550Uart1Txbufsize { get; private set; } = null!;
    public Config<bool> Value16550Uart1Iflowcontrol { get; private set; } = null!;
    public Config<bool> Value16550Uart1Oflowcontrol { get; private set; } = null!;
    public Config<bool> Value16550Uart1Dma { get; private set; } = null!;
    public Config<int> Value16550Uart1DmaTx { get; private set; } = null!;
    public Config<int> Value16550Uart1DmaRx { get; private set; } = null!;
    public Config<int> Value16550Uart1DmaRxbufsize { get; private set; } = null!;
    public Config<int> Value16550Uart1DmaRxtimeout { get; private set; } = null!;
    public Config<bool> Value16550Uart2 { get; private set; } = null!;
    public Config<Hex> Value16550Uart2Base { get; private set; } = null!;
    public Config<int> Value16550Uart2Clock { get; private set; } = null!;
    public Config<string> Value16550Uart2ClockName { get; private set; } = null!;
    public Config<int> Value16550Uart2Irq { get; private set; } = null!;
    public Config<int> Value16550Uart2Baud { get; private set; } = null!;
    public Config<int> Value16550Uart2Parity { get; private set; } = null!;
    public Config<int> Value16550Uart2Bits { get; private set; } = null!;
    public Config<int> Value16550Uart22stop { get; private set; } = null!;
    public Config<int> Value16550Uart2RxTrigger { get; private set; } = null!;
    public Config<int> Value16550Uart2Rxbufsize { get; private set; } = null!;
    public Config<int> Value16550Uart2Txbufsize { get; private set; } = null!;
    public Config<bool> Value16550Uart2Iflowcontrol { get; private set; } = null!;
    public Config<bool> Value16550Uart2Oflowcontrol { get; private set; } = null!;
    public Config<bool> Value16550Uart2Dma { get; private set; } = null!;
    public Config<int> Value16550Uart2DmaTx { get; private set; } = null!;
    public Config<int> Value16550Uart2DmaRx { get; private set; } = null!;
    public Config<int> Value16550Uart2DmaRxbufsize { get; private set; } = null!;
    public Config<int> Value16550Uart2DmaRxtimeout { get; private set; } = null!;
    public Config<bool> Value16550Uart3 { get; private set; } = null!;
    public Config<Hex> Value16550Uart3Base { get; private set; } = null!;
    public Config<int> Value16550Uart3Clock { get; private set; } = null!;
    public Config<string> Value16550Uart3ClockName { get; private set; } = null!;
    public Config<int> Value16550Uart3Irq { get; private set; } = null!;
    public Config<int> Value16550Uart3Baud { get; private set; } = null!;
    public Config<int> Value16550Uart3Parity { get; private set; } = null!;
    public Config<int> Value16550Uart3Bits { get; private set; } = null!;
    public Config<int> Value16550Uart32stop { get; private set; } = null!;
    public Config<int> Value16550Uart3RxTrigger { get; private set; } = null!;
    public Config<int> Value16550Uart3Rxbufsize { get; private set; } = null!;
    public Config<int> Value16550Uart3Txbufsize { get; private set; } = null!;
    public Config<bool> Value16550Uart3Iflowcontrol { get; private set; } = null!;
    public Config<bool> Value16550Uart3Oflowcontrol { get; private set; } = null!;
    public Config<bool> Value16550Uart3Dma { get; private set; } = null!;
    public Config<int> Value16550Uart3DmaTx { get; private set; } = null!;
    public Config<int> Value16550Uart3DmaRx { get; private set; } = null!;
    public Config<int> Value16550Uart3DmaRxbufsize { get; private set; } = null!;
    public Config<int> Value16550Uart3DmaRxtimeout { get; private set; } = null!;
    public Choice<Value16550SerialConsole> SelectedValue16550SerialConsole { get; private set; } = null!;
    public Config<bool> Value16550SupressConfig { get; private set; } = null!;
    public Config<bool> Value16550SupressInitialConfig { get; private set; } = null!;
    public Config<bool> SerialUartArchMmio { get; private set; } = null!;
    public Config<bool> SerialUartArchIoctl { get; private set; } = null!;
    public Config<int> Value16550Regincr { get; private set; } = null!;
    public Config<int> Value16550Regwidth { get; private set; } = null!;
    public Config<int> Value16550Addrwidth { get; private set; } = null!;
    public Config<bool> Value16550WaitLcr { get; private set; } = null!;
    public Config<bool> Value16550SetMcrOut2 { get; private set; } = null!;
    public Config<int> Value16550DlfSize { get; private set; } = null!;

    internal Serial16550Menu()
    {
        if (Symbols.Value16550Uart.Value)
        {
            Value16550Polling = this.Config<bool>("16550_POLLING")
                .Prompt("Force polling mode for TX")
                .Default(false)
                .Help("Force using polling mode for transmission. This avoids using TX interrupts\nand potentially reduces interrupt latency, at the cost of blocking execution\nduring transmission.");

            Value16550SerialDisableReordering = this.Config<bool>("16550_SERIAL_DISABLE_REORDERING")
                .Prompt("Disable reordering of ttySx devices.")
                .Default(false)
                .Help("NuttX per default reorders the serial ports (/dev/ttySx) so that the\nconsole is always on /dev/ttyS0. If more than one UART is in use this\ncan, however, have the side-effect that all port mappings\n(hardware USART1 -> /dev/ttyS0) change if the console is moved to another\nUART.  This option disables that re-ordering for 16550 UARTs.");

            Value16550Uart0 = this.Config<bool>("16550_UART0")
                .Prompt("16550 UART0")
                .Default(false);

            if (Value16550Uart0.Value)
            {
                Value16550Uart0Base = this.Config<Hex>("16550_UART0_BASE")
                    .Prompt("16550 UART0 base address");

                Value16550Uart0Clock = this.Config<int>("16550_UART0_CLOCK")
                    .Prompt("16550 UART0 clock");

                if (Symbols.Clk.Value)
                {
                    Value16550Uart0ClockName = this.Config<string>("16550_UART0_CLOCK_NAME")
                        .Prompt("16550 UART0 clock name");
                }

                Value16550Uart0Irq = this.Config<int>("16550_UART0_IRQ")
                    .Prompt("16550 UART0 IRQ number");

                Value16550Uart0Baud = this.Config<int>("16550_UART0_BAUD")
                    .Prompt("16550 UART0 BAUD")
                    .Default(115200);

                Value16550Uart0Parity = this.Config<int>("16550_UART0_PARITY")
                    .Prompt("16550 UART0 parity")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("16550 UART0 parity.  0=None, 1=Odd, 2=Even.  Default: None");

                Value16550Uart0Bits = this.Config<int>("16550_UART0_BITS")
                    .Prompt("16550 UART0 number of bits")
                    .Default(8)
                    .Help("16550 UART0 number of bits.  Default: 8");

                Value16550Uart02stop = this.Config<int>("16550_UART0_2STOP")
                    .Prompt("16550 UART0 two stop bits")
                    .Default(0)
                    .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

                Value16550Uart0RxTrigger = this.Config<int>("16550_UART0_RX_TRIGGER")
                    .Prompt("16550 UART0 RX interrupt trigger level")
                    .Default(2)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));

                Value16550Uart0Rxbufsize = this.Config<int>("16550_UART0_RXBUFSIZE")
                    .Prompt("16550 UART0 Rx buffer size")
                    .Default(256)
                    .Help("16550 UART0 Rx buffer size.  Default: 256");

                Value16550Uart0Txbufsize = this.Config<int>("16550_UART0_TXBUFSIZE")
                    .Prompt("16550 UART0 Tx buffer size")
                    .Default(256)
                    .Help("16550 UART0 Tx buffer size.  Default: 256");

                Value16550Uart0Iflowcontrol = this.Config<bool>("16550_UART0_IFLOWCONTROL")
                    .Prompt("16550 UART0 RTS flow control")
                    .Default(false)
                    .Help("Enable 16550 UART0 RTS flow control");
                if (Symbols.Value16550Uart0Iflowcontrol.Value)
                {
                    Symbols.SerialIflowcontrol.Value = true;
                }

                Value16550Uart0Oflowcontrol = this.Config<bool>("16550_UART0_OFLOWCONTROL")
                    .Prompt("16550 UART0 CTS flow control")
                    .Default(false)
                    .Help("Enable 16550 UART0 CTS flow control");
                if (Symbols.Value16550Uart0Oflowcontrol.Value)
                {
                    Symbols.SerialOflowcontrol.Value = true;
                }

                Value16550Uart0Dma = this.Config<bool>("16550_UART0_DMA")
                    .Prompt("16550 UART0 DMA support")
                    .Default(false)
                    .Help("Enable DMA transfers on 16550 UART0");
                if (Symbols.Value16550Uart0Dma.Value)
                {
                    Symbols.ArchDma.Value = true;
                    Symbols.SerialTxdma.Value = true;
                    Symbols.SerialRxdma.Value = true;
                }

                if (Value16550Uart0Dma.Value)
                {
                    Value16550Uart0DmaTx = this.Config<int>("16550_UART0_DMA_TX")
                        .Prompt("16550 UART0 DMA Tx channel identity")
                        .Default(-1)
                        .Help("-1 means don't use DMA for sending");

                    Value16550Uart0DmaRx = this.Config<int>("16550_UART0_DMA_RX")
                        .Prompt("16550 UART0 DMA Rx channel identity")
                        .Default(-1)
                        .Help("-1 means don't use DMA for receiving");

                    if (Symbols.Value16550Uart0DmaRx.Raw != RuleValue.From("-1"))
                    {
                        Value16550Uart0DmaRxbufsize = this.Config<int>("16550_UART0_DMA_RXBUFSIZE")
                            .Prompt("16550 UART0 DMA Rx buffer size")
                            .Default(static () => Symbols.Value16550Uart0Rxbufsize.Raw)
                            .Help("16550 UART0 DMA Rx buffer size.");
                    }

                    if (Symbols.Value16550Uart0DmaRx.Raw != RuleValue.From("-1"))
                    {
                        Value16550Uart0DmaRxtimeout = this.Config<int>("16550_UART0_DMA_RXTIMEOUT")
                            .Prompt("16550 UART0 DMA Rx timeout(char)")
                            .Default(1)
                            .Help("0 means DMA has no timeout for receiving");
                    }
                }
            }

            Value16550Uart1 = this.Config<bool>("16550_UART1")
                .Prompt("16550 UART1")
                .Default(false);

            if (Value16550Uart1.Value)
            {
                Value16550Uart1Base = this.Config<Hex>("16550_UART1_BASE")
                    .Prompt("16550 UART1 base address");

                Value16550Uart1Clock = this.Config<int>("16550_UART1_CLOCK")
                    .Prompt("16550 UART1 clock");

                if (Symbols.Clk.Value)
                {
                    Value16550Uart1ClockName = this.Config<string>("16550_UART1_CLOCK_NAME")
                        .Prompt("16550 UART1 clock name");
                }

                Value16550Uart1Irq = this.Config<int>("16550_UART1_IRQ")
                    .Prompt("16550 UART1 IRQ number");

                Value16550Uart1Baud = this.Config<int>("16550_UART1_BAUD")
                    .Prompt("16550 UART1 BAUD")
                    .Default(115200);

                Value16550Uart1Parity = this.Config<int>("16550_UART1_PARITY")
                    .Prompt("16550 UART1 parity")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("16550 UART1 parity.  0=None, 1=Odd, 2=Even.  Default: None");

                Value16550Uart1Bits = this.Config<int>("16550_UART1_BITS")
                    .Prompt("16550 UART1 number of bits")
                    .Default(8)
                    .Help("16550 UART1 number of bits.  Default: 8");

                Value16550Uart12stop = this.Config<int>("16550_UART1_2STOP")
                    .Prompt("16550 UART1 two stop bits")
                    .Default(0)
                    .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

                Value16550Uart1RxTrigger = this.Config<int>("16550_UART1_RX_TRIGGER")
                    .Prompt("16550 UART1 RX interrupt trigger level")
                    .Default(2)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));

                Value16550Uart1Rxbufsize = this.Config<int>("16550_UART1_RXBUFSIZE")
                    .Prompt("16550 UART1 Rx buffer size")
                    .Default(256)
                    .Help("16550 UART1 Rx buffer size.  Default: 256");

                Value16550Uart1Txbufsize = this.Config<int>("16550_UART1_TXBUFSIZE")
                    .Prompt("16550 UART1 Tx buffer size")
                    .Default(256)
                    .Help("16550 UART1 Tx buffer size.  Default: 256");

                Value16550Uart1Iflowcontrol = this.Config<bool>("16550_UART1_IFLOWCONTROL")
                    .Prompt("16550 UART1 RTS flow control")
                    .Default(false)
                    .Help("Enable 16550 UART1 RTS flow control");
                if (Symbols.Value16550Uart1Iflowcontrol.Value)
                {
                    Symbols.SerialIflowcontrol.Value = true;
                }

                Value16550Uart1Oflowcontrol = this.Config<bool>("16550_UART1_OFLOWCONTROL")
                    .Prompt("16550 UART1 CTS flow control")
                    .Default(false)
                    .Help("Enable 16550 UART1 CTS flow control");
                if (Symbols.Value16550Uart1Oflowcontrol.Value)
                {
                    Symbols.SerialOflowcontrol.Value = true;
                }

                Value16550Uart1Dma = this.Config<bool>("16550_UART1_DMA")
                    .Prompt("16550 UART1 DMA support")
                    .Default(false)
                    .Help("Enable DMA transfers on 16550 UART1");
                if (Symbols.Value16550Uart1Dma.Value)
                {
                    Symbols.ArchDma.Value = true;
                    Symbols.SerialTxdma.Value = true;
                    Symbols.SerialRxdma.Value = true;
                }

                if (Value16550Uart1Dma.Value)
                {
                    Value16550Uart1DmaTx = this.Config<int>("16550_UART1_DMA_TX")
                        .Prompt("16550 UART1 DMA Tx channel identity")
                        .Default(-1)
                        .Help("-1 means don't use DMA for sending");

                    Value16550Uart1DmaRx = this.Config<int>("16550_UART1_DMA_RX")
                        .Prompt("16550 UART1 DMA Rx channel identity")
                        .Default(-1)
                        .Help("-1 means don't use DMA for receiving");

                    if (Symbols.Value16550Uart1DmaRx.Raw != RuleValue.From("-1"))
                    {
                        Value16550Uart1DmaRxbufsize = this.Config<int>("16550_UART1_DMA_RXBUFSIZE")
                            .Prompt("16550 UART1 DMA Rx buffer size")
                            .Default(static () => Symbols.Value16550Uart1Rxbufsize.Raw)
                            .Help("16550 UART1 DMA Rx buffer size.");
                    }

                    if (Symbols.Value16550Uart1DmaRx.Raw != RuleValue.From("-1"))
                    {
                        Value16550Uart1DmaRxtimeout = this.Config<int>("16550_UART1_DMA_RXTIMEOUT")
                            .Prompt("16550 UART1 DMA Rx timeout(char)")
                            .Default(1)
                            .Help("0 means DMA has no timeout for receiving");
                    }
                }
            }

            Value16550Uart2 = this.Config<bool>("16550_UART2")
                .Prompt("16550 UART2")
                .Default(false);

            if (Value16550Uart2.Value)
            {
                Value16550Uart2Base = this.Config<Hex>("16550_UART2_BASE")
                    .Prompt("16550 UART2 base address");

                Value16550Uart2Clock = this.Config<int>("16550_UART2_CLOCK")
                    .Prompt("16550 UART2 clock");

                if (Symbols.Clk.Value)
                {
                    Value16550Uart2ClockName = this.Config<string>("16550_UART2_CLOCK_NAME")
                        .Prompt("16550 UART2 clock name");
                }

                Value16550Uart2Irq = this.Config<int>("16550_UART2_IRQ")
                    .Prompt("16550 UART2 IRQ number");

                Value16550Uart2Baud = this.Config<int>("16550_UART2_BAUD")
                    .Prompt("16550 UART2 BAUD")
                    .Default(115200);

                Value16550Uart2Parity = this.Config<int>("16550_UART2_PARITY")
                    .Prompt("16550 UART2 parity")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("16550 UART2 parity.  0=None, 1=Odd, 2=Even.  Default: None");

                Value16550Uart2Bits = this.Config<int>("16550_UART2_BITS")
                    .Prompt("16550 UART2 number of bits")
                    .Default(8)
                    .Help("16550 UART2 number of bits.  Default: 8");

                Value16550Uart22stop = this.Config<int>("16550_UART2_2STOP")
                    .Prompt("16550 UART2 two stop bits")
                    .Default(0)
                    .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

                Value16550Uart2RxTrigger = this.Config<int>("16550_UART2_RX_TRIGGER")
                    .Prompt("16550 UART2 RX interrupt trigger level")
                    .Default(2)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));

                Value16550Uart2Rxbufsize = this.Config<int>("16550_UART2_RXBUFSIZE")
                    .Prompt("16550 UART2 Rx buffer size")
                    .Default(256)
                    .Help("16550 UART2 Rx buffer size.  Default: 256");

                Value16550Uart2Txbufsize = this.Config<int>("16550_UART2_TXBUFSIZE")
                    .Prompt("16550 UART2 Tx buffer size")
                    .Default(256)
                    .Help("16550 UART2 Tx buffer size.  Default: 256");

                Value16550Uart2Iflowcontrol = this.Config<bool>("16550_UART2_IFLOWCONTROL")
                    .Prompt("16550 UART2 RTS flow control")
                    .Default(false)
                    .Help("Enable 16550 UART2 RTS flow control");
                if (Symbols.Value16550Uart2Iflowcontrol.Value)
                {
                    Symbols.SerialIflowcontrol.Value = true;
                }

                Value16550Uart2Oflowcontrol = this.Config<bool>("16550_UART2_OFLOWCONTROL")
                    .Prompt("16550 UART2 CTS flow control")
                    .Default(false)
                    .Help("Enable 16550 UART2 CTS flow control");
                if (Symbols.Value16550Uart2Oflowcontrol.Value)
                {
                    Symbols.SerialOflowcontrol.Value = true;
                }

                Value16550Uart2Dma = this.Config<bool>("16550_UART2_DMA")
                    .Prompt("16550 UART2 DMA support")
                    .Default(false)
                    .Help("Enable DMA transfers on 16550 UART2");
                if (Symbols.Value16550Uart2Dma.Value)
                {
                    Symbols.ArchDma.Value = true;
                    Symbols.SerialTxdma.Value = true;
                    Symbols.SerialRxdma.Value = true;
                }

                if (Value16550Uart2Dma.Value)
                {
                    Value16550Uart2DmaTx = this.Config<int>("16550_UART2_DMA_TX")
                        .Prompt("16550 UART2 DMA Tx channel identity")
                        .Default(-1)
                        .Help("-1 means don't use DMA for sending");

                    Value16550Uart2DmaRx = this.Config<int>("16550_UART2_DMA_RX")
                        .Prompt("16550 UART2 DMA Rx channel identity")
                        .Default(-1)
                        .Help("-1 means don't use DMA for receiving");

                    if (Symbols.Value16550Uart2DmaRx.Raw != RuleValue.From("-1"))
                    {
                        Value16550Uart2DmaRxbufsize = this.Config<int>("16550_UART2_DMA_RXBUFSIZE")
                            .Prompt("16550 UART2 DMA Rx buffer size")
                            .Default(static () => Symbols.Value16550Uart2Rxbufsize.Raw)
                            .Help("16550 UART2 DMA Rx buffer size.");
                    }

                    if (Symbols.Value16550Uart2DmaRx.Raw != RuleValue.From("-1"))
                    {
                        Value16550Uart2DmaRxtimeout = this.Config<int>("16550_UART2_DMA_RXTIMEOUT")
                            .Prompt("16550 UART2 DMA Rx timeout(char)")
                            .Default(1)
                            .Help("0 means DMA has no timeout for receiving");
                    }
                }
            }

            Value16550Uart3 = this.Config<bool>("16550_UART3")
                .Prompt("16550 UART3")
                .Default(false);

            if (Value16550Uart3.Value)
            {
                Value16550Uart3Base = this.Config<Hex>("16550_UART3_BASE")
                    .Prompt("16550 UART3 base address");

                Value16550Uart3Clock = this.Config<int>("16550_UART3_CLOCK")
                    .Prompt("16550 UART3 clock");

                if (Symbols.Clk.Value)
                {
                    Value16550Uart3ClockName = this.Config<string>("16550_UART3_CLOCK_NAME")
                        .Prompt("16550 UART3 clock name");
                }

                Value16550Uart3Irq = this.Config<int>("16550_UART3_IRQ")
                    .Prompt("16550 UART3 IRQ number");

                Value16550Uart3Baud = this.Config<int>("16550_UART3_BAUD")
                    .Prompt("16550 UART3 BAUD")
                    .Default(115200);

                Value16550Uart3Parity = this.Config<int>("16550_UART3_PARITY")
                    .Prompt("16550 UART3 parity")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("16550 UART3 parity.  0=None, 1=Odd, 2=Even.  Default: None");

                Value16550Uart3Bits = this.Config<int>("16550_UART3_BITS")
                    .Prompt("16550 UART3 number of bits")
                    .Default(8)
                    .Help("16550 UART3 number of bits.  Default: 8");

                Value16550Uart32stop = this.Config<int>("16550_UART3_2STOP")
                    .Prompt("16550 UART3 two stop bits")
                    .Default(0)
                    .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

                Value16550Uart3RxTrigger = this.Config<int>("16550_UART3_RX_TRIGGER")
                    .Prompt("16550 UART3 RX interrupt trigger level")
                    .Default(2)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));

                Value16550Uart3Rxbufsize = this.Config<int>("16550_UART3_RXBUFSIZE")
                    .Prompt("16550 UART3 Rx buffer size")
                    .Default(256)
                    .Help("16550 UART3 Rx buffer size.  Default: 256");

                Value16550Uart3Txbufsize = this.Config<int>("16550_UART3_TXBUFSIZE")
                    .Prompt("16550 UART3 Tx buffer size")
                    .Default(256)
                    .Help("16550 UART3 Tx buffer size.  Default: 256");

                Value16550Uart3Iflowcontrol = this.Config<bool>("16550_UART3_IFLOWCONTROL")
                    .Prompt("16550 UART3 RTS flow control")
                    .Default(false)
                    .Help("Enable 16550 UART3 RTS flow control");
                if (Symbols.Value16550Uart3Iflowcontrol.Value)
                {
                    Symbols.SerialIflowcontrol.Value = true;
                }

                Value16550Uart3Oflowcontrol = this.Config<bool>("16550_UART3_OFLOWCONTROL")
                    .Prompt("16550 UART3 CTS flow control")
                    .Default(false)
                    .Help("Enable 16550 UART3 CTS flow control");
                if (Symbols.Value16550Uart3Oflowcontrol.Value)
                {
                    Symbols.SerialOflowcontrol.Value = true;
                }

                Value16550Uart3Dma = this.Config<bool>("16550_UART3_DMA")
                    .Prompt("16550 UART3 DMA support")
                    .Default(false)
                    .Help("Enable DMA transfers on 16550 UART3");
                if (Symbols.Value16550Uart3Dma.Value)
                {
                    Symbols.ArchDma.Value = true;
                    Symbols.SerialTxdma.Value = true;
                    Symbols.SerialRxdma.Value = true;
                }

                if (Value16550Uart3Dma.Value)
                {
                    Value16550Uart3DmaTx = this.Config<int>("16550_UART3_DMA_TX")
                        .Prompt("16550 UART3 DMA Tx channel identity")
                        .Default(-1)
                        .Help("-1 means don't use DMA for sending");

                    Value16550Uart3DmaRx = this.Config<int>("16550_UART3_DMA_RX")
                        .Prompt("16550 UART3 DMA Rx channel identity")
                        .Default(-1)
                        .Help("-1 means don't use DMA for receiving");

                    if (Symbols.Value16550Uart3DmaRx.Raw != RuleValue.From("-1"))
                    {
                        Value16550Uart3DmaRxbufsize = this.Config<int>("16550_UART3_DMA_RXBUFSIZE")
                            .Prompt("16550 UART3 DMA Rx buffer size")
                            .Default(static () => Symbols.Value16550Uart3Rxbufsize.Raw)
                            .Help("16550 UART3 DMA Rx buffer size.");
                    }

                    if (Symbols.Value16550Uart3DmaRx.Raw != RuleValue.From("-1"))
                    {
                        Value16550Uart3DmaRxtimeout = this.Config<int>("16550_UART3_DMA_RXTIMEOUT")
                            .Prompt("16550 UART3 DMA Rx timeout(char)")
                            .Default(1)
                            .Help("0 means DMA has no timeout for receiving");
                    }
                }
            }

            if (Symbols.DevConsole.Value)
            {
                SelectedValue16550SerialConsole = this.Choice<Value16550SerialConsole>(choice =>
                {
                    choice.Prompt("16550 Serial Console");
                    choice.Default(Value16550SerialConsole.NoSerialConsole);

                    if (Value16550Uart0.Value)
                    {
                        choice.Option(Value16550SerialConsole.Uart0SerialConsole, "16550_UART0_SERIAL_CONSOLE", "16550 UART0 serial console");
                        if (choice.Is(Value16550SerialConsole.Uart0SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Value16550Uart1.Value)
                    {
                        choice.Option(Value16550SerialConsole.Uart1SerialConsole, "16550_UART1_SERIAL_CONSOLE", "16550 UART1 serial console");
                        if (choice.Is(Value16550SerialConsole.Uart1SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Value16550Uart2.Value)
                    {
                        choice.Option(Value16550SerialConsole.Uart2SerialConsole, "16550_UART2_SERIAL_CONSOLE", "16550 UART2 serial console");
                        if (choice.Is(Value16550SerialConsole.Uart2SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Value16550Uart3.Value)
                    {
                        choice.Option(Value16550SerialConsole.Uart3SerialConsole, "16550_UART3_SERIAL_CONSOLE", "16550 UART3 serial console");
                        if (choice.Is(Value16550SerialConsole.Uart3SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    choice.Option(Value16550SerialConsole.NoSerialConsole, "16550_NO_SERIAL_CONSOLE", "No 16550 serial console");
                });
            }

            Value16550SupressConfig = this.Config<bool>("16550_SUPRESS_CONFIG")
                .Prompt("Suppress 16550 configuration")
                .Default(false);

            if (!Value16550SupressConfig.Value)
            {
                Value16550SupressInitialConfig = this.Config<bool>("16550_SUPRESS_INITIAL_CONFIG")
                    .Prompt("Suppress initial 16550 configuration")
                    .Default(false)
                    .Help("This option is useful, for example, if you are using a bootloader\nthat configures the 16550_UART.  In that case, you may want to\njust leave the existing console configuration in place.  Default: n");
            }

            SerialUartArchMmio = this.Config<bool>("SERIAL_UART_ARCH_MMIO")
                .Prompt("Platform access register through the memory mapping")
                .Default(false);

            SerialUartArchIoctl = this.Config<bool>("SERIAL_UART_ARCH_IOCTL")
                .Prompt("Platform has own custom IOCTL")
                .Default(false);

            Value16550Regincr = this.Config<int>("16550_REGINCR")
                .Prompt("Address increment between 16550 registers")
                .Default(1)
                .Help("The address increment between 16550 registers.  Options are 1, 2, or 4.\nDefault: 1");

            Value16550Regwidth = this.Config<int>("16550_REGWIDTH")
                .Prompt("Bit width of 16550 registers")
                .Default(8)
                .Help("The bit width of registers.  Options are 8, 16, or 32. Default: 8");

            Value16550Addrwidth = this.Config<int>("16550_ADDRWIDTH")
                .Prompt("Address width of 16550 registers")
                .Default(8)
                .Help("The bit width of registers.  Options are 0, 8, 16, or 32.\nDefault: 8\nNote: 0 means auto detect address size (uintptr_t)");

            Value16550WaitLcr = this.Config<bool>("16550_WAIT_LCR")
                .Prompt("Wait for UART before setting LCR")
                .Default(false)
                .Help("Before setting the Line Control Register (LCR), wait until UART is\nnot busy.  This is required for Synopsys DesignWare 8250, which\nwill trigger spurious interrupts when setting the LCR without\nwaiting.  Default: n");

            Value16550SetMcrOut2 = this.Config<bool>("16550_SET_MCR_OUT2")
                .Prompt("Set MCR OUT2 bit high")
                .Default(false)
                .Help("Some platforms require OUT2 of MCR being set for interrupt to be triggered");

            Value16550DlfSize = this.Config<int>("16550_DLF_SIZE")
                .Prompt("DLF(Divisor Latch Fraction) size of DesignWare APB UART")
                .Default(0)
                .Help("The bit width of DLF register for DesignWare APB UART.\nDLF_SIZE=0 means no support. Default: 0");
        }
    }
}
