using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Tricore.Src.Tc4xx;

internal sealed class Tc4xxMenu : Menu
{
    public Tc4xxPeripheralSupportMenu PeripheralSupport { get; private set; } = null!;

    internal Tc4xxMenu()
    {
        this.Comment("TC4XX Configuration Options");

        PeripheralSupport = this.Add(new Tc4xxPeripheralSupportMenu());
    }
}

internal sealed class Tc4xxPeripheralSupportMenu : Menu
{
    public Config<bool> Tc4xxUart0 { get; private set; } = null!;

    internal Tc4xxPeripheralSupportMenu() : base("TC4XX Peripheral Support")
    {
        Tc4xxUart0 = this.Config<bool>("TC4XX_UART0")
            .Prompt("TC4XX UART0")
            .Default(true);
        if (Symbols.Tc4xxUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }
    }
}
