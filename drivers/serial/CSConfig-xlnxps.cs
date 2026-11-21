using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial;

internal sealed class SerialXlnxpsMenu : Menu
{
    public enum XlnxpsSerialConsole { UartXlnxps0SerialConsole, XlnxpsNoSerialConsole }
    public Config<bool> UartXlnxpsPolling { get; private set; } = null!;
    public Config<bool> XlnxpsSerialDisableReordering { get; private set; } = null!;
    public Config<bool> UartXlnxps0 { get; private set; } = null!;
    public Config<Hex> UartXlnxps0Base { get; private set; } = null!;
    public Config<int> UartXlnxps0Clock { get; private set; } = null!;
    public Config<int> UartXlnxps0Irq { get; private set; } = null!;
    public Config<int> UartXlnxps0Baud { get; private set; } = null!;
    public Config<int> UartXlnxps0Parity { get; private set; } = null!;
    public Config<int> UartXlnxps0Bits { get; private set; } = null!;
    public Config<int> UartXlnxps02stop { get; private set; } = null!;
    public Config<int> UartXlnxps0RxTrigger { get; private set; } = null!;
    public Config<int> UartXlnxps0Rxbufsize { get; private set; } = null!;
    public Config<int> UartXlnxps0Txbufsize { get; private set; } = null!;
    public Config<bool> UartXlnxps0Iflowcontrol { get; private set; } = null!;
    public Config<bool> UartXlnxps0Oflowcontrol { get; private set; } = null!;
    public Choice<XlnxpsSerialConsole> SelectedXlnxpsSerialConsole { get; private set; } = null!;
    public Config<bool> XlnxpsSupressConfig { get; private set; } = null!;
    public Config<bool> XlnxpsSupressInitialConfig { get; private set; } = null!;
    public Config<bool> SerialUartArchMmio { get; private set; } = null!;
    public Config<bool> SerialUartArchIoctl { get; private set; } = null!;

