using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Wdt;

internal sealed class WdtMenu : Menu
{
    public Config<bool> OsWdt { get; private set; } = null!;

    internal WdtMenu()
    {
        OsWdt = this.Config<bool>("OS_WDT")
            .Default(false);
    }
}
