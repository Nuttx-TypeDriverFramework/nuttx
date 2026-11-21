using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Rtl8720c;

internal sealed class Rtl8720cMenu : Menu
{
    public enum AmebaChipSelection { Amebaz }
    public enum AmebazChipTypeSelection { CCut, DCut }
    public enum AmebaSerialConsole { Uart0SerialConsole, Uart1SerialConsole, Uart2SerialConsole, Uart3SerialConsole, NoSerialConsole }
    public Choice<AmebaChipSelection> SelectedAmebaChipSelection { get; private set; } = null!;
    public Choice<AmebazChipTypeSelection> SelectedAmebazChipTypeSelection { get; private set; } = null!;
    public Config<int> AmebaNrIrqs { get; private set; } = null!;
    public Config<bool> AmebaUart { get; private set; } = null!;
    public Config<bool> AmebaUart0 { get; private set; } = null!;
    public Config<int> AmebaUart0TxPin { get; private set; } = null!;
    public Config<int> AmebaUart0RxPin { get; private set; } = null!;
    public Config<int> AmebaUart0Baud { get; private set; } = null!;
    public Config<int> AmebaUart0Parity { get; private set; } = null!;
    public Config<int> AmebaUart0Bits { get; private set; } = null!;
    public Config<int> AmebaUart02stop { get; private set; } = null!;
    public Config<int> AmebaUart0Rxbufsize { get; private set; } = null!;
    public Config<int> AmebaUart0Txbufsize { get; private set; } = null!;
    public Config<bool> AmebaUart0Iflowcontrol { get; private set; } = null!;
    public Config<bool> AmebaUart0Oflowcontrol { get; private set; } = null!;
    public Config<bool> AmebaUart1 { get; private set; } = null!;
    public Config<int> AmebaUart1TxPin { get; private set; } = null!;
    public Config<int> AmebaUart1RxPin { get; private set; } = null!;
    public Config<int> AmebaUart1Baud { get; private set; } = null!;
    public Config<int> AmebaUart1Parity { get; private set; } = null!;
    public Config<int> AmebaUart1Bits { get; private set; } = null!;
    public Config<int> AmebaUart12stop { get; private set; } = null!;
    public Config<int> AmebaUart1Rxbufsize { get; private set; } = null!;
    public Config<int> AmebaUart1Txbufsize { get; private set; } = null!;
    public Config<bool> AmebaUart1Iflowcontrol { get; private set; } = null!;
    public Config<bool> AmebaUart1Oflowcontrol { get; private set; } = null!;
    public Config<bool> AmebaUart2 { get; private set; } = null!;
    public Config<int> AmebaUart2TxPin { get; private set; } = null!;
    public Config<int> AmebaUart2RxPin { get; private set; } = null!;
    public Config<int> AmebaUart2Baud { get; private set; } = null!;
    public Config<int> AmebaUart2Parity { get; private set; } = null!;
    public Config<int> AmebaUart2Bits { get; private set; } = null!;
    public Config<int> AmebaUart22stop { get; private set; } = null!;
    public Config<int> AmebaUart2Rxbufsize { get; private set; } = null!;
    public Config<int> AmebaUart2Txbufsize { get; private set; } = null!;
    public Config<bool> AmebaUart2Iflowcontrol { get; private set; } = null!;
    public Config<bool> AmebaUart2Oflowcontrol { get; private set; } = null!;
    public Config<bool> AmebaUart3 { get; private set; } = null!;
    public Config<int> AmebaUart3TxPin { get; private set; } = null!;
    public Config<int> AmebaUart3RxPin { get; private set; } = null!;
    public Config<int> AmebaUart3Baud { get; private set; } = null!;
    public Config<int> AmebaUart3Parity { get; private set; } = null!;
    public Config<int> AmebaUart3Bits { get; private set; } = null!;
    public Config<int> AmebaUart32stop { get; private set; } = null!;
    public Config<int> AmebaUart3Rxbufsize { get; private set; } = null!;
    public Config<int> AmebaUart3Txbufsize { get; private set; } = null!;
    public Config<bool> AmebaUart3Iflowcontrol { get; private set; } = null!;
    public Config<bool> AmebaUart3Oflowcontrol { get; private set; } = null!;
    public Choice<AmebaSerialConsole> SelectedAmebaSerialConsole { get; private set; } = null!;
    public Config<bool> AmebaSupressConfig { get; private set; } = null!;
    public Config<bool> AmebaSupressInitialConfig { get; private set; } = null!;
    public Config<bool> SerialUartArchMmio { get; private set; } = null!;
    public Config<bool> SerialUartArchIoctl { get; private set; } = null!;
    public Config<int> AmebaRegincr { get; private set; } = null!;
    public Config<int> AmebaRegwidth { get; private set; } = null!;
    public Config<int> AmebaAddrwidth { get; private set; } = null!;
    public Config<string> AmebaHciDevName { get; private set; } = null!;
    public Config<string> AmebaHciProxyDevName { get; private set; } = null!;
    public Config<bool> Ieee80211RealtekAmebaz { get; private set; } = null!;
    public Config<int> Ieee80211RealtekAmebazRecvStacksize { get; private set; } = null!;

