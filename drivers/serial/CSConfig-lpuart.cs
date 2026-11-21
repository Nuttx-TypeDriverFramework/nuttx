using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial;

internal sealed class SerialLpuartMenu : Menu
{
    public Config<bool> LpuartSerialdriver { get; private set; } = null!;
    public Config<bool> Lpuart0Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart1Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart2Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart3Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart4Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart5Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart6Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart7Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart8Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart9Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart10Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart11Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart12Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart13Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart14Serialdriver { get; private set; } = null!;
    public Config<bool> Lpuart15Serialdriver { get; private set; } = null!;
    public SerialLpuartLpuart0ConfigurationMenu Lpuart0Configuration { get; private set; } = null!;
    public SerialLpuartLpuart1ConfigurationMenu Lpuart1Configuration { get; private set; } = null!;
    public SerialLpuartLpuart2ConfigurationMenu Lpuart2Configuration { get; private set; } = null!;
    public SerialLpuartLpuart3ConfigurationMenu Lpuart3Configuration { get; private set; } = null!;
    public SerialLpuartLpuart4ConfigurationMenu Lpuart4Configuration { get; private set; } = null!;
    public SerialLpuartLpuart5ConfigurationMenu Lpuart5Configuration { get; private set; } = null!;
    public SerialLpuartLpuart6ConfigurationMenu Lpuart6Configuration { get; private set; } = null!;
    public SerialLpuartLpuart7ConfigurationMenu Lpuart7Configuration { get; private set; } = null!;
    public SerialLpuartLpuart8ConfigurationMenu Lpuart8Configuration { get; private set; } = null!;
    public SerialLpuartLpuart9ConfigurationMenu Lpuart9Configuration { get; private set; } = null!;
    public SerialLpuartLpuart10ConfigurationMenu Lpuart10Configuration { get; private set; } = null!;
    public SerialLpuartLpuart11ConfigurationMenu Lpuart11Configuration { get; private set; } = null!;
    public SerialLpuartLpuart12ConfigurationMenu Lpuart12Configuration { get; private set; } = null!;
    public SerialLpuartLpuart13ConfigurationMenu Lpuart13Configuration { get; private set; } = null!;
    public SerialLpuartLpuart14ConfigurationMenu Lpuart14Configuration { get; private set; } = null!;
    public SerialLpuartLpuart15ConfigurationMenu Lpuart15Configuration { get; private set; } = null!;

