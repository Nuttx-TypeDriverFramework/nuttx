using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Arp;

internal sealed class ArpMenu : Menu
{
    public ArpConfigurationMenu Configuration { get; private set; } = null!;

    internal ArpMenu()
    {
        Configuration = this.Add(new ArpConfigurationMenu());
    }
}

internal sealed class ArpConfigurationMenu : Menu
{
    public Config<bool> NetArp { get; private set; } = null!;
    public Config<int> NetArptabSize { get; private set; } = null!;
    public Config<int> NetArpMaxage { get; private set; } = null!;
    public Config<int> NetArpMaxageUnreachable { get; private set; } = null!;
    public Config<bool> NetArpIpin { get; private set; } = null!;
    public Config<bool> NetArpGratuitous { get; private set; } = null!;
    public Config<bool> NetArpSend { get; private set; } = null!;
    public Config<bool> NetArpSendQueue { get; private set; } = null!;
    public Config<int> ArpSendMaxtries { get; private set; } = null!;
    public Config<int> ArpSendDelaymsec { get; private set; } = null!;
    public Config<bool> NetArpDump { get; private set; } = null!;
    public Config<bool> NetArpAcd { get; private set; } = null!;

    internal ArpConfigurationMenu() : base("ARP Configuration")
    {
        if (Symbols.NetEthernet.Value && Symbols.NetIpv4.Value)
        {
            NetArp = this.Config<bool>("NET_ARP")
                .Prompt("Address Resolution Protocol")
                .Default(true)
                .Help("This setting is currently overridden by logic in include/nuttx/net");
            if (Symbols.NetArp.Value)
            {
                Symbols.MmIob.Value = true;
            }
        }

        if (NetArp.Value)
        {
            NetArptabSize = this.Config<int>("NET_ARPTAB_SIZE")
                .Prompt("ARP table size")
                .Default(16)
                .Help("The size of the ARP table (in entries).");

            NetArpMaxage = this.Config<int>("NET_ARP_MAXAGE")
                .Prompt("Max ARP entry age")
                .Default(120)
                .Help("The maximum age of ARP table entries measured in deciseconds.  The\ndefault value of 120 corresponds to 20 minutes (BSD default).");

            NetArpMaxageUnreachable = this.Config<int>("NET_ARP_MAXAGE_UNREACHABLE")
                .Prompt("Max unreachable ARP entry age")
                .Default(1)
                .Help("The maximum age of unreachable ARP table entries measured in\ndeciseconds. During unreachable period not send a retry ARP\nrequest for the same destination.");

            NetArpIpin = this.Config<bool>("NET_ARP_IPIN")
                .Prompt("ARP address harvesting")
                .Default(false)
                .Help("Harvest IP/MAC address mappings from the ARP table from incoming\nIP packets.  If this option is selected, CONFIG_NET_ARTAB_SIZE\nshould be large enough to hold the hosts on the network.\n\nThis option is NOT recommended on busy networks with many remote\nhosts.  On such networks the ARP table will be full most of the\ntime and the MAC addresses that you want will get flushed from\nthe table often.");

            NetArpGratuitous = this.Config<bool>("NET_ARP_GRATUITOUS")
                .Prompt("Gratuitous ARP address accept")
                .Default(false)
                .Help("Accept IP/MAC address mappings from the ARP table from incoming\nGratuitous ARP packets.  If this option is selected,\nCONFIG_NET_ARTAB_SIZE should be large enough to hold the hosts\non the network.");

            NetArpSend = this.Config<bool>("NET_ARP_SEND")
                .Prompt("ARP send")
                .Default(static () => !Symbols.NetArpSendQueue.Value)
                .Help("Enable logic to send ARP requests if the target IP address mapping\ndoes not appear in the ARP table.");

            if (Symbols.IobNchains.Raw > RuleValue.From("0"))
            {
                NetArpSendQueue = this.Config<bool>("NET_ARP_SEND_QUEUE")
                    .Prompt("Iob queue in arp entry support")
                    .Default(false)
                    .Help("Enable queue iob to arp entry when arp_out failed to wait for arp\nfinished, then resend queue iobs.");
            }

            if (NetArpSend.Value || NetArpSendQueue.Value)
            {
                ArpSendMaxtries = this.Config<int>("ARP_SEND_MAXTRIES")
                    .Prompt("ARP send retries")
                    .Default(5)
                    .Help("Send the ARP request this number of times before giving up and\ndeciding that the target IP address is non reachable.");

                ArpSendDelaymsec = this.Config<int>("ARP_SEND_DELAYMSEC")
                    .Prompt("ARP re-send delay")
                    .Default(20)
                    .Help("Wait this number of milliseconds after sending the ARP request\nbefore checking if the IP address mapping is present in the ARP\ntable.  This time should be related to the maximum round trip time\non the network since it is basically the time from when an ARP\nrequest is sent until the response is received.");
            }

            if (Symbols.DebugNetInfo.Value)
            {
                NetArpDump = this.Config<bool>("NET_ARP_DUMP")
                    .Prompt("Dump ARP packet header")
                    .Default(false)
                    .Help("Dump ARP packets to the SYSLOG device.");
            }

            if (NetArpSend.Value)
            {
                NetArpAcd = this.Config<bool>("NET_ARP_ACD")
                    .Prompt("Support of ARP address Address Conflict Detection")
                    .Default(false)
                    .Help("Enable Support of ARP address Address Conflict Detection");
            }
        }
    }
}
