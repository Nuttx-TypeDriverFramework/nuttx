using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Userfs;

internal sealed class UserfsMenu : Menu
{
    public Config<bool> FsUserfs { get; private set; } = null!;

    internal UserfsMenu()
    {
        if (Symbols.NetIpv4.Value && Symbols.NetUdp.Value && Symbols.NetLoopback.Value)
        {
            FsUserfs = this.Config<bool>("FS_USERFS")
                .Prompt("User file system")
                .Default(false)
                .Help("Enable support for user file system.  See include/nuttx/fs/userfs.h");
        }

        if (FsUserfs.Value)
        {
        }
    }
}
