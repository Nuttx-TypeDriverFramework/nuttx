using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial;

internal sealed class SerialPciMenu : Menu
{
    public enum Value16550PciSerialConsole { Uart0SerialConsole, Uart1SerialConsole, Uart2SerialConsole, Uart3SerialConsole, NoSerialConsole }
    public Config<bool> Value16550PciUart { get; private set; } = null!;
    public Config<bool> Value16550PciUart0 { get; private set; } = null!;
    public Config<bool> Value16550PciUart1 { get; private set; } = null!;
    public Config<bool> Value16550PciUart2 { get; private set; } = null!;
    public Config<bool> Value16550PciUart3 { get; private set; } = null!;
    public Config<Hex> Value16550PciUart0Vendor { get; private set; } = null!;
    public Config<Hex> Value16550PciUart0Device { get; private set; } = null!;
    public Config<int> Value16550PciUart0Port { get; private set; } = null!;
    public Config<int> Value16550PciUart0Clock { get; private set; } = null!;
    public Config<int> Value16550PciUart0Baud { get; private set; } = null!;
    public Config<int> Value16550PciUart0Parity { get; private set; } = null!;
    public Config<int> Value16550PciUart0Bits { get; private set; } = null!;
    public Config<int> Value16550PciUart02stop { get; private set; } = null!;
    public Config<int> Value16550PciUart0Rxbufsize { get; private set; } = null!;
    public Config<int> Value16550PciUart0Txbufsize { get; private set; } = null!;
    public Config<Hex> Value16550PciUart1Vendor { get; private set; } = null!;
    public Config<Hex> Value16550PciUart1Device { get; private set; } = null!;
    public Config<int> Value16550PciUart1Port { get; private set; } = null!;
    public Config<int> Value16550PciUart1Clock { get; private set; } = null!;
    public Config<int> Value16550PciUart1Baud { get; private set; } = null!;
    public Config<int> Value16550PciUart1Parity { get; private set; } = null!;
    public Config<int> Value16550PciUart1Bits { get; private set; } = null!;
    public Config<int> Value16550PciUart12stop { get; private set; } = null!;
    public Config<int> Value16550PciUart1Rxbufsize { get; private set; } = null!;
    public Config<int> Value16550PciUart1Txbufsize { get; private set; } = null!;
    public Config<Hex> Value16550PciUart2Vendor { get; private set; } = null!;
    public Config<Hex> Value16550PciUart2Device { get; private set; } = null!;
    public Config<int> Value16550PciUart2Port { get; private set; } = null!;
    public Config<int> Value16550PciUart2Clock { get; private set; } = null!;
    public Config<int> Value16550PciUart2Baud { get; private set; } = null!;
    public Config<int> Value16550PciUart2Parity { get; private set; } = null!;
    public Config<int> Value16550PciUart2Bits { get; private set; } = null!;
    public Config<int> Value16550PciUart22stop { get; private set; } = null!;
    public Config<int> Value16550PciUart2Rxbufsize { get; private set; } = null!;
    public Config<int> Value16550PciUart2Txbufsize { get; private set; } = null!;
    public Config<Hex> Value16550PciUart3Vendor { get; private set; } = null!;
    public Config<Hex> Value16550PciUart3Device { get; private set; } = null!;
    public Config<int> Value16550PciUart3Port { get; private set; } = null!;
    public Config<int> Value16550PciUart3Clock { get; private set; } = null!;
    public Config<int> Value16550PciUart3Baud { get; private set; } = null!;
    public Config<int> Value16550PciUart3Parity { get; private set; } = null!;
    public Config<int> Value16550PciUart3Bits { get; private set; } = null!;
    public Config<int> Value16550PciUart32stop { get; private set; } = null!;
    public Config<int> Value16550PciUart3Rxbufsize { get; private set; } = null!;
    public Config<int> Value16550PciUart3Txbufsize { get; private set; } = null!;
    public Config<bool> Value16550PciConsole { get; private set; } = null!;
    public Choice<Value16550PciSerialConsole> SelectedValue16550PciSerialConsole { get; private set; } = null!;

