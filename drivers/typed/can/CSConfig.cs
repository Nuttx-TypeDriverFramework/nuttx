using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Can;

internal sealed class CanMenu : Menu
{
    public Config<bool> OsCan { get; private set; } = null!;

    internal CanMenu()
    {
        OsCan = this.Config<bool>("OS_CAN")
            .Default(false);
    }
}