    internal SerialXlnxpsMenu()
    {
        if (Symbols.UartXlnxps.Value)
        {
            UartXlnxpsPolling = this.Config<bool>("UART_XLNXPS_POLLING")
                .Prompt("Force polling mode for TX")
                .Default(false)
                .Help("Force using polling mode for transmission. This avoids using TX interrupts\nand potentially reduces interrupt latency, at the cost of blocking execution\nduring transmission.");

            XlnxpsSerialDisableReordering = this.Config<bool>("XLNXPS_SERIAL_DISABLE_REORDERING")
                .Prompt("Disable reordering of ttySx devices.")
                .Default(false)
                .Help("NuttX per default reorders the serial ports (/dev/ttySx) so that the\nconsole is always on /dev/ttyS0. If more than one UART is in use this\ncan, however, have the side-effect that all port mappings\n(hardware USART1 -> /dev/ttyS0) change if the console is moved to another\nUART.  This option disables that re-ordering for XLNXPS UARTs.");

            UartXlnxps0 = this.Config<bool>("UART_XLNXPS0")
                .Prompt("XLNXPS UART0")
                .Default(false);

            if (UartXlnxps0.Value)
            {
                UartXlnxps0Base = this.Config<Hex>("UART_XLNXPS0_BASE")
                    .Prompt("XLNXPS UART0 base address")
                    .Default(static () => RuleValue.From("0x0"));

                UartXlnxps0Clock = this.Config<int>("UART_XLNXPS0_CLOCK")
                    .Prompt("XLNXPS UART0 clock")
                    .Default(0);

                UartXlnxps0Irq = this.Config<int>("UART_XLNXPS0_IRQ")
                    .Prompt("XLNXPS UART0 IRQ number")
                    .Default(0);

                UartXlnxps0Baud = this.Config<int>("UART_XLNXPS0_BAUD")
                    .Prompt("XLNXPS UART0 BAUD")
                    .Default(115200);

                UartXlnxps0Parity = this.Config<int>("UART_XLNXPS0_PARITY")
                    .Prompt("XLNXPS UART0 parity")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("XLNXPS UART0 parity.  0=None, 1=Odd, 2=Even.  Default: None");

                UartXlnxps0Bits = this.Config<int>("UART_XLNXPS0_BITS")
                    .Prompt("XLNXPS UART0 number of bits")
                    .Default(8)
                    .Help("XLNXPS UART0 number of bits.  Default: 8");

                UartXlnxps02stop = this.Config<int>("UART_XLNXPS0_2STOP")
                    .Prompt("XLNXPS UART0 two stop bits")
                    .Default(0)
                    .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

                UartXlnxps0RxTrigger = this.Config<int>("UART_XLNXPS0_RX_TRIGGER")
                    .Prompt("XLNXPS UART0 RX interrupt trigger level")
                    .Default(2)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));

                UartXlnxps0Rxbufsize = this.Config<int>("UART_XLNXPS0_RXBUFSIZE")
                    .Prompt("XLNXPS UART0 Rx buffer size")
                    .Default(256)
                    .Help("XLNXPS UART0 Rx buffer size.  Default: 256");

                UartXlnxps0Txbufsize = this.Config<int>("UART_XLNXPS0_TXBUFSIZE")
                    .Prompt("XLNXPS UART0 Tx buffer size")
                    .Default(256)
                    .Help("XLNXPS UART0 Tx buffer size.  Default: 256");

                UartXlnxps0Iflowcontrol = this.Config<bool>("UART_XLNXPS0_IFLOWCONTROL")
                    .Prompt("XLNXPS UART0 RTS flow control")
                    .Default(false)
                    .Help("Enable XLNXPS UART0 RTS flow control");
                if (Symbols.UartXlnxps0Iflowcontrol.Value)
                {
                    Symbols.SerialIflowcontrol.Value = true;
                }

                UartXlnxps0Oflowcontrol = this.Config<bool>("UART_XLNXPS0_OFLOWCONTROL")
                    .Prompt("XLNXPS UART0 CTS flow control")
                    .Default(false)
                    .Help("Enable XLNXPS UART0 CTS flow control");
                if (Symbols.UartXlnxps0Oflowcontrol.Value)
                {
                    Symbols.SerialOflowcontrol.Value = true;
                }
            }

            if (Symbols.DevConsole.Value)
            {
                SelectedXlnxpsSerialConsole = this.Choice<XlnxpsSerialConsole>(choice =>
                {
                    choice.Prompt("XLNXPS Serial Console");
                    choice.Default(XlnxpsSerialConsole.XlnxpsNoSerialConsole);

                    if (UartXlnxps0.Value)
                    {
                        choice.Option(XlnxpsSerialConsole.UartXlnxps0SerialConsole, "UART_XLNXPS0_SERIAL_CONSOLE", "XLNXPS UART0 serial console");
                        if (choice.Is(XlnxpsSerialConsole.UartXlnxps0SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    choice.Option(XlnxpsSerialConsole.XlnxpsNoSerialConsole, "XLNXPS_NO_SERIAL_CONSOLE", "No XLNXPS serial console");
                });
            }

            XlnxpsSupressConfig = this.Config<bool>("XLNXPS_SUPRESS_CONFIG")
                .Prompt("Suppress XLNXPS configuration")
                .Default(false);

            if (!XlnxpsSupressConfig.Value)
            {
                XlnxpsSupressInitialConfig = this.Config<bool>("XLNXPS_SUPRESS_INITIAL_CONFIG")
                    .Prompt("Suppress initial XLNXPS configuration")
                    .Default(false)
                    .Help("This option is useful, for example, if you are using a bootloader\nthat configures the UART_XLNXPS.  In that case, you may want to\njust leave the existing console configuration in place.  Default: n");
            }

            SerialUartArchMmio = this.Config<bool>("SERIAL_UART_ARCH_MMIO")
                .Prompt("Platform access register through the memory mapping")
                .Default(false);

            SerialUartArchIoctl = this.Config<bool>("SERIAL_UART_ARCH_IOCTL")
                .Prompt("Platform has own custom IOCTL")
                .Default(false);
        }
    }
}
