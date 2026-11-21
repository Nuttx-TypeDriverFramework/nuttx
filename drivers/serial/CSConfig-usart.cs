using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial;

internal sealed class SerialUsartMenu : Menu
{
    public Config<bool> Usart0Serialdriver { get; private set; } = null!;
    public Config<bool> Usart1Serialdriver { get; private set; } = null!;
    public Config<bool> Usart2Serialdriver { get; private set; } = null!;
    public Config<bool> Usart3Serialdriver { get; private set; } = null!;
    public Config<bool> Usart4Serialdriver { get; private set; } = null!;
    public Config<bool> Usart5Serialdriver { get; private set; } = null!;
    public Config<bool> Usart6Serialdriver { get; private set; } = null!;
    public Config<bool> Usart7Serialdriver { get; private set; } = null!;
    public Config<bool> Usart8Serialdriver { get; private set; } = null!;
    public Config<bool> Usart9Serialdriver { get; private set; } = null!;
    public SerialUsartUsart0ConfigurationMenu Usart0Configuration { get; private set; } = null!;
    public SerialUsartUsart1ConfigurationMenu Usart1Configuration { get; private set; } = null!;
    public SerialUsartUsart2ConfigurationMenu Usart2Configuration { get; private set; } = null!;
    public SerialUsartUsart3ConfigurationMenu Usart3Configuration { get; private set; } = null!;
    public SerialUsartUsart4ConfigurationMenu Usart4Configuration { get; private set; } = null!;
    public SerialUsartUsart5ConfigurationMenu Usart5Configuration { get; private set; } = null!;
    public SerialUsartUsart6ConfigurationMenu Usart6Configuration { get; private set; } = null!;
    public SerialUsartUsart7ConfigurationMenu Usart7Configuration { get; private set; } = null!;
    public SerialUsartUsart8ConfigurationMenu Usart8Configuration { get; private set; } = null!;
    public SerialUsartUsart9ConfigurationMenu Usart9Configuration { get; private set; } = null!;

