using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Netfilter;

internal sealed class NetfilterMenu : Menu
{
    public Config<bool> NetIptables { get; private set; } = null!;

    internal NetfilterMenu()
    {
        if (Symbols.NetIpv4.Value || Symbols.NetIpv6.Value)
        {
            if (Symbols.NetSockopts.Value)
            {
                if (Symbols.NetNat.Value || Symbols.NetIpfilter.Value)
                {
                    NetIptables = this.Config<bool>("NET_IPTABLES")
                        .Prompt("Iptables & Ip6tables Interface")
                        .Default(true)
                        .Help("Enable or disable iptables compatible interface (for NAT).");
                }
            }
        }
    }
}
