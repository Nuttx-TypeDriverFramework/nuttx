using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Nfs;

internal sealed class NfsMenu : Menu
{
    public Config<bool> Nfs { get; private set; } = null!;
    public Config<bool> NfsDontBindTcpSocket { get; private set; } = null!;
    public Config<bool> NfsStatistics { get; private set; } = null!;

    internal NfsMenu()
    {
        if (!Symbols.DisableMountpoint.Value && Symbols.AllowBsdComponents.Value)
        {
            Nfs = this.Config<bool>("NFS")
                .Prompt("NFS client file system")
                .Default(false)
                .Help("Enable network file system (NFS) client file system");
            if (Symbols.Nfs.Value)
            {
                Symbols.FsLargefile.Value = true;
            }
        }

        if (Nfs.Value)
        {
            if (Symbols.NetTcp.Value)
            {
                NfsDontBindTcpSocket = this.Config<bool>("NFS_DONT_BIND_TCP_SOCKET")
                    .Default(false)
                    .Help("Some network drivers such as GS2200M do not support to bind\na local port for TCP client socket. In this case, this config\ndisables to bind the port.");
            }

            if (Nfs.Value)
            {
                NfsStatistics = this.Config<bool>("NFS_STATISTICS")
                    .Prompt("NFS Statistics")
                    .Default(false)
                    .Help("Collect support for NFS statistics.  There is no user interface to\nobtain these statistics, however.  So they would only be of value\nif you add debug instrumentation or use a debugger.");
            }
        }
    }
}
