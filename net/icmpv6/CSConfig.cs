using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Icmpv6;

internal sealed class Icmpv6Menu : Menu
{
    public Icmpv6ICMPv6NetworkingSupportMenu ICMPv6NetworkingSupport { get; private set; } = null!;

    internal Icmpv6Menu()
    {
        ICMPv6NetworkingSupport = this.Add(new Icmpv6ICMPv6NetworkingSupportMenu());
    }
}

internal sealed class Icmpv6ICMPv6NetworkingSupportMenu : Menu
{
    public Config<bool> NetICMPv6 { get; private set; } = null!;
    public Config<bool> NetICMPv6NoStack { get; private set; } = null!;
    public Config<int> NetICMPv6PmtuEntries { get; private set; } = null!;
    public Config<int> NetICMPv6PmtuTimeout { get; private set; } = null!;
    public Config<bool> NetICMPv6Socket { get; private set; } = null!;
    public Config<bool> NetICMPv6Checksums { get; private set; } = null!;
    public Config<bool> NetICMPv6Neighbor { get; private set; } = null!;
    public Config<int> ICMPv6NeighborMaxtries { get; private set; } = null!;
    public Config<int> ICMPv6NeighborDelaymsec { get; private set; } = null!;
    public Config<bool> NetICMPv6Autoconf { get; private set; } = null!;
    public Config<int> ICMPv6AutoconfMaxtries { get; private set; } = null!;
    public Config<int> ICMPv6AutoconfDelaymsec { get; private set; } = null!;
    public Config<bool> ICMPv6AutoconfRdnss { get; private set; } = null!;
    public Config<bool> NetICMPv6Router { get; private set; } = null!;
    public Config<int> NetICMPv6RouterLifetime { get; private set; } = null!;
    public Config<bool> NetICMPv6RouterManual { get; private set; } = null!;
    public Config<int> NetICMPv6Preflen { get; private set; } = null!;
    public Config<Hex> NetICMPv6Prefix1 { get; private set; } = null!;
    public Config<Hex> NetICMPv6Prefix2 { get; private set; } = null!;
    public Config<Hex> NetICMPv6Prefix3 { get; private set; } = null!;
    public Config<Hex> NetICMPv6Prefix4 { get; private set; } = null!;
    public Config<Hex> NetICMPv6Prefix5 { get; private set; } = null!;
    public Config<Hex> NetICMPv6Prefix6 { get; private set; } = null!;
    public Config<Hex> NetICMPv6Prefix7 { get; private set; } = null!;
    public Config<Hex> NetICMPv6Prefix8 { get; private set; } = null!;
    public Config<bool> NetICMPv6RouterRdnss { get; private set; } = null!;
    public Config<int> NetICMPv6PreallocConns { get; private set; } = null!;
    public Config<int> NetICMPv6AllocConns { get; private set; } = null!;
    public Config<int> NetICMPv6MaxConns { get; private set; } = null!;
    public Config<int> NetICMPv6Npollwaiters { get; private set; } = null!;

