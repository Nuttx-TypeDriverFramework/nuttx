using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Renesas.Src.M16c;

internal sealed class M16cMenu : Menu
{
    public Config<bool> M16cUart0 { get; private set; } = null!;
    public Config<bool> M16cUart1 { get; private set; } = null!;
    public Config<bool> M16cUart2 { get; private set; } = null!;

    internal M16cMenu()
    {
        if (Symbols.ArchM16c.Value)
        {
            M16cUart0 = this.Config<bool>("M16C_UART0")
                .Prompt("UART0")
                .Default(false);
            if (Symbols.M16cUart0.Value)
            {
                Symbols.Uart0Serialdriver.Value = true;
            }

            M16cUart1 = this.Config<bool>("M16C_UART1")
                .Prompt("UART1")
                .Default(false);
            if (Symbols.M16cUart1.Value)
            {
                Symbols.Uart1Serialdriver.Value = true;
            }

            M16cUart2 = this.Config<bool>("M16C_UART2")
                .Prompt("UART2")
                .Default(false);
            if (Symbols.M16cUart2.Value)
            {
                Symbols.Uart2Serialdriver.Value = true;
            }
        }
    }
}
