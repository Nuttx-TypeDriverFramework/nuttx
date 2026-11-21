using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Spirit.Drivers;

internal sealed class DriversMenu : Menu
{
    public Config<bool> SpiritNetdev { get; private set; } = null!;
    public Config<int> SpiritPktlen { get; private set; } = null!;
    public Config<bool> SpiritFifos { get; private set; } = null!;
    public Config<bool> SpiritPromisicuous { get; private set; } = null!;
    public Config<bool> SpiritMulticast { get; private set; } = null!;
    public Config<bool> SpiritBroadcast { get; private set; } = null!;
    public Config<bool> SpiritCrcdisable { get; private set; } = null!;
    public Config<Hex> SpiritHubnode { get; private set; } = null!;

    internal DriversMenu()
    {
        SpiritNetdev = this.Config<bool>("SPIRIT_NETDEV")
            .Prompt("STMicro Spirit1-based Network Driver")
            .Default(false)
            .Help("This selection enables support for the STMicro Spirit1-based device.\nThis configuration generates an IEEE802.15.4 work-alike radio device that\nworks with the 6LoWPAN stack.");
        if (Symbols.SpiritNetdev.Value)
        {
            Symbols.WlSpirit.Value = true;
            Symbols.ArchHaveNetdevStatistics.Value = true;
        }

        if (SpiritNetdev.Value)
        {
            SpiritPktlen = this.Config<int>("SPIRIT_PKTLEN")
                .Prompt("Fixed packet length")
                .Default(96)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("96"), when: static () => !Symbols.SpiritFifos.Value)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("65535"), when: static () => Symbols.SpiritFifos.Value)
                .Help("Fixed pkt sizes are used.  This setting describes that fixed packet\nsize.\n\nThis comment exists in the STMicro Spirit driver.  I have not\nexperienced this myself, but this is something you should be aware\nof:  \"Sometimes Spirit1 seems to NOT deliver (correctly) the\n'IRQ_RX_DATA_READY' event for packets which have a length which is\nclose to a multiple of RX FIFO size. Furthermore, in these cases\nalso the content delivery seems to be compromised as well as the\ngeneration of RX/TX FIFO errors. This can be avoided by reducing\nthe maximum packet length to a value which is lower than the RX FIFO\nsize.\"");

            if (Symbols.Experimental.Value)
            {
                SpiritFifos = this.Config<bool>("SPIRIT_FIFOS")
                    .Prompt("FIFO Watermarks")
                    .Default(false)
                    .Help("The Spirit hardware can provided interrupts when indicate when the\nRX or TX FIFOs are almost full or empty.  This is useful for\nsupporting very large packets, larger than the FIFO size.  The RX/TX\nFIFO size is 96 bytes.  If the packet size is significantly less than\n96 bytes, this feature is not needed.  It is required for packet sizes\ngreater than 96 bytes and if it is not selected, there may be\noccurrences of RX FIFO errors if the packet size is less than but close\nto 96.\n\nThis comment exists in the STMicro Spirit driver.  I have not\nexperienced this myself, but this is something you should be aware\nof:  \"Sometimes Spirit1 seems to NOT deliver (correctly) the\n'IRQ_RX_DATA_READY' event for packets which have a length which is\nclose to a multiple of RX FIFO size. Furthermore, in these cases\nalso the content delivery seems to be compromised as well as the\ngeneration of RX/TX FIFO errors. This can be avoided by reducing\nthe maximum packet length to a value which is lower than the RX FIFO\nsize.\"\n\nFrom my reading, the only known work-around is to reduce the maximum\npacket size so that it is smaller than 96.  Hence, this option is\nconditioned on EXPERIMENTAL.");
            }

            SpiritPromisicuous = this.Config<bool>("SPIRIT_PROMISICUOUS")
                .Prompt("Promiscuous mode")
                .Default(false)
                .Help("Disables all address filtering.  Otherwise, filtering the node\naddress will be supported.");

            if (!SpiritPromisicuous.Value)
            {
                SpiritMulticast = this.Config<bool>("SPIRIT_MULTICAST")
                    .Prompt("Multicast address filter")
                    .Default(false)
                    .Help("Enables address filtering for the multicast address 0xee.");
            }

            if (!SpiritPromisicuous.Value)
            {
                SpiritBroadcast = this.Config<bool>("SPIRIT_BROADCAST")
                    .Prompt("Broadcast address filter")
                    .Default(false)
                    .Help("Enables address filtering for the broadcast address 0xff.");
            }

            SpiritCrcdisable = this.Config<bool>("SPIRIT_CRCDISABLE")
                .Prompt("Disable CRC")
                .Default(false)
                .Help("Disables CRC calculation and filtering.  Default is enabled.\n\nErrata:  \"Using the STack packet format and no CRC field, the\nreading from RX FIFO to the last received byte, is not possible. ...\"\nWorkaround: \"By configuring the packet handler with at least one byte\nof CRC, the problem is solved. If the CRC is not required in the\napplication, configure one byte of CRC in the receiver only, to read\nthe payload correctly from RX FIFO.\"");

            if (Symbols.NetStar.Value)
            {
                SpiritHubnode = this.Config<Hex>("SPIRIT_HUBNODE")
                    .Prompt("Address of hub node")
                    .Default(static () => RuleValue.From("0x34"))
                    .Help("Provides the \"well known\" address of the hub node in the\nstar configuration.");
            }
        }
    }
}
