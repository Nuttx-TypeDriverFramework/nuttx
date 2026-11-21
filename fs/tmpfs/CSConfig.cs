using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Tmpfs;

internal sealed class TmpfsMenu : Menu
{
    public Config<bool> FsTmpfs { get; private set; } = null!;
    public Config<int> FsTmpfsBlocksize { get; private set; } = null!;
    public Config<int> FsTmpfsDirectoryAllocguard { get; private set; } = null!;
    public Config<int> FsTmpfsDirectoryFreeguard { get; private set; } = null!;
    public Config<int> FsTmpfsFileAllocguard { get; private set; } = null!;
    public Config<int> FsTmpfsFileFreeguard { get; private set; } = null!;

    internal TmpfsMenu()
    {
        if (!Symbols.DisableMountpoint.Value)
        {
            FsTmpfs = this.Config<bool>("FS_TMPFS")
                .Prompt("TMPFS file system")
                .Default(false)
                .Help("Enable TMPFS filesystem support");
        }

        if (FsTmpfs.Value)
        {
            FsTmpfsBlocksize = this.Config<int>("FS_TMPFS_BLOCKSIZE")
                .Prompt("Reported block size")
                .Default(512)
                .Help("Various queries expect the file system to report resources in units\nof blocks.  There are, of course, no blocks with the TMPFS.  This\noptions is available to control how sizes are reported.  For very\nsmall TMPFS systems, you might want to set this to something smaller\nthe usual 512 bytes.");

            FsTmpfsDirectoryAllocguard = this.Config<int>("FS_TMPFS_DIRECTORY_ALLOCGUARD")
                .Prompt("Directory object over-allocation")
                .Default(64)
                .Help("In order to avoid frequent reallocations, a little more memory than\nneeded is always allocated.  This permits the directory to grow\nwithout so many reallocations.");

            FsTmpfsDirectoryFreeguard = this.Config<int>("FS_TMPFS_DIRECTORY_FREEGUARD")
                .Prompt("Directory under free")
                .Default(128)
                .Help("In order to avoid frequent reallocations, a lot of free memory has\nto be available before a directory entry shrinks (via reallocation)\nlittle more memory than needed is always allocated.  This permits\nthe directory to shrink without so many reallocations.");

            FsTmpfsFileAllocguard = this.Config<int>("FS_TMPFS_FILE_ALLOCGUARD")
                .Prompt("Directory object over-allocation")
                .Default(512)
                .Help("In order to avoid frequent reallocations, a little more memory than\nneeded is always allocated.  This permits the file to grow without\nso many reallocations.\n\nYou will probably want to use smaller value than the default on tiny\nTMFPS systems.");

            FsTmpfsFileFreeguard = this.Config<int>("FS_TMPFS_FILE_FREEGUARD")
                .Prompt("Directory under free")
                .Default(1024)
                .Help("In order to avoid frequent reallocations, a lot of free memory has\nto be available before a directory entry shrinks (via reallocation)\nlittle more memory than needed is always allocated.  This permits\nthe file to shrink without so many reallocations.");
        }
    }
}
