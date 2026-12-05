using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Block;

internal sealed class BlockMenu : Menu
{
    public Config<bool> OsBlock { get; private set; } = null!;
    public Config<int> OsBlockMaxMediaWatchers { get; private set; } = null!;
    public Config<bool> OsBlockAutomount { get; private set; } = null!;
    public Config<int> OsBlockAutomountPathMax { get; private set; } = null!;
    public Config<int> OsBlockAutomountStacksize { get; private set; } = null!;
    public Config<int> OsBlockAutomountPriority { get; private set; } = null!;

    internal BlockMenu()
    {
        OsBlock = this.Config<bool>("OS_BLOCK")
            .Default(false);

        if (OsBlock.Value)
        {
            OsBlockMaxMediaWatchers = this.Config<int>("OS_BLOCK_MAX_MEDIA_WATCHERS")
                .Prompt("Maximum concurrent block media watchers")
                .Default(8)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("64"))
                .Help("Maximum number of media hot-plug listeners that may be registered concurrently per block device.");
        }

        if (OsBlock.Value && !Symbols.DisableMountpoint.Value)
        {
            OsBlockAutomount = this.Config<bool>("OS_BLOCK_AUTOMOUNT")
                .Prompt("Event-driven block device auto-mount service")
                .Default(false)
                .Help("Automatically mount and unmount removable VFS-exported block devices on interrupt-driven media hot-plug events.");

            if (OsBlockAutomount.Value)
            {
                OsBlockAutomountPathMax = this.Config<int>("OS_BLOCK_AUTOMOUNT_PATH_MAX")
                    .Prompt("Maximum auto-mount path buffer size (bytes)")
                    .Default(64)
                    .Range(static () => RuleValue.From("16"), static () => RuleValue.From("256"))
                    .Help("Maximum buffer capacity in bytes (including NUL terminator) for block device and mount point paths.");

                OsBlockAutomountStacksize = this.Config<int>("OS_BLOCK_AUTOMOUNT_STACKSIZE")
                    .Prompt("Auto-mount worker thread stack size (bytes)")
                    .Default(4096)
                    .Range(static () => RuleValue.From("2048"), static () => RuleValue.From("16384"))
                    .Help("Stack size in bytes for the block auto-mount kernel worker thread.");

                OsBlockAutomountPriority = this.Config<int>("OS_BLOCK_AUTOMOUNT_PRIORITY")
                    .Prompt("Auto-mount worker thread priority")
                    .Default(100)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                    .Help("Scheduling priority for the block auto-mount kernel worker thread.");
            }
        }
    }
}
