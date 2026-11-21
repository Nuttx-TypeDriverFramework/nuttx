using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Pinctrl;

internal sealed class PinctrlMenu : Menu
{
    public PinctrlSupportMenu Support { get; private set; } = null!;

    internal PinctrlMenu()
    {
        Support = this.Add(new PinctrlSupportMenu());
    }
}

internal sealed class PinctrlSupportMenu : Menu
{
    public Config<bool> Pinctrl { get; private set; } = null!;

    internal PinctrlSupportMenu() : base("Pinctrl Support")
    {
        Pinctrl = this.Config<bool>("PINCTRL")
            .Prompt("PINCTRL Driver Support")
            .Default(false)
            .Help("This selection enables selection of common PINCTRL options.  This option\nshould be enabled by all platforms that support PINCTRL interfaces.\nSee include/nuttx/pinctrl/pinctrl.h for further PINCTRL driver information.");
    }
}
