using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net;

internal sealed class NetworkMenu : Menu
{
    public Config<bool> ArchHaveNet { get; private set; } = null!;
    public Config<bool> ArchHavePhy { get; private set; } = null!;
    public Config<bool> ArchPhyInterrupt { get; private set; } = null!;
    public Config<bool> ArchPhyPolled { get; private set; } = null!;
    public Config<bool> ArchHaveNetdevStatistics { get; private set; } = null!;
    public Config<bool> ArchHaveNetdevTimestamp { get; private set; } = null!;
    public Config<bool> NetWriteBuffers { get; private set; } = null!;
    public Config<bool> NetReadahead { get; private set; } = null!;
    public Config<bool> NetMcastgroup { get; private set; } = null!;
    public Config<bool> Net { get; private set; } = null!;
    public Config<bool> NetPromiscuous { get; private set; } = null!;
    public Config<int> NetDefaultMinPort { get; private set; } = null!;
    public Config<int> NetDefaultMaxPort { get; private set; } = null!;
    public NetworkDriverBufferConfigurationMenu DriverBufferConfiguration { get; private set; } = null!;
    public NetworkLinkLayerSupportMenu LinkLayerSupport { get; private set; } = null!;
    public NetworkInternetProtocolSelectionMenu InternetProtocolSelection { get; private set; } = null!;
    public Config<bool> Statistics { get; private set; } = null!;
    public Config<bool> NetHaveStar { get; private set; } = null!;
    public NetworkTopologiesMenu Topologies { get; private set; } = null!;
    public Config<bool> NetNoLto { get; private set; } = null!;

    internal NetworkMenu()
    {
        ArchHaveNet = this.Config<bool>("ARCH_HAVE_NET")
            .Default(false);

        ArchHavePhy = this.Config<bool>("ARCH_HAVE_PHY")
            .Default(false);

        ArchPhyInterrupt = this.Config<bool>("ARCH_PHY_INTERRUPT")
            .Default(false);

        ArchPhyPolled = this.Config<bool>("ARCH_PHY_POLLED")
            .Default(false);

        ArchHaveNetdevStatistics = this.Config<bool>("ARCH_HAVE_NETDEV_STATISTICS")
            .Default(false);

        ArchHaveNetdevTimestamp = this.Config<bool>("ARCH_HAVE_NETDEV_TIMESTAMP")
            .Default(false);

        NetWriteBuffers = this.Config<bool>("NET_WRITE_BUFFERS")
            .Default(false);
        if (Symbols.NetWriteBuffers.Value)
        {
            Symbols.MmIob.Value = true;
        }

        NetReadahead = this.Config<bool>("NET_READAHEAD")
            .Default(false);
        if (Symbols.NetReadahead.Value)
        {
            Symbols.MmIob.Value = true;
        }

        NetMcastgroup = this.Config<bool>("NET_MCASTGROUP")
            .Default(false);

        Net = this.Config<bool>("NET")
            .Prompt("Networking support")
            .Default(false)
            .Help("Enable or disable all network features");
        if (Symbols.Net.Value)
        {
            Symbols.ArchHaveNet.Value = true;
        }

        if (Net.Value)
        {
            NetPromiscuous = this.Config<bool>("NET_PROMISCUOUS")
                .Prompt("Promiscuous mode")
                .Default(false)
                .Help("Force the Ethernet driver to operate in promiscuous mode (if supported\nby the Ethernet driver).");

            NetDefaultMinPort = this.Config<int>("NET_DEFAULT_MIN_PORT")
                .Prompt("Net Default Min Port")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("65535"))
                .Default(4096)
                .Help("Default Network min port");

            NetDefaultMaxPort = this.Config<int>("NET_DEFAULT_MAX_PORT")
                .Prompt("Net Default Max Port")
                .Range(static () => Symbols.NetDefaultMinPort.Raw, static () => RuleValue.From("65535"))
                .Default(32000)
                .Help("Default Network max port");

            DriverBufferConfiguration = this.Add(new NetworkDriverBufferConfigurationMenu());

            LinkLayerSupport = this.Add(new NetworkLinkLayerSupportMenu());

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Netdev.NetdevMenu>();

            InternetProtocolSelection = this.Add(new NetworkInternetProtocolSelectionMenu());

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Socket.SocketMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Inet.InetMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Pkt.PktMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Local.LocalMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Rpmsg.RpmsgMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Can.CanMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Netlink.NetlinkMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Tcp.TcpMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Udp.UdpMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Bluetooth.BluetoothMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Ieee802154.Ieee802154Menu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Icmp.IcmpMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Icmpv6.Icmpv6Menu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Mld.MldMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Igmp.IgmpMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Arp.ArpMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Procfs.ProcfsMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Usrsock.UsrsockMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Utils.UtilsMenu>();

            Statistics = this.Config<bool>("NET_STATISTICS")
                .Prompt("Collect network statistics")
                .Default(false)
                .Help("Network layer statistics on or off");

            NetHaveStar = this.Config<bool>("NET_HAVE_STAR")
                .Default(false)
                .Help("Automatically enabled if at least one selected L2 protocol supports\na STAR topology.  In order to support the star topology, the L2\nprotocol must support relaying all packets to a well-known hub node.");

            Topologies = this.Add(new NetworkTopologiesMenu());

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Route.RouteMenu>();

            NetNoLto = this.Config<bool>("NET_NO_LTO")
                .Prompt("Support no-lto option for the network Makefile")
                .Default(false)
                .Help("This option disables Link Time Optimization (LTO) specifically for the\nnetwork subsystem.\n\nLTO can sometimes introduce build issues, excessive compilation time,\nor difficult-to-debug runtime behaviors in complex network stacks\ndepending on the compiler version and architecture.\n\nEnable this option if you encounter LTO-related issues in the network\nstack or need to debug network code without the aggressive optimizations\nintroduced by LTO, while keeping LTO enabled for the rest of the system.");
        }
    }
}

