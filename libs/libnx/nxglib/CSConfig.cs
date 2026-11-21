using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libnx.Nxglib;

internal sealed class NxglibMenu : Menu
{
    public Config<bool> Nxglib { get; private set; } = null!;

    internal NxglibMenu()
    {
        Nxglib = this.Config<bool>("NXGLIB")
            .Default(false);
    }
}
