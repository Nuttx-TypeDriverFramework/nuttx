using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial;

internal sealed class SerialSciMenu : Menu
{
    public Config<bool> Sci0Serialdriver { get; private set; } = null!;
    public Config<bool> Sci1Serialdriver { get; private set; } = null!;
    public Config<bool> Sci2Serialdriver { get; private set; } = null!;
    public Config<bool> Sci3Serialdriver { get; private set; } = null!;
    public Config<bool> Sci4Serialdriver { get; private set; } = null!;
    public Config<bool> Sci5Serialdriver { get; private set; } = null!;
    public Config<bool> Sci6Serialdriver { get; private set; } = null!;
    public Config<bool> Sci7Serialdriver { get; private set; } = null!;
    public Config<bool> Sci8Serialdriver { get; private set; } = null!;
    public Config<bool> Sci9Serialdriver { get; private set; } = null!;
    public Config<bool> Sci10Serialdriver { get; private set; } = null!;
    public Config<bool> Sci11Serialdriver { get; private set; } = null!;
    public Config<bool> Sci12Serialdriver { get; private set; } = null!;
    public SerialSciSci0ConfigurationMenu Sci0Configuration { get; private set; } = null!;
    public SerialSciSci1ConfigurationMenu Sci1Configuration { get; private set; } = null!;
    public SerialSciSci2ConfigurationMenu Sci2Configuration { get; private set; } = null!;
    public SerialSciSci3ConfigurationMenu Sci3Configuration { get; private set; } = null!;
    public SerialSciSci4ConfigurationMenu Sci4Configuration { get; private set; } = null!;
    public SerialSciSci5ConfigurationMenu Sci5Configuration { get; private set; } = null!;
    public SerialSciSci6ConfigurationMenu Sci6Configuration { get; private set; } = null!;
    public SerialSciSci7ConfigurationMenu Sci7Configuration { get; private set; } = null!;
    public SerialSciSci8ConfigurationMenu Sci8Configuration { get; private set; } = null!;
    public SerialSciSci9ConfigurationMenu Sci9Configuration { get; private set; } = null!;
    public SerialSciSci10ConfigurationMenu Sci10Configuration { get; private set; } = null!;
    public SerialSciSci11ConfigurationMenu Sci11Configuration { get; private set; } = null!;
    public SerialSciSci12ConfigurationMenu Sci12Configuration { get; private set; } = null!;

