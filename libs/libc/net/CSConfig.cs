using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Net;

internal sealed class NetMenu : Menu
{
    public NetworkRelatedOptionsMenu workRelatedOptions { get; private set; } = null!;

    internal NetMenu()
    {
        workRelatedOptions = this.Add(new NetworkRelatedOptionsMenu());
    }
}

internal sealed class NetworkRelatedOptionsMenu : Menu
{
    public Config<bool> LibcIPv4Addrconv { get; private set; } = null!;
    public Config<bool> LibcIPv6Addrconv { get; private set; } = null!;

    internal NetworkRelatedOptionsMenu() : base("Network-Related Options")
    {
        if (!Symbols.NetIpv4.Value)
        {
            LibcIPv4Addrconv = this.Config<bool>("LIBC_IPv4_ADDRCONV")
                .Prompt("IPv4 address conversions")
                .Default(false);
        }

        if (!Symbols.NetIpv6.Value)
        {
            LibcIPv6Addrconv = this.Config<bool>("LIBC_IPv6_ADDRCONV")
                .Prompt("IPv6 address conversions")
                .Default(false);
        }
    }
}
