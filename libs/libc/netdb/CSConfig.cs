using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Netdb;

internal sealed class NetdbMenu : Menu
{
    public Config<bool> LibcNetdb { get; private set; } = null!;
    public NetdbSupportMenu Support { get; private set; } = null!;

    internal NetdbMenu()
    {
        if (Symbols.NetIpv4.Value || Symbols.NetIpv6.Value)
        {
            LibcNetdb = this.Config<bool>("LIBC_NETDB")
                .Prompt("netdb support")
                .Default(false);
        }

        Support = this.Add(new NetdbSupportMenu());
    }
}

internal sealed class NetdbSupportMenu : Menu
{
    public enum DnsServerAddressType { Noaddr, IPv4, IPv6 }
    public Config<bool> LibcGaistrerror { get; private set; } = null!;
    public Config<bool> LibcGaistrerrorErrnum { get; private set; } = null!;
    public Config<int> NetdbBufsize { get; private set; } = null!;
    public Config<int> NetdbMaxIPv4ADDR { get; private set; } = null!;
    public Config<int> NetdbMaxIPv6ADDR { get; private set; } = null!;
    public Config<bool> NetdbHostfile { get; private set; } = null!;
    public Config<string> NetdbHostconfPath { get; private set; } = null!;
    public Config<int> NetdbMaxAltnames { get; private set; } = null!;
    public Config<bool> NetdbDnsclient { get; private set; } = null!;
    public Config<int> NetdbDnsclientEntries { get; private set; } = null!;
    public Config<int> NetdbDnsclientNamesize { get; private set; } = null!;
    public Config<int> NetdbDnsclientLifesec { get; private set; } = null!;
    public Config<int> NetdbDnsclientMaxresponse { get; private set; } = null!;
    public Config<int> NetdbDnsclientRecvTimeout { get; private set; } = null!;
    public Config<int> NetdbDnsclientSendTimeout { get; private set; } = null!;
    public Config<int> NetdbDnsclientMaxTimeout { get; private set; } = null!;
    public Config<int> NetdbDnsclientRetries { get; private set; } = null!;
    public Config<bool> NetdbResolvconf { get; private set; } = null!;
    public Config<string> NetdbResolvconfPath { get; private set; } = null!;
    public Config<bool> NetdbResolvconfNonstdport { get; private set; } = null!;
    public Config<int> NetdbDnsserverNameservers { get; private set; } = null!;
    public Choice<DnsServerAddressType> SelectedDnsServerAddressType { get; private set; } = null!;
    public Config<Hex> NetdbDnsserverIPv4ADDR { get; private set; } = null!;
    public Config<Hex> NetdbDnsserverIPv6ADDR1 { get; private set; } = null!;
    public Config<Hex> NetdbDnsserverIPv6ADDR2 { get; private set; } = null!;
    public Config<Hex> NetdbDnsserverIPv6ADDR3 { get; private set; } = null!;
    public Config<Hex> NetdbDnsserverIPv6ADDR4 { get; private set; } = null!;
    public Config<Hex> NetdbDnsserverIPv6ADDR5 { get; private set; } = null!;
    public Config<Hex> NetdbDnsserverIPv6ADDR6 { get; private set; } = null!;
    public Config<Hex> NetdbDnsserverIPv6ADDR7 { get; private set; } = null!;
    public Config<Hex> NetdbDnsserverIPv6ADDR8 { get; private set; } = null!;