    internal SerialSciMenu()
    {
        Sci0Serialdriver = this.Config<bool>("SCI0_SERIALDRIVER")
            .Default(false);
        if (Symbols.Sci0Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Sci1Serialdriver = this.Config<bool>("SCI1_SERIALDRIVER")
            .Default(false);
        if (Symbols.Sci1Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Sci2Serialdriver = this.Config<bool>("SCI2_SERIALDRIVER")
            .Default(false);
        if (Symbols.Sci2Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Sci3Serialdriver = this.Config<bool>("SCI3_SERIALDRIVER")
            .Default(false);
        if (Symbols.Sci3Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Sci4Serialdriver = this.Config<bool>("SCI4_SERIALDRIVER")
            .Default(false);
        if (Symbols.Sci4Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Sci5Serialdriver = this.Config<bool>("SCI5_SERIALDRIVER")
            .Default(false);
        if (Symbols.Sci5Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Sci6Serialdriver = this.Config<bool>("SCI6_SERIALDRIVER")
            .Default(false);
        if (Symbols.Sci6Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Sci7Serialdriver = this.Config<bool>("SCI7_SERIALDRIVER")
            .Default(false);
        if (Symbols.Sci7Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Sci8Serialdriver = this.Config<bool>("SCI8_SERIALDRIVER")
            .Default(false);
        if (Symbols.Sci8Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Sci9Serialdriver = this.Config<bool>("SCI9_SERIALDRIVER")
            .Default(false);
        if (Symbols.Sci9Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Sci10Serialdriver = this.Config<bool>("SCI10_SERIALDRIVER")
            .Default(false);
        if (Symbols.Sci10Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Sci11Serialdriver = this.Config<bool>("SCI11_SERIALDRIVER")
            .Default(false);
        if (Symbols.Sci11Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Sci12Serialdriver = this.Config<bool>("SCI12_SERIALDRIVER")
            .Default(false);
        if (Symbols.Sci12Serialdriver.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        if (Sci0Serialdriver.Value)
        {
            Sci0Configuration = this.Add(new SerialSciSci0ConfigurationMenu());
        }

        if (Sci1Serialdriver.Value)
        {
            Sci1Configuration = this.Add(new SerialSciSci1ConfigurationMenu());
        }

        if (Sci2Serialdriver.Value)
        {
            Sci2Configuration = this.Add(new SerialSciSci2ConfigurationMenu());
        }

        if (Sci3Serialdriver.Value)
        {
            Sci3Configuration = this.Add(new SerialSciSci3ConfigurationMenu());
        }

        if (Sci4Serialdriver.Value)
        {
            Sci4Configuration = this.Add(new SerialSciSci4ConfigurationMenu());
        }

        if (Sci5Serialdriver.Value)
        {
            Sci5Configuration = this.Add(new SerialSciSci5ConfigurationMenu());
        }

        if (Sci6Serialdriver.Value)
        {
            Sci6Configuration = this.Add(new SerialSciSci6ConfigurationMenu());
        }

        if (Sci7Serialdriver.Value)
        {
            Sci7Configuration = this.Add(new SerialSciSci7ConfigurationMenu());
        }

        if (Sci8Serialdriver.Value)
        {
            Sci8Configuration = this.Add(new SerialSciSci8ConfigurationMenu());
        }

        if (Sci9Serialdriver.Value)
        {
            Sci9Configuration = this.Add(new SerialSciSci9ConfigurationMenu());
        }

        if (Sci10Serialdriver.Value)
        {
            Sci10Configuration = this.Add(new SerialSciSci10ConfigurationMenu());
        }

        if (Sci11Serialdriver.Value)
        {
            Sci11Configuration = this.Add(new SerialSciSci11ConfigurationMenu());
        }

        if (Sci12Serialdriver.Value)
        {
            Sci12Configuration = this.Add(new SerialSciSci12ConfigurationMenu());
        }
    }
}

internal sealed class SerialSciSci0ConfigurationMenu : Menu
{
    public Config<int> Sci0Rxbufsize { get; private set; } = null!;
    public Config<int> Sci0Txbufsize { get; private set; } = null!;
    public Config<int> Sci0Baud { get; private set; } = null!;
    public Config<int> Sci0Bits { get; private set; } = null!;
    public Config<int> Sci0Parity { get; private set; } = null!;
    public Config<int> Sci02stop { get; private set; } = null!;

    internal SerialSciSci0ConfigurationMenu() : base("SCI0 Configuration")
    {
        Sci0Rxbufsize = this.Config<int>("SCI0_RXBUFSIZE")
            .Prompt("SCI0 receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sci0Txbufsize = this.Config<int>("SCI0_TXBUFSIZE")
            .Prompt("SCI0 transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Sci0Baud = this.Config<int>("SCI0_BAUD")
            .Prompt("SCI0 BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the SCI.");

        Sci0Bits = this.Config<int>("SCI0_BITS")
            .Prompt("SCI0 character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Sci0Parity = this.Config<int>("SCI0_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Sci02stop = this.Config<int>("SCI0_2STOP")
            .Prompt("SCI0 use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class SerialSciSci1ConfigurationMenu : Menu
{
    public Config<int> Sci1Rxbufsize { get; private set; } = null!;
    public Config<int> Sci1Txbufsize { get; private set; } = null!;
    public Config<int> Sci1Baud { get; private set; } = null!;
    public Config<int> Sci1Bits { get; private set; } = null!;
    public Config<int> Sci1Parity { get; private set; } = null!;
    public Config<int> Sci12stop { get; private set; } = null!;

    internal SerialSciSci1ConfigurationMenu() : base("SCI1 Configuration")
    {
        Sci1Rxbufsize = this.Config<int>("SCI1_RXBUFSIZE")
            .Prompt("SCI1 receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sci1Txbufsize = this.Config<int>("SCI1_TXBUFSIZE")
            .Prompt("SCI1 transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Sci1Baud = this.Config<int>("SCI1_BAUD")
            .Prompt("SCI1 BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the SCI.");

        Sci1Bits = this.Config<int>("SCI1_BITS")
            .Prompt("SCI1 character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Sci1Parity = this.Config<int>("SCI1_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Sci12stop = this.Config<int>("SCI1_2STOP")
            .Prompt("SCI1 use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class SerialSciSci2ConfigurationMenu : Menu
{
    public Config<int> Sci2Rxbufsize { get; private set; } = null!;
    public Config<int> Sci2Txbufsize { get; private set; } = null!;
    public Config<int> Sci2Baud { get; private set; } = null!;
    public Config<int> Sci2Bits { get; private set; } = null!;
    public Config<int> Sci2Parity { get; private set; } = null!;
    public Config<int> Sci22stop { get; private set; } = null!;

    internal SerialSciSci2ConfigurationMenu() : base("SCI2 Configuration")
    {
        Sci2Rxbufsize = this.Config<int>("SCI2_RXBUFSIZE")
            .Prompt("SCI2 receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sci2Txbufsize = this.Config<int>("SCI2_TXBUFSIZE")
            .Prompt("SCI2 transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Sci2Baud = this.Config<int>("SCI2_BAUD")
            .Prompt("SCI2 BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the SCI.");

        Sci2Bits = this.Config<int>("SCI2_BITS")
            .Prompt("SCI2 character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Sci2Parity = this.Config<int>("SCI2_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Sci22stop = this.Config<int>("SCI2_2STOP")
            .Prompt("SCI2 use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class SerialSciSci3ConfigurationMenu : Menu
{
    public Config<int> Sci3Rxbufsize { get; private set; } = null!;
    public Config<int> Sci3Txbufsize { get; private set; } = null!;
    public Config<int> Sci3Baud { get; private set; } = null!;
    public Config<int> Sci3Bits { get; private set; } = null!;
    public Config<int> Sci3Parity { get; private set; } = null!;
    public Config<int> Sci32stop { get; private set; } = null!;

    internal SerialSciSci3ConfigurationMenu() : base("SCI3 Configuration")
    {
        Sci3Rxbufsize = this.Config<int>("SCI3_RXBUFSIZE")
            .Prompt("SCI3 receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sci3Txbufsize = this.Config<int>("SCI3_TXBUFSIZE")
            .Prompt("SCI3 transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Sci3Baud = this.Config<int>("SCI3_BAUD")
            .Prompt("SCI3 BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the SCI.");

        Sci3Bits = this.Config<int>("SCI3_BITS")
            .Prompt("SCI3 character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Sci3Parity = this.Config<int>("SCI3_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Sci32stop = this.Config<int>("SCI3_2STOP")
            .Prompt("SCI3 use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class SerialSciSci4ConfigurationMenu : Menu
{
    public Config<int> Sci4Rxbufsize { get; private set; } = null!;
    public Config<int> Sci4Txbufsize { get; private set; } = null!;
    public Config<int> Sci4Baud { get; private set; } = null!;
    public Config<int> Sci4Bits { get; private set; } = null!;
    public Config<int> Sci4Parity { get; private set; } = null!;
    public Config<int> Sci42stop { get; private set; } = null!;

    internal SerialSciSci4ConfigurationMenu() : base("SCI4 Configuration")
    {
        Sci4Rxbufsize = this.Config<int>("SCI4_RXBUFSIZE")
            .Prompt("SCI4 receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sci4Txbufsize = this.Config<int>("SCI4_TXBUFSIZE")
            .Prompt("SCI4 transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Sci4Baud = this.Config<int>("SCI4_BAUD")
            .Prompt("SCI4 BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the SCI.");

        Sci4Bits = this.Config<int>("SCI4_BITS")
            .Prompt("SCI4 character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Sci4Parity = this.Config<int>("SCI4_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Sci42stop = this.Config<int>("SCI4_2STOP")
            .Prompt("SCI4 use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class SerialSciSci5ConfigurationMenu : Menu
{
    public Config<int> Sci5Rxbufsize { get; private set; } = null!;
    public Config<int> Sci5Txbufsize { get; private set; } = null!;
    public Config<int> Sci5Baud { get; private set; } = null!;
    public Config<int> Sci5Bits { get; private set; } = null!;
    public Config<int> Sci5Parity { get; private set; } = null!;
    public Config<int> Sci52stop { get; private set; } = null!;

    internal SerialSciSci5ConfigurationMenu() : base("SCI5 Configuration")
    {
        Sci5Rxbufsize = this.Config<int>("SCI5_RXBUFSIZE")
            .Prompt("SCI5 receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sci5Txbufsize = this.Config<int>("SCI5_TXBUFSIZE")
            .Prompt("SCI5 transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Sci5Baud = this.Config<int>("SCI5_BAUD")
            .Prompt("SCI5 BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the SCI.");

        Sci5Bits = this.Config<int>("SCI5_BITS")
            .Prompt("SCI5 character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Sci5Parity = this.Config<int>("SCI5_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Sci52stop = this.Config<int>("SCI5_2STOP")
            .Prompt("SCI5 use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class SerialSciSci6ConfigurationMenu : Menu
{
    public Config<int> Sci6Rxbufsize { get; private set; } = null!;
    public Config<int> Sci6Txbufsize { get; private set; } = null!;
    public Config<int> Sci6Baud { get; private set; } = null!;
    public Config<int> Sci6Bits { get; private set; } = null!;
    public Config<int> Sci6Parity { get; private set; } = null!;
    public Config<int> Sci62stop { get; private set; } = null!;

    internal SerialSciSci6ConfigurationMenu() : base("SCI6 Configuration")
    {
        Sci6Rxbufsize = this.Config<int>("SCI6_RXBUFSIZE")
            .Prompt("SCI6 receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sci6Txbufsize = this.Config<int>("SCI6_TXBUFSIZE")
            .Prompt("SCI6 transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Sci6Baud = this.Config<int>("SCI6_BAUD")
            .Prompt("SCI6 BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the SCI.");

        Sci6Bits = this.Config<int>("SCI6_BITS")
            .Prompt("SCI6 character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Sci6Parity = this.Config<int>("SCI6_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Sci62stop = this.Config<int>("SCI6_2STOP")
            .Prompt("SCI6 use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class SerialSciSci7ConfigurationMenu : Menu
{
    public Config<int> Sci7Rxbufsize { get; private set; } = null!;
    public Config<int> Sci7Txbufsize { get; private set; } = null!;
    public Config<int> Sci7Baud { get; private set; } = null!;
    public Config<int> Sci7Bits { get; private set; } = null!;
    public Config<int> Sci7Parity { get; private set; } = null!;
    public Config<int> Sci72stop { get; private set; } = null!;

    internal SerialSciSci7ConfigurationMenu() : base("SCI7 Configuration")
    {
        Sci7Rxbufsize = this.Config<int>("SCI7_RXBUFSIZE")
            .Prompt("SCI7 receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sci7Txbufsize = this.Config<int>("SCI7_TXBUFSIZE")
            .Prompt("SCI7 transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Sci7Baud = this.Config<int>("SCI7_BAUD")
            .Prompt("SCI7 BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the SCI.");

        Sci7Bits = this.Config<int>("SCI7_BITS")
            .Prompt("SCI7 character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Sci7Parity = this.Config<int>("SCI7_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Sci72stop = this.Config<int>("SCI7_2STOP")
            .Prompt("SCI7 use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class SerialSciSci8ConfigurationMenu : Menu
{
    public Config<int> Sci8Rxbufsize { get; private set; } = null!;
    public Config<int> Sci8Txbufsize { get; private set; } = null!;
    public Config<int> Sci8Baud { get; private set; } = null!;
    public Config<int> Sci8Bits { get; private set; } = null!;
    public Config<int> Sci8Parity { get; private set; } = null!;
    public Config<int> Sci82stop { get; private set; } = null!;

    internal SerialSciSci8ConfigurationMenu() : base("SCI8 Configuration")
    {
        Sci8Rxbufsize = this.Config<int>("SCI8_RXBUFSIZE")
            .Prompt("SCI8 receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sci8Txbufsize = this.Config<int>("SCI8_TXBUFSIZE")
            .Prompt("SCI8 transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Sci8Baud = this.Config<int>("SCI8_BAUD")
            .Prompt("SCI8 BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the SCI.");

        Sci8Bits = this.Config<int>("SCI8_BITS")
            .Prompt("SCI8 character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Sci8Parity = this.Config<int>("SCI8_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Sci82stop = this.Config<int>("SCI8_2STOP")
            .Prompt("SCI8 use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class SerialSciSci9ConfigurationMenu : Menu
{
    public Config<int> Sci9Rxbufsize { get; private set; } = null!;
    public Config<int> Sci9Txbufsize { get; private set; } = null!;
    public Config<int> Sci9Baud { get; private set; } = null!;
    public Config<int> Sci9Bits { get; private set; } = null!;
    public Config<int> Sci9Parity { get; private set; } = null!;
    public Config<int> Sci92stop { get; private set; } = null!;

    internal SerialSciSci9ConfigurationMenu() : base("SCI9 Configuration")
    {
        Sci9Rxbufsize = this.Config<int>("SCI9_RXBUFSIZE")
            .Prompt("SCI9 receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sci9Txbufsize = this.Config<int>("SCI9_TXBUFSIZE")
            .Prompt("SCI9 transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Sci9Baud = this.Config<int>("SCI9_BAUD")
            .Prompt("SCI9 BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the SCI.");

        Sci9Bits = this.Config<int>("SCI9_BITS")
            .Prompt("SCI9 character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Sci9Parity = this.Config<int>("SCI9_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Sci92stop = this.Config<int>("SCI9_2STOP")
            .Prompt("SCI9 use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class SerialSciSci10ConfigurationMenu : Menu
{
    public Config<int> Sci10Rxbufsize { get; private set; } = null!;
    public Config<int> Sci10Txbufsize { get; private set; } = null!;
    public Config<int> Sci10Baud { get; private set; } = null!;
    public Config<int> Sci10Bits { get; private set; } = null!;
    public Config<int> Sci10Parity { get; private set; } = null!;
    public Config<int> Sci102stop { get; private set; } = null!;

    internal SerialSciSci10ConfigurationMenu() : base("SCI10 Configuration")
    {
        Sci10Rxbufsize = this.Config<int>("SCI10_RXBUFSIZE")
            .Prompt("SCI10 receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sci10Txbufsize = this.Config<int>("SCI10_TXBUFSIZE")
            .Prompt("SCI10 transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Sci10Baud = this.Config<int>("SCI10_BAUD")
            .Prompt("SCI10 BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the SCI.");

        Sci10Bits = this.Config<int>("SCI10_BITS")
            .Prompt("SCI10 character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Sci10Parity = this.Config<int>("SCI10_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Sci102stop = this.Config<int>("SCI10_2STOP")
            .Prompt("SCI10 use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class SerialSciSci11ConfigurationMenu : Menu
{
    public Config<int> Sci11Rxbufsize { get; private set; } = null!;
    public Config<int> Sci11Txbufsize { get; private set; } = null!;
    public Config<int> Sci11Baud { get; private set; } = null!;
    public Config<int> Sci11Bits { get; private set; } = null!;
    public Config<int> Sci11Parity { get; private set; } = null!;
    public Config<int> Sci112stop { get; private set; } = null!;

    internal SerialSciSci11ConfigurationMenu() : base("SCI11 Configuration")
    {
        Sci11Rxbufsize = this.Config<int>("SCI11_RXBUFSIZE")
            .Prompt("SCI11 receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sci11Txbufsize = this.Config<int>("SCI11_TXBUFSIZE")
            .Prompt("SCI11 transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Sci11Baud = this.Config<int>("SCI11_BAUD")
            .Prompt("SCI11 BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the SCI.");

        Sci11Bits = this.Config<int>("SCI11_BITS")
            .Prompt("SCI11 character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Sci11Parity = this.Config<int>("SCI11_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Sci112stop = this.Config<int>("SCI11_2STOP")
            .Prompt("SCI11 use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class SerialSciSci12ConfigurationMenu : Menu
{
    public Config<int> Sci12Rxbufsize { get; private set; } = null!;
    public Config<int> Sci12Txbufsize { get; private set; } = null!;
    public Config<int> Sci12Baud { get; private set; } = null!;
    public Config<int> Sci12Bits { get; private set; } = null!;
    public Config<int> Sci12Parity { get; private set; } = null!;
    public Config<int> Sci122stop { get; private set; } = null!;

    internal SerialSciSci12ConfigurationMenu() : base("SCI12 Configuration")
    {
        Sci12Rxbufsize = this.Config<int>("SCI12_RXBUFSIZE")
            .Prompt("SCI12 receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sci12Txbufsize = this.Config<int>("SCI12_TXBUFSIZE")
            .Prompt("SCI12 transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Sci12Baud = this.Config<int>("SCI12_BAUD")
            .Prompt("SCI12 BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the SCI.");

        Sci12Bits = this.Config<int>("SCI12_BITS")
            .Prompt("SCI12 character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        Sci12Parity = this.Config<int>("SCI12_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Sci122stop = this.Config<int>("SCI12_2STOP")
            .Prompt("SCI12 use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}
