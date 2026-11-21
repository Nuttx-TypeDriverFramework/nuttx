using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Ceva.Src.Xc5;

internal sealed class Xc5Menu : Menu
{
    public Config<bool> Xc5PsuEnable { get; private set; } = null!;

    internal Xc5Menu()
    {
        this.Comment("XC5 Configuration Options");

        Xc5PsuEnable = this.Config<bool>("XC5_PSU_ENABLE")
            .Prompt("Enable power management of XC5")
            .Help("Doze or idle mode of xc5 power management.");
    }
}
