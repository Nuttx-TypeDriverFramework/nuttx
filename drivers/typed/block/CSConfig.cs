using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Block;

internal sealed class BlockMenu : Menu
{
    public Config<bool> OsBlock { get; private set; } = null!;

    internal BlockMenu()
    {
        OsBlock = this.Config<bool>("OS_BLOCK")
            .Default(false);
    }
}
