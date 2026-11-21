using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Neighbor;

internal sealed class NeighborMenu : Menu
{
    public Config<int> NetIPv6NconfEntries { get; private set; } = null!;

    internal NeighborMenu()
    {
        if (Symbols.NetIpv6.Value)
        {
            NetIPv6NconfEntries = this.Config<int>("NET_IPv6_NCONF_ENTRIES")
                .Prompt("Number of IPv6 neighbors")
                .Default(8);
        }
    }
}
