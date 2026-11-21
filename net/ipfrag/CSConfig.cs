using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Ipfrag;

internal sealed class IpfragMenu : Menu
{
    public Config<bool> NetIpfrag { get; private set; } = null!;
    public Config<int> NetIpfragReassMaxage { get; private set; } = null!;

    internal IpfragMenu()
    {
        if ((RuleValue)(Symbols.NetIpv4.Value || Symbols.NetIpv6.Value) & Symbols.IobNchains.Raw > RuleValue.From("0"))
        {
            NetIpfrag = this.Config<bool>("NET_IPFRAG")
                .Prompt("IP fragmentation support")
                .Default(false)
                .Help("Enable support IP packet fragmentation and IP packet reassembly of\nfragmented IP packets.");
        }

        if (NetIpfrag.Value)
        {
            NetIpfragReassMaxage = this.Config<int>("NET_IPFRAG_REASS_MAXAGE")
                .Prompt("IP fragmentation timeout")
                .Default(20)
                .Help("The maximum time an IP fragment should wait in the reassembly buffer\nbefore it is dropped.  Units are deci-seconds. Default: 2 seconds.");
        }
    }
}
