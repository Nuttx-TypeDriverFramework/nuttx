using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Inet;

internal sealed class InetMenu : Menu
{
    public Config<bool> NetIpv4Checksums { get; private set; } = null!;

    internal InetMenu()
    {
        NetIpv4Checksums = this.Config<bool>("NET_IPV4_CHECKSUMS")
            .Prompt("IPV4 checksums")
            .Default(true)
            .Help("Enable/disable IPV4 checksum support.");
    }
}
