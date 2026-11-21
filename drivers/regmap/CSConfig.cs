using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Regmap;

internal sealed class RegmapMenu : Menu
{
    public Config<bool> Regmap { get; private set; } = null!;

    internal RegmapMenu()
    {
        Regmap = this.Config<bool>("REGMAP", isMenu: true)
            .Prompt("Regmap Subsystems Support")
            .Default(false)
            .Help("This selection enables building of the regmap subsystems.\nSee include/nuttx/regmap/regmap.h for further regmpap subsystems information.");
    }
}
