using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Rpmsg;

internal sealed class RpmsgMenu : Menu
{
    public RpmsgSocketSupportMenu SocketSupport { get; private set; } = null!;

    internal RpmsgMenu()
    {
        if (Symbols.Net.Value)
        {
            SocketSupport = this.Add(new RpmsgSocketSupportMenu());
        }
    }
}

internal sealed class RpmsgSocketSupportMenu : Menu
{
    public Config<bool> NetRpmsg { get; private set; } = null!;
    public Config<int> NetRpmsgRxbufSize { get; private set; } = null!;
    public Config<int> NetRpmsgNpollwaiters { get; private set; } = null!;

    internal RpmsgSocketSupportMenu() : base("RPMSG Socket Support")
    {
        if (Symbols.Rpmsg.Value)
        {
            NetRpmsg = this.Config<bool>("NET_RPMSG")
                .Prompt("RPMSG domain (remote) sockets")
                .Default(false)
                .Help("Enable or disable RPMSG (aka remote) sockets.");
        }

        if (NetRpmsg.Value)
        {
            NetRpmsgRxbufSize = this.Config<int>("NET_RPMSG_RXBUF_SIZE")
                .Prompt("RPMSG socket rx buffer size")
                .Default(1024)
                .Help("Socket RPMSG rx buffer size, for recv slowly");

            NetRpmsgNpollwaiters = this.Config<int>("NET_RPMSG_NPOLLWAITERS")
                .Prompt("RPMSG socket number of poll waiters")
                .Default(4)
                .Help("Socket RPMSG number of poll waiters");
        }
    }
}
