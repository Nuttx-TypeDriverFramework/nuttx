using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Mld;

internal sealed class MldMenu : Menu
{
    public Config<bool> NetMld { get; private set; } = null!;
    public Config<bool> NetMldRouter { get; private set; } = null!;
    public Config<bool> NetMldDebug { get; private set; } = null!;
    public Config<bool> NetMldTxdump { get; private set; } = null!;

    internal MldMenu()
    {
        if (Symbols.NetIcmpv6.Value)
        {
            NetMld = this.Config<bool>("NET_MLD", isMenu: true)
                .Prompt("Multicast Listener Discovery (MLD)")
                .Default(false)
                .Help("Enable Multicast Listener Discovery (MLD) support.");
            if (Symbols.NetMld.Value)
            {
                Symbols.NetMcastgroup.Value = true;
                Symbols.NetdevIfindex.Value = true;
            }

            if (NetMld.Value)
            {
                NetMldRouter = this.Config<bool>("NET_MLD_ROUTER")
                    .Prompt("MLD Router support")
                    .Default(false)
                    .Help("Enables a few hooks that will be needed for router support in the\nfuture. Use IPv6 multicast routers to discover the presence of multicast\nlisteners (nodes configured to receive IPv6 multicast packets)\non its directly attached links and to discover which multicast packets\nare of interest to neighboring nodes. All IPv6 multicast routers that\nrun MLD on the same subnet can monitor MLD listener report messages\n(often called reports) from hosts. However, only one router can act as\nthe MLD querier to send MLD query messages (often called queries).\nA querier election mechanism determines which router acts as the MLD\nquerier on the subnet.");

                if (Symbols.DebugError.Value)
                {
                    NetMldDebug = this.Config<bool>("NET_MLD_DEBUG")
                        .Prompt("Force MLD debug")
                        .Default(false)
                        .Help("Normally, MLD debug output is controlled by CONFIG_DEBUG_NET_*.\nThis option will force debug output from MLD files even if network\ndebug is not enabled.  This feature does still depend on global\ndebug output CONFIG_DEBUG_INFO, CONFIG_DEBUG_WARN, and\nCONFIG_DEBUG_ERROR.");
                }

                NetMldTxdump = this.Config<bool>("NET_MLD_TXDUMP")
                    .Prompt("Enable TX Packet Dump")
                    .Default(false)
                    .Help("Dump the content of all outgoing packets.");
            }
        }
    }
}
