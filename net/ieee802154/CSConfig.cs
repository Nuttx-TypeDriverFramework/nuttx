using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Ieee802154;

internal sealed class Ieee802154Menu : Menu
{
    public Ieee802154SocketSupportMenu SocketSupport { get; private set; } = null!;

    internal Ieee802154Menu()
    {
        SocketSupport = this.Add(new Ieee802154SocketSupportMenu());
    }
}

internal sealed class Ieee802154SocketSupportMenu : Menu
{
    public Config<bool> NetIeee802154 { get; private set; } = null!;
    public Config<int> NetIeee802154Framelen { get; private set; } = null!;
    public Config<int> NetIeee802154PreallocConns { get; private set; } = null!;
    public Config<int> NetIeee802154AllocConns { get; private set; } = null!;
    public Config<int> NetIeee802154MaxConns { get; private set; } = null!;
    public Config<int> NetIeee802154Ncontainers { get; private set; } = null!;
    public Config<int> NetIeee802154Backlog { get; private set; } = null!;

    internal Ieee802154SocketSupportMenu() : base("IEEE 802.15.4 socket support")
    {
        if (Symbols.WirelessIeee802154.Value)
        {
            NetIeee802154 = this.Config<bool>("NET_IEEE802154")
                .Prompt("IEEE 802.15.4 socket support")
                .Default(false)
                .Help("Enable support for raw, IEEE 802.15.4 sockets.\n\nRaw sockets allow receiving and transmitting IEEE 802.15.4 radio\nframes without a layer2 protocol such as 6LoWPAN in between. Frames\nreceived are copied into a IEEE 802.15.4 socket tap before they\nenter the network. Frames written into a IEEE 802.15.4 socket will\nbypass the network altogether and will be sent directly to the\nIEEE 802.15.4 MAC network interface driver outgoing frame queue.");
            if (Symbols.NetIeee802154.Value)
            {
                Symbols.NetdevIoctl.Value = true;
            }
        }

        if (NetIeee802154.Value)
        {
            NetIeee802154Framelen = this.Config<int>("NET_IEEE802154_FRAMELEN")
                .Prompt("IEEE 802.15.4 Frame Length")
                .Default(127)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("999999"))
                .Help("For standard IEEE 802.15.4 radios, this should always be 127 bytes.\nHowever, some IEEE 802.15.4 radios may non-standard frame lengths.\n\nThis setting is currently used only for detection data transfers\nthat would exceed the radio frame length.");

            NetIeee802154PreallocConns = this.Config<int>("NET_IEEE802154_PREALLOC_CONNS")
                .Prompt("Preallocated IEEE 802.15.4 sockets")
                .Default(4)
                .Help("Number of IEEE 802.15.4 connections (all tasks).\n\nThis number of connections will be pre-allocated during system boot.\nIf dynamic connections allocation is enabled, more connections may\nbe allocated at a later time, as the system needs them. Else this\nwill be the maximum number of connections available to the system\nat all times.\n\nSet to 0 to disable (and rely only on dynamic allocations).");

            NetIeee802154AllocConns = this.Config<int>("NET_IEEE802154_ALLOC_CONNS")
                .Prompt("Dynamic IEEE 802.15.4 connections allocation")
                .Default(0)
                .Help("Dynamic memory allocations for IEEE 802.15.4.\n\nWhen set to 0 all dynamic allocations are disabled.\n\nWhen set to 1 a new connection will be allocated every time,\nand it will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the connections in\nbatches (with batch size equal to this config). When a\nconnection is no longer needed, it will be returned to the\nfree connections pool, and it will never be deallocated!");

            if (Symbols.NetIeee802154AllocConns.Raw > RuleValue.From("0"))
            {
                NetIeee802154MaxConns = this.Config<int>("NET_IEEE802154_MAX_CONNS")
                    .Prompt("Maximum number of IEEE 802.15.4 connections")
                    .Default(0)
                    .Help("If dynamic connections allocation is selected (NET_IEEE802154_ALLOC_CONNS > 0)\nthis will limit the number of connections that can be allocated.\n\nThis is useful in case the system is under very heavy load (or\nunder attack), ensuring that the heap will not be exhausted.");
            }

            NetIeee802154Ncontainers = this.Config<int>("NET_IEEE802154_NCONTAINERS")
                .Prompt("Number of pre-allocated frame containers")
                .Default(8)
                .Help("This specifies the total number of preallocated frame containers.\nOne must be allocated with each incoming frame.");

            NetIeee802154Backlog = this.Config<int>("NET_IEEE802154_BACKLOG")
                .Prompt("Maximum frame backlog")
                .Default(8)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("As frames are received, then are help in an RX queue.  They remain\nin the RX queue until application logic reads the queue frames.  To\nprevent overrun, the maximum backlog may be set to a nonzero value.\nWhat the backlog of queue frames reaches that count, the olds frame\nwill be freed, preventing overrun at the cost of losing the oldest\nframes.\n\nNOTE: The special value of zero will disable all backlog checks.");
        }
    }
}
