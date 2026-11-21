using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Sixlowpan;

internal sealed class SixlowpanMenu : Menu
{
    public enum Value6LoWPANCompression { IPv6, Hc1, Hc06 }
    public Config<int> Net6lowpanNreassbuf { get; private set; } = null!;
    public Config<bool> Net6lowpanReassStatic { get; private set; } = null!;
    public Choice<Value6LoWPANCompression> SelectedValue6LoWPANCompression { get; private set; } = null!;
    public Config<int> Net6lowpanCompressionThreshold { get; private set; } = null!;
    public Config<Hex> Net6lowpanMinport { get; private set; } = null!;
    public Config<int> Net6lowpanMaxaddrcontext { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix00 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix01 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix02 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix03 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix04 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix05 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix06 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix07 { get; private set; } = null!;
    public Config<bool> Net6lowpanMaxaddrcontextPreinit1 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix10 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix11 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix12 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix13 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix14 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix15 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix16 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix17 { get; private set; } = null!;
    public Config<bool> Net6lowpanMaxaddrcontextPreinit2 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix20 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix21 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix22 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix23 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix24 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix25 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix26 { get; private set; } = null!;
    public Config<Hex> Net6lowpanMaxaddrcontextPrefix27 { get; private set; } = null!;
    public Config<bool> Net6lowpanExtendedaddr { get; private set; } = null!;
    public Config<int> Net6lowpanMaxage { get; private set; } = null!;
    public Config<int> Net6lowpanMaxMactransmits { get; private set; } = null!;
    public Config<int> Net6lowpanPktsize { get; private set; } = null!;
    public Config<bool> Net6lowpanDumpbuffer { get; private set; } = null!;

    internal SixlowpanMenu()
    {
        if (Symbols.Net6Lowpan.Value)
        {
            Net6lowpanNreassbuf = this.Config<int>("NET_6LOWPAN_NREASSBUF")
                .Prompt("Number of preallocated reassembly buffers")
                .Default(2)
                .Help("Large IPv6 packets will be fragmented by 6LoWPAN into multiple\nframes and reconstitued into a reassembly buffer on the receiving\nside.  Each concurrent reassembly requires one buffer.  Reassembly\nbuffers are large:  The size of the 6LoWPAN MTU plus some overhead\nfor the reassembly state.\n\nSome reassembly buffers may be preallocated; some may be allocated\ndynamically from the stack.  The former require more static memory\nusage; the later require additional CPU cycles to perform the\nallocation and may effect deterministic behavior.  So this is a\ntrade-off between resources and performance.  If the number of pre-\nallocated reassembly buffers are exhausted, the reassembly will\ncontinue with dynamically allocated reassembly buffers.\n\nThis behavior can be changed with CONFIG_NET_6LOWPAN_REASS_STATIC");

            Net6lowpanReassStatic = this.Config<bool>("NET_6LOWPAN_REASS_STATIC")
                .Prompt("Static reassembly buffers")
                .Default(false)
                .Help("By default, reassembly buffers may be allocated dynamically from the\nstack when all of the statically allocation reassembly buffers are\nin use.  This will require additional CPU cycles to perform the\nallocation and may effect deterministic behavior.  This option may\nbe selected to suppress all dynamica allocation of reassembly\nbuffers.  In that case, only static reassembly buffers are available;\nwhen those are exhausted, frames that require reassembly will be lost.");

            SelectedValue6LoWPANCompression = this.Choice<Value6LoWPANCompression>(choice =>
            {
                choice.Prompt("6LoWPAN Compression");
                choice.Default(Value6LoWPANCompression.Hc06);

                choice.Option(Value6LoWPANCompression.IPv6, "NET_6LOWPAN_COMPRESSION_IPv6", "IPv6 Dispatch")
                    .Help("Packets compression when only IPv6 dispatch is used.  There is no\ncompression in this case, all fields are sent inline. We just add\nthe IPv6 dispatch byte before the packet.");

                choice.Option(Value6LoWPANCompression.Hc1, "NET_6LOWPAN_COMPRESSION_HC1", "6LoWPAN HC1")
                    .Help("Compress IP/UDP header using HC1 and HC_UDP");

                choice.Option(Value6LoWPANCompression.Hc06, "NET_6LOWPAN_COMPRESSION_HC06", "6LoWPAN HC06")
                    .Help("Compress IP/UDP header using HC06 compression");
            });

            if (!SelectedValue6LoWPANCompression.Is(Value6LoWPANCompression.IPv6))
            {
                Net6lowpanCompressionThreshold = this.Config<int>("NET_6LOWPAN_COMPRESSION_THRESHOLD")
                    .Prompt("Lower compression threshold")
                    .Default(63)
                    .Help("CONFIG_NET_6LOWPAN_COMPRESSION_THRESHOLD sets a lower threshold for\nwhen packets should not be compressed.");
            }

            if (SelectedValue6LoWPANCompression.Is(Value6LoWPANCompression.Hc1))
            {
                Net6lowpanMinport = this.Config<Hex>("NET_6LOWPAN_MINPORT")
                    .Prompt("Minimum port number")
                    .Default(static () => RuleValue.From("0xf0b0"))
                    .Help("HC1 compression of UDP headersis feasible only if both src and dest\nports are between CONFIG_NET_6LOWPAN_MINPORT and\nCONFIG_NET_6LOWPAN_MINPORT + 15, inclusive.\n\nAll nodes must agree on the value of CONFIG_NET_6LOWPAN_MINPORT");
            }

            if (SelectedValue6LoWPANCompression.Is(Value6LoWPANCompression.Hc06))
            {
                Net6lowpanMaxaddrcontext = this.Config<int>("NET_6LOWPAN_MAXADDRCONTEXT")
                    .Prompt("Maximum address contexts")
                    .Default(1)
                    .Help("If we use IPHC compression, how many address contexts do we support?");

                Net6lowpanMaxaddrcontextPrefix00 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_0_0")
                    .Prompt("Address context 0 Prefix 0")
                    .Default(static () => RuleValue.From("0xaa"))
                    .Help("Prefix 0 for address context zero (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 0)");

                Net6lowpanMaxaddrcontextPrefix01 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_0_1")
                    .Prompt("Address context 0 Prefix 1")
                    .Default(static () => RuleValue.From("0xaa"))
                    .Help("Prefix 1 for address context 0 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 0)");

                Net6lowpanMaxaddrcontextPrefix02 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_0_2")
                    .Prompt("Address context 0 Prefix 2")
                    .Default(static () => RuleValue.From("0xaa"))
                    .Help("Prefix 2 for address context 0 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 0)");

                Net6lowpanMaxaddrcontextPrefix03 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_0_3")
                    .Prompt("Address context 0 Prefix 3")
                    .Default(static () => RuleValue.From("0xaa"))
                    .Help("Prefix 3 for address context 0 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 0)");

                Net6lowpanMaxaddrcontextPrefix04 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_0_4")
                    .Prompt("Address context 0 Prefix 4")
                    .Default(static () => RuleValue.From("0xaa"))
                    .Help("Prefix 4 for address context 0 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 0)");

                Net6lowpanMaxaddrcontextPrefix05 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_0_5")
                    .Prompt("Address context 0 Prefix 5")
                    .Default(static () => RuleValue.From("0xaa"))
                    .Help("Prefix 5 for address context 0 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 0)");

                Net6lowpanMaxaddrcontextPrefix06 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_0_6")
                    .Prompt("Address context 0 Prefix 6")
                    .Default(static () => RuleValue.From("0xaa"))
                    .Help("Prefix 6 for address context 0 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 0)");

                Net6lowpanMaxaddrcontextPrefix07 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_0_7")
                    .Prompt("Address context 0 Prefix 7")
                    .Default(static () => RuleValue.From("0xaa"))
                    .Help("Prefix 7 for address context 0 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 0)");

                Net6lowpanMaxaddrcontextPreinit1 = this.Config<bool>("NET_6LOWPAN_MAXADDRCONTEXT_PREINIT_1")
                    .Prompt("Pre-initialize address context 1")
                    .Default(false)
                    .Help("Preinitialize address context 1 for better header compression\n(Saves up to 13 bytes per 6lowpan packet).  Assumes\nCONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 1)");

                if (Net6lowpanMaxaddrcontextPreinit1.Value)
                {
                    Net6lowpanMaxaddrcontextPrefix10 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_1_0")
                        .Prompt("Address context 1 Prefix 0")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 0 for address context 1 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 1)");

                    Net6lowpanMaxaddrcontextPrefix11 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_1_1")
                        .Prompt("Address context 1 Prefix 1")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 1 for address context 1 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 1)");

                    Net6lowpanMaxaddrcontextPrefix12 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_1_2")
                        .Prompt("Address context 1 Prefix 2")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 2 for address context 1 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 1)");

                    Net6lowpanMaxaddrcontextPrefix13 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_1_3")
                        .Prompt("Address context 1 Prefix 3")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 3 for address context 1 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 1)");

                    Net6lowpanMaxaddrcontextPrefix14 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_1_4")
                        .Prompt("Address context 1 Prefix 4")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 4 for address context 1 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 1)");

