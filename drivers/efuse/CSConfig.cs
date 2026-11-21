using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Efuse;

internal sealed class EfuseMenu : Menu
{
    public Config<bool> Efuse { get; private set; } = null!;

    internal EfuseMenu()
    {
        Efuse = this.Config<bool>("EFUSE", isMenu: true)
            .Prompt("EFUSE support")
            .Default(false)
            .Help("This directory holds implementations of EFUSE subsystem.");
    }
}