    internal SerialPciMenu()
    {
        Value16550PciUart = this.Config<bool>("16550_PCI_UART")
            .Prompt("16550 UART PCI support")
            .Default(false);
        if (Symbols.Value16550PciUart.Value)
        {
            Symbols.Value16550Uart.Value = true;
        }

        if (Value16550PciUart.Value)
        {
            Value16550PciUart0 = this.Config<bool>("16550_PCI_UART0")
                .Prompt("16550 UART0 PCI")
                .Default(false)
                .Help("Support for PCI UART0, will be registered as /dev/ttyS0");

            Value16550PciUart1 = this.Config<bool>("16550_PCI_UART1")
                .Prompt("16550 UART1 PCI")
                .Default(false)
                .Help("Support for PCI UART1, will be registered as /dev/ttyS1");

            Value16550PciUart2 = this.Config<bool>("16550_PCI_UART2")
                .Prompt("16550 UART2 PCI")
                .Default(false)
                .Help("Support for PCI UART2, will be registered as /dev/ttyS2");

            Value16550PciUart3 = this.Config<bool>("16550_PCI_UART3")
                .Prompt("16550 UART3 PCI")
                .Default(false)
                .Help("Support for PCI UART3, will be registered as /dev/ttyS3");
        }

        if (Value16550PciUart0.Value)
        {
            Value16550PciUart0Vendor = this.Config<Hex>("16550_PCI_UART0_VENDOR")
                .Prompt("16550 UART0 PCI vendor")
                .Help("PCI vendor number that will be associated with UART0");

            Value16550PciUart0Device = this.Config<Hex>("16550_PCI_UART0_DEVICE")
                .Prompt("16550 UART0 PCI device")
                .Help("PCI device number that will be associated with UART0");

            Value16550PciUart0Port = this.Config<int>("16550_PCI_UART0_PORT")
                .Prompt("16550 UART0 PCI port")
                .Default(0)
                .Help("Port in multi-port device. Starts from 0.\nMust be set to 0 for single port devices .");

            Value16550PciUart0Clock = this.Config<int>("16550_PCI_UART0_CLOCK")
                .Prompt("16550 UART0 PCI clock");

            Value16550PciUart0Baud = this.Config<int>("16550_PCI_UART0_BAUD")
                .Prompt("16550 UART0 PCI BAUD")
                .Default(115200);

            Value16550PciUart0Parity = this.Config<int>("16550_PCI_UART0_PARITY")
                .Prompt("16550 UART0 PCI parity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("16550 UART0 PCI parity.  0=None, 1=Odd, 2=Even.  Default: None");

            Value16550PciUart0Bits = this.Config<int>("16550_PCI_UART0_BITS")
                .Prompt("16550 UART0 PCI number of bits")
                .Default(8)
                .Help("16550 UART0 PCI number of bits.  Default: 8");

            Value16550PciUart02stop = this.Config<int>("16550_PCI_UART0_2STOP")
                .Prompt("16550 UART0 PCI two stop bits")
                .Default(0)
                .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

            Value16550PciUart0Rxbufsize = this.Config<int>("16550_PCI_UART0_RXBUFSIZE")
                .Prompt("16550 UART0 PCI Rx buffer size")
                .Default(256)
                .Help("16550 UART0 PCI Rx buffer size.  Default: 256");

            Value16550PciUart0Txbufsize = this.Config<int>("16550_PCI_UART0_TXBUFSIZE")
                .Prompt("16550 UART0 PCI Tx buffer size")
                .Default(256)
                .Help("16550 UART0 PCI Tx buffer size.  Default: 256");
        }

        if (Value16550PciUart1.Value)
        {
            Value16550PciUart1Vendor = this.Config<Hex>("16550_PCI_UART1_VENDOR")
                .Prompt("16550 UART1 PCI vendor")
                .Default(static () => Symbols.Value16550PciUart0Vendor.Raw)
                .Help("PCI vendor number that will be associated with UART1");

            Value16550PciUart1Device = this.Config<Hex>("16550_PCI_UART1_DEVICE")
                .Prompt("16550 UART1 PCI device")
                .Default(static () => Symbols.Value16550PciUart0Device.Raw)
                .Help("PCI device number that will be associated with UART1");

            Value16550PciUart1Port = this.Config<int>("16550_PCI_UART1_PORT")
                .Prompt("16550 UART1 PCI port")
                .Default(1)
                .Help("Port in multi-port device. Starts from 0.\nMust be set to 0 for single port devices .");

            Value16550PciUart1Clock = this.Config<int>("16550_PCI_UART1_CLOCK")
                .Prompt("16550 UART1 PCI clock")
                .Default(static () => Symbols.Value16550PciUart0Clock.Raw);

            Value16550PciUart1Baud = this.Config<int>("16550_PCI_UART1_BAUD")
                .Prompt("16550 UART1 PCI BAUD")
                .Default(115200);

            Value16550PciUart1Parity = this.Config<int>("16550_PCI_UART1_PARITY")
                .Prompt("16550 UART1 PCI parity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("16550 UART1 PCI parity.  0=None, 1=Odd, 2=Even.  Default: None");

            Value16550PciUart1Bits = this.Config<int>("16550_PCI_UART1_BITS")
                .Prompt("16550 UART1 PCI number of bits")
                .Default(8)
                .Help("16550 UART1 PCI number of bits.  Default: 8");

            Value16550PciUart12stop = this.Config<int>("16550_PCI_UART1_2STOP")
                .Prompt("16550 UART1 PCI two stop bits")
                .Default(0)
                .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

            Value16550PciUart1Rxbufsize = this.Config<int>("16550_PCI_UART1_RXBUFSIZE")
                .Prompt("16550 UART1 PCI Rx buffer size")
                .Default(256)
                .Help("16550 UART1 PCI Rx buffer size.  Default: 256");

            Value16550PciUart1Txbufsize = this.Config<int>("16550_PCI_UART1_TXBUFSIZE")
                .Prompt("16550 UART1 PCI Tx buffer size")
                .Default(256)
                .Help("16550 UART1 PCI Tx buffer size.  Default: 256");
        }

        if (Value16550PciUart2.Value)
        {
            Value16550PciUart2Vendor = this.Config<Hex>("16550_PCI_UART2_VENDOR")
                .Prompt("16550 UART2 PCI vendor")
                .Default(static () => Symbols.Value16550PciUart1Vendor.Raw)
                .Help("PCI vendor number that will be associated with UART2");

            Value16550PciUart2Device = this.Config<Hex>("16550_PCI_UART2_DEVICE")
                .Prompt("16550 UART2 PCI device")
                .Default(static () => Symbols.Value16550PciUart1Device.Raw)
                .Help("PCI device number that will be associated with UART2");

            Value16550PciUart2Port = this.Config<int>("16550_PCI_UART2_PORT")
                .Prompt("16550 UART2 PCI port")
                .Default(2)
                .Help("Port in multi-port device. Starts from 0.\nMust be set to 0 for single port devices .");

            Value16550PciUart2Clock = this.Config<int>("16550_PCI_UART2_CLOCK")
                .Prompt("16550 UART2 PCI clock")
                .Default(static () => Symbols.Value16550PciUart1Clock.Raw);

            Value16550PciUart2Baud = this.Config<int>("16550_PCI_UART2_BAUD")
                .Prompt("16550 UART2 PCI BAUD")
                .Default(115200);

            Value16550PciUart2Parity = this.Config<int>("16550_PCI_UART2_PARITY")
                .Prompt("16550 UART2 PCI parity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("16550 UART2 PCI parity.  0=None, 1=Odd, 2=Even.  Default: None");

            Value16550PciUart2Bits = this.Config<int>("16550_PCI_UART2_BITS")
                .Prompt("16550 UART2 PCI number of bits")
                .Default(8)
                .Help("16550 UART2 PCI number of bits.  Default: 8");

            Value16550PciUart22stop = this.Config<int>("16550_PCI_UART2_2STOP")
                .Prompt("16550 UART2 PCI two stop bits")
                .Default(0)
                .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

            Value16550PciUart2Rxbufsize = this.Config<int>("16550_PCI_UART2_RXBUFSIZE")
                .Prompt("16550 UART2 PCI Rx buffer size")
                .Default(256)
                .Help("16550 UART2 PCI Rx buffer size.  Default: 256");

            Value16550PciUart2Txbufsize = this.Config<int>("16550_PCI_UART2_TXBUFSIZE")
                .Prompt("16550 UART2 PCI Tx buffer size")
                .Default(256)
                .Help("16550 UART2 PCI Tx buffer size.  Default: 256");
        }

        if (Value16550PciUart3.Value)
        {
            Value16550PciUart3Vendor = this.Config<Hex>("16550_PCI_UART3_VENDOR")
                .Prompt("16550 UART3 PCI vendor")
                .Default(static () => Symbols.Value16550PciUart2Vendor.Raw)
                .Help("PCI vendor number that will be associated with UART3");

            Value16550PciUart3Device = this.Config<Hex>("16550_PCI_UART3_DEVICE")
                .Prompt("16550 UART3 PCI device")
                .Default(static () => Symbols.Value16550PciUart2Device.Raw)
                .Help("PCI device number that will be associated with UART3");

            Value16550PciUart3Port = this.Config<int>("16550_PCI_UART3_PORT")
                .Prompt("16550 UART3 PCI port")
                .Default(3)
                .Help("Port in multi-port device. Starts from 0.\nMust be set to 0 for single port devices .");

            Value16550PciUart3Clock = this.Config<int>("16550_PCI_UART3_CLOCK")
                .Prompt("16550 UART3 PCI clock")
                .Default(static () => Symbols.Value16550PciUart2Clock.Raw);

            Value16550PciUart3Baud = this.Config<int>("16550_PCI_UART3_BAUD")
                .Prompt("16550 UART3 PCI BAUD")
                .Default(115200);

            Value16550PciUart3Parity = this.Config<int>("16550_PCI_UART3_PARITY")
                .Prompt("16550 UART3 PCI parity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("16550 UART3 PCI parity.  0=None, 1=Odd, 2=Even.  Default: None");

            Value16550PciUart3Bits = this.Config<int>("16550_PCI_UART3_BITS")
                .Prompt("16550 UART3 PCI number of bits")
                .Default(8)
                .Help("16550 UART3 PCI number of bits.  Default: 8");

            Value16550PciUart32stop = this.Config<int>("16550_PCI_UART3_2STOP")
                .Prompt("16550 UART3 PCI two stop bits")
                .Default(0)
                .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

            Value16550PciUart3Rxbufsize = this.Config<int>("16550_PCI_UART3_RXBUFSIZE")
                .Prompt("16550 UART3 PCI Rx buffer size")
                .Default(256)
                .Help("16550 UART3 PCI Rx buffer size.  Default: 256");

            Value16550PciUart3Txbufsize = this.Config<int>("16550_PCI_UART3_TXBUFSIZE")
                .Prompt("16550 UART3 PCI Tx buffer size")
                .Default(256)
                .Help("16550 UART3 PCI Tx buffer size.  Default: 256");
        }

        if (Value16550PciUart.Value && Symbols.Value16550NoSerialConsole.Value)
        {
            Value16550PciConsole = this.Config<bool>("16550_PCI_CONSOLE");
            if (Symbols.Value16550PciConsole.Value)
            {
                Symbols.SerialConsole.Value = true;
            }
        }

        if (Symbols.DevConsole.Value && Value16550PciUart.Value)
        {
            SelectedValue16550PciSerialConsole = this.Choice<Value16550PciSerialConsole>(choice =>
            {
                choice.Prompt("16550 PCI Serial Console");
                choice.Default(Value16550PciSerialConsole.NoSerialConsole);

                if (Value16550PciUart0.Value)
                {
                    choice.Option(Value16550PciSerialConsole.Uart0SerialConsole, "16550_PCI_UART0_SERIAL_CONSOLE", "16550 PCI UART0 serial console");
                    if (choice.Is(Value16550PciSerialConsole.Uart0SerialConsole))
                    {
                        Symbols.Value16550PciConsole.Value = true;
                    }
                }

                if (Value16550PciUart1.Value)
                {
                    choice.Option(Value16550PciSerialConsole.Uart1SerialConsole, "16550_PCI_UART1_SERIAL_CONSOLE", "16550 PCI UART1 serial console");
                    if (choice.Is(Value16550PciSerialConsole.Uart1SerialConsole))
                    {
                        Symbols.Value16550PciConsole.Value = true;
                    }
                }

                if (Value16550PciUart2.Value)
                {
                    choice.Option(Value16550PciSerialConsole.Uart2SerialConsole, "16550_PCI_UART2_SERIAL_CONSOLE", "16550 PCI UART2 serial console");
                    if (choice.Is(Value16550PciSerialConsole.Uart2SerialConsole))
                    {
                        Symbols.Value16550PciConsole.Value = true;
                    }
                }

                if (Value16550PciUart3.Value)
                {
                    choice.Option(Value16550PciSerialConsole.Uart3SerialConsole, "16550_PCI_UART3_SERIAL_CONSOLE", "16550 PCI UART3 serial console");
                    if (choice.Is(Value16550PciSerialConsole.Uart3SerialConsole))
                    {
                        Symbols.Value16550PciConsole.Value = true;
                    }
                }

                choice.Option(Value16550PciSerialConsole.NoSerialConsole, "16550_PCI_NO_SERIAL_CONSOLE", "No 16550 PCI serial console");
            });
        }
    }
}
