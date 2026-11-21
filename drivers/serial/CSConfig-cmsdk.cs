using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial;

internal sealed class SerialCmsdkMenu : Menu
{
    public enum CmsdkSerialConsole { Uart0SerialConsole, Uart1SerialConsole, Uart2SerialConsole, NoSerialConsole }
    public Config<bool> CmsdkUart0 { get; private set; } = null!;
    public Config<Hex> CmsdkUart0Base { get; private set; } = null!;
    public Config<int> CmsdkUart0Clock { get; private set; } = null!;
    public Config<int> CmsdkUart0TxIrq { get; private set; } = null!;
    public Config<int> CmsdkUart0RxIrq { get; private set; } = null!;
    public Config<int> CmsdkUart0OvIrq { get; private set; } = null!;
    public Config<int> CmsdkUart0Baud { get; private set; } = null!;
    public Config<int> CmsdkUart0Rxbufsize { get; private set; } = null!;
    public Config<int> CmsdkUart0Txbufsize { get; private set; } = null!;
    public Config<bool> CmsdkUart1 { get; private set; } = null!;
    public Config<Hex> CmsdkUart1Base { get; private set; } = null!;
    public Config<int> CmsdkUart1Clock { get; private set; } = null!;
    public Config<int> CmsdkUart1TxIrq { get; private set; } = null!;
    public Config<int> CmsdkUart1RxIrq { get; private set; } = null!;
    public Config<int> CmsdkUart1OvIrq { get; private set; } = null!;
    public Config<int> CmsdkUart1Baud { get; private set; } = null!;
    public Config<int> CmsdkUart1Rxbufsize { get; private set; } = null!;
    public Config<int> CmsdkUart1Txbufsize { get; private set; } = null!;
    public Config<bool> CmsdkUart2 { get; private set; } = null!;
    public Config<Hex> CmsdkUart2Base { get; private set; } = null!;
    public Config<Hex> CmsdkUart2Clock { get; private set; } = null!;
    public Config<int> CmsdkUart2TxIrq { get; private set; } = null!;
    public Config<int> CmsdkUart2RxIrq { get; private set; } = null!;
    public Config<int> CmsdkUart2OvIrq { get; private set; } = null!;
    public Config<int> CmsdkUart2Baud { get; private set; } = null!;
    public Config<int> CmsdkUart2Rxbufsize { get; private set; } = null!;
    public Config<int> CmsdkUart2Txbufsize { get; private set; } = null!;
    public Choice<CmsdkSerialConsole> SelectedCmsdkSerialConsole { get; private set; } = null!;

