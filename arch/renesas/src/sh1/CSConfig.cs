using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Renesas.Src.Sh1;

internal sealed class Sh1Menu : Menu
{
    public Sh1PeripheralSelectionsMenu PeripheralSelections { get; private set; } = null!;

    internal Sh1Menu()
    {
        if (Symbols.ArchSh1.Value)
        {
            this.Comment("SH-1 Configuration Options");

            PeripheralSelections = this.Add(new Sh1PeripheralSelectionsMenu());
        }
    }
}

internal sealed class Sh1PeripheralSelectionsMenu : Menu
{
    public Config<bool> Sh1Dmac0 { get; private set; } = null!;
    public Config<bool> Sh1Dmac1 { get; private set; } = null!;
    public Config<bool> Sh1Dmac2 { get; private set; } = null!;
    public Config<bool> Sh1Dmac3 { get; private set; } = null!;
    public Config<bool> Sh1Itu1 { get; private set; } = null!;
    public Config<bool> Sh1Itu2 { get; private set; } = null!;
    public Config<bool> Sh1Itu3 { get; private set; } = null!;
    public Config<bool> Sh1Itu4 { get; private set; } = null!;
    public Config<bool> Sh1Sci0 { get; private set; } = null!;
    public Config<bool> Sh1Sci1 { get; private set; } = null!;
    public Config<bool> Sh1Pcu { get; private set; } = null!;
    public Config<bool> Sh1Ad { get; private set; } = null!;
    public Config<bool> Sh1Wdt { get; private set; } = null!;
    public Config<bool> Sh1Cmi { get; private set; } = null!;

    internal Sh1PeripheralSelectionsMenu() : base("SH-1 Peripheral Selections")
    {
        Sh1Dmac0 = this.Config<bool>("SH1_DMAC0")
            .Prompt("DMAC0")
            .Default(false);

        Sh1Dmac1 = this.Config<bool>("SH1_DMAC1")
            .Prompt("DMAC1")
            .Default(false);

        Sh1Dmac2 = this.Config<bool>("SH1_DMAC2")
            .Prompt("DMAC2")
            .Default(false);

        Sh1Dmac3 = this.Config<bool>("SH1_DMAC3")
            .Prompt("DMAC3")
            .Default(false);

        Sh1Itu1 = this.Config<bool>("SH1_ITU1")
            .Prompt("ITU2")
            .Default(false);

        Sh1Itu2 = this.Config<bool>("SH1_ITU2")
            .Prompt("ITU2")
            .Default(false);

        Sh1Itu3 = this.Config<bool>("SH1_ITU3")
            .Prompt("ITU3")
            .Default(false);

        Sh1Itu4 = this.Config<bool>("SH1_ITU4")
            .Prompt("ITU4")
            .Default(false);

        Sh1Sci0 = this.Config<bool>("SH1_SCI0")
            .Prompt("SCI0")
            .Default(false);
        if (Symbols.Sh1Sci0.Value)
        {
            Symbols.Sci0Serialdriver.Value = true;
        }

        Sh1Sci1 = this.Config<bool>("SH1_SCI1")
            .Prompt("SCI1")
            .Default(false);
        if (Symbols.Sh1Sci1.Value)
        {
            Symbols.Sci1Serialdriver.Value = true;
        }

        Sh1Pcu = this.Config<bool>("SH1_PCU")
            .Prompt("PCU")
            .Default(false);

        Sh1Ad = this.Config<bool>("SH1_AD")
            .Prompt("AD")
            .Default(false);

        Sh1Wdt = this.Config<bool>("SH1_WDT")
            .Prompt("WDT")
            .Default(false);

        Sh1Cmi = this.Config<bool>("SH1_CMI")
            .Prompt("CMI")
            .Default(false);
    }
}