internal sealed class NetworkDriverBufferConfigurationMenu : Menu
{
    public Config<int> NetEthPktsize { get; private set; } = null!;
    public Config<int> NetSlipPktsize { get; private set; } = null!;
    public Config<int> NetGuardsize { get; private set; } = null!;
    public Config<int> NetLlGuardsize { get; private set; } = null!;
    public Config<bool> NetJumboFrame { get; private set; } = null!;
    public Config<int> NetRecvBufsize { get; private set; } = null!;
    public Config<int> NetMaxRecvBufsize { get; private set; } = null!;
    public Config<int> NetSendBufsize { get; private set; } = null!;
    public Config<int> NetMaxSendBufsize { get; private set; } = null!;

    internal NetworkDriverBufferConfigurationMenu() : base("Driver buffer configuration")
    {
        if (Symbols.NetEthernet.Value)
        {
            NetEthPktsize = this.Config<int>("NET_ETH_PKTSIZE")
                .Prompt("Ethernet packet buffer size")
                .Default(1294, when: static () => Symbols.NetIpv6.Value)
                .Default(590, when: static () => !Symbols.NetIpv6.Value)
                .Range(static () => RuleValue.From("1294"), static () => RuleValue.From("1518"), when: static () => Symbols.NetIpv6.Value)
                .Range(static () => RuleValue.From("590"), static () => RuleValue.From("1518"), when: static () => !Symbols.NetIpv6.Value)
                .Help("Packet buffer size.  This size includes the TCP/UDP payload plus the\nsize of TCP/UDP header, the IP header, and the Ethernet header.\nThis value is related to the MTU (Maximum Transmission Unit), except\nthat it includes the size of the link layer header; the payload is\nthe MSS (Maximum Segment Size).\n\nIPv4 hosts are required to be able to handle an MSS of at least\n536 octets, resulting in a minimum buffer size of 536+20+20+14 =\n590.\n\nIPv6 hosts are required to be able to handle an MSS of 1220 octets,\nresulting in a minimum buffer size of 1220+20+40+14 = 1294\n\nTo get an MTU of 1500, for example, you would need packet buffer of\nsize 1514.");
        }

        if (Symbols.NetSlip.Value)
        {
            NetSlipPktsize = this.Config<int>("NET_SLIP_PKTSIZE")
                .Prompt("SLIP packet buffer size")
                .Default(296)
                .Range(static () => RuleValue.From("296"), static () => RuleValue.From("1518"))
                .Help("Provides the size of the SLIP packet buffers.  This size includes\nthe TCP/UDP payload plus the size of TCP/UDP header and the IP header.\nThis value is related to the MTU (Maximum Transmission Unit), except\nthat it includes the size of the link layer header; the payload is\nthe MSS (Maximum Segment Size).  SLIP has no link layer header so for\nSLIP the MTU is the same as the PKTSIZE.\n\nSLIP is required to support at least 256+20+20 = 296.  Values other than\n296 are not recommended.\n\nThe Linux slip module hard-codes its MTU size to 296 (40 bytes for\nthe IP+TCP headers plus 256 bytes of data).  So you might as well\nset CONFIG_NET_SLIP_PKTSIZE to 296 as well.\n\nThere may be an issue with this setting, however.  I see that Linux\nuses a MTU of 296 and window of 256, but actually only sends 168\nbytes of data: 40 + 128.  I believe that is to allow for the 2x\nworst cast packet expansion.  Ideally we would like to advertise the\n256 MSS, but restrict transfers to 128 bytes (possibly by modifying\nthe MSS value in the TCP connection structure).");
        }

        NetGuardsize = this.Config<int>("NET_GUARDSIZE")
            .Prompt("Driver I/O guard size")
            .Default(2)
            .Help("Network drivers often receive packets with garbage at the end and\nare longer than the size of packet in the TCP header.  The following\n\"fudge\" factor increases the size of the I/O buffering by a small\namount to allocate slightly oversize packets.  After receipt, the\npacket size will be chopped down to the size indicated in the TCP\nheader.");

        NetLlGuardsize = this.Config<int>("NET_LL_GUARDSIZE")
            .Prompt("Data Link Layer(L2) Guard size of Network buffer(IOB)")
            .Default(50, when: static () => Symbols.Rndis.Value)
            .Default(18, when: static () => Symbols.NetVlan.Value)
            .Default(16, when: static () => Symbols.NetCan.Value && Symbols.NetTimestamp.Value)
            .Default(14, when: static () => Symbols.NetEthernet.Value)
            .Default(0)
            .Help("This is reserved l2 buffer header size of network buffer to isolate\nthe L2/L3 (MAC/IP) data on Network layer, which will be beneficial\nto L3 network layer protocol transparent transmission and forwarding");

        if (Symbols.IobAlloc.Value)
        {
            NetJumboFrame = this.Config<bool>("NET_JUMBO_FRAME")
                .Prompt("Net jumbo frame")
                .Default(false)
                .Help("Optimize the sending of the JUMBO frame in network stack.");
        }

        NetRecvBufsize = this.Config<int>("NET_RECV_BUFSIZE")
            .Prompt("Net Default Receive buffer size")
            .Default(0)
            .Help("This is the default value for receive buffer size.");

        if (Symbols.NetRecvBufsize.Raw > RuleValue.From("0"))
        {
            NetMaxRecvBufsize = this.Config<int>("NET_MAX_RECV_BUFSIZE")
                .Prompt("Net Max Receive buffer size")
                .Default(0)
                .Help("Limit the max value for receive buffer size to avoid overconsumption.\nZero means no limit.");
        }

        if (Symbols.NetTcpWriteBuffers.Value || Symbols.NetUdpWriteBuffers.Value || Symbols.NetCanWriteBuffers.Value)
        {
            NetSendBufsize = this.Config<int>("NET_SEND_BUFSIZE")
                .Prompt("Net Default Send buffer size")
                .Default(0)
                .Help("This is the default value for send buffer size.");
        }

        if (Symbols.NetSendBufsize.Raw > RuleValue.From("0"))
        {
            NetMaxSendBufsize = this.Config<int>("NET_MAX_SEND_BUFSIZE")
                .Prompt("Net Max Send buffer size")
                .Default(0)
                .Help("Limit the max value for send buffer size to avoid overconsumption.\nZero means no limit.");
        }
    }
}