    internal SerialCmsdkMenu()
    {
        if (Symbols.CmsdkUart.Value)
        {
            CmsdkUart0 = this.Config<bool>("CMSDK_UART0")
                .Prompt("CMSDK UART0")
                .Default(false);

            if (CmsdkUart0.Value)
            {
                CmsdkUart0Base = this.Config<Hex>("CMSDK_UART0_BASE")
                    .Prompt("CMSDK UART0 base address");

                CmsdkUart0Clock = this.Config<int>("CMSDK_UART0_CLOCK")
                    .Prompt("CMSDK UART0 clock");

                CmsdkUart0TxIrq = this.Config<int>("CMSDK_UART0_TX_IRQ")
                    .Prompt("CMSDK UART0 TX IRQ number");

                CmsdkUart0RxIrq = this.Config<int>("CMSDK_UART0_RX_IRQ")
                    .Prompt("CMSDK UART0 RX IRQ number");

                CmsdkUart0OvIrq = this.Config<int>("CMSDK_UART0_OV_IRQ")
                    .Prompt("CMSDK UART0 OVERRUN IRQ number");

                CmsdkUart0Baud = this.Config<int>("CMSDK_UART0_BAUD")
                    .Prompt("CMSDK UART0 BAUD")
                    .Default(115200);

                CmsdkUart0Rxbufsize = this.Config<int>("CMSDK_UART0_RXBUFSIZE")
                    .Prompt("CMSDK UART0 RX buffer size")
                    .Default(256)
                    .Help("CMSDK UART0 RX buffer size.  Default: 256");

                CmsdkUart0Txbufsize = this.Config<int>("CMSDK_UART0_TXBUFSIZE")
                    .Prompt("CMSDK UART0 TX buffer size")
                    .Default(256)
                    .Help("CMSDK UART0 TX buffer size.  Default: 256");
            }

            CmsdkUart1 = this.Config<bool>("CMSDK_UART1")
                .Prompt("CMSDK UART1")
                .Default(false);

            if (CmsdkUart1.Value)
            {
                CmsdkUart1Base = this.Config<Hex>("CMSDK_UART1_BASE")
                    .Prompt("CMSDK UART1 base address");

                CmsdkUart1Clock = this.Config<int>("CMSDK_UART1_CLOCK")
                    .Prompt("CMSDK UART1 clock");

                CmsdkUart1TxIrq = this.Config<int>("CMSDK_UART1_TX_IRQ")
                    .Prompt("CMSDK UART1 TX IRQ number");

                CmsdkUart1RxIrq = this.Config<int>("CMSDK_UART1_RX_IRQ")
                    .Prompt("CMSDK UART1 RX IRQ number");

                CmsdkUart1OvIrq = this.Config<int>("CMSDK_UART1_OV_IRQ")
                    .Prompt("CMSDK UART1 OVERRUN IRQ number");

                CmsdkUart1Baud = this.Config<int>("CMSDK_UART1_BAUD")
                    .Prompt("CMSDK UART1 BAUD")
                    .Default(115200);

                CmsdkUart1Rxbufsize = this.Config<int>("CMSDK_UART1_RXBUFSIZE")
                    .Prompt("CMSDK UART1 RX buffer size")
                    .Default(256)
                    .Help("CMSDK UART1 RX buffer size.  Default: 256");

                CmsdkUart1Txbufsize = this.Config<int>("CMSDK_UART1_TXBUFSIZE")
                    .Prompt("CMSDK UART1 TX buffer size")
                    .Default(256)
                    .Help("CMSDK UART1 TX buffer size.  Default: 256");
            }

            CmsdkUart2 = this.Config<bool>("CMSDK_UART2")
                .Prompt("CMSDK UART2")
                .Default(false);

            if (CmsdkUart2.Value)
            {
                CmsdkUart2Base = this.Config<Hex>("CMSDK_UART2_BASE")
                    .Prompt("CMSDK UART2 base address");

                CmsdkUart2Clock = this.Config<Hex>("CMSDK_UART2_CLOCK")
                    .Prompt("CMSDK UART2 clock");

                CmsdkUart2TxIrq = this.Config<int>("CMSDK_UART2_TX_IRQ")
                    .Prompt("CMSDK UART2 TX IRQ number");

                CmsdkUart2RxIrq = this.Config<int>("CMSDK_UART2_RX_IRQ")
                    .Prompt("CMSDK UART2 RX IRQ number");

                CmsdkUart2OvIrq = this.Config<int>("CMSDK_UART2_OV_IRQ")
                    .Prompt("CMSDK UART2 OVERRUN IRQ number");

                CmsdkUart2Baud = this.Config<int>("CMSDK_UART2_BAUD")
                    .Prompt("CMSDK UART2 BAUD")
                    .Default(115200);

                CmsdkUart2Rxbufsize = this.Config<int>("CMSDK_UART2_RXBUFSIZE")
                    .Prompt("CMSDK UART2 RX buffer size")
                    .Default(256)
                    .Help("CMSDK UART2 RX buffer size.  Default: 256");

                CmsdkUart2Txbufsize = this.Config<int>("CMSDK_UART2_TXBUFSIZE")
                    .Prompt("CMSDK UART2 TX buffer size")
                    .Default(256)
                    .Help("CMSDK UART2 TX buffer size.  Default: 256");
            }

            if (Symbols.DevConsole.Value)
            {
                SelectedCmsdkSerialConsole = this.Choice<CmsdkSerialConsole>(choice =>
                {
                    choice.Prompt("CMSDK Serial Console");
                    choice.Default(CmsdkSerialConsole.NoSerialConsole);

                    if (CmsdkUart0.Value)
                    {
                        choice.Option(CmsdkSerialConsole.Uart0SerialConsole, "CMSDK_UART0_SERIAL_CONSOLE", "CMSDK UART0 serial console");
                        if (choice.Is(CmsdkSerialConsole.Uart0SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (CmsdkUart1.Value)
                    {
                        choice.Option(CmsdkSerialConsole.Uart1SerialConsole, "CMSDK_UART1_SERIAL_CONSOLE", "CMSDK UART1 serial console");
                        if (choice.Is(CmsdkSerialConsole.Uart1SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (CmsdkUart2.Value)
                    {
                        choice.Option(CmsdkSerialConsole.Uart2SerialConsole, "CMSDK_UART2_SERIAL_CONSOLE", "CMSDK UART2 serial console");
                        if (choice.Is(CmsdkSerialConsole.Uart2SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    choice.Option(CmsdkSerialConsole.NoSerialConsole, "CMSDK_NO_SERIAL_CONSOLE", "No CMSDK serial console");
                });
            }
        }
    }
}