    internal Icmpv6ICMPv6NetworkingSupportMenu() : base("ICMPv6 Networking Support")
    {
        if (Symbols.Net.Value)
        {
            NetICMPv6 = this.Config<bool>("NET_ICMPv6")
                .Prompt("Enable ICMPv6 networking")
                .Default(false)
                .Help("Enable minimal ICMPv6 support. Includes built-in support\nfor sending replies to received ECHO (ping) requests.");
            if (Symbols.NetIcmpv6.Value)
            {
                Symbols.NetMcastgroup.Value = true;
            }
        }

        NetICMPv6NoStack = this.Config<bool>("NET_ICMPv6_NO_STACK")
            .Prompt("Disable ICMPv6 stack")
            .Default(false)
            .Help("Build without ICMPv6 stack even if ICMPv6 networking support enabled.");
        if (Symbols.NetIcmpv6NoStack.Value)
        {
            Symbols.NetIcmpv6.Value = true;
        }

        if (NetICMPv6.Value && !NetICMPv6NoStack.Value)
        {
            NetICMPv6PmtuEntries = this.Config<int>("NET_ICMPv6_PMTU_ENTRIES")
                .Prompt("PMTUD ICMPv6 pmtu entry")
                .Default(0)
                .Help("The number of the ICMPv6 pmtu entry");

            if (Symbols.NetIcmpv6PmtuEntries.Raw != RuleValue.From("0"))
            {
                NetICMPv6PmtuTimeout = this.Config<int>("NET_ICMPv6_PMTU_TIMEOUT")
                    .Prompt("PMTUD ICMPv6 pmtu entry timeout (Time Unit:minute)")
                    .Default(10)
                    .Help("The timeout of the ICMPv6 pmtu entry");
            }

            NetICMPv6Socket = this.Config<bool>("NET_ICMPv6_SOCKET")
                .Prompt("IPPROTO_ICMP6 socket support")
                .Default(false)
                .Help("Enable support for IPPROTO_ICMP6 sockets.  These sockets are needed\nfor application level support for sending ICMPv7 ECHO requests and\nreceiving associated ICMPv6 ECHO replies.");
            if (Symbols.NetIcmpv6Socket.Value)
            {
                Symbols.NetReadahead.Value = true;
            }

            NetICMPv6Checksums = this.Config<bool>("NET_ICMPv6_CHECKSUMS")
                .Prompt("ICMPv6 checksums")
                .Default(true)
                .Help("Enable/disable ICMPv6 checksum support.");

            NetICMPv6Neighbor = this.Config<bool>("NET_ICMPv6_NEIGHBOR")
                .Prompt("Solicit destination addresses")
                .Default(false)
                .Help("Enable logic to send ICMPv6 neighbor solicitation requests if\nthe target IPv6 address mapping does not appear in the Neighbor\ntable.");

            if (NetICMPv6Neighbor.Value)
            {
                ICMPv6NeighborMaxtries = this.Config<int>("ICMPv6_NEIGHBOR_MAXTRIES")
                    .Prompt("ICMPv6 neighbor solicitation retries")
                    .Default(5)
                    .Help("Send the Neighbor solicitation this number of times before giving\nup and deciding that the target IP6 address is non reachable.");

                ICMPv6NeighborDelaymsec = this.Config<int>("ICMPv6_NEIGHBOR_DELAYMSEC")
                    .Prompt("ICMPv6 neighbor re-solicit delay")
                    .Default(20)
                    .Help("Wait this number of milliseconds after sending the Neighbor\nSolicitation before checking if the IPv6 address mapping is present\nin the Neighbor Table.  This time should be related to the maximum\nround trip time on the network since it is basically the time from\nwhen an Neighbor Solicitation is sent until the Neighbor\nAdvertisement is received.");
            }

            NetICMPv6Autoconf = this.Config<bool>("NET_ICMPv6_AUTOCONF")
                .Prompt("ICMPv6 auto-configuration")
                .Default(false)
                .Help("Enable ioctl() logic that implements ICMPv6 auto configuration.\nICMPv6 auto configuration is an alternative to DHCPv6 for obtaining\nan IPv6 address from a router.");

            if (NetICMPv6Autoconf.Value)
            {
                ICMPv6AutoconfMaxtries = this.Config<int>("ICMPv6_AUTOCONF_MAXTRIES")
                    .Prompt("ICMPv6 router solicitation retries")
                    .Default(5)
                    .Help("Send the Router solicitation this number of times before giving\nup and deciding that no router is going to provide an IP address.");

                ICMPv6AutoconfDelaymsec = this.Config<int>("ICMPv6_AUTOCONF_DELAYMSEC")
                    .Prompt("ICMPv6 router re-solicit delay")
                    .Default(20)
                    .Help("Wait this number of milliseconds before re-sending the Router\nSolicitation.  This time should be related to the maximum\nround trip time on the network since it is basically the time from\nwhen an Router Solicitation is sent until the Router\nAdvertisement is received.");

                ICMPv6AutoconfRdnss = this.Config<bool>("ICMPv6_AUTOCONF_RDNSS")
                    .Prompt("ICMPv6 handle RDNSS field in router advertise")
                    .Default(false)
                    .Help("Handle the RDNSS field in the Router Advertisement and add it to\nnetdb DNS Server.");
            }

            NetICMPv6Router = this.Config<bool>("NET_ICMPv6_ROUTER")
                .Prompt("Router Advertisement")
                .Default(false)
                .Help("In a router-less environment, NuttX can be configured to provide a\nresponse to Router Solicitation messages and, hence, providing\naddressing to IPv6 nodes on the network.");

            if (NetICMPv6Router.Value)
            {
                NetICMPv6RouterLifetime = this.Config<int>("NET_ICMPv6_ROUTER_LIFETIME")
                    .Prompt("Router Advertisement router lifetime in seconds")
                    .Default(1800)
                    .Help("Set the router lifetime for advertising as a default router.\nSet to 0 to only advertise autoconfiguration prefix without\nadvertising as a router.");

                NetICMPv6RouterManual = this.Config<bool>("NET_ICMPv6_ROUTER_MANUAL")
                    .Prompt("Manual router prefix")
                    .Default(false)
                    .Help("Select this to set the advertised router prefix manually. Otherwise, it\nwill be derived from the device IPv6 address and prefix length set in\nthe netdev structure.");

                if (NetICMPv6RouterManual.Value)
                {
                    NetICMPv6Preflen = this.Config<int>("NET_ICMPv6_PREFLEN")
                        .Prompt("Prefix length")
                        .Default(64)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("128"))
                        .Help("The length (in bits) of the IPv6 address prefix.  This is the number\nof MS bits under the network mask.  The default of 64 would\ncorrespond to a network mask of:\n\n        0xffff:0xffff:0xffff:0xffff:0x0000:0x0000:0x0000:0x0000.");

                    this.Comment("Router Prefix");

                    NetICMPv6Prefix1 = this.Config<Hex>("NET_ICMPv6_PREFIX_1")
                        .Prompt("[0]")
                        .Default(static () => RuleValue.From("0xfc00"))
                        .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                        .Help("This the IPv6 address prefix that will be provided in the IPv6 Router\nAdvertisement message.  This is the first of the 8-values.  The\ndefault for all eight values is fc00::0.");

                    NetICMPv6Prefix2 = this.Config<Hex>("NET_ICMPv6_PREFIX_2")
                        .Prompt("[1]")
                        .Default(static () => RuleValue.From("0x0000"))
                        .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                        .Help("This the IPv6 address prefix that will be provided in the IPv6 Router\nAdvertisement message.  This is the second of the 8-values.  The\ndefault for all eight values is fc00::0.");

                    NetICMPv6Prefix3 = this.Config<Hex>("NET_ICMPv6_PREFIX_3")
                        .Prompt("[2]")
                        .Default(static () => RuleValue.From("0x0000"))
                        .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                        .Help("This the IPv6 address prefix that will be provided in the IPv6 Router\nAdvertisement message.  This is the third of the 8-values.  The\ndefault for all eight values is fc00::0.");

                    NetICMPv6Prefix4 = this.Config<Hex>("NET_ICMPv6_PREFIX_4")
                        .Prompt("[3]")
                        .Default(static () => RuleValue.From("0x0000"))
                        .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                        .Help("This the IPv6 address prefix that will be provided in the IPv6 Router\nAdvertisement message.  This is the fourth of the 8-values.  The\ndefault for all eight values is fc00::0.");

                    NetICMPv6Prefix5 = this.Config<Hex>("NET_ICMPv6_PREFIX_5")
                        .Prompt("[4]")
                        .Default(static () => RuleValue.From("0x0000"))
                        .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                        .Help("This the IPv6 address prefix that will be provided in the IPv6 Router\nAdvertisement message.  This is the fifth of the 8-values.  The\ndefault for all eight values is fc00::0.");

                    NetICMPv6Prefix6 = this.Config<Hex>("NET_ICMPv6_PREFIX_6")
                        .Prompt("[5]")
                        .Default(static () => RuleValue.From("0x0000"))
                        .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                        .Help("This the IPv6 address prefix that will be provided in the IPv6 Router\nAdvertisement message.  This is the sixth of the 8-values.  The\ndefault for all eight values is fc00::0.");

                    NetICMPv6Prefix7 = this.Config<Hex>("NET_ICMPv6_PREFIX_7")
                        .Prompt("[6]")
                        .Default(static () => RuleValue.From("0x0000"))
                        .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                        .Help("This the IPv6 address prefix that will be provided in the IPv6 Router\nAdvertisement message.  This is the seventh of the 8-values.  The\ndefault for all eight values is fc00::0.");

                    NetICMPv6Prefix8 = this.Config<Hex>("NET_ICMPv6_PREFIX_8")
                        .Prompt("[7]")
                        .Default(static () => RuleValue.From("0x0000"))
                        .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                        .Help("This the IPv6 address prefix that will be provided in the IPv6 Router\nAdvertisement message.  This is the last of the 8-values.  The\ndefault for all eight values is fc00::0.");

                    NetICMPv6RouterRdnss = this.Config<bool>("NET_ICMPv6_ROUTER_RDNSS")
                        .Prompt("Fill the RDNSS into Router Advertisement")
                        .Default(false)
                        .Help("Fill the RDNSS from the netdb DNS Server into the Router\nAdvertisement.");
                }
            }

            if (NetICMPv6Socket.Value)
            {
                NetICMPv6PreallocConns = this.Config<int>("NET_ICMPv6_PREALLOC_CONNS")
                    .Prompt("Preallocated ICMPv6 packet sockets")
                    .Default(4)
                    .Help("Number of ICMPv6 connections (all tasks).\n\nThis number of connections will be pre-allocated during system boot.\nIf dynamic connections allocation is enabled, more connections may\nbe allocated at a later time, as the system needs them. Else this\nwill be the maximum number of connections available to the system\nat all times.\n\nSet to 0 to disable (and rely only on dynamic allocations).");

                NetICMPv6AllocConns = this.Config<int>("NET_ICMPv6_ALLOC_CONNS")
                    .Prompt("Dynamic ICMPv6 connections allocation")
                    .Default(0)
                    .Help("Dynamic memory allocations for ICMPv6.\n\nWhen set to 0 all dynamic allocations are disabled.\n\nWhen set to 1 a new connection will be allocated every time,\nand it will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the connections in\nbatches (with batch size equal to this config). When a\nconnection is no longer needed, it will be returned to the\nfree connections pool, and it will never be deallocated!");

                if (Symbols.NetIcmpv6AllocConns.Raw > RuleValue.From("0"))
                {
                    NetICMPv6MaxConns = this.Config<int>("NET_ICMPv6_MAX_CONNS")
                        .Prompt("Maximum number of ICMPv6 connections")
                        .Default(0)
                        .Help("If dynamic connections allocation is selected (NET_ICMPv6_ALLOC_CONNS > 0)\nthis will limit the number of connections that can be allocated.\n\nThis is useful in case the system is under very heavy load (or\nunder attack), ensuring that the heap will not be exhausted.");
                }

                NetICMPv6Npollwaiters = this.Config<int>("NET_ICMPv6_NPOLLWAITERS")
                    .Prompt("Number of ICMPv6 poll waiters")
                    .Default(1);
            }
        }
    }
}