    internal SerialUsartMenu()
    {
        Usart0Serialdriver = this.Config<bool>("USART0_SERIALDRIVER")
            .Default(false);
        if (Symbols.Usart0Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Usart1Serialdriver = this.Config<bool>("USART1_SERIALDRIVER")
            .Default(false);
        if (Symbols.Usart1Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Usart2Serialdriver = this.Config<bool>("USART2_SERIALDRIVER")
            .Default(false);
        if (Symbols.Usart2Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Usart3Serialdriver = this.Config<bool>("USART3_SERIALDRIVER")
            .Default(false);
        if (Symbols.Usart3Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Usart4Serialdriver = this.Config<bool>("USART4_SERIALDRIVER")
            .Default(false);
        if (Symbols.Usart4Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Usart5Serialdriver = this.Config<bool>("USART5_SERIALDRIVER")
            .Default(false);
        if (Symbols.Usart5Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Usart6Serialdriver = this.Config<bool>("USART6_SERIALDRIVER")
            .Default(false);
        if (Symbols.Usart6Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Usart7Serialdriver = this.Config<bool>("USART7_SERIALDRIVER")
            .Default(false);
        if (Symbols.Usart7Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Usart8Serialdriver = this.Config<bool>("USART8_SERIALDRIVER")
            .Default(false);
        if (Symbols.Usart8Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Usart9Serialdriver = this.Config<bool>("USART9_SERIALDRIVER")
            .Default(false);
        if (Symbols.Usart9Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        if (Usart0Serialdriver.Value)
        {
            Usart0Configuration = this.Add(new SerialUsartUsart0ConfigurationMenu());
        }

        if (Usart1Serialdriver.Value)
        {
            Usart1Configuration = this.Add(new SerialUsartUsart1ConfigurationMenu());
        }

        if (Usart2Serialdriver.Value)
        {
            Usart2Configuration = this.Add(new SerialUsartUsart2ConfigurationMenu());
        }

        if (Usart3Serialdriver.Value)
        {
            Usart3Configuration = this.Add(new SerialUsartUsart3ConfigurationMenu());
        }

        if (Usart4Serialdriver.Value)
        {
            Usart4Configuration = this.Add(new SerialUsartUsart4ConfigurationMenu());
        }

        if (Usart5Serialdriver.Value)
        {
            Usart5Configuration = this.Add(new SerialUsartUsart5ConfigurationMenu());
        }

        if (Usart6Serialdriver.Value)
        {
            Usart6Configuration = this.Add(new SerialUsartUsart6ConfigurationMenu());
        }

        if (Usart7Serialdriver.Value)
        {
            Usart7Configuration = this.Add(new SerialUsartUsart7ConfigurationMenu());
        }

        if (Usart8Serialdriver.Value)
        {
            Usart8Configuration = this.Add(new SerialUsartUsart8ConfigurationMenu());
        }

        if (Usart9Serialdriver.Value)
        {
            Usart9Configuration = this.Add(new SerialUsartUsart9ConfigurationMenu());
        }
    }
}

internal sealed class SerialUsartUsart0ConfigurationMenu : Menu
{
    public Config<int> Usart0Rxbufsize { get; private set; } = null!;
    public Config<int> Usart0Txbufsize { get; private set; } = null!;
    public Config<int> Usart0Baud { get; private set; } = null!;
    public Config<int> Usart0Bits { get; private set; } = null!;
    public Config<int> Usart0Parity { get; private set; } = null!;
    public Config<int> Usart02stop { get; private set; } = null!;
    public Config<bool> Usart0Iflowcontrol { get; private set; } = null!;
    public Config<bool> Usart0Oflowcontrol { get; private set; } = null!;
    public Config<bool> Usart0Rxdma { get; private set; } = null!;
    public Config<bool> Usart0Txdma { get; private set; } = null!;

    internal SerialUsartUsart0ConfigurationMenu() : base("USART0 Configuration")
    {
        Usart0Rxbufsize = this.Config<int>("USART0_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(252)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart0Txbufsize = this.Config<int>("USART0_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(252)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart0Baud = this.Config<int>("USART0_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the USART.");

        Usart0Bits = this.Config<int>("USART0_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Usart0Parity = this.Config<int>("USART0_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Usart02stop = this.Config<int>("USART0_2STOP")
            .Prompt("use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Usart0Iflowcontrol = this.Config<bool>("USART0_IFLOWCONTROL")
            .Prompt("USART0 RTS flow control")
            .Default(false)
            .Help("Enable USART0 RTS flow control");
        if (Symbols.Usart0Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Usart0Oflowcontrol = this.Config<bool>("USART0_OFLOWCONTROL")
            .Prompt("USART0 CTS flow control")
            .Default(false)
            .Help("Enable USART0 CTS flow control");
        if (Symbols.Usart0Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Usart0Rxdma = this.Config<bool>("USART0_RXDMA")
            .Prompt("USART0 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on USART0");
        if (Symbols.Usart0Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Usart0Txdma = this.Config<bool>("USART0_TXDMA")
            .Prompt("USART0 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on USART0");
        if (Symbols.Usart0Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUsartUsart1ConfigurationMenu : Menu
{
    public Config<int> Usart1Rxbufsize { get; private set; } = null!;
    public Config<int> Usart1Txbufsize { get; private set; } = null!;
    public Config<int> Usart1Baud { get; private set; } = null!;
    public Config<int> Usart1Bits { get; private set; } = null!;
    public Config<int> Usart1Parity { get; private set; } = null!;
    public Config<int> Usart12stop { get; private set; } = null!;
    public Config<bool> Usart1Iflowcontrol { get; private set; } = null!;
    public Config<bool> Usart1Oflowcontrol { get; private set; } = null!;
    public Config<bool> Usart1Rxdma { get; private set; } = null!;
    public Config<bool> Usart1Txdma { get; private set; } = null!;

    internal SerialUsartUsart1ConfigurationMenu() : base("USART1 Configuration")
    {
        Usart1Rxbufsize = this.Config<int>("USART1_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(252)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart1Txbufsize = this.Config<int>("USART1_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(252)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart1Baud = this.Config<int>("USART1_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the USART.");

        Usart1Bits = this.Config<int>("USART1_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Usart1Parity = this.Config<int>("USART1_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Usart12stop = this.Config<int>("USART1_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Usart1Iflowcontrol = this.Config<bool>("USART1_IFLOWCONTROL")
            .Prompt("USART1 RTS flow control")
            .Default(false)
            .Help("Enable USART1 RTS flow control");
        if (Symbols.Usart1Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Usart1Oflowcontrol = this.Config<bool>("USART1_OFLOWCONTROL")
            .Prompt("USART1 CTS flow control")
            .Default(false)
            .Help("Enable USART1 CTS flow control");
        if (Symbols.Usart1Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Usart1Rxdma = this.Config<bool>("USART1_RXDMA")
            .Prompt("USART1 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on USART1");
        if (Symbols.Usart1Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Usart1Txdma = this.Config<bool>("USART1_TXDMA")
            .Prompt("USART1 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on USART1");
        if (Symbols.Usart1Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUsartUsart2ConfigurationMenu : Menu
{
    public Config<int> Usart2Rxbufsize { get; private set; } = null!;
    public Config<int> Usart2Txbufsize { get; private set; } = null!;
    public Config<int> Usart2Baud { get; private set; } = null!;
    public Config<int> Usart2Bits { get; private set; } = null!;
    public Config<int> Usart2Parity { get; private set; } = null!;
    public Config<int> Usart22stop { get; private set; } = null!;
    public Config<bool> Usart2Iflowcontrol { get; private set; } = null!;
    public Config<bool> Usart2Oflowcontrol { get; private set; } = null!;
    public Config<bool> Usart2Rxdma { get; private set; } = null!;
    public Config<bool> Usart2Txdma { get; private set; } = null!;

    internal SerialUsartUsart2ConfigurationMenu() : base("USART2 Configuration")
    {
        Usart2Rxbufsize = this.Config<int>("USART2_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(252)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart2Txbufsize = this.Config<int>("USART2_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(252)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart2Baud = this.Config<int>("USART2_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the USART.");

        Usart2Bits = this.Config<int>("USART2_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Usart2Parity = this.Config<int>("USART2_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Usart22stop = this.Config<int>("USART2_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Usart2Iflowcontrol = this.Config<bool>("USART2_IFLOWCONTROL")
            .Prompt("USART2 RTS flow control")
            .Default(false)
            .Help("Enable USART2 RTS flow control");
        if (Symbols.Usart2Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Usart2Oflowcontrol = this.Config<bool>("USART2_OFLOWCONTROL")
            .Prompt("USART2 CTS flow control")
            .Default(false)
            .Help("Enable USART2 CTS flow control");
        if (Symbols.Usart2Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Usart2Rxdma = this.Config<bool>("USART2_RXDMA")
            .Prompt("USART2 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on USART2");
        if (Symbols.Usart2Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Usart2Txdma = this.Config<bool>("USART2_TXDMA")
            .Prompt("USART2 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on USART2");
        if (Symbols.Usart2Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUsartUsart3ConfigurationMenu : Menu
{
    public Config<int> Usart3Rxbufsize { get; private set; } = null!;
    public Config<int> Usart3Txbufsize { get; private set; } = null!;
    public Config<int> Usart3Baud { get; private set; } = null!;
    public Config<int> Usart3Bits { get; private set; } = null!;
    public Config<int> Usart3Parity { get; private set; } = null!;
    public Config<int> Usart32stop { get; private set; } = null!;
    public Config<bool> Usart3Iflowcontrol { get; private set; } = null!;
    public Config<bool> Usart3Oflowcontrol { get; private set; } = null!;
    public Config<bool> Usart3Rxdma { get; private set; } = null!;
    public Config<bool> Usart3Txdma { get; private set; } = null!;

    internal SerialUsartUsart3ConfigurationMenu() : base("USART3 Configuration")
    {
        Usart3Rxbufsize = this.Config<int>("USART3_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(252)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart3Txbufsize = this.Config<int>("USART3_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(252)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart3Baud = this.Config<int>("USART3_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the USART.");

        Usart3Bits = this.Config<int>("USART3_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Usart3Parity = this.Config<int>("USART3_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Usart32stop = this.Config<int>("USART3_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Usart3Iflowcontrol = this.Config<bool>("USART3_IFLOWCONTROL")
            .Prompt("USART3 RTS flow control")
            .Default(false)
            .Help("Enable USART3 RTS flow control");
        if (Symbols.Usart3Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Usart3Oflowcontrol = this.Config<bool>("USART3_OFLOWCONTROL")
            .Prompt("USART3 CTS flow control")
            .Default(false)
            .Help("Enable USART3 CTS flow control");
        if (Symbols.Usart3Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Usart3Rxdma = this.Config<bool>("USART3_RXDMA")
            .Prompt("USART3 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on USART3");
        if (Symbols.Usart3Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Usart3Txdma = this.Config<bool>("USART3_TXDMA")
            .Prompt("USART3 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on USART3");
        if (Symbols.Usart3Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUsartUsart4ConfigurationMenu : Menu
{
    public Config<int> Usart4Rxbufsize { get; private set; } = null!;
    public Config<int> Usart4Txbufsize { get; private set; } = null!;
    public Config<int> Usart4Baud { get; private set; } = null!;
    public Config<int> Usart4Bits { get; private set; } = null!;
    public Config<int> Usart4Parity { get; private set; } = null!;
    public Config<int> Usart42stop { get; private set; } = null!;
    public Config<bool> Usart4Iflowcontrol { get; private set; } = null!;
    public Config<bool> Usart4Oflowcontrol { get; private set; } = null!;
    public Config<bool> Usart4Rxdma { get; private set; } = null!;
    public Config<bool> Usart4Txdma { get; private set; } = null!;

    internal SerialUsartUsart4ConfigurationMenu() : base("USART4 Configuration")
    {
        Usart4Rxbufsize = this.Config<int>("USART4_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(252)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart4Txbufsize = this.Config<int>("USART4_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(252)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart4Baud = this.Config<int>("USART4_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the USART.");

        Usart4Bits = this.Config<int>("USART4_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Usart4Parity = this.Config<int>("USART4_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Usart42stop = this.Config<int>("USART4_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Usart4Iflowcontrol = this.Config<bool>("USART4_IFLOWCONTROL")
            .Prompt("USART4 RTS flow control")
            .Default(false)
            .Help("Enable USART4 RTS flow control");
        if (Symbols.Usart4Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Usart4Oflowcontrol = this.Config<bool>("USART4_OFLOWCONTROL")
            .Prompt("USART4 CTS flow control")
            .Default(false)
            .Help("Enable USART4 CTS flow control");
        if (Symbols.Usart4Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Usart4Rxdma = this.Config<bool>("USART4_RXDMA")
            .Prompt("USART4 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on USART4");
        if (Symbols.Usart4Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Usart4Txdma = this.Config<bool>("USART4_TXDMA")
            .Prompt("USART4 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on USART4");
        if (Symbols.Usart4Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUsartUsart5ConfigurationMenu : Menu
{
    public Config<int> Usart5Rxbufsize { get; private set; } = null!;
    public Config<int> Usart5Txbufsize { get; private set; } = null!;
    public Config<int> Usart5Baud { get; private set; } = null!;
    public Config<int> Usart5Bits { get; private set; } = null!;
    public Config<int> Usart5Parity { get; private set; } = null!;
    public Config<int> Usart52stop { get; private set; } = null!;
    public Config<bool> Usart5Iflowcontrol { get; private set; } = null!;
    public Config<bool> Usart5Oflowcontrol { get; private set; } = null!;
    public Config<bool> Usart5Rxdma { get; private set; } = null!;
    public Config<bool> Usart5Txdma { get; private set; } = null!;

    internal SerialUsartUsart5ConfigurationMenu() : base("USART5 Configuration")
    {
        Usart5Rxbufsize = this.Config<int>("USART5_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(252)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart5Txbufsize = this.Config<int>("USART5_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(252)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart5Baud = this.Config<int>("USART5_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the USART.");

        Usart5Bits = this.Config<int>("USART5_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Usart5Parity = this.Config<int>("USART5_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Usart52stop = this.Config<int>("USART5_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Usart5Iflowcontrol = this.Config<bool>("USART5_IFLOWCONTROL")
            .Prompt("USART5 RTS flow control")
            .Default(false)
            .Help("Enable USART5 RTS flow control");
        if (Symbols.Usart5Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Usart5Oflowcontrol = this.Config<bool>("USART5_OFLOWCONTROL")
            .Prompt("USART5 CTS flow control")
            .Default(false)
            .Help("Enable USART5 CTS flow control");
        if (Symbols.Usart5Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Usart5Rxdma = this.Config<bool>("USART5_RXDMA")
            .Prompt("USART5 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on USART5");
        if (Symbols.Usart5Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Usart5Txdma = this.Config<bool>("USART5_TXDMA")
            .Prompt("USART5 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on USART5");
        if (Symbols.Usart5Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUsartUsart6ConfigurationMenu : Menu
{
    public Config<int> Usart6Rxbufsize { get; private set; } = null!;
    public Config<int> Usart6Txbufsize { get; private set; } = null!;
    public Config<int> Usart6Baud { get; private set; } = null!;
    public Config<int> Usart6Bits { get; private set; } = null!;
    public Config<int> Usart6Parity { get; private set; } = null!;
    public Config<int> Usart62stop { get; private set; } = null!;
    public Config<bool> Usart6Iflowcontrol { get; private set; } = null!;
    public Config<bool> Usart6Oflowcontrol { get; private set; } = null!;
    public Config<bool> Usart6Rxdma { get; private set; } = null!;
    public Config<bool> Usart6Txdma { get; private set; } = null!;

    internal SerialUsartUsart6ConfigurationMenu() : base("USART6 Configuration")
    {
        Usart6Rxbufsize = this.Config<int>("USART6_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(252)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart6Txbufsize = this.Config<int>("USART6_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(252)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart6Baud = this.Config<int>("USART6_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the USART.");

        Usart6Bits = this.Config<int>("USART6_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Usart6Parity = this.Config<int>("USART6_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Usart62stop = this.Config<int>("USART6_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Usart6Iflowcontrol = this.Config<bool>("USART6_IFLOWCONTROL")
            .Prompt("USART6 RTS flow control")
            .Default(false)
            .Help("Enable USART6 RTS flow control");
        if (Symbols.Usart6Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Usart6Oflowcontrol = this.Config<bool>("USART6_OFLOWCONTROL")
            .Prompt("USART6 CTS flow control")
            .Default(false)
            .Help("Enable USART6 CTS flow control");
        if (Symbols.Usart6Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Usart6Rxdma = this.Config<bool>("USART6_RXDMA")
            .Prompt("USART6 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on USART6");
        if (Symbols.Usart6Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Usart6Txdma = this.Config<bool>("USART6_TXDMA")
            .Prompt("USART6 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on USART6");
        if (Symbols.Usart6Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUsartUsart7ConfigurationMenu : Menu
{
    public Config<int> Usart7Rxbufsize { get; private set; } = null!;
    public Config<int> Usart7Txbufsize { get; private set; } = null!;
    public Config<int> Usart7Baud { get; private set; } = null!;
    public Config<int> Usart7Bits { get; private set; } = null!;
    public Config<int> Usart7Parity { get; private set; } = null!;
    public Config<int> Usart72stop { get; private set; } = null!;
    public Config<bool> Usart7Iflowcontrol { get; private set; } = null!;
    public Config<bool> Usart7Oflowcontrol { get; private set; } = null!;
    public Config<bool> Usart7Rxdma { get; private set; } = null!;
    public Config<bool> Usart7Txdma { get; private set; } = null!;

    internal SerialUsartUsart7ConfigurationMenu() : base("USART7 Configuration")
    {
        Usart7Rxbufsize = this.Config<int>("USART7_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(252)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart7Txbufsize = this.Config<int>("USART7_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(252)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart7Baud = this.Config<int>("USART7_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the USART.");

        Usart7Bits = this.Config<int>("USART7_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Usart7Parity = this.Config<int>("USART7_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Usart72stop = this.Config<int>("USART7_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Usart7Iflowcontrol = this.Config<bool>("USART7_IFLOWCONTROL")
            .Prompt("USART7 RTS flow control")
            .Default(false)
            .Help("Enable USART7 RTS flow control");
        if (Symbols.Usart7Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Usart7Oflowcontrol = this.Config<bool>("USART7_OFLOWCONTROL")
            .Prompt("USART7 CTS flow control")
            .Default(false)
            .Help("Enable USART7 CTS flow control");
        if (Symbols.Usart7Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Usart7Rxdma = this.Config<bool>("USART7_RXDMA")
            .Prompt("USART7 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on USART7");
        if (Symbols.Usart7Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Usart7Txdma = this.Config<bool>("USART7_TXDMA")
            .Prompt("USART7 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on USART7");
        if (Symbols.Usart7Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUsartUsart8ConfigurationMenu : Menu
{
    public Config<int> Usart8Rxbufsize { get; private set; } = null!;
    public Config<int> Usart8Txbufsize { get; private set; } = null!;
    public Config<int> Usart8Baud { get; private set; } = null!;
    public Config<int> Usart8Bits { get; private set; } = null!;
    public Config<int> Usart8Parity { get; private set; } = null!;
    public Config<int> Usart82stop { get; private set; } = null!;
    public Config<bool> Usart8Iflowcontrol { get; private set; } = null!;
    public Config<bool> Usart8Oflowcontrol { get; private set; } = null!;
    public Config<bool> Usart8Rxdma { get; private set; } = null!;
    public Config<bool> Usart8Txdma { get; private set; } = null!;

    internal SerialUsartUsart8ConfigurationMenu() : base("USART8 Configuration")
    {
        Usart8Rxbufsize = this.Config<int>("USART8_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(252)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart8Txbufsize = this.Config<int>("USART8_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(252)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart8Baud = this.Config<int>("USART8_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the USART.");

        Usart8Bits = this.Config<int>("USART8_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Usart8Parity = this.Config<int>("USART8_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Usart82stop = this.Config<int>("USART8_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Usart8Iflowcontrol = this.Config<bool>("USART8_IFLOWCONTROL")
            .Prompt("USART8 RTS flow control")
            .Default(false)
            .Help("Enable USART8 RTS flow control");
        if (Symbols.Usart8Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Usart8Oflowcontrol = this.Config<bool>("USART8_OFLOWCONTROL")
            .Prompt("USART8 CTS flow control")
            .Default(false)
            .Help("Enable USART8 CTS flow control");
        if (Symbols.Usart8Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Usart8Rxdma = this.Config<bool>("USART8_RXDMA")
            .Prompt("USART8 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on USART8");
        if (Symbols.Usart8Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Usart8Txdma = this.Config<bool>("USART8_TXDMA")
            .Prompt("USART8 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on USART8");
        if (Symbols.Usart8Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialUsartUsart9ConfigurationMenu : Menu
{
    public Config<int> Usart9Rxbufsize { get; private set; } = null!;
    public Config<int> Usart9Txbufsize { get; private set; } = null!;
    public Config<int> Usart9Baud { get; private set; } = null!;
    public Config<int> Usart9Bits { get; private set; } = null!;
    public Config<int> Usart9Parity { get; private set; } = null!;
    public Config<int> Usart92stop { get; private set; } = null!;
    public Config<bool> Usart9Iflowcontrol { get; private set; } = null!;
    public Config<bool> Usart9Oflowcontrol { get; private set; } = null!;
    public Config<bool> Usart9Rxdma { get; private set; } = null!;
    public Config<bool> Usart9Txdma { get; private set; } = null!;

    internal SerialUsartUsart9ConfigurationMenu() : base("USART9 Configuration")
    {
        Usart9Rxbufsize = this.Config<int>("USART9_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(252)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart9Txbufsize = this.Config<int>("USART9_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(252)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.\n\nNote that on architectures that are unable to load 16-bit\nvalues atomically without eg. disabling interrupts, the size\nof the buffer is stored in uint8_t variable.");

        Usart9Baud = this.Config<int>("USART9_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the USART.");

        Usart9Bits = this.Config<int>("USART9_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Usart9Parity = this.Config<int>("USART9_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Usart92stop = this.Config<int>("USART9_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        Usart9Iflowcontrol = this.Config<bool>("USART9_IFLOWCONTROL")
            .Prompt("USART9 RTS flow control")
            .Default(false)
            .Help("Enable USART9 RTS flow control");
        if (Symbols.Usart9Iflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        Usart9Oflowcontrol = this.Config<bool>("USART9_OFLOWCONTROL")
            .Prompt("USART9 CTS flow control")
            .Default(false)
            .Help("Enable USART9 CTS flow control");
        if (Symbols.Usart9Oflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        Usart9Rxdma = this.Config<bool>("USART9_RXDMA")
            .Prompt("USART9 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on USART9");
        if (Symbols.Usart9Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Usart9Txdma = this.Config<bool>("USART9_TXDMA")
            .Prompt("USART9 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on USART9");
        if (Symbols.Usart9Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}
