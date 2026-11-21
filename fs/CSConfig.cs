using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs;

internal sealed class FsMenu : Menu
{
    public Config<bool> FsProfiler { get; private set; } = null!;
    public Config<bool> DisableMountpoint { get; private set; } = null!;
    public Config<bool> FsLargefile { get; private set; } = null!;
    public Config<bool> FsAutomounter { get; private set; } = null!;
    public Config<bool> FsAutomounterDebug { get; private set; } = null!;
    public Config<bool> FsAutomounterDriver { get; private set; } = null!;
    public Config<string> FsAutomounterVfsPath { get; private set; } = null!;
    public Config<int> FsNepollDescriptors { get; private set; } = null!;
    public Config<int> FsLockBucketSize { get; private set; } = null!;
    public Config<bool> DisablePseudofsOperations { get; private set; } = null!;
    public Config<bool> PseudofsAttributes { get; private set; } = null!;
    public Config<bool> FsPermission { get; private set; } = null!;
    public Config<bool> PseudofsSoftlinks { get; private set; } = null!;
    public Config<bool> PseudofsFile { get; private set; } = null!;
    public Config<int> SendfileBufsize { get; private set; } = null!;
    public Config<int> FsHeapsize { get; private set; } = null!;
    public Config<string> FsHeapbufSection { get; private set; } = null!;

