using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Wireless.Ieee802154;

internal sealed class Ieee802154Menu : Menu
{
    public Config<bool> WirelessIeee802154 { get; private set; } = null!;
    public Config<int> Ieee802154PrimitivePrealloc { get; private set; } = null!;
    public Config<int> Ieee802154PrimitiveIrqreserve { get; private set; } = null!;
    public Config<bool> Ieee802154Mac { get; private set; } = null!;
    public Config<int> Mac802154Ntxdesc { get; private set; } = null!;
    public Config<int> Mac802154Npandesc { get; private set; } = null!;
    public Config<bool> Mac802154SfeventVerbose { get; private set; } = null!;
    public Config<bool> Ieee802154Macdev { get; private set; } = null!;
    public Config<int> Ieee802154MacdevRecvrprio { get; private set; } = null!;
    public Config<bool> Ieee802154Netdev { get; private set; } = null!;
    public Config<int> Ieee802154NetdevRecvrprio { get; private set; } = null!;
    public Config<Hex> Ieee802154NetdevDefaultPrefix0 { get; private set; } = null!;
    public Config<Hex> Ieee802154NetdevDefaultPrefix1 { get; private set; } = null!;
    public Config<Hex> Ieee802154NetdevDefaultPrefix2 { get; private set; } = null!;
    public Config<Hex> Ieee802154NetdevDefaultPrefix3 { get; private set; } = null!;
    public Config<bool> Ieee802154Loopback { get; private set; } = null!;

