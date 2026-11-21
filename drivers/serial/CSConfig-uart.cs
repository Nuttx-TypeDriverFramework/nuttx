using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial;

internal sealed class SerialUartMenu : Menu
{
    public Config<bool> UartSerialdriver { get; private set; } = null!;
    public Config<bool> Uart0Serialdriver { get; private set; } = null!;
    public Config<bool> Uart1Serialdriver { get; private set; } = null!;
    public Config<bool> Uart2Serialdriver { get; private set; } = null!;
    public Config<bool> Uart3Serialdriver { get; private set; } = null!;
    public Config<bool> Uart4Serialdriver { get; private set; } = null!;
    public Config<bool> Uart5Serialdriver { get; private set; } = null!;
    public Config<bool> Uart6Serialdriver { get; private set; } = null!;
    public Config<bool> Uart7Serialdriver { get; private set; } = null!;
    public Config<bool> Uart8Serialdriver { get; private set; } = null!;
    public SerialUartUart0ConfigurationMenu Uart0Configuration { get; private set; } = null!;
    public SerialUartUart1ConfigurationMenu Uart1Configuration { get; private set; } = null!;
    public SerialUartUart2ConfigurationMenu Uart2Configuration { get; private set; } = null!;
    public SerialUartUart3ConfigurationMenu Uart3Configuration { get; private set; } = null!;
    public SerialUartUart4ConfigurationMenu Uart4Configuration { get; private set; } = null!;
    public SerialUartUart5ConfigurationMenu Uart5Configuration { get; private set; } = null!;
    public SerialUartUart6ConfigurationMenu Uart6Configuration { get; private set; } = null!;
    public SerialUartUart7ConfigurationMenu Uart7Configuration { get; private set; } = null!;
    public SerialUartUart8ConfigurationMenu Uart8Configuration { get; private set; } = null!;