                    Net6lowpanMaxaddrcontextPrefix15 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_1_5")
                        .Prompt("Address context 1 Prefix 5")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 5 for address context 1 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 1)");

                    Net6lowpanMaxaddrcontextPrefix16 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_1_6")
                        .Prompt("Address context 1 Prefix 6")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 6 for address context 1 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 1)");

                    Net6lowpanMaxaddrcontextPrefix17 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_1_7")
                        .Prompt("Address context 1 Prefix 7")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 7 for address context 1 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 1)");
                }

                if (Net6lowpanMaxaddrcontextPreinit1.Value)
                {
                    Net6lowpanMaxaddrcontextPreinit2 = this.Config<bool>("NET_6LOWPAN_MAXADDRCONTEXT_PREINIT_2")
                        .Prompt("Pre-initialize address context 2")
                        .Default(false)
                        .Help("Preinitialize any address contexts for better header compression\n(Saves up to 13 bytes per 6lowpan packet).  Assumes\nCONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 2)");
                }

                if (Net6lowpanMaxaddrcontextPreinit2.Value)
                {
                    Net6lowpanMaxaddrcontextPrefix20 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_2_0")
                        .Prompt("Address context 2 Prefix 0")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 0 for address context 2 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 2)");

                    Net6lowpanMaxaddrcontextPrefix21 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_2_1")
                        .Prompt("Address context 2 Prefix 1")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 1 for address context 2 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 2)");

                    Net6lowpanMaxaddrcontextPrefix22 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_2_2")
                        .Prompt("Address context 2 Prefix 2")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 2 for address context 2 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 2)");

                    Net6lowpanMaxaddrcontextPrefix23 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_2_3")
                        .Prompt("Address context 2 Prefix 3")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 3 for address context 2 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 2)");

                    Net6lowpanMaxaddrcontextPrefix24 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_2_4")
                        .Prompt("Address context 2 Prefix 4")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 4 for address context 2 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 2)");

                    Net6lowpanMaxaddrcontextPrefix25 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_2_5")
                        .Prompt("Address context 2 Prefix 5")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 5 for address context 2 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 2)");

                    Net6lowpanMaxaddrcontextPrefix26 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_2_6")
                        .Prompt("Address context 2 Prefix 6")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 6 for address context 2 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 2)");

                    Net6lowpanMaxaddrcontextPrefix27 = this.Config<Hex>("NET_6LOWPAN_MAXADDRCONTEXT_PREFIX_2_7")
                        .Prompt("Address context 2 Prefix 7")
                        .Default(static () => RuleValue.From("0xaa"))
                        .Help("Prefix 7 for address context 2 (assumes CONFIG_NET_6LOWPAN_MAXADDRCONTEXT >= 2)");
                }
            }

            Net6lowpanExtendedaddr = this.Config<bool>("NET_6LOWPAN_EXTENDEDADDR")
                .Prompt("Extended IEEE 802.15.4 address")
                .Default(false)
                .Help("By default, a 2-byte short address is used for the IEEE802.15.4 MAC\ndevice's link layer address.  If this option is selected, then an\n8-byte extended address will be used.\n\nAll devices operating on a network have unique, 8-byte addresses,\nreferred to as extended addresses.  A device will use either the\nextended address for direct communication within the PAN or the\nshort 2-byte address that was allocated by the PAN coordinator when\nthe device associated.");

            Net6lowpanMaxage = this.Config<int>("NET_6LOWPAN_MAXAGE")
                .Prompt("Packet reassembly timeout")
                .Default(20)
                .Help("Timeout for packet reassembly at the 6lowpan layer in units of\nseconds (should be < 60s)");

            Net6lowpanMaxMactransmits = this.Config<int>("NET_6LOWPAN_MAX_MACTRANSMITS")
                .Prompt("Max MAC transmissions")
                .Default(4)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                .Help("CONFIG_NET_6LOWPAN_MAX_MACTRANSMITS specifies how many times the MAC\nlayer should resend packets if no link-layer ACK was received. This\nonly makes sense with the csma_driver.");

            Net6lowpanPktsize = this.Config<int>("NET_6LOWPAN_PKTSIZE")
                .Prompt("6LoWPAN packet buffer size")
                .Default(1294)
                .Range(static () => RuleValue.From("590"), static () => RuleValue.From("1518"))
                .Help("Packet buffer size.  This size includes the TCP/UDP payload plus the\nsize of TCP/UDP header, the IP header, and the Ethernet header.\nThis value is related to the MTU (Maximum Transmission Unit), except\nthat it includes the size of the link layer header; the payload is\nthe MSS (Maximum Segment Size).  6LoWPAN has no link layer header (at\nleast in the packet buffer which is only used for re-assembly).  So\nfor 6LoWPAN the MTU is the same as the PKTSIZE.\n\nNOTE that this option depends on fragmentation support.  By\nsupporting fragmentation, we can handle quite large \"logical\" packet\nsizes.  Without fragmentation support, the MTU is equal to the frame\nsize and that has already been selected.");

            if (Symbols.DebugNetInfo.Value)
            {
                Net6lowpanDumpbuffer = this.Config<bool>("NET_6LOWPAN_DUMPBUFFER")
                    .Prompt("Enable dumping of buffer data")
                    .Default(false)
                    .Help("Enable dumping of all packet and frame buffers coming into and out\nof the 6LoWPAN logic.  This will generate a large volume of data if\nselected.");
            }
        }
    }
}
