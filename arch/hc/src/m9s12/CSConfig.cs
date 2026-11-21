using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Hc.Src.M9s12;

internal sealed class M9s12Menu : Menu
{
    public M9s12PeripheralSelectionMenu PeripheralSelection { get; private set; } = null!;
    public M9s12Hsc12BuildOptionsMenu Hsc12BuildOptions { get; private set; } = null!;
    public Config<bool> Hcs12Gpioirq { get; private set; } = null!;

    internal M9s12Menu()
    {
        if (Symbols.ArchHsc12.Value)
        {
            this.Comment("M9S12 Configuration Options");

            PeripheralSelection = this.Add(new M9s12PeripheralSelectionMenu());

            Hsc12BuildOptions = this.Add(new M9s12Hsc12BuildOptionsMenu());

            if (Symbols.Experimental.Value)
            {
                Hcs12Gpioirq = this.Config<bool>("HCS12_GPIOIRQ")
                    .Prompt("GPIO interrupt support")
                    .Default(false)
                    .Help("Enable support for GPIO interrupts (not implemented)");
            }
        }
    }
}

internal sealed class M9s12PeripheralSelectionMenu : Menu
{
    public Config<bool> Hcs12Sci0 { get; private set; } = null!;
    public Config<bool> Hcs12Sci1 { get; private set; } = null!;

    internal M9s12PeripheralSelectionMenu() : base("M9S12 Peripheral Selection")
    {
        Hcs12Sci0 = this.Config<bool>("HCS12_SCI0")
            .Prompt("SCI0")
            .Default(false);
        if (Symbols.Hcs12Sci0.Value)
        {
            Symbols.Sci0Serialdriver.Value = true;
        }

        Hcs12Sci1 = this.Config<bool>("HCS12_SCI1")
            .Prompt("SCI1")
            .Default(false);
        if (Symbols.Hcs12Sci1.Value)
        {
            Symbols.Sci1Serialdriver.Value = true;
        }
    }
}

internal sealed class M9s12Hsc12BuildOptionsMenu : Menu
{
    public Config<bool> Hcs12Serialmon { get; private set; } = null!;
    public Config<bool> Hcs12Nonbanked { get; private set; } = null!;

    internal M9s12Hsc12BuildOptionsMenu() : base("HSC12 Build Options")
    {
        Hcs12Serialmon = this.Config<bool>("HCS12_SERIALMON")
            .Prompt("Freescale serial bootloader")
            .Default(false)
            .Help("Indicates that the target systems uses the Freescale serial\nbootloader.");

        Hcs12Nonbanked = this.Config<bool>("HCS12_NONBANKED")
            .Prompt("Non-banked")
            .Default(false)
            .Help("Indicates that the target systems does not support banking.\nOnly short calls are made; one fixed page is presented in the\npaging window.  Only 48Kb of FLASH is usable in this configuration:\npages 3e, 3d, then 3f will appear as a contiguous address space\nin memory.");
    }
}