internal sealed class NetworkLinkLayerSupportMenu : Menu
{
    public Config<bool> NetEthernet { get; private set; } = null!;
    public Config<bool> NetCellular { get; private set; } = null!;
    public Config<bool> NetLoopback { get; private set; } = null!;
    public Config<int> NetLoopbackPktsize { get; private set; } = null!;
    public Config<bool> NetMbim { get; private set; } = null!;
    public Config<bool> NetSlip { get; private set; } = null!;
    public Config<int> NetSlipNinterfaces { get; private set; } = null!;
    public Config<bool> NetTun { get; private set; } = null!;
    public Config<int> TunNinterfaces { get; private set; } = null!;
    public Config<int> NetTunPktsize { get; private set; } = null!;
    public Config<bool> NetVlan { get; private set; } = null!;
    public Config<int> NetVlanCount { get; private set; } = null!;
    public Config<bool> NetdevLateinit { get; private set; } = null!;

    internal NetworkLinkLayerSupportMenu() : base("Link layer support")
    {
        NetEthernet = this.Config<bool>("NET_ETHERNET")
            .Prompt("Ethernet support")
            .Default(true)
            .Help("If NET_SLIP is not selected, then Ethernet will be used (there is\nno need to define anything special in the configuration file to use\nEthernet -- it is the default).");

        NetCellular = this.Config<bool>("NET_CELLULAR")
            .Prompt("Cellular Link support")
            .Default(false)
            .Help("Add support for the cellular network device. Unlike Ethernet, cellular\nnetwork transmit pure IP packets.");

        NetLoopback = this.Config<bool>("NET_LOOPBACK")
            .Prompt("Local loopback")
            .Default(false)
            .Help("Add support for the local network loopback device, lo.");
        if (Symbols.NetLoopback.Value)
        {
            Symbols.ArchHaveNetdevStatistics.Value = true;
        }

        if (NetLoopback.Value)
        {
            NetLoopbackPktsize = this.Config<int>("NET_LOOPBACK_PKTSIZE")
                .Prompt("Loopback packet buffer size")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"))
                .Help("The loopback driver packet buffer should be quite large.  The larger\nthe loopback packet buffer, the better will be TCP performance of\nthe loopback transfers.  The Linux loopback device historically used\npacket buffers of size 16Kb, but that was increased in recent Linux\nversions to 64Kb.  Those sizes may be excessive for resource\nconstrained MCUs, however.\n\nThe network enforces a lower limit that is the maximum packet size\nof all enabled link layer protocols.  The default value of\nCONFIG_NET_LOOPBACK_PKTSIZE is zero, meaning that this maximum\npacket size will be used by loopback driver.");
        }

        NetMbim = this.Config<bool>("NET_MBIM", isMenu: true)
            .Prompt("MBIM modem support")
            .Default(false);

        if (Symbols.NetIpv4.Value)
        {
            NetSlip = this.Config<bool>("NET_SLIP", isMenu: true)
                .Prompt("SLIP support")
                .Default(false)
                .Help("Enables building of the SLIP driver. SLIP requires\nat least one IP protocol selected.\n\nSLIP supports point-to-point IP communications over a serial port.\nThe default link layer for network layer is Ethernet. If NET_SLIP\nis defined in the NuttX configuration file, then SLIP will be\nsupported.  The basic differences between the SLIP and Ethernet\nconfigurations is that when SLIP is selected:\n\n        * The link level header (that comes before the IP header) is omitted.\n        * All MAC address processing is suppressed.\n        * ARP is disabled.\n\nIf NET_SLIP is not selected, then Ethernet will be used (there is\nno need to define anything special in the configuration file to use\nEthernet -- it is the default).");
            if (Symbols.NetSlip.Value)
            {
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }
        }

        if (NetSlip.Value)
        {
            NetSlipNinterfaces = this.Config<int>("NET_SLIP_NINTERFACES")
                .Prompt("Number of SLIP interfaces")
                .Default(1)
                .Help("Selects the number of physical SLIP\ninterfaces to support.\nDefault: 1");
        }

        if (Symbols.AllowBsdComponents.Value)
        {
            NetTun = this.Config<bool>("NET_TUN", isMenu: true)
                .Prompt("TUN Virtual Network Device support")
                .Default(false);
            if (Symbols.NetTun.Value)
            {
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }
        }

        if (NetTun.Value)
        {
            TunNinterfaces = this.Config<int>("TUN_NINTERFACES")
                .Prompt("Number of TUN interfaces")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                .Help("Selects the number of TUN\ninterfaces to support.\nDefault: 1");

            NetTunPktsize = this.Config<int>("NET_TUN_PKTSIZE")
                .Prompt("TUN packet buffer size")
                .Default(296)
                .Range(static () => RuleValue.From("296"), static () => RuleValue.From("1518"))
                .Help("Provides the size of the TUN packet buffers.  This size includes\nthe TCP/UDP payload plus the size of TCP/UDP header and the IP header.\nThis value is related to the MTU (Maximum Transmission Unit), except\nthat it includes the size of the link layer header; the payload is\nthe MSS (Maximum Segment Size).  TUN has no link layer header so for\nTUN the MTU is the same as the PKTSIZE.");
        }

        if (NetEthernet.Value)
        {
            NetVlan = this.Config<bool>("NET_VLAN", isMenu: true)
                .Prompt("VLAN support")
                .Default(false)
                .Help("Enable support for VLANs (Virtual Local Area Networks) on Ethernet\ndevices.");
        }

        if (NetVlan.Value)
        {
            NetVlanCount = this.Config<int>("NET_VLAN_COUNT")
                .Prompt("MAX number of VLAN interfaces per physical interface")
                .Default(2)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("32"))
                .Help("Selects the number of VLAN interfaces per physical interface to support.\nDefault: 2");
        }