    internal NetdbSupportMenu() : base("NETDB Support")
    {
        if (Symbols.LibcNetdb.Value)
        {
            LibcGaistrerror = this.Config<bool>("LIBC_GAISTRERROR")
                .Prompt("Enable gai_strerror")
                .Default(false)
                .Help("The gai_strerror() function shall return a text string describing an error\nvalue for the getaddrinfo() and getnameinfo(). But it can also require a lot\nof memory. If this option is not selected, gai_strerror() will still exist in\nthe build but it will not decode error values.");
        }

        LibcGaistrerrorErrnum = this.Config<bool>("LIBC_GAISTRERROR_ERRNUM")
            .Prompt("Print unknown error code in gai_strerror()")
            .Default(() => !LibcGaistrerror.Value)
            .Help("If this option is selected, then gai_strerror() will print error code\nfor unknown errors like \"Unknown error 11\". Default enabled when\nLIBC_GAISTRERROR is not selected.");

        if (Symbols.LibcNetdb.Value)
        {
            NetdbBufsize = this.Config<int>("NETDB_BUFSIZE")
                .Prompt("gethostbyname/gethostbyaddr buffer size")
                .Default(256);
        }

        if (Symbols.NetIpv4.Value)
        {
            if (Symbols.LibcNetdb.Value)
            {
                NetdbMaxIPv4ADDR = this.Config<int>("NETDB_MAX_IPv4ADDR")
                    .Prompt("Max number of IPv4 addresses per host")
                    .Default(1)
                    .Help("This setting determines the maximum number of IPv4 addresses\nstored to the name resolution cache for a given host.");
            }
        }

        if (Symbols.NetIpv6.Value)
        {
            if (Symbols.LibcNetdb.Value)
            {
                NetdbMaxIPv6ADDR = this.Config<int>("NETDB_MAX_IPv6ADDR")
                    .Prompt("Max number of IPv6 addresses per host")
                    .Default(1)
                    .Help("This setting determines the maximum number of IPv6 addresses\nstored to the name resolution cache for a given host.");
            }
        }

        NetdbHostfile = this.Config<bool>("NETDB_HOSTFILE", isMenu: true)
            .Prompt("Network host file support")
            .Default(false)
            .Help("Enable network host table look ups via gethostbyname() and\ngethostbyaddr().");
        if (Symbols.NetdbHostfile.Value)
        {
            Symbols.LibcNetdb.Value = true;
        }

        if (NetdbHostfile.Value)
        {
            NetdbHostconfPath = this.Config<string>("NETDB_HOSTCONF_PATH")
                .Prompt("Path to host configuration file")
                .Default("/etc/hosts");

            NetdbMaxAltnames = this.Config<int>("NETDB_MAX_ALTNAMES")
                .Prompt("Max number of alternate host names")
                .Default(4);
        }

        if (Symbols.Net.Value && Symbols.NetUdp.Value)
        {
            NetdbDnsclient = this.Config<bool>("NETDB_DNSCLIENT", isMenu: true)
                .Prompt("DNS Name resolution")
                .Default(false)
                .Help("Enable support for the name resolution; Enable network host\nresolution via gethostbyname().");
            if (Symbols.NetdbDnsclient.Value)
            {
                Symbols.LibcNetdb.Value = true;
                Symbols.NetSockopts.Value = true;
            }
        }

        if (NetdbDnsclient.Value)
        {
            NetdbDnsclientEntries = this.Config<int>("NETDB_DNSCLIENT_ENTRIES")
                .Prompt("Number of DNS resolver entries")
                .Default(0, when: static () => Symbols.DefaultSmall.Value)
                .Default(8, when: static () => !Symbols.DefaultSmall.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Number of cached DNS resolver entries.  Default: 8.  Zero disables\nall cached name resolutions.\n\nDisabling the DNS cache means that each access call to\ngethostbyname() will result in a new DNS network query.  If\nCONFIG_NETDB_DNSCLIENT_ENTRIES is non-zero, then entries will be\ncached and if the name mapping can be found in that cache, the\nnetwork query can be avoid.  Of course, this is only useful if you\nquery the same name often and if the IP address of the name is\nstable.  If the IP address can change, then caching DNS address\nmight have undesirable side-effects (see help for\nCONFIG_NETDB_DNSCLIENT_LIFESEC).");

            NetdbDnsclientNamesize = this.Config<int>("NETDB_DNSCLIENT_NAMESIZE")
                .Prompt("Max size of a cached hostname")
                .Default(static () => Symbols.PathMax.Raw)
                .Help("The size of a hostname string in the DNS resolver cache is fixed.\nThis setting provides the maximum size of a hostname.  Names longer\nthan this will be aliased!  Default: 32");

            NetdbDnsclientLifesec = this.Config<int>("NETDB_DNSCLIENT_LIFESEC")
                .Prompt("Life of a DNS cache entry (seconds)")
                .Default(3600)
                .Help("Cached entries in the name resolution cache older than this will not\nbe used.  Default: 1 hour.  Zero means that entries will not expire.\n\nSmall values of CONFIG_NETDB_DNSCLIENT_LIFESEC may result in more\nnetwork DNS queries; larger values can make a host unreachable for\nthe entire duration of the timeout value.  This might happen, for\nexample, if the remote host was assigned a different IP address by\na DHCP server.");

            NetdbDnsclientMaxresponse = this.Config<int>("NETDB_DNSCLIENT_MAXRESPONSE")
                .Prompt("Max response size")
                .Default(512)
                .Help("This setting determines the maximum size of response message that\ncan be received by the DNS resolver.  The default used to be 96,\nwhich might be enough if you have a control on the DNS servers.\nIt may need to be larger on enterprise networks.");

            NetdbDnsclientRecvTimeout = this.Config<int>("NETDB_DNSCLIENT_RECV_TIMEOUT")
                .Prompt("DNS receive timeout")
                .Default(5)
                .Help("This is the timeout value when DNS receives response after\ndns_send_query, unit: seconds");

            NetdbDnsclientSendTimeout = this.Config<int>("NETDB_DNSCLIENT_SEND_TIMEOUT")
                .Prompt("DNS send timeout")
                .Default(static () => Symbols.NetdbDnsclientRecvTimeout.Raw)
                .Help("This is the timeout value when DNS send request on dns_send_query,\nunit: seconds");

            NetdbDnsclientMaxTimeout = this.Config<int>("NETDB_DNSCLIENT_MAX_TIMEOUT")
                .Prompt("DNS maximum timeout")
                .Default(30)
                .Help("Maximum timeout value in seconds when using exponential backoff\nfor DNS retries. The timeout grows exponentially with each retry\n(base_timeout * 2^retry_count) but is capped at this maximum value.\nSet to 0 to disable the cap.");

            NetdbDnsclientRetries = this.Config<int>("NETDB_DNSCLIENT_RETRIES")
                .Prompt("Number of retries for DNS request")
                .Default(3)
                .Help("This setting determines how many times resolver retries request\nuntil failing.");

            NetdbResolvconf = this.Config<bool>("NETDB_RESOLVCONF")
                .Prompt("DNS resolver file support")
                .Default(false)
                .Help("Enable DNS server look ups in resolver file like /etc/resolv.conf.");

            if (NetdbResolvconf.Value)
            {
                NetdbResolvconfPath = this.Config<string>("NETDB_RESOLVCONF_PATH")
                    .Prompt("Path to host configuration file")
                    .Default("/etc/resolv.conf");

                NetdbResolvconfNonstdport = this.Config<bool>("NETDB_RESOLVCONF_NONSTDPORT")
                    .Prompt("Non-standard port support")
                    .Default(false)
                    .Help("By default, the resolv.conf file will hold only records like:\n\n        nameserver xx.xx.xx.xx\n        nameserver xxxx:::::::xxxx\n\nThe default port of 53 is always assumed.\n\nIf this option is selected, then OpenBSD style resolv.conf files\nwill be supported.  This adds logic for a bracket port notation\nlike:\n\n        nameserver [xx.xx.xx.xx]:ppppp\n        nameserver [xxxx:::::::xxxx]:ppppp");
            }

            NetdbDnsserverNameservers = this.Config<int>("NETDB_DNSSERVER_NAMESERVERS")
                .Prompt("Max number of configured nameservers")
                .Default(1)
                .Help("This setting determines how many nameservers there can be\nin use concurrently.");

            if (!NetdbResolvconf.Value)
            {
                SelectedDnsServerAddressType = this.Choice<DnsServerAddressType>(choice =>
                {
                    choice.Prompt("DNS server address type");
                    choice.Default(DnsServerAddressType.IPv4, when: static () => Symbols.NetIpv4.Value);
                    choice.Default(DnsServerAddressType.IPv6, when: static () => !Symbols.NetIpv4.Value && Symbols.NetIpv6.Value);
                    choice.Default(DnsServerAddressType.Noaddr, when: static () => !Symbols.NetIpv4.Value && !Symbols.NetIpv6.Value);

                    choice.Option(DnsServerAddressType.Noaddr, "NETDB_DNSSERVER_NOADDR", "No default DNS server address")
                        .Help("There is not default DNS nameserver address.  Application must call\ndns_add_nameserver() at runtime to add the DNS server address.");

                    if (Symbols.NetIpv4.Value)
                    {
                        choice.Option(DnsServerAddressType.IPv4, "NETDB_DNSSERVER_IPv4", "IPv4 DNS server address")
                            .Help("An IPv4 default DNS nameserver address will be provided.  Application\nmay overwrite this start default server address by calling\ndns_add_nameserver() at runtime.");
                    }

                    if (Symbols.NetIpv6.Value)
                    {
                        choice.Option(DnsServerAddressType.IPv6, "NETDB_DNSSERVER_IPv6", "IPv6 DNS server address")
                            .Help("An IPv6 default DNS nameserver address will be provided.  Application\nmay overwrite this start default server address by calling\ndns_add_nameserver() at runtime.");
                    }
                });
            }

            if (SelectedDnsServerAddressType.Is(DnsServerAddressType.IPv4))
            {
                NetdbDnsserverIPv4ADDR = this.Config<Hex>("NETDB_DNSSERVER_IPv4ADDR")
                    .Prompt("Target IPv4 address")
                    .Default(static () => RuleValue.From("0x0a000001"))
                    .Help("Default DNS server IPv4 address in host byte order.  Default value\n10.0.0.1.  This may be changed via dns_add_nameserver().");
            }

            if (SelectedDnsServerAddressType.Is(DnsServerAddressType.IPv6))
            {
                NetdbDnsserverIPv6ADDR1 = this.Config<Hex>("NETDB_DNSSERVER_IPv6ADDR_1")
                    .Prompt("[0]")
                    .Default(static () => RuleValue.From("0xfc00"))
                    .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                    .Help("This is the default IP address of the DNS server.  This is a 16-bit\ninteger value in host order.  Each of the eight values forming the\nfull IPv6 address must be specified individually.  This is the first\nof the 8-values.  The default for all eight values is fc00::1.");

                NetdbDnsserverIPv6ADDR2 = this.Config<Hex>("NETDB_DNSSERVER_IPv6ADDR_2")
                    .Prompt("[1]")
                    .Default(static () => RuleValue.From("0x0000"))
                    .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                    .Help("This is the default IP address of the DNS server.  This is a 16-bit\ninteger value in host order.  Each of the eight values forming the\nfull IPv6 address must be specified individually.  This is the second\nof the 8-values.  The default for all eight values is fc00::1.");

                NetdbDnsserverIPv6ADDR3 = this.Config<Hex>("NETDB_DNSSERVER_IPv6ADDR_3")
                    .Prompt("[2]")
                    .Default(static () => RuleValue.From("0x0000"))
                    .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                    .Help("This is the default IP address of the DNS server.  This is a 16-bit\ninteger value in host order.  Each of the eight values forming the\nfull IPv6 address must be specified individually.  This is the third\nof the 8-values.  The default for all eight values is fc00::1.");

                NetdbDnsserverIPv6ADDR4 = this.Config<Hex>("NETDB_DNSSERVER_IPv6ADDR_4")
                    .Prompt("[3]")
                    .Default(static () => RuleValue.From("0x0000"))
                    .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                    .Help("This is the default IP address of the DNS server.  This is a 16-bit\ninteger value in host order.  Each of the eight values forming the\nfull IPv6 address must be specified individually.  This is the fourth\nof the 8-values.  The default for all eight values is fc00::1.");

                NetdbDnsserverIPv6ADDR5 = this.Config<Hex>("NETDB_DNSSERVER_IPv6ADDR_5")
                    .Prompt("[4]")
                    .Default(static () => RuleValue.From("0x0000"))
                    .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                    .Help("This is the default IP address of the DNS server.  This is a 16-bit\ninteger value in host order.  Each of the eight values forming the\nfull IPv6 address must be specified individually.  This is the fifth\nof the 8-values.  The default for all eight values is fc00::1.");

                NetdbDnsserverIPv6ADDR6 = this.Config<Hex>("NETDB_DNSSERVER_IPv6ADDR_6")
                    .Prompt("[5]")
                    .Default(static () => RuleValue.From("0x0000"))
                    .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                    .Help("This is the default IP address of the DNS server.  This is a 16-bit\ninteger value in host order.  Each of the eight values forming the\nfull IPv6 address must be specified individually.  This is the sixth\nof the 8-values.  The default for all eight values is fc00::1.");

                NetdbDnsserverIPv6ADDR7 = this.Config<Hex>("NETDB_DNSSERVER_IPv6ADDR_7")
                    .Prompt("[6]")
                    .Default(static () => RuleValue.From("0x0000"))
                    .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                    .Help("This is the default IP address of the DNS server.  This is a 16-bit\ninteger value in host order.  Each of the eight values forming the\nfull IPv6 address must be specified individually.  This is the seventh\nof the 8-values.  The default for all eight values is fc00::1.");

                NetdbDnsserverIPv6ADDR8 = this.Config<Hex>("NETDB_DNSSERVER_IPv6ADDR_8")
                    .Prompt("[7]")
                    .Default(static () => RuleValue.From("0x0001"))
                    .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                    .Help("This is the default IP address of the DNS server.  This is a 16-bit\ninteger value in host order.  Each of the eight values forming the\nfull IPv6 address must be specified individually.  This is the last\nof the 8-values.  The default for all eight values is fc00::1.");
            }
        }
    }
}
