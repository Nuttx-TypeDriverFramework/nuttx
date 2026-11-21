using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Icmp;

internal sealed class IcmpMenu : Menu
{
    public IcmpNetworkingSupportMenu NetworkingSupport { get; private set; } = null!;

    internal IcmpMenu()
    {
        NetworkingSupport = this.Add(new IcmpNetworkingSupportMenu());
    }
}

internal sealed class IcmpNetworkingSupportMenu : Menu
{
    public Config<bool> NetIcmp { get; private set; } = null!;
    public Config<bool> NetIcmpNoStack { get; private set; } = null!;
    public Config<int> NetIcmpPmtuEntries { get; private set; } = null!;
    public Config<int> NetIcmpPmtuTimeout { get; private set; } = null!;
    public Config<bool> NetIcmpSocket { get; private set; } = null!;
    public Config<bool> NetIcmpChecksums { get; private set; } = null!;
    public Config<int> NetIcmpPreallocConns { get; private set; } = null!;
    public Config<int> NetIcmpAllocConns { get; private set; } = null!;
    public Config<int> NetIcmpMaxConns { get; private set; } = null!;
    public Config<int> NetIcmpNpollwaiters { get; private set; } = null!;

    internal IcmpNetworkingSupportMenu() : base("ICMP Networking Support")
    {
        NetIcmp = this.Config<bool>("NET_ICMP")
            .Prompt("Enable ICMP networking")
            .Default(static () => Symbols.NetIpv4.Value)
            .Help("Enable minimal ICMP support. Includes built-in support\nfor sending replies to received ECHO (ping) requests.");

        NetIcmpNoStack = this.Config<bool>("NET_ICMP_NO_STACK")
            .Prompt("Disable ICMP stack")
            .Default(false)
            .Help("Build without ICMP stack even if ICMP networking support enabled.");
        if (Symbols.NetIcmpNoStack.Value)
        {
            Symbols.NetIcmp.Value = true;
        }

        if (NetIcmp.Value && !NetIcmpNoStack.Value)
        {
            NetIcmpPmtuEntries = this.Config<int>("NET_ICMP_PMTU_ENTRIES")
                .Prompt("Path MTU Discovery (PMTUD) ICMP pmtu entry number")
                .Default(0)
                .Help("The number of the ICMP pmtu entry");

            if (Symbols.NetIcmpPmtuEntries.Raw != RuleValue.From("0"))
            {
                NetIcmpPmtuTimeout = this.Config<int>("NET_ICMP_PMTU_TIMEOUT")
                    .Prompt("Path MTU Discovery (PMTUD) ICMP pmtu entry timeout (Time Unit:minute)")
                    .Default(10)
                    .Help("The timeout of the ICMP pmtu entry");
            }

            NetIcmpSocket = this.Config<bool>("NET_ICMP_SOCKET")
                .Prompt("IPPROTO_ICMP socket support")
                .Default(false)
                .Help("Enable support for IPPROTO_ICMP sockets.  These sockets are needed\nfor application level support for sending ECHO (ping) requests and\nreceiving associated ECHO replies.");
            if (Symbols.NetIcmpSocket.Value)
            {
                Symbols.NetReadahead.Value = true;
            }

            NetIcmpChecksums = this.Config<bool>("NET_ICMP_CHECKSUMS")
                .Prompt("ICMP checksums")
                .Default(true)
                .Help("Enable/disable ICMP checksum support.");

            if (NetIcmpSocket.Value)
            {
                NetIcmpPreallocConns = this.Config<int>("NET_ICMP_PREALLOC_CONNS")
                    .Prompt("Preallocated ICMP packet sockets")
                    .Default(4)
                    .Help("Number of ICMP connections (all tasks).\n\nThis number of connections will be pre-allocated during system boot.\nIf dynamic connections allocation is enabled, more connections may\nbe allocated at a later time, as the system needs them. Else this\nwill be the maximum number of connections available to the system\nat all times.\n\nSet to 0 to disable (and rely only on dynamic allocations).");

                NetIcmpAllocConns = this.Config<int>("NET_ICMP_ALLOC_CONNS")
                    .Prompt("Dynamic ICMP connections allocation")
                    .Default(0)
                    .Help("Dynamic memory allocations for ICMP.\n\nWhen set to 0 all dynamic allocations are disabled.\n\nWhen set to 1 a new connection will be allocated every time,\nand it will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the connections in\nbatches (with batch size equal to this config). When a\nconnection is no longer needed, it will be returned to the\nfree connections pool, and it will never be deallocated!");

                if (Symbols.NetIcmpAllocConns.Raw > RuleValue.From("0"))
                {
                    NetIcmpMaxConns = this.Config<int>("NET_ICMP_MAX_CONNS")
                        .Prompt("Maximum number of ICMP connections")
                        .Default(0)
                        .Help("If dynamic connections allocation is selected (NET_ICMP_ALLOC_CONNS > 0)\nthis will limit the number of connections that can be allocated.\n\nThis is useful in case the system is under very heavy load (or\nunder attack), ensuring that the heap will not be exhausted.");
                }

                NetIcmpNpollwaiters = this.Config<int>("NET_ICMP_NPOLLWAITERS")
                    .Prompt("Number of ICMP poll waiters")
                    .Default(1);
            }
        }
    }
}
