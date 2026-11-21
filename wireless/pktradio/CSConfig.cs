using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Wireless.Pktradio;

internal sealed class PktradioMenu : Menu
{
    public Config<bool> WirelessPktradio { get; private set; } = null!;
    public Config<int> PktradioAddrlen { get; private set; } = null!;
    public Config<int> PktradioNrxmeta { get; private set; } = null!;
    public Config<bool> PktradioLoopback { get; private set; } = null!;

    internal PktradioMenu()
    {
        if (Symbols.Wireless.Value)
        {
            WirelessPktradio = this.Config<bool>("WIRELESS_PKTRADIO", isMenu: true)
                .Prompt("Packet Radio Support")
                .Default(false)
                .Help("Enables support for non-standard packet radios.  This option enables\nspecial hooks to support interoperability of these non-standard\nradios to support 6LoWPAN networking.  This option should not be\nselected for standard IEEE 802.15.4.");
            if (Symbols.WirelessPktradio.Value)
            {
                Symbols.MmIob.Value = true;
            }
        }

        if (WirelessPktradio.Value)
        {
            PktradioAddrlen = this.Config<int>("PKTRADIO_ADDRLEN")
                .Prompt("Maximum address size")
                .Default(1)
                .Help("This value provides the size of the MAC address used by the packet\nradio.  If there are multiple packet radios in the configuration,\nthen this must be set to the a value greater than or equal to the\nmaximum of address lengths used by the radios.");

            PktradioNrxmeta = this.Config<int>("PKTRADIO_NRXMETA")
                .Prompt("Number of pre-allocated meta-data structures")
                .Default(20)
                .Help("This specifies the total number of preallocated meta data structures\nmust be allocated with each incoming packet.");

            if (Symbols.Net6Lowpan.Value && Symbols.NetIpv6.Value)
            {
                PktradioLoopback = this.Config<bool>("PKTRADIO_LOOPBACK")
                    .Prompt("PktRadio 6LoWPAN Loopback")
                    .Default(false)
                    .Help("Add support for the PktRadio 6LoWPAN Loopback test device.");
                if (Symbols.PktradioLoopback.Value)
                {
                    Symbols.ArchHaveNetdevStatistics.Value = true;
                }
            }
        }
    }
}
