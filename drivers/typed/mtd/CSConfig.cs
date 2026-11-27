using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Mtd;

internal sealed class MtdMenu : Menu
{
    public Config<bool> OsMtd { get; private set; } = null!;

    internal MtdMenu()
    {
        OsMtd = this.Config<bool>("OS_MTD")
            .Default(false);
    }
}