        NetdevLateinit = this.Config<bool>("NETDEV_LATEINIT")
            .Prompt("Late driver initialization")
            .Default(false)
            .Help("Normally, networking initialization occur in the later phase of the\nboot process in the function up_initialize() when it calls the\ndriver initialization function, xxx_netinitialize().  This\ninitialization occurs after a sufficient amount of the OS has been\ninitialized so that driver registration can be performed, but\nbefore the completion of OS initialization and before the first\napplication is started.\n\nIn a few situations, however, you may want to suppress this early\nnetwork driver initialization.  As examples:\n\n        - If you are using SLIP or PPPD, then there will be no network\n          driver to be initialized,\n        - Certain multi-network configurations where a simple call to\n          xxx_netinitialize() may be insufficient, and\n        - Situations where there are other board-level hardware\n          dependencies so that the hardware is not in an appropriate\n          state for xxx_netinitialize() to be called.\n\nExamples of this latter situation include such things as network\ndrivers that required some setup via an I2C I/O expander, or network\ndrivers that depend on USB, SPI, I2C, PCI, serial, or other\ninterfaces that may not be ready when xxx_netinitialize() is normally\ncalled.");
    }
}

internal sealed class NetworkInternetProtocolSelectionMenu : Menu
{
    public Config<bool> NetIPv4 { get; private set; } = null!;
    public Config<bool> NetIPv6 { get; private set; } = null!;
    public Config<bool> Net6lowpan { get; private set; } = null!;

