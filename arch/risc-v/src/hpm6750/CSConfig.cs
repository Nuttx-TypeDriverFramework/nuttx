using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Hpm6750;

internal sealed class Hpm6750Menu : Menu
{
    public Hpm6750PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;

    internal Hpm6750Menu()
    {
        this.Comment("HPM6750 Configuration Options");

        PeripheralSupport = this.Add(new Hpm6750PeripheralSupportMenu());
    }
}

internal sealed class Hpm6750PeripheralSupportMenu : Menu
{
    public Config<bool> Hpm6750HaveUart0 { get; private set; } = null!;
    public Config<bool> Hpm6750Uart0 { get; private set; } = null!;

    internal Hpm6750PeripheralSupportMenu() : base("HPM6750 Peripheral Support")
    {
        Hpm6750HaveUart0 = this.Config<bool>("HPM6750_HAVE_UART0")
            .Default(true);
        if (Symbols.Hpm6750HaveUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Hpm6750Uart0 = this.Config<bool>("HPM6750_UART0")
            .Prompt("UART0")
            .Default(true);
        if (Symbols.Hpm6750Uart0.Value)
        {
            Symbols.ArchHaveUart0.Raw = "y";
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.Hpm6750Uart.Raw = "y";
        }
    }
}
