using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Block;

internal sealed class BlockMenu : Menu
{
    public Config<bool> OsBlock { get; private set; } = null!;
    public Config<bool> OsBlockAutomount { get; private set; } = null!;

    internal BlockMenu()
    {
        OsBlock = this.Config<bool>("OS_BLOCK")
            .Default(false);

        if (OsBlock.Value && !Symbols.DisableMountpoint.Value)
        {
            OsBlockAutomount = this.Config<bool>("OS_BLOCK_AUTOMOUNT")
                .Prompt("Event-driven block device auto-mount service")
                .Default(false)
                .Help("Automatically mount and unmount removable VFS-exported block devices on interrupt-driven media hot-plug events.");
        }
    }
}
