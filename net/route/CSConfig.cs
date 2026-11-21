using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Route;

internal sealed class RouteMenu : Menu
{
    public RouteRoutingTableConfigurationMenu RoutingTableConfiguration { get; private set; } = null!;

    internal RouteMenu()
    {
        RoutingTableConfiguration = this.Add(new RouteRoutingTableConfigurationMenu());
    }
}

internal sealed class RouteRoutingTableConfigurationMenu : Menu
{
    public enum IPv4RoutingTable { Ramroute, Romroute, Fileroute }
    public enum IPv6RoutingTable { Ramroute, Romroute, Fileroute }
    public Config<bool> NetRoute { get; private set; } = null!;
    public Choice<IPv4RoutingTable> SelectedIPv4RoutingTable { get; private set; } = null!;
    public Config<int> RouteMaxIPv4Ramroutes { get; private set; } = null!;
    public Config<bool> RouteIPv4Cacheroute { get; private set; } = null!;
    public Config<int> RouteMaxIPv4Cacheroutes { get; private set; } = null!;
    public Choice<IPv6RoutingTable> SelectedIPv6RoutingTable { get; private set; } = null!;
    public Config<int> RouteMaxIPv6Ramroutes { get; private set; } = null!;
    public Config<string> RouteFiledir { get; private set; } = null!;
    public Config<bool> RouteIPv6Cacheroute { get; private set; } = null!;
    public Config<int> RouteMaxIPv6Cacheroutes { get; private set; } = null!;
    public Config<bool> RouteLongestMatch { get; private set; } = null!;

