using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Can;

internal sealed class CanMenu : Menu
{
    public CanSocketCANSupportMenu SocketCANSupport { get; private set; } = null!;

    internal CanMenu()
    {
        SocketCANSupport = this.Add(new CanSocketCANSupportMenu());
    }
}

internal sealed class CanSocketCANSupportMenu : Menu
{
    public Config<bool> NetCan { get; private set; } = null!;
    public Config<bool> NetCanHaveTxDeadline { get; private set; } = null!;
    public Config<bool> NetCanHaveCanfd { get; private set; } = null!;
    public Config<bool> NetCanHaveErrors { get; private set; } = null!;
    public Config<bool> NetCanWriteBuffers { get; private set; } = null!;
    public Config<int> CanPreallocConns { get; private set; } = null!;
    public Config<int> CanAllocConns { get; private set; } = null!;
    public Config<int> CanMaxConns { get; private set; } = null!;
    public Config<bool> NetCanExtid { get; private set; } = null!;
    public Config<bool> NetCanCanfd { get; private set; } = null!;
    public Config<bool> NetCanErrors { get; private set; } = null!;
    public Config<bool> NetCanSockOpts { get; private set; } = null!;
    public Config<bool> NetCanRawTxDeadline { get; private set; } = null!;
    public Config<int> NetCanRawDefaultTxDeadline { get; private set; } = null!;
    public Config<int> NetCanRawFilterMax { get; private set; } = null!;
    public Config<bool> NetCanNotifier { get; private set; } = null!;
    public Config<int> NetCanNbuffers { get; private set; } = null!;
    public Config<int> NetCanNpollwaiters { get; private set; } = null!;

