using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Procfs;

internal sealed class ProcfsMenu : Menu
{
    public Config<bool> FsProcfs { get; private set; } = null!;
    public Config<bool> FsProcfsRegister { get; private set; } = null!;
    public ProcfsExcludeIndividualProcfsEntriesMenu ExcludeIndividualProcfsEntries { get; private set; } = null!;

    internal ProcfsMenu()
    {
        FsProcfs = this.Config<bool>("FS_PROCFS")
            .Prompt("PROCFS File System")
            .Default(false)
            .Help("The PROCFS file system provides access to task status and other driver\nstatus through the NuttX file system.  The PROCFS may, for example, be\nmount at /proc.  Then information about all of the currently active\ntasks and threads will be available in /proc.");

        if (FsProcfs.Value)
        {
            FsProcfsRegister = this.Config<bool>("FS_PROCFS_REGISTER")
                .Prompt("Run-time registration")
                .Default(false)
                .Help("Support run-time registration of the new entries in the procfs file\nsystem.");

            ExcludeIndividualProcfsEntries = this.Add(new ProcfsExcludeIndividualProcfsEntriesMenu());
        }
    }
}

internal sealed class ProcfsExcludeIndividualProcfsEntriesMenu : Menu
{
    public Config<bool> FsProcfsExcludeBlocks { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeCpuinfo { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeCpuload { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeEnviron { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeFdt { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeIobinfo { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeProcess { get; private set; } = null!;
    public Config<bool> FsProcfsIncludeProgmem { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeMemdump { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeMeminfo { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeModule { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeMount { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeMounts { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeNet { get; private set; } = null!;
    public Config<bool> FsProcfsExcludePartitions { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeRoute { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeSmartfs { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeTcbinfo { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeUptime { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeUsage { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeVersion { get; private set; } = null!;
    public Config<bool> FsProcfsProfiler { get; private set; } = null!;
    public Config<bool> FsProcfsIncludePressure { get; private set; } = null!;

    internal ProcfsExcludeIndividualProcfsEntriesMenu() : base("Exclude individual procfs entries")
    {
        if (!Symbols.DisableMountpoint.Value)
        {
            FsProcfsExcludeBlocks = this.Config<bool>("FS_PROCFS_EXCLUDE_BLOCKS")
                .Prompt("Exclude fs/blocks information")
                .Default(static () => Symbols.DefaultSmall.Value)
                .Help("Causes the fs block usage information to be excluded from the procfs\nsystem.  This procfs file provides the text output for the NSH 'df'\ncommand.");
        }

        if (Symbols.ArchHaveCpuinfo.Value)
        {
            FsProcfsExcludeCpuinfo = this.Config<bool>("FS_PROCFS_EXCLUDE_CPUINFO")
                .Prompt("Exclude cpuinfo procfs")
                .Default(static () => Symbols.DefaultSmall.Value);
        }

        if (!Symbols.SchedCpuloadNone.Value)
        {
            FsProcfsExcludeCpuload = this.Config<bool>("FS_PROCFS_EXCLUDE_CPULOAD")
                .Prompt("Exclude CPU load")
                .Default(static () => Symbols.DefaultSmall.Value);
        }

        if (!Symbols.FsProcfsExcludeProcess.Value)
        {
            FsProcfsExcludeEnviron = this.Config<bool>("FS_PROCFS_EXCLUDE_ENVIRON")
                .Prompt("Exclude environment information")
                .Default(static () => Symbols.DefaultSmall.Value)
                .Help("Causes the environment variable information to be excluded from the\nprocfs system.  This will reduce code space slightly.");
        }

        if (Symbols.DeviceTree.Raw)
        {
            FsProcfsExcludeFdt = this.Config<bool>("FS_PROCFS_EXCLUDE_FDT")
                .Prompt("Exclude flattened device tree blob")
                .Default(static () => Symbols.DefaultSmall.Value)
                .Help("Causes the flatted device tree information to be excluded from the\nprocfs system.  This will reduce code space slightly.");
        }

        if (Symbols.MmIob.Value)
        {
            FsProcfsExcludeIobinfo = this.Config<bool>("FS_PROCFS_EXCLUDE_IOBINFO")
                .Prompt("Exclude iobinfo")
                .Default(static () => Symbols.DefaultSmall.Value);
        }

        FsProcfsExcludeProcess = this.Config<bool>("FS_PROCFS_EXCLUDE_PROCESS")
            .Prompt("Exclude process information")
            .Default(static () => Symbols.DefaultSmall.Value)
            .Help("Causes the process information to be excluded from the procfs system.\nThis will reduce code space, but then giving access to process info\nwas kinda the whole point of procfs, but hey, whatever.");

        if (Symbols.ArchHaveProgmem.Raw & (RuleValue)(!Symbols.FsProcfsExcludeMeminfo.Value))
        {
            FsProcfsIncludeProgmem = this.Config<bool>("FS_PROCFS_INCLUDE_PROGMEM")
                .Prompt("Include prog mem")
                .Default(static () => Symbols.DefaultSmall.Value);
        }

        if (!Symbols.FsProcfsExcludeMeminfo.Value)
        {
            FsProcfsExcludeMemdump = this.Config<bool>("FS_PROCFS_EXCLUDE_MEMDUMP")
                .Prompt("Exclude memdump")
                .Default(static () => Symbols.DefaultSmall.Value);
        }

        FsProcfsExcludeMeminfo = this.Config<bool>("FS_PROCFS_EXCLUDE_MEMINFO")
            .Prompt("Exclude meminfo")
            .Default(static () => Symbols.DefaultSmall.Value);

        if (Symbols.Module.Value)
        {
            FsProcfsExcludeModule = this.Config<bool>("FS_PROCFS_EXCLUDE_MODULE")
                .Prompt("Exclude module information")
                .Default(static () => Symbols.DefaultSmall.Value)
                .Help("Causes the module information to be excluded from the procfs system.");
        }

        if (!Symbols.DisableMountpoint.Value)
        {
            FsProcfsExcludeMount = this.Config<bool>("FS_PROCFS_EXCLUDE_MOUNT")
                .Prompt("Exclude fs/mount information")
                .Default(static () => Symbols.DefaultSmall.Value)
                .Help("Causes the mount point information to be excluded from the procfs\nsystem.  This procfs file provides the text output for the NSH 'mount'\ncommand.");
        }

        if (!Symbols.DisableMountpoint.Value)
        {
            FsProcfsExcludeMounts = this.Config<bool>("FS_PROCFS_EXCLUDE_MOUNTS")
                .Prompt("Exclude mounts")
                .Default(static () => Symbols.DefaultSmall.Value);
        }

        if (Symbols.Net.Value)
        {
            FsProcfsExcludeNet = this.Config<bool>("FS_PROCFS_EXCLUDE_NET")
                .Prompt("Exclude network")
                .Default(static () => Symbols.DefaultSmall.Value);
        }

        if (Symbols.MtdPartition.Value)
        {
            FsProcfsExcludePartitions = this.Config<bool>("FS_PROCFS_EXCLUDE_PARTITIONS")
                .Prompt("Exclude partitions")
                .Default(static () => Symbols.DefaultSmall.Value);
        }

        if (!FsProcfsExcludeNet.Value && Symbols.NetRoute.Value)
        {
            FsProcfsExcludeRoute = this.Config<bool>("FS_PROCFS_EXCLUDE_ROUTE")
                .Prompt("Exclude routing table")
                .Default(static () => Symbols.DefaultSmall.Value);
        }

        if (Symbols.FsSmartfs.Value)
        {
            FsProcfsExcludeSmartfs = this.Config<bool>("FS_PROCFS_EXCLUDE_SMARTFS")
                .Prompt("Exclude fs/smartfs")
                .Default(static () => Symbols.DefaultSmall.Value);
        }

        if (Symbols.ArchHaveTcbinfo.Value)
        {
            FsProcfsExcludeTcbinfo = this.Config<bool>("FS_PROCFS_EXCLUDE_TCBINFO")
                .Prompt("Exclude tcbinfo procfs")
                .Default(static () => Symbols.DefaultSmall.Value);
        }

        FsProcfsExcludeUptime = this.Config<bool>("FS_PROCFS_EXCLUDE_UPTIME")
            .Prompt("Exclude uptime")
            .Default(static () => Symbols.DefaultSmall.Value);

        if (!Symbols.DisableMountpoint.Value)
        {
            FsProcfsExcludeUsage = this.Config<bool>("FS_PROCFS_EXCLUDE_USAGE")
                .Prompt("Exclude fs/usage information")
                .Default(static () => Symbols.DefaultSmall.Value)
                .Help("Causes the fs usage information to be excluded from the procfs\nsystem.  This procfs file provides the text output for the NSH 'df -h'\ncommand.");
        }

        FsProcfsExcludeVersion = this.Config<bool>("FS_PROCFS_EXCLUDE_VERSION")
            .Prompt("Exclude version")
            .Default(static () => Symbols.DefaultSmall.Value);

        if (Symbols.FsProfiler.Value && !Symbols.DefaultSmall.Value)
        {
            FsProcfsProfiler = this.Config<bool>("FS_PROCFS_PROFILER")
                .Prompt("Include fs/profile information")
                .Default(false)
                .Help("Enable the VFS performance profiler procfs node at /proc/fs/profile.\nThis node provides real-time dynamic statistics (call counts, elapsed\ntime) for core VFS operations (read, write, open, close) to help\nidentify filesystem performance bottlenecks and regressions.");
        }

        FsProcfsIncludePressure = this.Config<bool>("FS_PROCFS_INCLUDE_PRESSURE")
            .Prompt("Include memory pressure notification")
            .Default(false);
    }
}
