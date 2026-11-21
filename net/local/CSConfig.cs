using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Local;

internal sealed class LocalMenu : Menu
{
    public LocalUnixDomainSocketSupportMenu UnixDomainSocketSupport { get; private set; } = null!;

    internal LocalMenu()
    {
        if (Symbols.Net.Value && !Symbols.DisablePseudofsOperations.Value)
        {
            UnixDomainSocketSupport = this.Add(new LocalUnixDomainSocketSupportMenu());
        }
    }
}

internal sealed class LocalUnixDomainSocketSupportMenu : Menu
{
    public Config<bool> NetLocal { get; private set; } = null!;
    public Config<string> NetLocalVfsPath { get; private set; } = null!;
    public Config<bool> NetLocalStream { get; private set; } = null!;
    public Config<bool> NetLocalDgram { get; private set; } = null!;
    public Config<bool> NetLocalScm { get; private set; } = null!;

    internal LocalUnixDomainSocketSupportMenu() : base("Unix Domain Socket Support")
    {
        NetLocal = this.Config<bool>("NET_LOCAL")
            .Prompt("Unix domain (local) sockets")
            .Default(false)
            .Help("Enable or disable Unix domain (aka Local) sockets.");
        if (Symbols.NetLocal.Value)
        {
            Symbols.Pipes.Value = true;
        }

        if (NetLocal.Value)
        {
            NetLocalVfsPath = this.Config<string>("NET_LOCAL_VFS_PATH")
                .Prompt("Path prefix to Unix domain sockets")
                .Default("/var/run")
                .Help("The path prefix to where Unix domain sockets will exist in the VFS namespace.");

            NetLocalStream = this.Config<bool>("NET_LOCAL_STREAM")
                .Prompt("Unix domain stream sockets")
                .Default(true)
                .Help("Enable support for Unix domain SOCK_STREAM type sockets");

            NetLocalDgram = this.Config<bool>("NET_LOCAL_DGRAM")
                .Prompt("Unix domain datagram sockets")
                .Default(true)
                .Help("Enable support for Unix domain SOCK_DGRAM type sockets");

            NetLocalScm = this.Config<bool>("NET_LOCAL_SCM")
                .Prompt("Unix domain socket control message")
                .Default(false)
                .Help("Enable support for Unix domain socket control message");
        }
    }
}