    internal SerialLpuartMenu()
    {
        LpuartSerialdriver = this.Config<bool>("LPUART_SERIALDRIVER")
            .Default(false);
        if (Symbols.LpuartSerialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart0Serialdriver = this.Config<bool>("LPUART0_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart0Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart1Serialdriver = this.Config<bool>("LPUART1_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart1Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart2Serialdriver = this.Config<bool>("LPUART2_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart2Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart3Serialdriver = this.Config<bool>("LPUART3_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart3Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart4Serialdriver = this.Config<bool>("LPUART4_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart4Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart5Serialdriver = this.Config<bool>("LPUART5_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart5Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart6Serialdriver = this.Config<bool>("LPUART6_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart6Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart7Serialdriver = this.Config<bool>("LPUART7_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart7Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart8Serialdriver = this.Config<bool>("LPUART8_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart8Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart9Serialdriver = this.Config<bool>("LPUART9_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart9Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart10Serialdriver = this.Config<bool>("LPUART10_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart10Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart11Serialdriver = this.Config<bool>("LPUART11_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart11Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart12Serialdriver = this.Config<bool>("LPUART12_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart12Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart13Serialdriver = this.Config<bool>("LPUART13_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart13Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart14Serialdriver = this.Config<bool>("LPUART14_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart14Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Lpuart15Serialdriver = this.Config<bool>("LPUART15_SERIALDRIVER")
            .Default(false);
        if (Symbols.Lpuart15Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        if (Lpuart0Serialdriver.Value)
        {
            Lpuart0Configuration = this.Add(new SerialLpuartLpuart0ConfigurationMenu());
        }

        if (Lpuart1Serialdriver.Value)
        {
            Lpuart1Configuration = this.Add(new SerialLpuartLpuart1ConfigurationMenu());
        }

        if (Lpuart2Serialdriver.Value)
        {
            Lpuart2Configuration = this.Add(new SerialLpuartLpuart2ConfigurationMenu());
        }

        if (Lpuart3Serialdriver.Value)
        {
            Lpuart3Configuration = this.Add(new SerialLpuartLpuart3ConfigurationMenu());
        }

        if (Lpuart4Serialdriver.Value)
        {
            Lpuart4Configuration = this.Add(new SerialLpuartLpuart4ConfigurationMenu());
        }

        if (Lpuart5Serialdriver.Value)
        {
            Lpuart5Configuration = this.Add(new SerialLpuartLpuart5ConfigurationMenu());
        }

        if (Lpuart6Serialdriver.Value)
        {
            Lpuart6Configuration = this.Add(new SerialLpuartLpuart6ConfigurationMenu());
        }

        if (Lpuart7Serialdriver.Value)
        {
            Lpuart7Configuration = this.Add(new SerialLpuartLpuart7ConfigurationMenu());
        }

        if (Lpuart8Serialdriver.Value)
        {
            Lpuart8Configuration = this.Add(new SerialLpuartLpuart8ConfigurationMenu());
        }

        if (Lpuart9Serialdriver.Value)
        {
            Lpuart9Configuration = this.Add(new SerialLpuartLpuart9ConfigurationMenu());
        }

        if (Lpuart10Serialdriver.Value)
        {
            Lpuart10Configuration = this.Add(new SerialLpuartLpuart10ConfigurationMenu());
        }

        if (Lpuart11Serialdriver.Value)
        {
            Lpuart11Configuration = this.Add(new SerialLpuartLpuart11ConfigurationMenu());
        }

        if (Lpuart12Serialdriver.Value)
        {
            Lpuart12Configuration = this.Add(new SerialLpuartLpuart12ConfigurationMenu());
        }

        if (Lpuart13Serialdriver.Value)
        {
            Lpuart13Configuration = this.Add(new SerialLpuartLpuart13ConfigurationMenu());
        }

        if (Lpuart14Serialdriver.Value)
        {
            Lpuart14Configuration = this.Add(new SerialLpuartLpuart14ConfigurationMenu());
        }

        if (Lpuart15Serialdriver.Value)
        {
            Lpuart15Configuration = this.Add(new SerialLpuartLpuart15ConfigurationMenu());
        }
    }
}

internal sealed class SerialLpuartLpuart0ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart0Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart0Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart0Baud { get; private set; } = null!;
    public Config<int> Lpuart0Bits { get; private set; } = null!;
    public Config<int> Lpuart0Parity { get; private set; } = null!;
    public Config<int> Lpuart02stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart0Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart0Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart0Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart0Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart0ConfigurationMenu() : base("LPUART0 Configuration")
    {
        Lpuart0Rxbufsize = this.Config<int>("LPUART0_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart0Txbufsize = this.Config<int>("LPUART0_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart0Baud = this.Config<int>("LPUART0_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart0Bits = this.Config<int>("LPUART0_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart0Parity = this.Config<int>("LPUART0_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart02stop = this.Config<int>("LPUART0_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART0_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART0_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART0_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart0Invertiflowcontrol = this.Config<bool>("LPUART0_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart0Oflowcontrol = this.Config<bool>("LPUART0_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart0Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart0Rxdma = this.Config<bool>("LPUART0_RXDMA")
            .Prompt("LPUART0 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART0");
        if (Symbols.Lpuart0Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart0Txdma = this.Config<bool>("LPUART0_TXDMA")
            .Prompt("LPUART0 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART0");
        if (Symbols.Lpuart0Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart1ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart1Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart1Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart1Baud { get; private set; } = null!;
    public Config<int> Lpuart1Bits { get; private set; } = null!;
    public Config<int> Lpuart1Parity { get; private set; } = null!;
    public Config<int> Lpuart12stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart1Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart1Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart1Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart1Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart1ConfigurationMenu() : base("LPUART1 Configuration")
    {
        Lpuart1Rxbufsize = this.Config<int>("LPUART1_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart1Txbufsize = this.Config<int>("LPUART1_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart1Baud = this.Config<int>("LPUART1_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart1Bits = this.Config<int>("LPUART1_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart1Parity = this.Config<int>("LPUART1_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart12stop = this.Config<int>("LPUART1_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART1_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART1_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART1_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart1Invertiflowcontrol = this.Config<bool>("LPUART1_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart1Oflowcontrol = this.Config<bool>("LPUART1_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart1Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart1Rxdma = this.Config<bool>("LPUART1_RXDMA")
            .Prompt("LPUART1 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART1");
        if (Symbols.Lpuart1Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart1Txdma = this.Config<bool>("LPUART1_TXDMA")
            .Prompt("LPUART1 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART1");
        if (Symbols.Lpuart1Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart2ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart2Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart2Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart2Baud { get; private set; } = null!;
    public Config<int> Lpuart2Bits { get; private set; } = null!;
    public Config<int> Lpuart2Parity { get; private set; } = null!;
    public Config<int> Lpuart22stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart2Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart2Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart2Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart2Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart2ConfigurationMenu() : base("LPUART2 Configuration")
    {
        Lpuart2Rxbufsize = this.Config<int>("LPUART2_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart2Txbufsize = this.Config<int>("LPUART2_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart2Baud = this.Config<int>("LPUART2_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart2Bits = this.Config<int>("LPUART2_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart2Parity = this.Config<int>("LPUART2_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart22stop = this.Config<int>("LPUART2_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART2_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART2_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART2_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart2Invertiflowcontrol = this.Config<bool>("LPUART2_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart2Oflowcontrol = this.Config<bool>("LPUART2_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart2Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart2Rxdma = this.Config<bool>("LPUART2_RXDMA")
            .Prompt("LPUART2 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART2");
        if (Symbols.Lpuart2Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart2Txdma = this.Config<bool>("LPUART2_TXDMA")
            .Prompt("LPUART2 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART2");
        if (Symbols.Lpuart2Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart3ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart3Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart3Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart3Baud { get; private set; } = null!;
    public Config<int> Lpuart3Bits { get; private set; } = null!;
    public Config<int> Lpuart3Parity { get; private set; } = null!;
    public Config<int> Lpuart32stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart3Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart3Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart3Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart3Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart3ConfigurationMenu() : base("LPUART3 Configuration")
    {
        Lpuart3Rxbufsize = this.Config<int>("LPUART3_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart3Txbufsize = this.Config<int>("LPUART3_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart3Baud = this.Config<int>("LPUART3_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart3Bits = this.Config<int>("LPUART3_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart3Parity = this.Config<int>("LPUART3_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart32stop = this.Config<int>("LPUART3_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART3_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART3_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART3_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart3Invertiflowcontrol = this.Config<bool>("LPUART3_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart3Oflowcontrol = this.Config<bool>("LPUART3_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart3Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart3Rxdma = this.Config<bool>("LPUART3_RXDMA")
            .Prompt("LPUART3 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART3");
        if (Symbols.Lpuart3Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart3Txdma = this.Config<bool>("LPUART3_TXDMA")
            .Prompt("LPUART3 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART3");
        if (Symbols.Lpuart3Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart4ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart4Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart4Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart4Baud { get; private set; } = null!;
    public Config<int> Lpuart4Bits { get; private set; } = null!;
    public Config<int> Lpuart4Parity { get; private set; } = null!;
    public Config<int> Lpuart42stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart4Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart4Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart4Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart4Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart4ConfigurationMenu() : base("LPUART4 Configuration")
    {
        Lpuart4Rxbufsize = this.Config<int>("LPUART4_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart4Txbufsize = this.Config<int>("LPUART4_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart4Baud = this.Config<int>("LPUART4_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart4Bits = this.Config<int>("LPUART4_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart4Parity = this.Config<int>("LPUART4_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart42stop = this.Config<int>("LPUART4_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART4_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART4_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART4_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart4Invertiflowcontrol = this.Config<bool>("LPUART4_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart4Oflowcontrol = this.Config<bool>("LPUART4_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart4Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart4Rxdma = this.Config<bool>("LPUART4_RXDMA")
            .Prompt("LPUART4 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART4");
        if (Symbols.Lpuart4Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart4Txdma = this.Config<bool>("LPUART4_TXDMA")
            .Prompt("LPUART4 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART4");
        if (Symbols.Lpuart4Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart5ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart5Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart5Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart5Baud { get; private set; } = null!;
    public Config<int> Lpuart5Bits { get; private set; } = null!;
    public Config<int> Lpuart5Parity { get; private set; } = null!;
    public Config<int> Lpuart52stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart5Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart5Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart5Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart5Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart5ConfigurationMenu() : base("LPUART5 Configuration")
    {
        Lpuart5Rxbufsize = this.Config<int>("LPUART5_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart5Txbufsize = this.Config<int>("LPUART5_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart5Baud = this.Config<int>("LPUART5_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart5Bits = this.Config<int>("LPUART5_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart5Parity = this.Config<int>("LPUART5_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart52stop = this.Config<int>("LPUART5_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART5_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART5_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART5_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart5Invertiflowcontrol = this.Config<bool>("LPUART5_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart5Oflowcontrol = this.Config<bool>("LPUART5_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart5Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart5Rxdma = this.Config<bool>("LPUART5_RXDMA")
            .Prompt("LPUART5 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART5");
        if (Symbols.Lpuart5Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart5Txdma = this.Config<bool>("LPUART5_TXDMA")
            .Prompt("LPUART5 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART5");
        if (Symbols.Lpuart5Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart6ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart6Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart6Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart6Baud { get; private set; } = null!;
    public Config<int> Lpuart6Bits { get; private set; } = null!;
    public Config<int> Lpuart6Parity { get; private set; } = null!;
    public Config<int> Lpuart62stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart6Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart6Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart6Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart6Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart6ConfigurationMenu() : base("LPUART6 Configuration")
    {
        Lpuart6Rxbufsize = this.Config<int>("LPUART6_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart6Txbufsize = this.Config<int>("LPUART6_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart6Baud = this.Config<int>("LPUART6_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart6Bits = this.Config<int>("LPUART6_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart6Parity = this.Config<int>("LPUART6_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart62stop = this.Config<int>("LPUART6_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART6_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART6_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART6_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart6Invertiflowcontrol = this.Config<bool>("LPUART6_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart6Oflowcontrol = this.Config<bool>("LPUART6_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart6Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart6Rxdma = this.Config<bool>("LPUART6_RXDMA")
            .Prompt("LPUART6 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART6");
        if (Symbols.Lpuart6Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart6Txdma = this.Config<bool>("LPUART6_TXDMA")
            .Prompt("LPUART6 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART6");
        if (Symbols.Lpuart6Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart7ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart7Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart7Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart7Baud { get; private set; } = null!;
    public Config<int> Lpuart7Bits { get; private set; } = null!;
    public Config<int> Lpuart7Parity { get; private set; } = null!;
    public Config<int> Lpuart72stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart7Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart7Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart7Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart7Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart7ConfigurationMenu() : base("LPUART7 Configuration")
    {
        Lpuart7Rxbufsize = this.Config<int>("LPUART7_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart7Txbufsize = this.Config<int>("LPUART7_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart7Baud = this.Config<int>("LPUART7_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart7Bits = this.Config<int>("LPUART7_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart7Parity = this.Config<int>("LPUART7_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart72stop = this.Config<int>("LPUART7_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART7_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART7_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART7_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart7Invertiflowcontrol = this.Config<bool>("LPUART7_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart7Oflowcontrol = this.Config<bool>("LPUART7_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart7Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart7Rxdma = this.Config<bool>("LPUART7_RXDMA")
            .Prompt("LPUART7 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART7");
        if (Symbols.Lpuart7Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart7Txdma = this.Config<bool>("LPUART7_TXDMA")
            .Prompt("LPUART7 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART7");
        if (Symbols.Lpuart7Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart8ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart8Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart8Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart8Baud { get; private set; } = null!;
    public Config<int> Lpuart8Bits { get; private set; } = null!;
    public Config<int> Lpuart8Parity { get; private set; } = null!;
    public Config<int> Lpuart82stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart8Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart8Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart8Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart8Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart8ConfigurationMenu() : base("LPUART8 Configuration")
    {
        Lpuart8Rxbufsize = this.Config<int>("LPUART8_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart8Txbufsize = this.Config<int>("LPUART8_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart8Baud = this.Config<int>("LPUART8_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart8Bits = this.Config<int>("LPUART8_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart8Parity = this.Config<int>("LPUART8_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart82stop = this.Config<int>("LPUART8_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART8_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART8_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART8_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart8Invertiflowcontrol = this.Config<bool>("LPUART8_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart8Oflowcontrol = this.Config<bool>("LPUART8_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart8Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart8Rxdma = this.Config<bool>("LPUART8_RXDMA")
            .Prompt("LPUART8 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART8");
        if (Symbols.Lpuart8Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart8Txdma = this.Config<bool>("LPUART8_TXDMA")
            .Prompt("LPUART8 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART8");
        if (Symbols.Lpuart8Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart9ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart9Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart9Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart9Baud { get; private set; } = null!;
    public Config<int> Lpuart9Bits { get; private set; } = null!;
    public Config<int> Lpuart9Parity { get; private set; } = null!;
    public Config<int> Lpuart92stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart9Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart9Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart9Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart9Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart9ConfigurationMenu() : base("LPUART9 Configuration")
    {
        Lpuart9Rxbufsize = this.Config<int>("LPUART9_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart9Txbufsize = this.Config<int>("LPUART9_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart9Baud = this.Config<int>("LPUART9_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart9Bits = this.Config<int>("LPUART9_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart9Parity = this.Config<int>("LPUART9_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart92stop = this.Config<int>("LPUART9_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART9_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART9_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART9_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart9Invertiflowcontrol = this.Config<bool>("LPUART9_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart9Oflowcontrol = this.Config<bool>("LPUART9_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart9Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart9Rxdma = this.Config<bool>("LPUART9_RXDMA")
            .Prompt("LPUART9 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART9");
        if (Symbols.Lpuart9Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart9Txdma = this.Config<bool>("LPUART9_TXDMA")
            .Prompt("LPUART9 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART9");
        if (Symbols.Lpuart9Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart10ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart10Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart10Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart10Baud { get; private set; } = null!;
    public Config<int> Lpuart10Bits { get; private set; } = null!;
    public Config<int> Lpuart10Parity { get; private set; } = null!;
    public Config<int> Lpuart102stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart10Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart10Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart10Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart10Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart10ConfigurationMenu() : base("LPUART10 Configuration")
    {
        Lpuart10Rxbufsize = this.Config<int>("LPUART10_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart10Txbufsize = this.Config<int>("LPUART10_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart10Baud = this.Config<int>("LPUART10_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart10Bits = this.Config<int>("LPUART10_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart10Parity = this.Config<int>("LPUART10_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart102stop = this.Config<int>("LPUART10_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART10_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART10_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART10_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart10Invertiflowcontrol = this.Config<bool>("LPUART10_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart10Oflowcontrol = this.Config<bool>("LPUART10_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart10Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart10Rxdma = this.Config<bool>("LPUART10_RXDMA")
            .Prompt("LPUART10 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART10");
        if (Symbols.Lpuart10Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart10Txdma = this.Config<bool>("LPUART10_TXDMA")
            .Prompt("LPUART10 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART10");
        if (Symbols.Lpuart10Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart11ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart11Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart11Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart11Baud { get; private set; } = null!;
    public Config<int> Lpuart11Bits { get; private set; } = null!;
    public Config<int> Lpuart11Parity { get; private set; } = null!;
    public Config<int> Lpuart112stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart11Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart11Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart11Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart11Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart11ConfigurationMenu() : base("LPUART11 Configuration")
    {
        Lpuart11Rxbufsize = this.Config<int>("LPUART11_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart11Txbufsize = this.Config<int>("LPUART11_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart11Baud = this.Config<int>("LPUART11_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart11Bits = this.Config<int>("LPUART11_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart11Parity = this.Config<int>("LPUART11_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart112stop = this.Config<int>("LPUART11_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART11_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART11_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART11_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart11Invertiflowcontrol = this.Config<bool>("LPUART11_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart11Oflowcontrol = this.Config<bool>("LPUART11_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart11Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart11Rxdma = this.Config<bool>("LPUART11_RXDMA")
            .Prompt("LPUART11 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART11");
        if (Symbols.Lpuart11Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart11Txdma = this.Config<bool>("LPUART11_TXDMA")
            .Prompt("LPUART11 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART11");
        if (Symbols.Lpuart11Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart12ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart12Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart12Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart12Baud { get; private set; } = null!;
    public Config<int> Lpuart12Bits { get; private set; } = null!;
    public Config<int> Lpuart12Parity { get; private set; } = null!;
    public Config<int> Lpuart122stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart12Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart12Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart12Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart12Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart12ConfigurationMenu() : base("LPUART12 Configuration")
    {
        Lpuart12Rxbufsize = this.Config<int>("LPUART12_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart12Txbufsize = this.Config<int>("LPUART12_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart12Baud = this.Config<int>("LPUART12_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart12Bits = this.Config<int>("LPUART12_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart12Parity = this.Config<int>("LPUART12_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart122stop = this.Config<int>("LPUART12_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART12_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART12_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART12_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart12Invertiflowcontrol = this.Config<bool>("LPUART12_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart12Oflowcontrol = this.Config<bool>("LPUART12_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart12Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart12Rxdma = this.Config<bool>("LPUART12_RXDMA")
            .Prompt("LPUART12 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART12");
        if (Symbols.Lpuart12Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart12Txdma = this.Config<bool>("LPUART12_TXDMA")
            .Prompt("LPUART12 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART12");
        if (Symbols.Lpuart12Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart13ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart13Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart13Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart13Baud { get; private set; } = null!;
    public Config<int> Lpuart13Bits { get; private set; } = null!;
    public Config<int> Lpuart13Parity { get; private set; } = null!;
    public Config<int> Lpuart132stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart13Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart13Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart13Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart13Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart13ConfigurationMenu() : base("LPUART13 Configuration")
    {
        Lpuart13Rxbufsize = this.Config<int>("LPUART13_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart13Txbufsize = this.Config<int>("LPUART13_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart13Baud = this.Config<int>("LPUART13_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart13Bits = this.Config<int>("LPUART13_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart13Parity = this.Config<int>("LPUART13_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart132stop = this.Config<int>("LPUART13_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART13_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART13_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART13_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart13Invertiflowcontrol = this.Config<bool>("LPUART13_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart13Oflowcontrol = this.Config<bool>("LPUART13_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart13Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart13Rxdma = this.Config<bool>("LPUART13_RXDMA")
            .Prompt("LPUART13 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART13");
        if (Symbols.Lpuart13Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart13Txdma = this.Config<bool>("LPUART13_TXDMA")
            .Prompt("LPUART13 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART13");
        if (Symbols.Lpuart13Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart14ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart14Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart14Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart14Baud { get; private set; } = null!;
    public Config<int> Lpuart14Bits { get; private set; } = null!;
    public Config<int> Lpuart14Parity { get; private set; } = null!;
    public Config<int> Lpuart142stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart14Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart14Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart14Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart14Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart14ConfigurationMenu() : base("LPUART14 Configuration")
    {
        Lpuart14Rxbufsize = this.Config<int>("LPUART14_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart14Txbufsize = this.Config<int>("LPUART14_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart14Baud = this.Config<int>("LPUART14_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart14Bits = this.Config<int>("LPUART14_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart14Parity = this.Config<int>("LPUART14_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart142stop = this.Config<int>("LPUART14_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART14_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART14_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART14_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart14Invertiflowcontrol = this.Config<bool>("LPUART14_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart14Oflowcontrol = this.Config<bool>("LPUART14_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart14Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart14Rxdma = this.Config<bool>("LPUART14_RXDMA")
            .Prompt("LPUART14 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART14");
        if (Symbols.Lpuart14Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart14Txdma = this.Config<bool>("LPUART14_TXDMA")
            .Prompt("LPUART14 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART14");
        if (Symbols.Lpuart14Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}

internal sealed class SerialLpuartLpuart15ConfigurationMenu : Menu
{
    public enum IflowControl { Noiflowcontrol, Rs485rtscontrol, Iflowcontrol }
    public Config<int> Lpuart15Rxbufsize { get; private set; } = null!;
    public Config<int> Lpuart15Txbufsize { get; private set; } = null!;
    public Config<int> Lpuart15Baud { get; private set; } = null!;
    public Config<int> Lpuart15Bits { get; private set; } = null!;
    public Config<int> Lpuart15Parity { get; private set; } = null!;
    public Config<int> Lpuart152stop { get; private set; } = null!;
    public Choice<IflowControl> SelectedIflowControl { get; private set; } = null!;
    public Config<bool> Lpuart15Invertiflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart15Oflowcontrol { get; private set; } = null!;
    public Config<bool> Lpuart15Rxdma { get; private set; } = null!;
    public Config<bool> Lpuart15Txdma { get; private set; } = null!;

    internal SerialLpuartLpuart15ConfigurationMenu() : base("LPUART15 Configuration")
    {
        Lpuart15Rxbufsize = this.Config<int>("LPUART15_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Lpuart15Txbufsize = this.Config<int>("LPUART15_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Lpuart15Baud = this.Config<int>("LPUART15_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the LPUART.");

        Lpuart15Bits = this.Config<int>("LPUART15_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Lpuart15Parity = this.Config<int>("LPUART15_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Lpuart152stop = this.Config<int>("LPUART15_2STOP")
            .Prompt("Uses 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        SelectedIflowControl = this.Choice<IflowControl>(choice =>
        {
            choice.Prompt("IFLOW Control");
            choice.Default(IflowControl.Noiflowcontrol);

            choice.Option(IflowControl.Noiflowcontrol, "LPUART15_NOIFLOWCONTROL", "No IFLOW control")
                .Help("No IFLOW control");

            choice.Option(IflowControl.Rs485rtscontrol, "LPUART15_RS485RTSCONTROL", "RTS for RS485 Direction")
                .Help("Use RTS pin for RS485 direction switching");
            if (choice.Is(IflowControl.Rs485rtscontrol))
            {
                Symbols.SerialRs485control.Value = true;
            }

            choice.Option(IflowControl.Iflowcontrol, "LPUART15_IFLOWCONTROL", "RTS for IFLOW control")
                .Help("Enable RTS flow control");
            if (choice.Is(IflowControl.Iflowcontrol))
            {
                Symbols.SerialIflowcontrol.Value = true;
            }
        });

        if (SelectedIflowControl.Is(IflowControl.Rs485rtscontrol) || SelectedIflowControl.Is(IflowControl.Iflowcontrol))
        {
            Lpuart15Invertiflowcontrol = this.Config<bool>("LPUART15_INVERTIFLOWCONTROL")
                .Prompt("Invert sense of RTS bit")
                .Default(false)
                .Help("Make RTS bit active high rather than active low");
        }

        if (!SelectedIflowControl.Is(IflowControl.Rs485rtscontrol))
        {
            Lpuart15Oflowcontrol = this.Config<bool>("LPUART15_OFLOWCONTROL")
                .Prompt("CTS OFLOW control")
                .Default(false)
                .Help("Enable CTS flow control");
            if (Symbols.Lpuart15Oflowcontrol.Value)
            {
                Symbols.SerialOflowcontrol.Value = true;
            }
        }

        Lpuart15Rxdma = this.Config<bool>("LPUART15_RXDMA")
            .Prompt("LPUART15 Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on LPUART15");
        if (Symbols.Lpuart15Rxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }

        Lpuart15Txdma = this.Config<bool>("LPUART15_TXDMA")
            .Prompt("LPUART15 Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on LPUART15");
        if (Symbols.Lpuart15Txdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }
    }
}