    internal Ieee802154Menu()
    {
        if (Symbols.Wireless.Value)
        {
            WirelessIeee802154 = this.Config<bool>("WIRELESS_IEEE802154", isMenu: true)
                .Prompt("IEEE 802.15.4 Support")
                .Default(false)
                .Help("Enables a Media Access Controller for any IEEE802.15.4 radio\ndevice. This in turn can be used by higher layer entities\nsuch as 6lowpan.");
            if (Symbols.WirelessIeee802154.Value)
            {
                Symbols.MmIob.Value = true;
            }
        }

        if (WirelessIeee802154.Value)
        {
            Ieee802154PrimitivePrealloc = this.Config<int>("IEEE802154_PRIMITIVE_PREALLOC")
                .Prompt("Number of pre-allocated primitive structures")
                .Default(20)
                .Help("This specifies the total number of preallocated primitive structures.\nA primitive is an abstracted data type that provides service information\nbetween the MAC layer and the next highest layer. These may be allocated\nfrom either from tasking logic or from interrupt level logic.");

            if (Symbols.Experimental.Value)
            {
                Ieee802154PrimitiveIrqreserve = this.Config<int>("IEEE802154_PRIMITIVE_IRQRESERVE")
                    .Prompt("Reserved pre-allocated primitive structures")
                    .Default(0)
                    .Help("If primitives can be allocated from interrupt handlers, then this\nspecifies the number of pre-allocated meta-data structures that are\nreserved for for use only by interrupt handlers.  This may be zero to\nreserve no meta-data structures for interrupt handlers. In that case,\nthe allocation will fail if tasking logic has allocated them all.\n\nInterrupt logic will first attempt to allocate from the general,\npre-allocated structure pool that will contain up to (size\nCONFIG_IEEE802154_PRIMITIVE_PREALLOC - CONFIG_IEEE802154_PRIMITIVE_IRQRESERVE)\nentries.  If that fails, then it will try to take a structure from\nthe reserve (size CONFIG_IEEE802154_PRIMITIVE_IRQRESERVE).\n\nNon-interrupt logic will also first attempt to allocate from the\ngeneral, pre-allocated structure pool.  If that fails, it will\ndynamically allocate the primitive with an additional cost in performance.\n\nNOTE: Currently marked as experimental and with a default of zero\nbecause there are no interrupt level allocations performed by the\ncurrent IEEE 802.15.4 MAC code.");
            }

            Ieee802154Mac = this.Config<bool>("IEEE802154_MAC")
                .Prompt("Software MAC layer")
                .Default(false)
                .Help("There are two types of IEEE 802.15.4 radios supported. Those that provide\nall MAC functionality equivalent to the MAC802154 software implementation,\nand radios that provide a lower half to the MAC802154 software layer.\nThis option enables the software MAC layer that can interface with\nthe lower-half radio drivers.");

            if (Ieee802154Mac.Value)
            {
                Mac802154Ntxdesc = this.Config<int>("MAC802154_NTXDESC")
                    .Prompt("Number or TX descriptors")
                    .Default(5)
                    .Help("Configured number of Tx descriptors. Default: 3\n\nWhen used with 6LoWPAN, the descriptor allocator runs on a work\nand must avoid blocking if possible.  Each frame will be provided in\nan IOB and each TX frame will need a TX descriptor.  So the safe\nthing to do is set CONFIG_MAC802154_NTXDESC to CONFIG_IOB_NBUFFERS.\nThen there should be the maximum pre-allocated buffers for each\npossible TX frame.");

                Mac802154Npandesc = this.Config<int>("MAC802154_NPANDESC")
                    .Prompt("Number of PAN descriptors")
                    .Default(5)
                    .Help("Configured number of PAN descriptors Default: 5\n\nWhen performing a scan to find a suitable PAN, the MAC must store\ninformation for all unique beacons received. This is the number of unique\ndescriptors that can be held before the scan cancels with LIMIT_REACHED.");

                if (Symbols.DebugWirelessInfo.Value)
                {
                    Mac802154SfeventVerbose = this.Config<bool>("MAC802154_SFEVENT_VERBOSE")
                        .Prompt("Verbose logging related to superframe events")
                        .Default(false)
                        .Help("Enable verbose logging of superframe events Default: false");
                }

                if (WirelessIeee802154.Value)
                {
                    Ieee802154Macdev = this.Config<bool>("IEEE802154_MACDEV")
                        .Prompt("Character driver for IEEE 802.15.4 MAC layer")
                        .Default(false)
                        .Help("Enable the device driver to expose the IEEE 802.15.4 MAC layer\naccess to user space as IOCTLs");
                }

                if (Ieee802154Macdev.Value)
                {
                    Ieee802154MacdevRecvrprio = this.Config<int>("IEEE802154_MACDEV_RECVRPRIO")
                        .Prompt("Priority of frame receiver registered with the MAC layer")
                        .Default(0)
                        .Help("When the MAC layer receives an incoming data frame, it passes the frame\nto registered receivers, in order of receiver priority, until one of the\nreceivers claim the frame.\n\nAn example case would be when 6LoWPAN and the MAC character driver are\nenabled. Both have receivers registered with the MAC. The 6LoWPAN layer\nshould get assigned a higher priority than the character driver. In this\ncase, the 6LoWPAN receiver will receive the frame first. If the frame is\na 6LoWPAN frame, it will claim the frame and the MAC will not pass the\nframe to any additional receivers. If it does not claim the frame, the\nMAC layer will call the next highest priority receiver, in this case,\nthe MAC character driver (which should always be lowest priority since\nit is a \"catch-all\" type receiver).");
                }

                if (Symbols.Net6Lowpan.Value || Symbols.NetIeee802154.Value)
                {
                    Ieee802154Netdev = this.Config<bool>("IEEE802154_NETDEV")
                        .Prompt("IEEE802154 6LoWPAN Network Device")
                        .Default(false)
                        .Help("Add support for the IEEE802.15.4 6LoWPAN network device built on\nthe common IEEE802.15.4 MAC.");
                    if (Symbols.Ieee802154Netdev.Value)
                    {
                        Symbols.ArchHaveNetdevStatistics.Value = true;
                    }
                }

                if (Ieee802154Netdev.Value)
                {
                    Ieee802154NetdevRecvrprio = this.Config<int>("IEEE802154_NETDEV_RECVRPRIO")
                        .Prompt("Priority of frame receiver registered with the MAC layer")
                        .Default(1)
                        .Help("When the MAC layer receives an incoming data frame, it passes the frame\nto registered receivers, in order of receiver priority, until one of the\nreceivers claim the frame.\n\nAn example case would be when 6LoWPAN and the MAC character driver are\nenabled. Both have receivers registered with the MAC. The 6LoWPAN layer\nshould get assigned a higher priority than the character driver. In this\ncase, the 6LoWPAN receiver will receive the frame first. If the frame is\na 6LoWPAN frame, it will claim the frame and the MAC will not pass the\nframe to any additional receivers. If it does not claim the frame, the\nMAC layer will call the next highest priority receiver, in this case,\nthe MAC character driver (which should always be lowest priority since\nit is a \"catch-all\" type receiver).");

                    Ieee802154NetdevDefaultPrefix0 = this.Config<Hex>("IEEE802154_NETDEV_DEFAULT_PREFIX_0")
                        .Prompt("IPv6 Prefix 0")
                        .Default(static () => RuleValue.From("0xfe80"))
                        .Help("First section of IPv6 Prefix");

                    Ieee802154NetdevDefaultPrefix1 = this.Config<Hex>("IEEE802154_NETDEV_DEFAULT_PREFIX_1")
                        .Prompt("IPv6 Prefix 1")
                        .Default(static () => RuleValue.From("0x0000"))
                        .Help("Second section of IPv6 Prefix");

                    Ieee802154NetdevDefaultPrefix2 = this.Config<Hex>("IEEE802154_NETDEV_DEFAULT_PREFIX_2")
                        .Prompt("IPv6 Prefix 2")
                        .Default(static () => RuleValue.From("0x0000"))
                        .Help("Third section of IPv6 Prefix");

                    Ieee802154NetdevDefaultPrefix3 = this.Config<Hex>("IEEE802154_NETDEV_DEFAULT_PREFIX_3")
                        .Prompt("IPv6 Prefix 3")
                        .Default(static () => RuleValue.From("0x0000"))
                        .Help("Fourth section of IPv6 Prefix");
                }
            }

            if (Symbols.Net6Lowpan.Value || Symbols.NetIeee802154.Value)
            {
                Ieee802154Loopback = this.Config<bool>("IEEE802154_LOOPBACK")
                    .Prompt("IEEE802154 6LoWPAN Loopback")
                    .Default(false)
                    .Help("Add support for the IEEE802.15.4 6LoWPAN Loopback test device.");
                if (Symbols.Ieee802154Loopback.Value)
                {
                    Symbols.ArchHaveNetdevStatistics.Value = true;
                }
            }

            if (Ieee802154Loopback.Value)
            {
            }
        }
    }
}
