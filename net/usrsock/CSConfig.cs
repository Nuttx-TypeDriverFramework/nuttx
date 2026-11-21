using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Usrsock;

internal sealed class UsrsockMenu : Menu
{
    public UsrsockUserSpaceNetworkingStackApiMenu UserSpaceNetworkingStackApi { get; private set; } = null!;

    internal UsrsockMenu()
    {
        UserSpaceNetworkingStackApi = this.Add(new UsrsockUserSpaceNetworkingStackApiMenu());
    }
}

internal sealed class UsrsockUserSpaceNetworkingStackApiMenu : Menu
{
    public Config<bool> NetUsrsock { get; private set; } = null!;
    public Config<int> NetUsrsockPreallocConns { get; private set; } = null!;
    public Config<int> NetUsrsockAllocConns { get; private set; } = null!;
    public Config<int> NetUsrsockMaxConns { get; private set; } = null!;
    public Config<int> NetUsrsockNpollwaiters { get; private set; } = null!;
    public Config<bool> NetUsrsockUdp { get; private set; } = null!;
    public Config<bool> NetUsrsockTcp { get; private set; } = null!;
    public Config<bool> NetUsrsockIcmp { get; private set; } = null!;
    public Config<bool> NetUsrsockICMPv6 { get; private set; } = null!;

    internal UsrsockUserSpaceNetworkingStackApiMenu() : base("User-space networking stack API")
    {
        if (Symbols.Net.Value)
        {
            NetUsrsock = this.Config<bool>("NET_USRSOCK")
                .Prompt("User-space networking stack API")
                .Default(false)
                .Help("Enable or disable user-space networking stack support.\n\nUser-space networking stack API allows user-space daemon to\nprovide TCP/IP stack implementation for NuttX network.\n\nMain use for this is to allow use and integration of\nHW-provided TCP/IP stacks for NuttX.\n\nFor example, user-space daemon can translate /dev/usrsock API\nrequests to HW TCP/IP API requests while rest of the user-space\ncan access standard socket API, with socket descriptors that\ncan be used with NuttX system calls.");
        }

        if (NetUsrsock.Value)
        {
            NetUsrsockPreallocConns = this.Config<int>("NET_USRSOCK_PREALLOC_CONNS")
                .Prompt("Preallocated usrsock connections")
                .Default(6)
                .Help("Number of usrsock connections (all tasks).\n\nThis number of connections will be pre-allocated during system boot.\nIf dynamic connections allocation is enabled, more connections may\nbe allocated at a later time, as the system needs them. Else this\nwill be the maximum number of connections available to the system\nat all times.\n\nSet to 0 to disable (and rely only on dynamic allocations).\n\nNote: Usrsock daemon can impose additional restrictions for\nmaximum number of concurrent connections supported.");

            NetUsrsockAllocConns = this.Config<int>("NET_USRSOCK_ALLOC_CONNS")
                .Prompt("Dynamic usrsock connections allocation")
                .Default(0)
                .Help("Dynamic memory allocations for usrsock.\n\nWhen set to 0 all dynamic allocations are disabled.\n\nWhen set to 1 a new connection will be allocated every time,\nand it will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the connections in\nbatches (with batch size equal to this config). When a\nconnection is no longer needed, it will be returned to the\nfree connections pool, and it will never be deallocated!");

            if (Symbols.NetUsrsockAllocConns.Raw > RuleValue.From("0"))
            {
                NetUsrsockMaxConns = this.Config<int>("NET_USRSOCK_MAX_CONNS")
                    .Prompt("Maximum number of usrsock connections")
                    .Default(0)
                    .Help("If dynamic connections allocation is selected (NET_USRSOCK_ALLOC_CONNS > 0)\nthis will limit the number of connections that can be allocated.\n\nThis is useful in case the system is under very heavy load (or\nunder attack), ensuring that the heap will not be exhausted.");
            }

            NetUsrsockNpollwaiters = this.Config<int>("NET_USRSOCK_NPOLLWAITERS")
                .Prompt("Number of usrsock poll waiters")
                .Default(1);

            NetUsrsockUdp = this.Config<bool>("NET_USRSOCK_UDP")
                .Prompt("User-space daemon provides UDP sockets")
                .Default(false);

            NetUsrsockTcp = this.Config<bool>("NET_USRSOCK_TCP")
                .Prompt("User-space daemon provides TCP sockets")
                .Default(false);

            NetUsrsockIcmp = this.Config<bool>("NET_USRSOCK_ICMP")
                .Prompt("User-space daemon provides ICMP sockets")
                .Default(false);
            if (Symbols.NetUsrsockIcmp.Value)
            {
                Symbols.NetIcmpNoStack.Value = true;
            }

            NetUsrsockICMPv6 = this.Config<bool>("NET_USRSOCK_ICMPv6")
                .Prompt("User-space daemon provides ICMPv6 sockets")
                .Default(false);
            if (Symbols.NetUsrsockIcmpv6.Value)
            {
                Symbols.NetIcmpv6NoStack.Value = true;
            }
        }
    }
}