    internal FsMenu()
    {
        this.Comment("File system configuration");

        FsProfiler = this.Config<bool>("FS_PROFILER")
            .Prompt("VFS Performance Profiler")
            .Default(false)
            .Help("Enable nanosecond/microsecond-level profiling for the Virtual File\nSystem (VFS) operations (open, close, read, write). The profile stats\ncan be read via /proc/fs/profile if PROCFS is enabled.");

        DisableMountpoint = this.Config<bool>("DISABLE_MOUNTPOINT")
            .Prompt("Disable support for mount points")
            .Default(false);

        FsLargefile = this.Config<bool>("FS_LARGEFILE")
            .Prompt("Large File Support")
            .Default(false)
            .Help("Support files which's length is larger than 4GB:\nhttps://www.opengroup.org/platform/lfs.html\n\nNote: the protected and kernel mode on 32bit platform can't exceed\nthe 4GB limitation since the auto generated proxy and stub still\ncut 64bit to 32bit value. Please check tools/mksyscall.c for more\ninformation.");

        if (!DisableMountpoint.Value)
        {
            FsAutomounter = this.Config<bool>("FS_AUTOMOUNTER")
                .Prompt("Auto-mounter")
                .Default(false)
                .Help("The automounter provides an OS-internal mechanism for automatically\nmounting and unmounting removable media as the media is inserted and\nremoved.  See include/nuttx/fs/automout.h for interfacing details.");
            if (Symbols.FsAutomounter.Value)
            {
                Symbols.SchedLpwork.Value = true;
            }
        }

        if (FsAutomounter.Value && Symbols.DebugFeatures.Value)
        {
            FsAutomounterDebug = this.Config<bool>("FS_AUTOMOUNTER_DEBUG")
                .Prompt("Auto-mounter debug")
                .Default(false)
                .Help("Normally, the auto-mounter will generate debug output when sub-system\nlevel file system debug is enabled.  This option will select debug\noutput from the logic related to the auto-mount feature even when file\nsystem debug is not enable.  This is useful primarily for in vivo\nunit testing of the auto-mount feature.");
        }

        if (FsAutomounter.Value && !Symbols.DisableAllSignals.Value)
        {
            FsAutomounterDriver = this.Config<bool>("FS_AUTOMOUNTER_DRIVER")
                .Prompt("Auto-mounter driver")
                .Default(false)
                .Help("Enabling this option will lead to registering of a character driver\non FS_AUTOMOUNTER_VFS_PATH + mount point path for auto-mounter.\nExample: /var/mnt/sdcard0");
        }

        if (FsAutomounterDriver.Value)
        {
            FsAutomounterVfsPath = this.Config<string>("FS_AUTOMOUNTER_VFS_PATH")
                .Prompt("Path to auto-mounter driver")
                .Default("/var")
                .Help("The path to where auto-mounter driver will exist in the VFS namespace.");
        }

        FsNepollDescriptors = this.Config<int>("FS_NEPOLL_DESCRIPTORS")
            .Prompt("Maximum number of default epoll descriptors for epoll_create1(2)")
            .Default(8)
            .Help("The maximum number of default epoll descriptors for epoll_create1(2)");

        FsLockBucketSize = this.Config<int>("FS_LOCK_BUCKET_SIZE")
            .Prompt("Maximum number of hash bucket using file locks")
            .Default(0);

        DisablePseudofsOperations = this.Config<bool>("DISABLE_PSEUDOFS_OPERATIONS")
            .Prompt("Disable pseudo-filesystem operations")
            .Default(static () => Symbols.DefaultSmall.Value)
            .Help("Disable certain operations on pseudo-file systems include mkdir,\nrmdir, unlink, and rename.  These are necessary for the logical\ncompleteness of the illusion created by the pseudo-filesystem.\nHowever, in practical embedded system, they are seldom needed and\nyou can save a little FLASH space by disabling the capability.");

        if (!DisablePseudofsOperations.Value)
        {
            PseudofsAttributes = this.Config<bool>("PSEUDOFS_ATTRIBUTES")
                .Prompt("Pseudo-filesystem attributes")
                .Default(false)
                .Help("Enable support for attributes(e.g. mode, uid, gid and time)\nin the pseudo file system.");
        }

        if (!DisablePseudofsOperations.Value)
        {
            if (Symbols.SchedUserIdentity.Value)
            {
                if (PseudofsAttributes.Value)
                {
                    FsPermission = this.Config<bool>("FS_PERMISSION")
                        .Prompt("Enable UNIX Filesystem Permission Support")
                        .Default(false)
                        .Help("Enable filesystem ownership and permission metadata\nsupport for pseudoFS inodes.\n\nRequires SCHED_USER_IDENTITY and\nPSEUDOFS_ATTRIBUTES for task credential tracking\nand inode ownership/mode metadata support.\n\nThis option alone does not enforce runtime\npermission checks.");
                }
            }
        }

        if (!Symbols.SchedUserIdentity.Value || !PseudofsAttributes.Value || DisablePseudofsOperations.Value)
        {
            this.Comment("UNIX filesystem permission support requires SCHED_USER_IDENTITY=y, PSEUDOFS_ATTRIBUTES=y and DISABLE_PSEUDOFS_OPERATIONS=n");
        }

        if (!DisablePseudofsOperations.Value)
        {
            PseudofsSoftlinks = this.Config<bool>("PSEUDOFS_SOFTLINKS")
                .Prompt("Pseudo-filesystem soft links")
                .Default(false)
                .Help("Enable support for soft links in the pseudo file system.  Soft\nlinks are not supported within mounted volumes by any NuttX file\nsystem.  However, if this option is selected, then soft links\nmay be add in the pseudo file system.  This might be useful, for\nto link a directory in the pseudo-file system, such as /bin, to\nto a directory in a mounted volume, say /mnt/sdcard/bin.");
        }

        if (!DisablePseudofsOperations.Value)
        {
            PseudofsFile = this.Config<bool>("PSEUDOFS_FILE")
                .Prompt("Pseudo file support")
                .Default(false)
                .Help("Support to create a file on pseudo filesystem.");
        }

        SendfileBufsize = this.Config<int>("SENDFILE_BUFSIZE")
            .Prompt("sendfile() buffer size")
            .Default(512)
            .Help("Size of the I/O buffer to allocate in sendfile().  Default: 512b");

        if (Symbols.FsShmfs.Value || Symbols.FsTmpfs.Value || PseudofsFile.Value)
        {
            FsHeapsize = this.Config<int>("FS_HEAPSIZE")
                .Prompt("Independent heap bytes")
                .Default(0)
                .Help("Support for shm/tmpfs/fs_pseudofile.c ram based fs memory.\ndefault 0 to use kmm directly. independent heap disabled");
        }

        if (Symbols.FsHeapsize.Raw > RuleValue.From("0"))
        {
            FsHeapbufSection = this.Config<string>("FS_HEAPBUF_SECTION")
                .Prompt("FS heap use Userheap section")
                .Default("")
                .Help("Allocated fs heap from the specified section. If not\nspecified, it will alloc from kernel heap.");
        }

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Vfs.VfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Aio.AioMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Semaphore.SemaphoreMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Event.EventMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Mqueue.MqueueMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Shm.ShmMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Mmap.MmapMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Partition.PartitionMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Fat.FatMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Nfs.NfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Nxffs.NxffsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Romfs.RomfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Cromfs.CromfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Tmpfs.TmpfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Smartfs.SmartfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Binfs.BinfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Procfs.ProcfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Spiffs.SpiffsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Littlefs.LittlefsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Unionfs.UnionfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Userfs.UserfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Hostfs.HostfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Rpmsgfs.RpmsgfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Zipfs.ZipfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.Mnemofs.MnemofsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Fs.V9fs.V9fsMenu>();
    }
}
