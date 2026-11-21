using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial;

internal sealed class SerialPl011Menu : Menu
{
    public Config<bool> Uart0Pl011 { get; private set; } = null!;
    public Config<Hex> Uart0Base { get; private set; } = null!;
    public Config<int> Uart0Irq { get; private set; } = null!;
    public Config<int> Uart0ClkFreq { get; private set; } = null!;
    public Config<bool> Uart1Pl011 { get; private set; } = null!;
    public Config<Hex> Uart1Base { get; private set; } = null!;
    public Config<int> Uart1Irq { get; private set; } = null!;
    public Config<int> Uart1ClkFreq { get; private set; } = null!;
    public Config<bool> Uart2Pl011 { get; private set; } = null!;
    public Config<Hex> Uart2Base { get; private set; } = null!;
    public Config<int> Uart2Irq { get; private set; } = null!;
    public Config<int> Uart2ClkFreq { get; private set; } = null!;
    public Config<bool> Uart3Pl011 { get; private set; } = null!;
    public Config<Hex> Uart3Base { get; private set; } = null!;
    public Config<int> Uart3Irq { get; private set; } = null!;
    public Config<int> Uart3ClkFreq { get; private set; } = null!;
    public Config<bool> UartPl011Platformif { get; private set; } = null!;

    internal SerialPl011Menu()
    {
        if (Symbols.UartPl011.Value)
        {
            Uart0Pl011 = this.Config<bool>("UART0_PL011")
                .Prompt("UART0 PL011")
                .Default(false);
            if (Symbols.Uart0Pl011.Value)
            {
                Symbols.Uart0Serialdriver.Value = true;
            }

            if (Uart0Pl011.Value)
            {
                Uart0Base = this.Config<Hex>("UART0_BASE")
                    .Prompt("UART0 base address");

                Uart0Irq = this.Config<int>("UART0_IRQ")
                    .Prompt("PL011 UART0 IRQ number");

                Uart0ClkFreq = this.Config<int>("UART0_CLK_FREQ")
                    .Prompt("PL011 UART0 clock frequency")
                    .Default(24000000);
            }

            Uart1Pl011 = this.Config<bool>("UART1_PL011")
                .Prompt("UART1 PL011")
                .Default(false);
            if (Symbols.Uart1Pl011.Value)
            {
                Symbols.Uart1Serialdriver.Value = true;
            }

            if (Uart1Pl011.Value)
            {
                Uart1Base = this.Config<Hex>("UART1_BASE")
                    .Prompt("UART1 base address");

                Uart1Irq = this.Config<int>("UART1_IRQ")
                    .Prompt("PL011 UART1 IRQ number");

                Uart1ClkFreq = this.Config<int>("UART1_CLK_FREQ")
                    .Prompt("PL011 UART1 clock frequency")
                    .Default(24000000);
            }

            Uart2Pl011 = this.Config<bool>("UART2_PL011")
                .Prompt("UART2 PL011")
                .Default(false);
            if (Symbols.Uart2Pl011.Value)
            {
                Symbols.Uart2Serialdriver.Value = true;
            }

            if (Uart2Pl011.Value)
            {
                Uart2Base = this.Config<Hex>("UART2_BASE")
                    .Prompt("UART2 base address");

                Uart2Irq = this.Config<int>("UART2_IRQ")
                    .Prompt("PL011 UART2 IRQ number");

                Uart2ClkFreq = this.Config<int>("UART2_CLK_FREQ")
                    .Prompt("PL011 UART2 clock frequency")
                    .Default(24000000);
            }

            Uart3Pl011 = this.Config<bool>("UART3_PL011")
                .Prompt("UART3 PL011")
                .Default(false);
            if (Symbols.Uart3Pl011.Value)
            {
                Symbols.Uart3Serialdriver.Value = true;
            }

            if (Uart3Pl011.Value)
            {
                Uart3Base = this.Config<Hex>("UART3_BASE")
                    .Prompt("UART3 base address");

                Uart3Irq = this.Config<int>("UART3_IRQ")
                    .Prompt("PL011 UART3 IRQ number");

                Uart3ClkFreq = this.Config<int>("UART3_CLK_FREQ")
                    .Prompt("PL011 UART3 clock frequency")
                    .Default(24000000);
            }

            UartPl011Platformif = this.Config<bool>("UART_PL011_PLATFORMIF")
                .Prompt("PL011 platform interface")
                .Default(false);
        }
    }
}