    internal RouteRoutingTableConfigurationMenu() : base("Routing Table Configuration")
    {
        if (Symbols.NetIpv4.Value || Symbols.NetIpv6.Value)
        {
            NetRoute = this.Config<bool>("NET_ROUTE")
                .Prompt("Routing table support")
                .Default(false)
                .Help("Build in support for a routing table.  See include/net/route.h");
        }

        if (NetRoute.Value)
        {
            if (Symbols.NetIpv4.Value)
            {
                SelectedIPv4RoutingTable = this.Choice<IPv4RoutingTable>(choice =>
                {
                    choice.Prompt("IPv4 routing table");
                    choice.Default(IPv4RoutingTable.Ramroute);

                    choice.Option(IPv4RoutingTable.Ramroute, "ROUTE_IPv4_RAMROUTE", "In-memory")
                        .Help("Select to used a IPv4 routing table RAM.");

                    choice.Option(IPv4RoutingTable.Romroute, "ROUTE_IPv4_ROMROUTE", "Read-only")
                        .Help("Select to used a fixed read-only IPv4 routing table in FLASH or ROM.\nIn this case, the board-specific logic must provide a routing table\nof the form of a simple array:\n\n        FAR const struct net_route_ipv4_s g_ipv4_routes[];\n        const unsigned int g_ipv4_nroutes;\n\nNOTE:  The read-only variable g_ipv4_nroutes must be set to the\nactual number of valid entries in the array.");

                    choice.Option(IPv4RoutingTable.Fileroute, "ROUTE_IPv4_FILEROUTE", "File")
                        .Help("Select to used a IPv4 routing table in a file in a mounted file system.");
                });
            }

            if (SelectedIPv4RoutingTable.Is(IPv4RoutingTable.Ramroute))
            {
                RouteMaxIPv4Ramroutes = this.Config<int>("ROUTE_MAX_IPv4_RAMROUTES")
                    .Prompt("Preallocated IPv4 routing table entries")
                    .Default(4)
                    .Help("The number of preallocated of the IPv4 routing table entries.  This\neliminates dynamica memory allocations, but limits the maximum size\nof the in-memory routing table to this number.");
            }

            if (SelectedIPv4RoutingTable.Is(IPv4RoutingTable.Fileroute))
            {
                RouteIPv4Cacheroute = this.Config<bool>("ROUTE_IPv4_CACHEROUTE")
                    .Prompt("In-memory IPv4 cache")
                    .Default(false)
                    .Help("Accessing a routing table on a file system before each packet is sent\ncan harm performance.  This option will cache a few of the most\nfrequently used routing table entries in memory to reduce performance\nissues.");
            }

            if (RouteIPv4Cacheroute.Value)
            {
                RouteMaxIPv4Cacheroutes = this.Config<int>("ROUTE_MAX_IPv4_CACHEROUTES")
                    .Prompt("IPv4 cache size")
                    .Default(4)
                    .Help("This determines the maximum number of routes that can be cached in\nmemory.");
            }

            if (Symbols.NetIpv6.Value)
            {
                SelectedIPv6RoutingTable = this.Choice<IPv6RoutingTable>(choice =>
                {
                    choice.Prompt("IPv6 routing table");
                    choice.Default(IPv6RoutingTable.Ramroute);

                    choice.Option(IPv6RoutingTable.Ramroute, "ROUTE_IPv6_RAMROUTE", "In-memory")
                        .Help("Select to use a IPv6 routing table RAM.");

                    choice.Option(IPv6RoutingTable.Romroute, "ROUTE_IPv6_ROMROUTE", "Read-only")
                        .Help("Select to use a fixed read-only IPv6 routing table in FLASH or ROM.\nIn this case, the board-specific logic must provide a routing table\nof the form of simply array:\n\n        FAR const struct net_route_ipv6_s g_ipv6_routes[];\n        const unsigned int g_ipv6_nroutes;\n\nNOTE:  The read-only variable g_ipv6_nroutes must be set to the\nactual number of valid entries in the array.");

                    choice.Option(IPv6RoutingTable.Fileroute, "ROUTE_IPv6_FILEROUTE", "File")
                        .Help("Select to use a IPv6 routing table in a file in a mounted file system.");
                });
            }

            if (SelectedIPv6RoutingTable.Is(IPv6RoutingTable.Ramroute))
            {
                RouteMaxIPv6Ramroutes = this.Config<int>("ROUTE_MAX_IPv6_RAMROUTES")
                    .Prompt("Preallocated IPv6 routing table entries")
                    .Default(4)
                    .Help("The number of preallocated of the IPv6 routing table entries.  This\neliminates dynamica memory allocations, but limits the maximum size\nof the in-memory routing table to this number.");
            }

            if (SelectedIPv4RoutingTable.Is(IPv4RoutingTable.Fileroute) || SelectedIPv6RoutingTable.Is(IPv6RoutingTable.Fileroute))
            {
                RouteFiledir = this.Config<string>("ROUTE_FILEDIR")
                    .Prompt("Routing table directory")
                    .Default(static () => Symbols.LibcTmpdir.Raw)
                    .Help("Provides the full path to location in the file system where routing\ntable will be accessed.  This is a string and should not include\nany trailing '/'.");
            }

            if (SelectedIPv6RoutingTable.Is(IPv6RoutingTable.Fileroute))
            {
                RouteIPv6Cacheroute = this.Config<bool>("ROUTE_IPv6_CACHEROUTE")
                    .Prompt("In-memory IPv6 cache")
                    .Default(false)
                    .Help("Accessing a routing table on a file system before each packet is sent\ncan harm performance.  This option will cache a few of the most\nfrequently used routing table entries in memory to reduce performance\nissues.");
            }

            if (RouteIPv6Cacheroute.Value)
            {
                RouteMaxIPv6Cacheroutes = this.Config<int>("ROUTE_MAX_IPv6_CACHEROUTES")
                    .Prompt("IPv6 cache size")
                    .Default(4)
                    .Help("This determines the maximum number of routes that can be cached in\nmemory.");
            }

            RouteLongestMatch = this.Config<bool>("ROUTE_LONGEST_MATCH")
                .Prompt("Enable longest prefix match support")
                .Default(true)
                .Help("Enable support for longest prefix match routing.\n(\"Longest Match\" in RFC 1812, Section 5.2.4.3, Page 75)");
        }
    }
}