    internal CanSocketCANSupportMenu() : base("SocketCAN Support")
    {
        if (Symbols.Net.Value)
        {
            NetCan = this.Config<bool>("NET_CAN")
                .Prompt("SocketCAN support")
                .Default(false)
                .Help("Enable support for SocketCAN sockets.\n\nThis requires a lower-half driver compatible with the SocketCAN\nAPI.");
            if (Symbols.NetCan.Value)
            {
                Symbols.NetReadahead.Value = true;
            }
        }

        if (NetCan.Value)
        {
            NetCanHaveTxDeadline = this.Config<bool>("NET_CAN_HAVE_TX_DEADLINE")
                .Default(false);

            NetCanHaveCanfd = this.Config<bool>("NET_CAN_HAVE_CANFD")
                .Default(false);

            NetCanHaveErrors = this.Config<bool>("NET_CAN_HAVE_ERRORS")
                .Default(false);

            NetCanWriteBuffers = this.Config<bool>("NET_CAN_WRITE_BUFFERS")
                .Prompt("Enable CAN write buffering")
                .Default(false)
                .Help("Write buffers allows buffering of ongoing CAN packets, providing\nfor higher performance, nonblocking output.\n\nYou might want to disable CAN write buffering on a highly memory\nmemory constrained system where there are no performance issues.");
            if (Symbols.NetCanWriteBuffers.Value)
            {
                Symbols.NetWriteBuffers.Value = true;
            }

            CanPreallocConns = this.Config<int>("CAN_PREALLOC_CONNS")
                .Prompt("Preallocated CAN socket connections")
                .Default(4)
                .Help("Number of CAN connections (all tasks).\n\nThis number of connections will be pre-allocated during system boot.\nIf dynamic connections allocation is enabled, more connections may\nbe allocated at a later time, as the system needs them. Else this\nwill be the maximum number of connections available to the system\nat all times.\n\nSet to 0 to disable (and rely only on dynamic allocations).");

            CanAllocConns = this.Config<int>("CAN_ALLOC_CONNS")
                .Prompt("Dynamic CAN connections allocation")
                .Default(0)
                .Help("Dynamic memory allocations for CAN.\n\nWhen set to 0 all dynamic allocations are disabled.\n\nWhen set to 1 a new connection will be allocated every time,\nand it will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the connections in\nbatches (with batch size equal to this config). When a\nconnection is no longer needed, it will be returned to the\nfree connections pool, and it will never be deallocated!");

            if (Symbols.CanAllocConns.Raw > RuleValue.From("0"))
            {
                CanMaxConns = this.Config<int>("CAN_MAX_CONNS")
                    .Prompt("Maximum number of CAN connections")
                    .Default(0)
                    .Help("If dynamic connections allocation is selected (CAN_ALLOC_CONNS > 0)\nthis will limit the number of connections that can be allocated.\n\nThis is useful in case the system is under very heavy load (or\nunder attack), ensuring that the heap will not be exhausted.");
            }

            NetCanExtid = this.Config<bool>("NET_CAN_EXTID")
                .Prompt("Enable CAN extended IDs")
                .Default(false)
                .Help("Enables support for the 29-bit extended ID in SocketCAN stack.\nDefault Standard 11-bit IDs.");

            if (NetCanHaveCanfd.Value)
            {
                NetCanCanfd = this.Config<bool>("NET_CAN_CANFD")
                    .Prompt("Enable CAN FD support")
                    .Default(true)
                    .Help("Enable CAN FD support in SocketCAN stack");
            }

            if (NetCanHaveErrors.Value)
            {
                NetCanErrors = this.Config<bool>("NET_CAN_ERRORS")
                    .Prompt("Enable CAN errors support")
                    .Default(false)
                    .Help("Enable CAN errors support in SocketCAN stack");
            }

            NetCanSockOpts = this.Config<bool>("NET_CAN_SOCK_OPTS")
                .Prompt("sockopt support")
                .Default(false)
                .Help("Enable support for the CAN socket options");
            if (Symbols.NetCanSockOpts.Value)
            {
                Symbols.NetSockopts.Value = true;
                Symbols.NetCanprotoOptions.Value = true;
            }

            if (NetCanSockOpts.Value && NetCanHaveTxDeadline.Value)
            {
                NetCanRawTxDeadline = this.Config<bool>("NET_CAN_RAW_TX_DEADLINE")
                    .Prompt("TX deadline sockopt")
                    .Default(false)
                    .Help("Note: Non-standard SocketCAN sockopt, but this options helps us in\nreal-time use cases.\n\nWhen the CAN_RAW_TX_DEADLINE sockopt is enabled. The user can send\nCAN frames using sendmsg() function and add a deadline timespec\nvalue in the CMSG data. When the deadline has been passed and the\nCAN frame is still in the HW TX mailbox then the CAN driver will\ndiscard the CAN frame automatically.");
            }

            if (NetCanRawTxDeadline.Value)
            {
                NetCanRawDefaultTxDeadline = this.Config<int>("NET_CAN_RAW_DEFAULT_TX_DEADLINE")
                    .Prompt("Default TX deadline when no deadline is given (us)")
                    .Default(0)
                    .Help("Some applications may not use the NET_CAN_RAW_TX_DEADLINE flag.\nBy default their deadline becomes 0 which means it becomes infinite.\nThis would mean that packets from applications without the\nNET_CAN_RAW_TX_DEADLINE flag, can block the TX mailboxes forever.\nThis config can set the default deadline when no deadline has been\ngiven.");
            }

            if (Symbols.NetCanprotoOptions.Value)
            {
                NetCanRawFilterMax = this.Config<int>("NET_CAN_RAW_FILTER_MAX")
                    .Prompt("CAN_RAW_FILTER max filter count")
                    .Default(32)
                    .Help("Maximum number of CAN_RAW filters that can be set per CAN connection.");
            }

            if (Symbols.SchedWorkqueue.Value)
            {
                NetCanNotifier = this.Config<bool>("NET_CAN_NOTIFIER")
                    .Prompt("Support CAN notifications")
                    .Default(false)
                    .Help("Enable building of CAN notifier logic that will execute a worker\nfunction on the low priority work queue when read-ahead data\nis available or when a CAN connection is lost.  This is is a general\npurpose notifier, but was developed specifically to support poll()\nlogic where the poll must wait for these events.");
                if (Symbols.NetCanNotifier.Value)
                {
                    Symbols.WqueueNotifier.Value = true;
                }
            }

            if (Symbols.IobAlloc.Value)
            {
                NetCanNbuffers = this.Config<int>("NET_CAN_NBUFFERS")
                    .Prompt("Number of CAN buffers")
                    .Default(0)
                    .Help("Each CAN packet is represented by a CAN buffers.\nThis setting determines the number of preallocated CAN buffers\navailable for packet data.");
            }

            NetCanNpollwaiters = this.Config<int>("NET_CAN_NPOLLWAITERS")
                .Prompt("Number of poll threads")
                .Default(4)
                .Help("Maximum number of threads than can be waiting for POLL events.\nDefault: 4");
        }
    }
}
