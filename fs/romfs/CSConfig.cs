using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Romfs;

internal sealed class RomfsMenu : Menu
{
    public Config<bool> FsRomfs { get; private set; } = null!;
    public Config<bool> FsRomfsCacheNode { get; private set; } = null!;
    public Config<int> FsRomfsCacheFileNsectors { get; private set; } = null!;
    public Config<bool> FsRomfsDebug { get; private set; } = null!;

    internal RomfsMenu()
    {
        if (!Symbols.DisableMountpoint.Value)
        {
            FsRomfs = this.Config<bool>("FS_ROMFS")
                .Prompt("ROMFS file system")
                .Default(false)
                .Help("Enable ROMFS filesystem support");
        }

        if (FsRomfs.Value)
        {
            FsRomfsCacheNode = this.Config<bool>("FS_ROMFS_CACHE_NODE")
                .Prompt("Enable cache node of ROMFS file system")
                .Default(static () => !Symbols.DefaultSmall.Value)
                .Help("All node will be cached to ram when file system\nis mounted so that we can quick access entry of ROMFS\nfilesystem on emmc/sdcard.");

            FsRomfsCacheFileNsectors = this.Config<int>("FS_ROMFS_CACHE_FILE_NSECTORS")
                .Prompt("The number of file cache sector")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
                .Default(1)
                .Help("The number of file cache sector");

            if (Symbols.DebugFsError.Value)
            {
                FsRomfsDebug = this.Config<bool>("FS_ROMFS_DEBUG")
                    .Prompt("ROMFS file system read/write double check")
                    .Help("Enable ROMFS file system read/write double check.");
            }
        }
    }
}