    internal SerialUartMenu()
    {
        UartSerialdriver = this.Config<bool>("UART_SERIALDRIVER")
            .Default(false);
        if (Symbols.UartSerialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Uart0Serialdriver = this.Config<bool>("UART0_SERIALDRIVER")
            .Default(false);
        if (Symbols.Uart0Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Uart1Serialdriver = this.Config<bool>("UART1_SERIALDRIVER")
            .Default(false);
        if (Symbols.Uart1Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Uart2Serialdriver = this.Config<bool>("UART2_SERIALDRIVER")
            .Default(false);
        if (Symbols.Uart2Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Uart3Serialdriver = this.Config<bool>("UART3_SERIALDRIVER")
            .Default(false);
        if (Symbols.Uart3Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Uart4Serialdriver = this.Config<bool>("UART4_SERIALDRIVER")
            .Default(false);
        if (Symbols.Uart4Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Uart5Serialdriver = this.Config<bool>("UART5_SERIALDRIVER")
            .Default(false);
        if (Symbols.Uart5Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Uart6Serialdriver = this.Config<bool>("UART6_SERIALDRIVER")
            .Default(false);
        if (Symbols.Uart6Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Uart7Serialdriver = this.Config<bool>("UART7_SERIALDRIVER")
            .Default(false);
        if (Symbols.Uart7Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Uart8Serialdriver = this.Config<bool>("UART8_SERIALDRIVER")
            .Default(false);
        if (Symbols.Uart8Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        if (Uart0Serialdriver.Value)
        {
            Uart0Configuration = this.Add(new SerialUartUart0ConfigurationMenu());
        }

        if (Uart1Serialdriver.Value)
        {
            Uart1Configuration = this.Add(new SerialUartUart1ConfigurationMenu());
        }

        if (Uart2Serialdriver.Value)
        {
            Uart2Configuration = this.Add(new SerialUartUart2ConfigurationMenu());
        }

        if (Uart3Serialdriver.Value)
        {
            Uart3Configuration = this.Add(new SerialUartUart3ConfigurationMenu());
        }

        if (Uart4Serialdriver.Value)
        {
            Uart4Configuration = this.Add(new SerialUartUart4ConfigurationMenu());
        }

        if (Uart5Serialdriver.Value)
        {
            Uart5Configuration = this.Add(new SerialUartUart5ConfigurationMenu());
        }

        if (Uart6Serialdriver.Value)
        {
            Uart6Configuration = this.Add(new SerialUartUart6ConfigurationMenu());
        }

        if (Uart7Serialdriver.Value)
        {
            Uart7Configuration = this.Add(new SerialUartUart7ConfigurationMenu());
        }

        if (Uart8Serialdriver.Value)
        {
            Uart8Configuration = this.Add(new SerialUartUart8ConfigurationMenu());
        }
    }
}

internal sealed class SerialUartUart0ConfigurationMenu : Menu
{
    public Config<int> Uart0Rxbufsize { get; private set; } = null!;
    public Config<int> Uart0Txbufsize { get; private set; } = null!;
    public Config<int> Uart0Baud { get; private set; } = null!;
    public Config<int> Uart0Bits { get; private set; } = null!;
    public Config<int> Uart0Parity { get; private set; } = null!;
    public Config<int> Uart02stop { get; private set; } = null!;
    public Config<bool> Uart0Iflowcontrol { get; private set; } = null!;
    public Config<bool> Uart0Oflowcontrol { get; private set; } = null!;
    public Config<bool> Uart0Rxdma { get; private set; } = null!;
    public Config<bool> Uart0Txdma { get; private set; } = null!;

    internal SerialUartUart0ConfigurationMenu() : base("UART0 Configuration")
    {
        Uart0Rxbufsize = this.Config<int>("UART0_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Uart0Txbufsize = this.Config<int>("UART0_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Uart0Baud = this.Config<int>("UART0_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the UART.");

        Uart0Bits = this.Config<int>("UART0_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Uart0Parity = this.Config<int>("UART0_PARITY")
            .Prompt("Parity setting")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Default(0)
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Uart02stop = this.Config<int>("UART0_2STOP")
            .Prompt("use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Uart0Iflowcontrol = this.Config<bool>("UART0_IFLOWCONTROL")
            .Prompt("UART0 RTS flow control")
            .Default(false)
            .Help("Enable UART0 RTS flow control");
        if (Symbols.Uart0Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Uart0Oflowcontrol = this.Config<bool>("UART0_OFLOWCONTROL")
            .Prompt("UART0 CTS flow control")
            .Default(false)
            .Help("Enable UART0 CTS flow control");
        if (Symbols.Uart0Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Uart0Rxdma = this.Config<bool>("UART0_RXDMA")
            .Prompt("UART0 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on UART0");
        if (Symbols.Uart0Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Uart0Txdma = this.Config<bool>("UART0_TXDMA")
            .Prompt("UART0 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on UART0");
        if (Symbols.Uart0Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUartUart1ConfigurationMenu : Menu
{
    public Config<int> Uart1Rxbufsize { get; private set; } = null!;
    public Config<int> Uart1Txbufsize { get; private set; } = null!;
    public Config<int> Uart1Baud { get; private set; } = null!;
    public Config<int> Uart1Bits { get; private set; } = null!;
    public Config<int> Uart1Parity { get; private set; } = null!;
    public Config<int> Uart12stop { get; private set; } = null!;
    public Config<bool> Uart1Iflowcontrol { get; private set; } = null!;
    public Config<bool> Uart1Oflowcontrol { get; private set; } = null!;
    public Config<bool> Uart1Rxdma { get; private set; } = null!;
    public Config<bool> Uart1Txdma { get; private set; } = null!;

    internal SerialUartUart1ConfigurationMenu() : base("UART1 Configuration")
    {
        Uart1Rxbufsize = this.Config<int>("UART1_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Uart1Txbufsize = this.Config<int>("UART1_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Uart1Baud = this.Config<int>("UART1_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the UART.");

        Uart1Bits = this.Config<int>("UART1_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Uart1Parity = this.Config<int>("UART1_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Uart12stop = this.Config<int>("UART1_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Uart1Iflowcontrol = this.Config<bool>("UART1_IFLOWCONTROL")
            .Prompt("UART1 RTS flow control")
            .Default(false)
            .Help("Enable UART1 RTS flow control");
        if (Symbols.Uart1Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Uart1Oflowcontrol = this.Config<bool>("UART1_OFLOWCONTROL")
            .Prompt("UART1 CTS flow control")
            .Default(false)
            .Help("Enable UART1 CTS flow control");
        if (Symbols.Uart1Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Uart1Rxdma = this.Config<bool>("UART1_RXDMA")
            .Prompt("UART1 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on UART1");
        if (Symbols.Uart1Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Uart1Txdma = this.Config<bool>("UART1_TXDMA")
            .Prompt("UART1 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on UART1");
        if (Symbols.Uart1Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUartUart2ConfigurationMenu : Menu
{
    public Config<int> Uart2Rxbufsize { get; private set; } = null!;
    public Config<int> Uart2Txbufsize { get; private set; } = null!;
    public Config<int> Uart2Baud { get; private set; } = null!;
    public Config<int> Uart2Bits { get; private set; } = null!;
    public Config<int> Uart2Parity { get; private set; } = null!;
    public Config<int> Uart22stop { get; private set; } = null!;
    public Config<bool> Uart2Iflowcontrol { get; private set; } = null!;
    public Config<bool> Uart2Oflowcontrol { get; private set; } = null!;
    public Config<bool> Uart2Rxdma { get; private set; } = null!;
    public Config<bool> Uart2Txdma { get; private set; } = null!;

    internal SerialUartUart2ConfigurationMenu() : base("UART2 Configuration")
    {
        Uart2Rxbufsize = this.Config<int>("UART2_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Uart2Txbufsize = this.Config<int>("UART2_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Uart2Baud = this.Config<int>("UART2_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the UART.");

        Uart2Bits = this.Config<int>("UART2_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Uart2Parity = this.Config<int>("UART2_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Uart22stop = this.Config<int>("UART2_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Uart2Iflowcontrol = this.Config<bool>("UART2_IFLOWCONTROL")
            .Prompt("UART2 RTS flow control")
            .Default(false)
            .Help("Enable UART2 RTS flow control");
        if (Symbols.Uart2Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Uart2Oflowcontrol = this.Config<bool>("UART2_OFLOWCONTROL")
            .Prompt("UART2 CTS flow control")
            .Default(false)
            .Help("Enable UART2 CTS flow control");
        if (Symbols.Uart2Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Uart2Rxdma = this.Config<bool>("UART2_RXDMA")
            .Prompt("UART2 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on UART2");
        if (Symbols.Uart2Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Uart2Txdma = this.Config<bool>("UART2_TXDMA")
            .Prompt("UART2 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on UART2");
        if (Symbols.Uart2Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUartUart3ConfigurationMenu : Menu
{
    public Config<int> Uart3Rxbufsize { get; private set; } = null!;
    public Config<int> Uart3Txbufsize { get; private set; } = null!;
    public Config<int> Uart3Baud { get; private set; } = null!;
    public Config<int> Uart3Bits { get; private set; } = null!;
    public Config<int> Uart3Parity { get; private set; } = null!;
    public Config<int> Uart32stop { get; private set; } = null!;
    public Config<bool> Uart3Iflowcontrol { get; private set; } = null!;
    public Config<bool> Uart3Oflowcontrol { get; private set; } = null!;
    public Config<bool> Uart3Rxdma { get; private set; } = null!;
    public Config<bool> Uart3Txdma { get; private set; } = null!;

    internal SerialUartUart3ConfigurationMenu() : base("UART3 Configuration")
    {
        Uart3Rxbufsize = this.Config<int>("UART3_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Uart3Txbufsize = this.Config<int>("UART3_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Uart3Baud = this.Config<int>("UART3_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the UART.");

        Uart3Bits = this.Config<int>("UART3_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Uart3Parity = this.Config<int>("UART3_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Uart32stop = this.Config<int>("UART3_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Uart3Iflowcontrol = this.Config<bool>("UART3_IFLOWCONTROL")
            .Prompt("UART3 RTS flow control")
            .Default(false)
            .Help("Enable UART3 RTS flow control");
        if (Symbols.Uart3Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Uart3Oflowcontrol = this.Config<bool>("UART3_OFLOWCONTROL")
            .Prompt("UART3 CTS flow control")
            .Default(false)
            .Help("Enable UART3 CTS flow control");
        if (Symbols.Uart3Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Uart3Rxdma = this.Config<bool>("UART3_RXDMA")
            .Prompt("UART3 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on UART3");
        if (Symbols.Uart3Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Uart3Txdma = this.Config<bool>("UART3_TXDMA")
            .Prompt("UART3 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on UART3");
        if (Symbols.Uart3Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUartUart4ConfigurationMenu : Menu
{
    public Config<int> Uart4Rxbufsize { get; private set; } = null!;
    public Config<int> Uart4Txbufsize { get; private set; } = null!;
    public Config<int> Uart4Baud { get; private set; } = null!;
    public Config<int> Uart4Bits { get; private set; } = null!;
    public Config<int> Uart4Parity { get; private set; } = null!;
    public Config<int> Uart42stop { get; private set; } = null!;
    public Config<bool> Uart4Iflowcontrol { get; private set; } = null!;
    public Config<bool> Uart4Oflowcontrol { get; private set; } = null!;
    public Config<bool> Uart4Rxdma { get; private set; } = null!;
    public Config<bool> Uart4Txdma { get; private set; } = null!;

    internal SerialUartUart4ConfigurationMenu() : base("UART4 Configuration")
    {
        Uart4Rxbufsize = this.Config<int>("UART4_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Uart4Txbufsize = this.Config<int>("UART4_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Uart4Baud = this.Config<int>("UART4_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the UART.");

        Uart4Bits = this.Config<int>("UART4_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Uart4Parity = this.Config<int>("UART4_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Uart42stop = this.Config<int>("UART4_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Uart4Iflowcontrol = this.Config<bool>("UART4_IFLOWCONTROL")
            .Prompt("UART4 RTS flow control")
            .Default(false)
            .Help("Enable UART4 RTS flow control");
        if (Symbols.Uart4Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Uart4Oflowcontrol = this.Config<bool>("UART4_OFLOWCONTROL")
            .Prompt("UART4 CTS flow control")
            .Default(false)
            .Help("Enable UART4 CTS flow control");
        if (Symbols.Uart4Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Uart4Rxdma = this.Config<bool>("UART4_RXDMA")
            .Prompt("UART4 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on UART4");
        if (Symbols.Uart4Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Uart4Txdma = this.Config<bool>("UART4_TXDMA")
            .Prompt("UART4 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on UART4");
        if (Symbols.Uart4Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUartUart5ConfigurationMenu : Menu
{
    public Config<int> Uart5Rxbufsize { get; private set; } = null!;
    public Config<int> Uart5Txbufsize { get; private set; } = null!;
    public Config<int> Uart5Baud { get; private set; } = null!;
    public Config<int> Uart5Bits { get; private set; } = null!;
    public Config<int> Uart5Parity { get; private set; } = null!;
    public Config<int> Uart52stop { get; private set; } = null!;
    public Config<bool> Uart5Iflowcontrol { get; private set; } = null!;
    public Config<bool> Uart5Oflowcontrol { get; private set; } = null!;
    public Config<bool> Uart5Rxdma { get; private set; } = null!;
    public Config<bool> Uart5Txdma { get; private set; } = null!;

    internal SerialUartUart5ConfigurationMenu() : base("UART5 Configuration")
    {
        Uart5Rxbufsize = this.Config<int>("UART5_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Uart5Txbufsize = this.Config<int>("UART5_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Uart5Baud = this.Config<int>("UART5_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the UART.");

        Uart5Bits = this.Config<int>("UART5_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Uart5Parity = this.Config<int>("UART5_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Uart52stop = this.Config<int>("UART5_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Uart5Iflowcontrol = this.Config<bool>("UART5_IFLOWCONTROL")
            .Prompt("UART5 RTS flow control")
            .Default(false)
            .Help("Enable UART5 RTS flow control");
        if (Symbols.Uart5Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Uart5Oflowcontrol = this.Config<bool>("UART5_OFLOWCONTROL")
            .Prompt("UART5 CTS flow control")
            .Default(false)
            .Help("Enable UART5 CTS flow control");
        if (Symbols.Uart5Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Uart5Rxdma = this.Config<bool>("UART5_RXDMA")
            .Prompt("UART5 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on UART5");
        if (Symbols.Uart5Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Uart5Txdma = this.Config<bool>("UART5_TXDMA")
            .Prompt("UART5 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on UART5");
        if (Symbols.Uart5Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUartUart6ConfigurationMenu : Menu
{
    public Config<int> Uart6Rxbufsize { get; private set; } = null!;
    public Config<int> Uart6Txbufsize { get; private set; } = null!;
    public Config<int> Uart6Baud { get; private set; } = null!;
    public Config<int> Uart6Bits { get; private set; } = null!;
    public Config<int> Uart6Parity { get; private set; } = null!;
    public Config<int> Uart62stop { get; private set; } = null!;
    public Config<bool> Uart6Iflowcontrol { get; private set; } = null!;
    public Config<bool> Uart6Oflowcontrol { get; private set; } = null!;
    public Config<bool> Uart6Rxdma { get; private set; } = null!;
    public Config<bool> Uart6Txdma { get; private set; } = null!;

    internal SerialUartUart6ConfigurationMenu() : base("UART6 Configuration")
    {
        Uart6Rxbufsize = this.Config<int>("UART6_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Uart6Txbufsize = this.Config<int>("UART6_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Uart6Baud = this.Config<int>("UART6_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the UART.");

        Uart6Bits = this.Config<int>("UART6_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Uart6Parity = this.Config<int>("UART6_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Uart62stop = this.Config<int>("UART6_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Uart6Iflowcontrol = this.Config<bool>("UART6_IFLOWCONTROL")
            .Prompt("UART6 RTS flow control")
            .Default(false)
            .Help("Enable UART6 RTS flow control");
        if (Symbols.Uart6Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Uart6Oflowcontrol = this.Config<bool>("UART6_OFLOWCONTROL")
            .Prompt("UART6 CTS flow control")
            .Default(false)
            .Help("Enable UART6 CTS flow control");
        if (Symbols.Uart6Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Uart6Rxdma = this.Config<bool>("UART6_RXDMA")
            .Prompt("UART6 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on UART6");
        if (Symbols.Uart6Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Uart6Txdma = this.Config<bool>("UART6_TXDMA")
            .Prompt("UART6 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on UART6");
        if (Symbols.Uart6Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUartUart7ConfigurationMenu : Menu
{
    public Config<int> Uart7Rxbufsize { get; private set; } = null!;
    public Config<int> Uart7Txbufsize { get; private set; } = null!;
    public Config<int> Uart7Baud { get; private set; } = null!;
    public Config<int> Uart7Bits { get; private set; } = null!;
    public Config<int> Uart7Parity { get; private set; } = null!;
    public Config<int> Uart72stop { get; private set; } = null!;
    public Config<bool> Uart7Iflowcontrol { get; private set; } = null!;
    public Config<bool> Uart7Oflowcontrol { get; private set; } = null!;
    public Config<bool> Uart7Rxdma { get; private set; } = null!;
    public Config<bool> Uart7Txdma { get; private set; } = null!;

    internal SerialUartUart7ConfigurationMenu() : base("UART7 Configuration")
    {
        Uart7Rxbufsize = this.Config<int>("UART7_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Uart7Txbufsize = this.Config<int>("UART7_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Uart7Baud = this.Config<int>("UART7_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the UART.");

        Uart7Bits = this.Config<int>("UART7_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Uart7Parity = this.Config<int>("UART7_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Uart72stop = this.Config<int>("UART7_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Uart7Iflowcontrol = this.Config<bool>("UART7_IFLOWCONTROL")
            .Prompt("UART7 RTS flow control")
            .Default(false)
            .Help("Enable UART7 RTS flow control");
        if (Symbols.Uart7Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Uart7Oflowcontrol = this.Config<bool>("UART7_OFLOWCONTROL")
            .Prompt("UART7 CTS flow control")
            .Default(false)
            .Help("Enable UART7 CTS flow control");
        if (Symbols.Uart7Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Uart7Rxdma = this.Config<bool>("UART7_RXDMA")
            .Prompt("UART7 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on UART7");
        if (Symbols.Uart7Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Uart7Txdma = this.Config<bool>("UART7_TXDMA")
            .Prompt("UART7 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on UART7");
        if (Symbols.Uart7Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUartUart8ConfigurationMenu : Menu
{
    public Config<int> Uart8Rxbufsize { get; private set; } = null!;
    public Config<int> Uart8Txbufsize { get; private set; } = null!;
    public Config<int> Uart8Baud { get; private set; } = null!;
    public Config<int> Uart8Bits { get; private set; } = null!;
    public Config<int> Uart8Parity { get; private set; } = null!;
    public Config<int> Uart82stop { get; private set; } = null!;
    public Config<bool> Uart8Iflowcontrol { get; private set; } = null!;
    public Config<bool> Uart8Oflowcontrol { get; private set; } = null!;
    public Config<bool> Uart8Rxdma { get; private set; } = null!;
    public Config<bool> Uart8Txdma { get; private set; } = null!;

    internal SerialUartUart8ConfigurationMenu() : base("UART8 Configuration")
    {
        Uart8Rxbufsize = this.Config<int>("UART8_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Uart8Txbufsize = this.Config<int>("UART8_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Uart8Baud = this.Config<int>("UART8_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the UART.");

        Uart8Bits = this.Config<int>("UART8_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Uart8Parity = this.Config<int>("UART8_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Uart82stop = this.Config<int>("UART8_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Uart8Iflowcontrol = this.Config<bool>("UART8_IFLOWCONTROL")
            .Prompt("UART8 RTS flow control")
            .Default(false)
            .Help("Enable UART8 RTS flow control");
        if (Symbols.Uart8Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Uart8Oflowcontrol = this.Config<bool>("UART8_OFLOWCONTROL")
            .Prompt("UART8 CTS flow control")
            .Default(false)
            .Help("Enable UART8 CTS flow control");
        if (Symbols.Uart8Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Uart8Rxdma = this.Config<bool>("UART8_RXDMA")
            .Prompt("UART8 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on UART8");
        if (Symbols.Uart8Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Uart8Txdma = this.Config<bool>("UART8_TXDMA")
            .Prompt("UART8 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on UART8");
        if (Symbols.Uart8Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}