    internal Rtl8720cMenu()
    {
        if (Symbols.ArchChipCustom.Value)
        {
            this.Comment("AMEBA Configuration Options");

            SelectedAmebaChipSelection = this.Choice<AmebaChipSelection>(choice =>
            {
                choice.Prompt("AMEBA Chip Selection");
                choice.Default(AmebaChipSelection.Amebaz);

                choice.Option(AmebaChipSelection.Amebaz, "ARCH_CHIP_AMEBAZ", "AmebaZ");
                if (choice.Is(AmebaChipSelection.Amebaz))
                {
                    Symbols.ArchCortexm33.Value = true;
                }
            });

            if (SelectedAmebaChipSelection.Is(AmebaChipSelection.Amebaz))
            {
                SelectedAmebazChipTypeSelection = this.Choice<AmebazChipTypeSelection>(choice =>
                {
                    choice.Prompt("AMEBAZ Chip Type Selection");
                    choice.Default(AmebazChipTypeSelection.CCut);

                    choice.Option(AmebazChipTypeSelection.CCut, "ARCH_CHIP_AMEBAZ_C_CUT", "AmebaZ_C_CUT");

                    choice.Option(AmebazChipTypeSelection.DCut, "ARCH_CHIP_AMEBAZ_D_CUT", "AmebaZ_D_CUT");
                });
            }

            AmebaNrIrqs = this.Config<int>("AMEBA_NR_IRQS")
                .Prompt("Interrupt Number");

            AmebaUart = this.Config<bool>("AMEBA_UART", isMenu: true)
                .Prompt("AMEBA UART Chip support")
                .Default(false);
            if (Symbols.AmebaUart.Value)
            {
                Symbols.ArchHaveSerialTermios.Value = true;
            }

            if (AmebaUart.Value)
            {
                AmebaUart0 = this.Config<bool>("AMEBA_UART0")
                    .Prompt("AMEBA UART0")
                    .Default(false);

                if (AmebaUart0.Value)
                {
                    AmebaUart0TxPin = this.Config<int>("AMEBA_UART0_TX_PIN")
                        .Prompt("AMEBA UART0 tx pin");

                    AmebaUart0RxPin = this.Config<int>("AMEBA_UART0_RX_PIN")
                        .Prompt("AMEBA UART0 rx pin");

                    AmebaUart0Baud = this.Config<int>("AMEBA_UART0_BAUD")
                        .Prompt("AMEBA UART0 BAUD")
                        .Default(115200);

                    AmebaUart0Parity = this.Config<int>("AMEBA_UART0_PARITY")
                        .Prompt("AMEBA UART0 parity")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                        .Help("AMEBA UART0 parity.  0=None, 1=Odd, 2=Even.  Default: None");

                    AmebaUart0Bits = this.Config<int>("AMEBA_UART0_BITS")
                        .Prompt("AMEBA UART0 number of bits")
                        .Default(8)
                        .Help("AMEBA UART0 number of bits.  Default: 8");

                    AmebaUart02stop = this.Config<int>("AMEBA_UART0_2STOP")
                        .Prompt("AMEBA UART0 two stop bits")
                        .Default(0)
                        .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

                    AmebaUart0Rxbufsize = this.Config<int>("AMEBA_UART0_RXBUFSIZE")
                        .Prompt("AMEBA UART0 Rx buffer size")
                        .Default(256)
                        .Help("AMEBA UART0 Rx buffer size.  Default: 256");

                    AmebaUart0Txbufsize = this.Config<int>("AMEBA_UART0_TXBUFSIZE")
                        .Prompt("AMEBA UART0 Tx buffer size")
                        .Default(256)
                        .Help("AMEBA UART0 Tx buffer size.  Default: 256");

                    AmebaUart0Iflowcontrol = this.Config<bool>("AMEBA_UART0_IFLOWCONTROL")
                        .Prompt("AMEBA UART0 RTS flow control")
                        .Default(false)
                        .Help("Enable AMEBA UART0 RTS flow control");
                    if (Symbols.AmebaUart0Iflowcontrol.Value)
                    {
                        Symbols.SerialIflowcontrol.Value = true;
                    }

                    AmebaUart0Oflowcontrol = this.Config<bool>("AMEBA_UART0_OFLOWCONTROL")
                        .Prompt("AMEBA UART0 CTS flow control")
                        .Default(false)
                        .Help("Enable AMEBA UART0 CTS flow control");
                    if (Symbols.AmebaUart0Oflowcontrol.Value)
                    {
                        Symbols.SerialOflowcontrol.Value = true;
                    }
                }

                AmebaUart1 = this.Config<bool>("AMEBA_UART1")
                    .Prompt("AMEBA UART1")
                    .Default(false);

                if (AmebaUart1.Value)
                {
                    AmebaUart1TxPin = this.Config<int>("AMEBA_UART1_TX_PIN")
                        .Prompt("AMEBA UART1 tx pin");

                    AmebaUart1RxPin = this.Config<int>("AMEBA_UART1_RX_PIN")
                        .Prompt("AMEBA UART1 rx pin");

                    AmebaUart1Baud = this.Config<int>("AMEBA_UART1_BAUD")
                        .Prompt("AMEBA UART1 BAUD")
                        .Default(115200);

                    AmebaUart1Parity = this.Config<int>("AMEBA_UART1_PARITY")
                        .Prompt("AMEBA UART1 parity")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                        .Help("AMEBA UART1 parity.  0=None, 1=Odd, 2=Even.  Default: None");

                    AmebaUart1Bits = this.Config<int>("AMEBA_UART1_BITS")
                        .Prompt("AMEBA UART1 number of bits")
                        .Default(8)
                        .Help("AMEBA UART1 number of bits.  Default: 8");

                    AmebaUart12stop = this.Config<int>("AMEBA_UART1_2STOP")
                        .Prompt("AMEBA UART1 two stop bits")
                        .Default(0)
                        .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

                    AmebaUart1Rxbufsize = this.Config<int>("AMEBA_UART1_RXBUFSIZE")
                        .Prompt("AMEBA UART1 Rx buffer size")
                        .Default(256)
                        .Help("AMEBA UART1 Rx buffer size.  Default: 256");

                    AmebaUart1Txbufsize = this.Config<int>("AMEBA_UART1_TXBUFSIZE")
                        .Prompt("AMEBA UART1 Tx buffer size")
                        .Default(256)
                        .Help("AMEBA UART1 Tx buffer size.  Default: 256");

                    AmebaUart1Iflowcontrol = this.Config<bool>("AMEBA_UART1_IFLOWCONTROL")
                        .Prompt("AMEBA UART1 RTS flow control")
                        .Default(false)
                        .Help("Enable AMEBA UART1 RTS flow control");
                    if (Symbols.AmebaUart1Iflowcontrol.Value)
                    {
                        Symbols.SerialIflowcontrol.Value = true;
                    }

                    AmebaUart1Oflowcontrol = this.Config<bool>("AMEBA_UART1_OFLOWCONTROL")
                        .Prompt("AMEBA UART1 CTS flow control")
                        .Default(false)
                        .Help("Enable AMEBA UART1 CTS flow control");
                    if (Symbols.AmebaUart1Oflowcontrol.Value)
                    {
                        Symbols.SerialOflowcontrol.Value = true;
                    }
                }

                AmebaUart2 = this.Config<bool>("AMEBA_UART2")
                    .Prompt("AMEBA UART2")
                    .Default(false);

                if (AmebaUart2.Value)
                {
                    AmebaUart2TxPin = this.Config<int>("AMEBA_UART2_TX_PIN")
                        .Prompt("AMEBA UART2 tx pin");

                    AmebaUart2RxPin = this.Config<int>("AMEBA_UART2_RX_PIN")
                        .Prompt("AMEBA UART2 rx pin");

                    AmebaUart2Baud = this.Config<int>("AMEBA_UART2_BAUD")
                        .Prompt("AMEBA UART2 BAUD")
                        .Default(115200);

                    AmebaUart2Parity = this.Config<int>("AMEBA_UART2_PARITY")
                        .Prompt("AMEBA UART2 parity")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                        .Help("AMEBA UART2 parity.  0=None, 1=Odd, 2=Even.  Default: None");

                    AmebaUart2Bits = this.Config<int>("AMEBA_UART2_BITS")
                        .Prompt("AMEBA UART2 number of bits")
                        .Default(8)
                        .Help("AMEBA UART2 number of bits.  Default: 8");

                    AmebaUart22stop = this.Config<int>("AMEBA_UART2_2STOP")
                        .Prompt("AMEBA UART2 two stop bits")
                        .Default(0)
                        .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

                    AmebaUart2Rxbufsize = this.Config<int>("AMEBA_UART2_RXBUFSIZE")
                        .Prompt("AMEBA UART2 Rx buffer size")
                        .Default(256)
                        .Help("AMEBA UART2 Rx buffer size.  Default: 256");

                    AmebaUart2Txbufsize = this.Config<int>("AMEBA_UART2_TXBUFSIZE")
                        .Prompt("AMEBA UART2 Tx buffer size")
                        .Default(256)
                        .Help("AMEBA UART2 Tx buffer size.  Default: 256");

                    AmebaUart2Iflowcontrol = this.Config<bool>("AMEBA_UART2_IFLOWCONTROL")
                        .Prompt("AMEBA UART2 RTS flow control")
                        .Default(false)
                        .Help("Enable AMEBA UART2 RTS flow control");
                    if (Symbols.AmebaUart2Iflowcontrol.Value)
                    {
                        Symbols.SerialIflowcontrol.Value = true;
                    }

                    AmebaUart2Oflowcontrol = this.Config<bool>("AMEBA_UART2_OFLOWCONTROL")
                        .Prompt("AMEBA UART2 CTS flow control")
                        .Default(false)
                        .Help("Enable AMEBA UART2 CTS flow control");
                    if (Symbols.AmebaUart2Oflowcontrol.Value)
                    {
                        Symbols.SerialOflowcontrol.Value = true;
                    }
                }

                AmebaUart3 = this.Config<bool>("AMEBA_UART3")
                    .Prompt("AMEBA UART3")
                    .Default(false);

                if (AmebaUart3.Value)
                {
                    AmebaUart3TxPin = this.Config<int>("AMEBA_UART3_TX_PIN")
                        .Prompt("AMEBA UART3 tx pin");

                    AmebaUart3RxPin = this.Config<int>("AMEBA_UART3_RX_PIN")
                        .Prompt("AMEBA UART3 rx pin");

                    AmebaUart3Baud = this.Config<int>("AMEBA_UART3_BAUD")
                        .Prompt("AMEBA UART3 BAUD")
                        .Default(115200);

                    AmebaUart3Parity = this.Config<int>("AMEBA_UART3_PARITY")
                        .Prompt("AMEBA UART3 parity")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                        .Help("AMEBA UART3 parity.  0=None, 1=Odd, 2=Even.  Default: None");

                    AmebaUart3Bits = this.Config<int>("AMEBA_UART3_BITS")
                        .Prompt("AMEBA UART3 number of bits")
                        .Default(8)
                        .Help("AMEBA UART3 number of bits.  Default: 8");

                    AmebaUart32stop = this.Config<int>("AMEBA_UART3_2STOP")
                        .Prompt("AMEBA UART3 two stop bits")
                        .Default(0)
                        .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

                    AmebaUart3Rxbufsize = this.Config<int>("AMEBA_UART3_RXBUFSIZE")
                        .Prompt("AMEBA UART3 Rx buffer size")
                        .Default(256)
                        .Help("AMEBA UART3 Rx buffer size.  Default: 256");

                    AmebaUart3Txbufsize = this.Config<int>("AMEBA_UART3_TXBUFSIZE")
                        .Prompt("AMEBA UART3 Tx buffer size")
                        .Default(256)
                        .Help("AMEBA UART3 Tx buffer size.  Default: 256");

                    AmebaUart3Iflowcontrol = this.Config<bool>("AMEBA_UART3_IFLOWCONTROL")
                        .Prompt("AMEBA UART3 RTS flow control")
                        .Default(false)
                        .Help("Enable AMEBA UART3 RTS flow control");
                    if (Symbols.AmebaUart3Iflowcontrol.Value)
                    {
                        Symbols.SerialIflowcontrol.Value = true;
                    }

                    AmebaUart3Oflowcontrol = this.Config<bool>("AMEBA_UART3_OFLOWCONTROL")
                        .Prompt("AMEBA UART3 CTS flow control")
                        .Default(false)
                        .Help("Enable AMEBA UART3 CTS flow control");
                    if (Symbols.AmebaUart3Oflowcontrol.Value)
                    {
                        Symbols.SerialOflowcontrol.Value = true;
                    }
                }

                if (Symbols.DevConsole.Value)
                {
                    SelectedAmebaSerialConsole = this.Choice<AmebaSerialConsole>(choice =>
                    {
                        choice.Prompt("AMEBA Serial Console");
                        choice.Default(AmebaSerialConsole.NoSerialConsole);

                        if (AmebaUart0.Value)
                        {
                            choice.Option(AmebaSerialConsole.Uart0SerialConsole, "AMEBA_UART0_SERIAL_CONSOLE", "AMEBA UART0 serial console");
                            if (choice.Is(AmebaSerialConsole.Uart0SerialConsole))
                            {
                                Symbols.SerialConsole.Value = true;
                            }
                        }

                        if (AmebaUart1.Value)
                        {
                            choice.Option(AmebaSerialConsole.Uart1SerialConsole, "AMEBA_UART1_SERIAL_CONSOLE", "AMEBA UART1 serial console");
                            if (choice.Is(AmebaSerialConsole.Uart1SerialConsole))
                            {
                                Symbols.SerialConsole.Value = true;
                            }
                        }

                        if (AmebaUart2.Value)
                        {
                            choice.Option(AmebaSerialConsole.Uart2SerialConsole, "AMEBA_UART2_SERIAL_CONSOLE", "AMEBA UART2 serial console");
                            if (choice.Is(AmebaSerialConsole.Uart2SerialConsole))
                            {
                                Symbols.SerialConsole.Value = true;
                            }
                        }

                        if (AmebaUart3.Value)
                        {
                            choice.Option(AmebaSerialConsole.Uart3SerialConsole, "AMEBA_UART3_SERIAL_CONSOLE", "AMEBA UART3 serial console");
                            if (choice.Is(AmebaSerialConsole.Uart3SerialConsole))
                            {
                                Symbols.SerialConsole.Value = true;
                            }
                        }

                        choice.Option(AmebaSerialConsole.NoSerialConsole, "AMEBA_NO_SERIAL_CONSOLE", "No AMEBA serial console");
                    });
                }

                AmebaSupressConfig = this.Config<bool>("AMEBA_SUPRESS_CONFIG")
                    .Prompt("Suppress AMEBA configuration")
                    .Default(false);

                if (!AmebaSupressConfig.Value)
                {
                    AmebaSupressInitialConfig = this.Config<bool>("AMEBA_SUPRESS_INITIAL_CONFIG")
                        .Prompt("Suppress initial AMEBA configuration")
                        .Default(false)
                        .Help("This option is useful, for example, if you are using a bootloader\nthat configures the AMEBA_UART.  In that case, you may want to\njust leave the existing console configuration in place.  Default: n");
                }

                SerialUartArchMmio = this.Config<bool>("SERIAL_UART_ARCH_MMIO")
                    .Prompt("Platform access register through the memory mapping")
                    .Default(false);

                SerialUartArchIoctl = this.Config<bool>("SERIAL_UART_ARCH_IOCTL")
                    .Prompt("Platform has own custom IOCTL")
                    .Default(false);

                AmebaRegincr = this.Config<int>("AMEBA_REGINCR")
                    .Prompt("Address increment between AMEBA registers")
                    .Default(1)
                    .Help("The address increment between AMEBA registers.  Options are 1, 2, or 4.\nDefault: 1");

                AmebaRegwidth = this.Config<int>("AMEBA_REGWIDTH")
                    .Prompt("Bit width of AMEBA registers")
                    .Default(8)
                    .Help("The bit width of registers.  Options are 8, 16, or 32. Default: 8");

                AmebaAddrwidth = this.Config<int>("AMEBA_ADDRWIDTH")
                    .Prompt("Address width of AMEBA registers")
                    .Default(8)
                    .Help("The bit width of registers.  Options are 8, 16, or 32. Default: 8");

                AmebaHciDevName = this.Config<string>("AMEBA_HCI_DEV_NAME")
                    .Prompt("Device Name of UART Device for Bluetooth")
                    .Default("/dev/ttyS2")
                    .Help("This option specifies the name of UART device to be used\nfor Bluetooth.");

                AmebaHciProxyDevName = this.Config<string>("AMEBA_HCI_PROXY_DEV_NAME")
                    .Prompt("Device Name of UART Device for Bluetooth")
                    .Default("/dev/ttyBT")
                    .Help("This option specifies the name of UART device to be used\nfor Bluetooth.");
            }

            Ieee80211RealtekAmebaz = this.Config<bool>("IEEE80211_REALTEK_AMEBAZ")
                .Prompt("Realtek amebaZ chip support")
                .Default(false);

            if (Ieee80211RealtekAmebaz.Value)
            {
                Ieee80211RealtekAmebazRecvStacksize = this.Config<int>("IEEE80211_REALTEK_AMEBAZ_RECV_STACKSIZE")
                    .Prompt("Realtek amebaZ recv stack size")
                    .Default(4096)
                    .Help("Default recv stack size");
            }
        }
    }
}
