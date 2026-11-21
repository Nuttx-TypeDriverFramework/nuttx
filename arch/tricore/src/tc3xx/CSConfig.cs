using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Tricore.Src.Tc3xx;

internal sealed class Tc3xxMenu : Menu
{
    public Tc3xxPeripheralSupportMenu PeripheralSupport { get; private set; } = null!;

    internal Tc3xxMenu()
    {
        this.Comment("TC3XX Configuration Options");

        PeripheralSupport = this.Add(new Tc3xxPeripheralSupportMenu());
    }
}

internal sealed class Tc3xxPeripheralSupportMenu : Menu
{
    public Config<bool> Tc3xxUart0 { get; private set; } = null!;

    internal Tc3xxPeripheralSupportMenu() : base("TC3XX Peripheral Support")
    {
        Tc3xxUart0 = this.Config<bool>("TC3XX_UART0")
            .Prompt("TC3XX UART0")
            .Default(true);
        if (Symbols.Tc3xxUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }
    }
}
