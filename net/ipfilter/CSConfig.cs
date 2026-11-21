using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Ipfilter;

internal sealed class IpfilterMenu : Menu
{
    public Config<bool> NetIpfilter { get; private set; } = null!;

    internal IpfilterMenu()
    {
        if (Symbols.NetIpv4.Value || Symbols.NetIpv6.Value)
        {
            NetIpfilter = this.Config<bool>("NET_IPFILTER")
                .Prompt("Enable IP packet filter (firewall)")
                .Default(false)
                .Help("Enable this option to enable the IP packet filter (firewall).\nOur IP packet filter is a netfilter-like packet filter that\noperates on the IP (and transport) layer.  It is a stateless\npacket filter that can be used to filter packets based on\nsource and destination IP addresses, source and destination\nports, protocol, and interface.");
        }
    }
}
