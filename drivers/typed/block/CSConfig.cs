using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Block;

internal sealed class BlockMenu : Menu
{
    public Config<bool> OsBlock { get; private set; } = null!;
    public Config<int> OsBlockOpenTimeoutMs { get; private set; } = null!;
    public Config<int> OsBlockVfsIoTimeoutMs { get; private set; } = null!;
    public Config<bool> OsBlockAutomount { get; private set; } = null!;
    public Config<int> OsBlockAutomountStacksize { get; private set; } = null!;
    public Config<int> OsBlockAutomountPriority { get; private set; } = null!;
    public Config<string> OsBlockAutomountMountPrefix { get; private set; } = null!;
    public Config<string> OsBlockAutomountFstype { get; private set; } = null!;

    internal BlockMenu()
    {
        OsBlock = this.Config<bool>("OS_BLOCK")
            .Default(false);

        if (OsBlock.Value)
        {
            OsBlockOpenTimeoutMs = this.Config<int>("OS_BLOCK_OPEN_TIMEOUT_MS")
                .Prompt("Block session open timeout (ms)")
                .Default(2000)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("60000"))
                .Help("Timeout in milliseconds when opening a block backend session or performing a transient VFS geometry probe.");

            OsBlockVfsIoTimeoutMs = this.Config<int>("OS_BLOCK_VFS_IO_TIMEOUT_MS")
                .Prompt("Block VFS I/O and live probe timeout (ms)")
                .Default(5000)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("60000"))
                .Help("Timeout in milliseconds for VFS block I/O requests and live media geometry probes once the block I/O gate is acquired.");
        }

        if (OsBlock.Value && !Symbols.DisableMountpoint.Value)
        {
            OsBlockAutomount = this.Config<bool>("OS_BLOCK_AUTOMOUNT")
                .Prompt("Event-driven block device auto-mount service")
                .Default(false)
                .Help("Automatically mount and unmount removable VFS-exported block devices on interrupt-driven media hot-plug events.");

            if (OsBlockAutomount.Value)
            {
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

                OsBlockAutomountMountPrefix = this.Config<string>("OS_BLOCK_AUTOMOUNT_MOUNT_PREFIX")
                    .Prompt("Default mount point path prefix")
                    .Default("/mnt/sd")
                    .Help("Default mount point prefix used by os_block_automount_boot() (numeric suffix appended when multiple removable devices are present).");

                OsBlockAutomountFstype = this.Config<string>("OS_BLOCK_AUTOMOUNT_FSTYPE")
                    .Prompt("Default filesystem type")
                    .Default("vfat")
                    .Help("Default filesystem type passed to mount() by os_block_automount_boot().");
            }
        }
    }
}
