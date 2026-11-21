using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Dm320;

internal sealed class Dm320Menu : Menu
{
    public Dm320PeripheralSelectionsMenu PeripheralSelections { get; private set; } = null!;

    internal Dm320Menu()
    {
        if (Symbols.ArchChipDm320.Value)
        {
            this.Comment("DM320 Configuration Options");

            PeripheralSelections = this.Add(new Dm320PeripheralSelectionsMenu());
        }
    }
}

internal sealed class Dm320PeripheralSelectionsMenu : Menu
{
    public Config<bool> Dm320Uart0 { get; private set; } = null!;
    public Config<bool> Dm320Uart1 { get; private set; } = null!;

    internal Dm320PeripheralSelectionsMenu() : base("DM320 Peripheral Selections")
    {
        Dm320Uart0 = this.Config<bool>("DM320_UART0")
            .Default(true);
        if (Symbols.Dm320Uart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
        }

        Dm320Uart1 = this.Config<bool>("DM320_UART1")
            .Default(true);
        if (Symbols.Dm320Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
        }
    }
}
