using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.C5471;

internal sealed class C5471Menu : Menu
{
    public enum EthernetPhy { None, Ac101l, Lu3x31tT64 }
    public enum PhyMode { Autonegotiation, Baset100, Baset10 }
    public C5471IrDAUartConfigurationMenu IrDAUartConfiguration { get; private set; } = null!;
    public C5471ModemUartConfigurationMenu ModemUartConfiguration { get; private set; } = null!;
    public Choice<EthernetPhy> SelectedEthernetPhy { get; private set; } = null!;
    public Choice<PhyMode> SelectedPhyMode { get; private set; } = null!;

    internal C5471Menu()
    {
        this.Comment("C5471 Configuration Options");

        IrDAUartConfiguration = this.Add(new C5471IrDAUartConfigurationMenu());

        ModemUartConfiguration = this.Add(new C5471ModemUartConfigurationMenu());

        SelectedEthernetPhy = this.Choice<EthernetPhy>(choice =>
        {
            choice.Prompt("Ethernet PHY");
            choice.Default(EthernetPhy.Lu3x31tT64);

            choice.Option(EthernetPhy.None, "C5471_PHY_NONE", "None");

            choice.Option(EthernetPhy.Ac101l, "C5471_PHY_AC101L", "AC101L");

            choice.Option(EthernetPhy.Lu3x31tT64, "C5471_PHY_LU3X31T_T64", "LU3X31T T64");
        });

        SelectedPhyMode = this.Choice<PhyMode>(choice =>
        {
            choice.Prompt("PHY mode");
            choice.Default(PhyMode.Autonegotiation);

            choice.Option(PhyMode.Autonegotiation, "C5471_AUTONEGOTIATION", "Autonegotiation");

            choice.Option(PhyMode.Baset100, "C5471_BASET100", "100BaseT FullDuplex");

            choice.Option(PhyMode.Baset10, "C5471_BASET10", "10BaseT FullDuplex");
        });
    }
}

internal sealed class C5471IrDAUartConfigurationMenu : Menu
{
    public Config<int> UartIrdaBaud { get; private set; } = null!;
    public Config<int> UartIrdaParity { get; private set; } = null!;
    public Config<int> UartIrdaBits { get; private set; } = null!;
    public Config<int> UartIrda2stop { get; private set; } = null!;
    public Config<int> UartIrdaRxbufsize { get; private set; } = null!;
    public Config<int> UartIrdaTxbufsize { get; private set; } = null!;

    internal C5471IrDAUartConfigurationMenu() : base("IrDA UART Configuration")
    {
        UartIrdaBaud = this.Config<int>("UART_IRDA_BAUD")
            .Prompt("IrDA UART BAUD")
            .Default(115200);

        UartIrdaParity = this.Config<int>("UART_IRDA_PARITY")
            .Prompt("IrDA UART parity")
            .Default(0)
            .Help("IrDA UART parity.  0=None, 1=Odd, 2=Even.  Default: None");

        UartIrdaBits = this.Config<int>("UART_IRDA_BITS")
            .Prompt("IrDA UART number of bits")
            .Default(8)
            .Help("IrDA UART number of bits.  Default: 8");

        UartIrda2stop = this.Config<int>("UART_IRDA_2STOP")
            .Prompt("IrDA UART two stop bits")
            .Default(0)
            .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

        UartIrdaRxbufsize = this.Config<int>("UART_IRDA_RXBUFSIZE")
            .Prompt("IrDA UART Rx buffer size")
            .Default(256)
            .Help("IrDA UART Rx buffer size.  Default: 256");

        UartIrdaTxbufsize = this.Config<int>("UART_IRDA_TXBUFSIZE")
            .Prompt("IrDA UART Tx buffer size")
            .Default(256)
            .Help("IrDA UART Tx buffer size.  Default: 256");
    }
}

internal sealed class C5471ModemUartConfigurationMenu : Menu
{
    public Config<int> UartModemBaud { get; private set; } = null!;
    public Config<int> UartModemParity { get; private set; } = null!;
    public Config<int> UartModemBits { get; private set; } = null!;
    public Config<int> UartModem2stop { get; private set; } = null!;
    public Config<int> UartModemRxbufsize { get; private set; } = null!;
    public Config<int> UartModemTxbufsize { get; private set; } = null!;

    internal C5471ModemUartConfigurationMenu() : base("Modem UART Configuration")
    {
        UartModemBaud = this.Config<int>("UART_MODEM_BAUD")
            .Prompt("IrDA UART BAUD")
            .Default(115200);

        UartModemParity = this.Config<int>("UART_MODEM_PARITY")
            .Prompt("IrDA UART parity")
            .Default(0)
            .Help("IrDA UART parity.  0=None, 1=Odd, 2=Even.  Default: None");

        UartModemBits = this.Config<int>("UART_MODEM_BITS")
            .Prompt("IrDA UART number of bits")
            .Default(8)
            .Help("IrDA UART number of bits.  Default: 8");

        UartModem2stop = this.Config<int>("UART_MODEM_2STOP")
            .Prompt("IrDA UART two stop bits")
            .Default(0)
            .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

        UartModemRxbufsize = this.Config<int>("UART_MODEM_RXBUFSIZE")
            .Prompt("IrDA UART Rx buffer size")
            .Default(256)
            .Help("IrDA UART Rx buffer size.  Default: 256");

        UartModemTxbufsize = this.Config<int>("UART_MODEM_TXBUFSIZE")
            .Prompt("IrDA UART Tx buffer size")
            .Default(256)
            .Help("IrDA UART Tx buffer size.  Default: 256");
    }
}