    internal NetworkInternetProtocolSelectionMenu() : base("Internet Protocol Selection")
    {
        NetIPv4 = this.Config<bool>("NET_IPv4")
            .Prompt("IPv4")
            .Default(true)
            .Help("Build in support for IPv4.");

        NetIPv6 = this.Config<bool>("NET_IPv6")
            .Prompt("IPv6")
            .Default(false)
            .Help("Build in support for IPv6.");

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Neighbor.NeighborMenu>();

        if (NetIPv6.Value)
        {
            Net6lowpan = this.Config<bool>("NET_6LOWPAN", isMenu: true)
                .Prompt("6LoWPAN support")
                .Default(false)
                .Help("Enable support for Low power Wireless Personal Area Networking (6LoWPAN)\nfor IEEE 802.15.4 or other packet radios.");
            if (Symbols.Net6Lowpan.Value)
            {
                Symbols.NetdevIoctl.Value = true;
                Symbols.NetHaveStar.Value = true;
            }
        }

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Sixlowpan.SixlowpanMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Ipforward.IpforwardMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Nat.NatMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Ipfilter.IpfilterMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Netfilter.NetfilterMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Net.Ipfrag.IpfragMenu>();
    }
}

internal sealed class NetworkTopologiesMenu : Menu
{
    public enum NodeRole { Point, Hub }
    public Config<bool> EnableStar { get; private set; } = null!;
    public Choice<NodeRole> Role { get; private set; } = null!;

    internal NetworkTopologiesMenu() : base("Network Topologies")
    {
        if (Symbols.NetHaveStar.Value && Symbols.NetIpv6.Value)
        {
            EnableStar = this.Config<bool>("NET_STAR")
                .Prompt("Enable star topology")
                .Default(false)
                .Help("Enable support for a star network topology.\n\nNOTE: Currently only supported by 6LoWPAN.\nNOTE: L2 forwarding only supported for IPv6.");
        }

        if (EnableStar.Value)
        {
            Role = this.Choice<NodeRole>(choice =>
            {
                choice.Prompt("Node role");
                choice.Default(NodeRole.Point);
                choice.Help("Specifies the role of this node in the star configuration.");

                choice.Option(NodeRole.Point, "NET_STARPOINT", "Point node in star")
                    .Help("The node is a \"point\" in the star configuration and must send all\npackets to the star hub node.");

                choice.Option(NodeRole.Hub, "NET_STARHUB", "Hub node of star")
                    .Help("This is the \"hub\" node in the star configurations.  It will receive\npackets packets from all \"point\" nodes and perform L2 forwarding of\nthe packets that are not destined for this node.");
                if (choice.Is(NodeRole.Hub))
                {
                    Symbols.NetIpforward.Value = true;
                }
            });
        }
    }
}
