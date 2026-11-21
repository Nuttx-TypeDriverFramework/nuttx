using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Igmp;

internal sealed class IgmpMenu : Menu
{
    public Config<bool> NetIgmp { get; private set; } = null!;
    public Config<bool> NetIgmpChecksums { get; private set; } = null!;

    internal IgmpMenu()
    {
        if (Symbols.NetIpv4.Value)
        {
            NetIgmp = this.Config<bool>("NET_IGMP")
                .Prompt("IGMPv2 client support")
                .Default(false)
                .Help("Enable IGMPv2 client support.");
            if (Symbols.NetIgmp.Value)
            {
                Symbols.NetMcastgroup.Value = true;
                Symbols.NetdevIfindex.Value = true;
            }
        }

        NetIgmpChecksums = this.Config<bool>("NET_IGMP_CHECKSUMS")
            .Prompt("IGMP checksums")
            .Default(true)
            .Help("Enable/disable IGMP checksum support.");

        if (NetIgmp.Value)
        {
        }
    }
}
