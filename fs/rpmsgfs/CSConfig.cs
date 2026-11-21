using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Rpmsgfs;

internal sealed class RpmsgfsMenu : Menu
{
    public Config<bool> FsRpmsgfs { get; private set; } = null!;
    public Config<bool> FsRpmsgfsServer { get; private set; } = null!;

    internal RpmsgfsMenu()
    {
        if (Symbols.Rpmsg.Value)
        {
            FsRpmsgfs = this.Config<bool>("FS_RPMSGFS")
                .Prompt("RPMSG File System")
                .Default(false)
                .Help("Use RPMSG file system to mount remote directories to local.\nThis the method for user to use remote file like own core.");
        }

        if (Symbols.Rpmsg.Value)
        {
            FsRpmsgfsServer = this.Config<bool>("FS_RPMSGFS_SERVER")
                .Prompt("RPMSG File Server")
                .Default(false)
                .Help("Initialize RPMSG file system server automatically.");
        }
    }
}
