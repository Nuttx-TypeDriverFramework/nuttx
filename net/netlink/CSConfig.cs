using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Netlink;

internal sealed class NetlinkMenu : Menu
{
    public NetlinkSocketSupportMenu SocketSupport { get; private set; } = null!;

    internal NetlinkMenu()
    {
        SocketSupport = this.Add(new NetlinkSocketSupportMenu());
    }
}

internal sealed class NetlinkSocketSupportMenu : Menu
{
    public Config<bool> NetNetlink { get; private set; } = null!;
    public Config<int> NetlinkPreallocConns { get; private set; } = null!;
    public Config<int> NetlinkAllocConns { get; private set; } = null!;
    public Config<int> NetlinkMaxConns { get; private set; } = null!;
    public NetlinkProtocolsMenu Protocols { get; private set; } = null!;

    internal NetlinkSocketSupportMenu() : base("Netlink Socket Support")
    {
        if (Symbols.SchedWorkqueue.Value)
        {
            NetNetlink = this.Config<bool>("NET_NETLINK")
                .Prompt("Netlink socket support")
                .Default(false)
                .Help("Enable support for Netlink-like IPC sockets that will permit user-\nspace applications to interact with network services.\n\nThis logic is a WIP.  Currently only fragmentary support is\navailable, not enough to actually do anything of consequence.\nOnly the following features are implemented at this time:\n\n  NETLINK_ROUTE capability to read the ARP table.");
            if (Symbols.NetNetlink.Value)
            {
                Symbols.WqueueNotifier.Value = true;
            }
        }

        if (NetNetlink.Value)
        {
            NetlinkPreallocConns = this.Config<int>("NETLINK_PREALLOC_CONNS")
                .Prompt("Preallocated Netlink connections")
                .Default(4)
                .Help("Number of Netlink connections (all tasks).\n\nThis number of connections will be pre-allocated during system boot.\nIf dynamic connections allocation is enabled, more connections may\nbe allocated at a later time, as the system needs them. Else this\nwill be the maximum number of connections available to the system\nat all times.\n\nSet to 0 to disable (and rely only on dynamic allocations).");

            NetlinkAllocConns = this.Config<int>("NETLINK_ALLOC_CONNS")
                .Prompt("Dynamic Netlink connections allocation")
                .Default(0)
                .Help("Dynamic memory allocations for Netlink.\n\nWhen set to 0 all dynamic allocations are disabled.\n\nWhen set to 1 a new connection will be allocated every time,\nand it will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the connections in\nbatches (with batch size equal to this config). When a\nconnection is no longer needed, it will be returned to the\nfree connections pool, and it will never be deallocated!");

            if (Symbols.NetlinkAllocConns.Raw > RuleValue.From("0"))
            {
                NetlinkMaxConns = this.Config<int>("NETLINK_MAX_CONNS")
                    .Prompt("Maximum number of Netlink connections")
                    .Default(0)
                    .Help("If dynamic connections allocation is selected (NETLINK_ALLOC_CONNS > 0)\nthis will limit the number of connections that can be allocated.\n\nThis is useful in case the system is under very heavy load (or\nunder attack), ensuring that the heap will not be exhausted.");
            }

            Protocols = this.Add(new NetlinkProtocolsMenu());
        }
    }
}

internal sealed class NetlinkProtocolsMenu : Menu
{
    public Config<bool> NetlinkRoute { get; private set; } = null!;
    public Config<bool> NetlinkDisableGetlink { get; private set; } = null!;
    public Config<bool> NetlinkDisableGetneigh { get; private set; } = null!;
    public Config<bool> NetlinkDisableGetroute { get; private set; } = null!;
    public Config<bool> NetlinkDisableNewaddr { get; private set; } = null!;
    public Config<bool> NetlinkDisableDeladdr { get; private set; } = null!;
    public Config<bool> NetlinkDisableGetaddr { get; private set; } = null!;
    public Config<bool> NetlinkValidatePolicy { get; private set; } = null!;
    public Config<bool> NetlinkDisableNewprefix { get; private set; } = null!;
    public Config<bool> NetlinkNetfilter { get; private set; } = null!;

    internal NetlinkProtocolsMenu() : base("Netlink Protocols")
    {
        NetlinkRoute = this.Config<bool>("NETLINK_ROUTE")
            .Prompt("Netlink Route protocol")
            .Default(false)
            .Help("Support the NETLINK_ROUTE protocol option.");

        if (NetlinkRoute.Value)
        {
            NetlinkDisableGetlink = this.Config<bool>("NETLINK_DISABLE_GETLINK")
                .Prompt("Disable RTM_GETLINK support")
                .Default(false)
                .Help("RTM_GETLINK is used to enumerate network devices.");

            NetlinkDisableGetneigh = this.Config<bool>("NETLINK_DISABLE_GETNEIGH")
                .Prompt("Disable RTM_GETNEIGH support")
                .Default(false)
                .Help("RTM_GETNEIGH is used to retrieve Neighbor/ARP tables.");

            NetlinkDisableGetroute = this.Config<bool>("NETLINK_DISABLE_GETROUTE")
                .Prompt("Disable RTM_GETROUTE support")
                .Default(false)
                .Help("RTM_GETROUTE is used to retrieve routing tables.");

            NetlinkDisableNewaddr = this.Config<bool>("NETLINK_DISABLE_NEWADDR")
                .Prompt("Disable RTM_NEWADDR support")
                .Default(false)
                .Help("RTM_NEWADDR is used to set netdev address.");

            NetlinkDisableDeladdr = this.Config<bool>("NETLINK_DISABLE_DELADDR")
                .Prompt("Disable RTM_DELADDR support")
                .Default(false)
                .Help("RTM_DELADDR is used to delete netdev address.");

            NetlinkDisableGetaddr = this.Config<bool>("NETLINK_DISABLE_GETADDR")
                .Prompt("Disable RTM_GETADDR support")
                .Default(false)
                .Help("RTM_GETADDR is used to get netdev address.");

            NetlinkValidatePolicy = this.Config<bool>("NETLINK_VALIDATE_POLICY")
                .Prompt("Enable netlink message policy verification")
                .Default(false)
                .Help("VALIDATE_POLICY is used to make sure the parameters\nyou pass in are valid.");

            NetlinkDisableNewprefix = this.Config<bool>("NETLINK_DISABLE_NEWPREFIX")
                .Prompt("Disable RTM_NEWPREFIX support")
                .Default(false)
                .Help("RTM_NEWPREFIX is used to set netdev prefix.");
        }

        if (Symbols.NetNat.Value)
        {
            NetlinkNetfilter = this.Config<bool>("NETLINK_NETFILTER")
                .Prompt("Netlink Netfilter protocol")
                .Default(false)
                .Help("Support the NETLINK_NETFILTER protocol option, mainly\nfor conntrack with NAT.");
        }
    }
}
