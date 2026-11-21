using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Pkt;

internal sealed class PktMenu : Menu
{
    public PktRawSocketSupportMenu RawSocketSupport { get; private set; } = null!;

    internal PktMenu()
    {
        RawSocketSupport = this.Add(new PktRawSocketSupportMenu());
    }
}

internal sealed class PktRawSocketSupportMenu : Menu
{
    public Config<bool> NetPkt { get; private set; } = null!;
    public Config<bool> NetPktWriteBuffers { get; private set; } = null!;
    public Config<int> NetPktPreallocConns { get; private set; } = null!;
    public Config<int> NetPktAllocConns { get; private set; } = null!;
    public Config<int> NetPktMaxConns { get; private set; } = null!;
    public Config<int> NetPktNpollwaiters { get; private set; } = null!;

    internal PktRawSocketSupportMenu() : base("Raw Socket Support")
    {
        NetPkt = this.Config<bool>("NET_PKT")
            .Prompt("Socket packet socket support")
            .Default(false)
            .Help("Enable or disable support for packet sockets.\n\nPacket sockets allow receiving and transmitting frames without\na transport protocol in between. Frames received are copied into\na packet socket tap before they enter the network. Data written into\na packet socket will bypass the network altogether and be placed in\nthe transmission buffer of the network interface driver.");
        if (Symbols.NetPkt.Value)
        {
            Symbols.NetdevIfindex.Value = true;
            Symbols.NetReadahead.Value = true;
        }

        if (NetPkt.Value)
        {
            NetPktWriteBuffers = this.Config<bool>("NET_PKT_WRITE_BUFFERS")
                .Prompt("Enable PKT write buffering")
                .Default(false)
                .Help("Write buffers allows buffering of ongoing PKT packets, providing\nfor higher performance, nonblocking output.\n\nYou might want to disable PKT write buffering on a highly memory\nmemory constrained system where there are no performance issues.");
            if (Symbols.NetPktWriteBuffers.Value)
            {
                Symbols.NetWriteBuffers.Value = true;
                Symbols.NetPktprotoOptions.Value = true;
            }

            NetPktPreallocConns = this.Config<int>("NET_PKT_PREALLOC_CONNS")
                .Prompt("Preallocated packet sockets")
                .Default(1)
                .Help("Number of packet connections (all tasks).\n\nThis number of connections will be pre-allocated during system boot.\nIf dynamic connections allocation is enabled, more connections may\nbe allocated at a later time, as the system needs them. Else this\nwill be the maximum number of connections available to the system\nat all times.\n\nSet to 0 to disable (and rely only on dynamic allocations).");

            NetPktAllocConns = this.Config<int>("NET_PKT_ALLOC_CONNS")
                .Prompt("Dynamic packet connections allocation")
                .Default(0)
                .Help("Dynamic memory allocations for packet sockets.\n\nWhen set to 0 all dynamic allocations are disabled.\n\nWhen set to 1 a new connection will be allocated every time,\nand it will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the connections in\nbatches (with batch size equal to this config). When a\nconnection is no longer needed, it will be returned to the\nfree connections pool, and it will never be deallocated!");

            if (Symbols.NetPktAllocConns.Raw > RuleValue.From("0"))
            {
                NetPktMaxConns = this.Config<int>("NET_PKT_MAX_CONNS")
                    .Prompt("Maximum number of packet connections")
                    .Default(0)
                    .Help("If dynamic connections allocation is selected (NET_PKT_ALLOC_CONNS > 0)\nthis will limit the number of connections that can be allocated.\n\nThis is useful in case the system is under very heavy load (or\nunder attack), ensuring that the heap will not be exhausted.");
            }

            NetPktNpollwaiters = this.Config<int>("NET_PKT_NPOLLWAITERS")
                .Prompt("Number of PKT poll waiters")
                .Default(2);
        }
    }
}
