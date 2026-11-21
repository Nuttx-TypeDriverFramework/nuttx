using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Bluetooth;

internal sealed class BluetoothMenu : Menu
{
    public BluetoothSocketSupportMenu SocketSupport { get; private set; } = null!;

    internal BluetoothMenu()
    {
        SocketSupport = this.Add(new BluetoothSocketSupportMenu());
    }
}

internal sealed class BluetoothSocketSupportMenu : Menu
{
    public Config<bool> NetBluetooth { get; private set; } = null!;
    public Config<int> NetBluetoothPreallocConns { get; private set; } = null!;
    public Config<int> NetBluetoothAllocConns { get; private set; } = null!;
    public Config<int> NetBluetoothMaxConns { get; private set; } = null!;
    public Config<int> NetBluetoothNcontainers { get; private set; } = null!;
    public Config<int> NetBluetoothBacklog { get; private set; } = null!;

    internal BluetoothSocketSupportMenu() : base("Bluetooth socket support")
    {
        if (Symbols.WirelessBluetooth.Value)
        {
            NetBluetooth = this.Config<bool>("NET_BLUETOOTH")
                .Prompt("Bluetooth socket support")
                .Default(false)
                .Help("Enable support for raw, Bluetooth sockets.\n\nRaw sockets allow receiving and transmitting Bluetooth radio\nframes without a layer2 protocol such as 6LoWPAN in between. Frames\nreceived are copied into a Bluetooth socket tap before they\nenter the network. Frames written into a Bluetooth socket will\nbypass the network altogether and will be sent directly to the\nBluetooth MAC network interface driver outgoing frame queue.");
            if (Symbols.NetBluetooth.Value)
            {
                Symbols.NetdevIoctl.Value = true;
            }
        }

        if (NetBluetooth.Value)
        {
            NetBluetoothPreallocConns = this.Config<int>("NET_BLUETOOTH_PREALLOC_CONNS")
                .Prompt("Preallocated Bluetooth sockets")
                .Default(4)
                .Help("Number of Bluetooth connections (all tasks).\n\nThis number of connections will be pre-allocated during system boot.\nIf dynamic connections allocation is enabled, more connections may\nbe allocated at a later time, as the system needs them. Else this\nwill be the maximum number of connections available to the system\nat all times.\n\nSet to 0 to disable (and rely only on dynamic allocations).");

            NetBluetoothAllocConns = this.Config<int>("NET_BLUETOOTH_ALLOC_CONNS")
                .Prompt("Dynamic Bluetooth connections allocation")
                .Default(0)
                .Help("Dynamic memory allocations for Bluetooth.\n\nWhen set to 0 all dynamic allocations are disabled.\n\nWhen set to 1 a new connection will be allocated every time,\nand it will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the connections in\nbatches (with batch size equal to this config). When a\nconnection is no longer needed, it will be returned to the\nfree connections pool, and it will never be deallocated!");

            if (Symbols.NetBluetoothAllocConns.Raw > RuleValue.From("0"))
            {
                NetBluetoothMaxConns = this.Config<int>("NET_BLUETOOTH_MAX_CONNS")
                    .Prompt("Maximum number of Bluetooth connections")
                    .Default(0)
                    .Help("If dynamic connections allocation is selected (NET_BLUETOOTH_ALLOC_CONNS > 0)\nthis will limit the number of connections that can be allocated.\n\nThis is useful in case the system is under very heavy load (or\nunder attack), ensuring that the heap will not be exhausted.");
            }

            NetBluetoothNcontainers = this.Config<int>("NET_BLUETOOTH_NCONTAINERS")
                .Prompt("Number of pre-allocated frame containers")
                .Default(8)
                .Help("This specifies the total number of preallocated frame containers.\nOne must be allocated with each incoming frame.");

            NetBluetoothBacklog = this.Config<int>("NET_BLUETOOTH_BACKLOG")
                .Prompt("Maximum frame backlog")
                .Default(8)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("As frames are received, they are held in an RX queue.  They remain\nin the RX queue until application logic reads the queue frames.  To\nprevent overrun, the maximum backlog may be set to a nonzero value.\nWhen the backlog of queue frames reaches that count, the old frame\nwill be freed, preventing overrun at the cost of losing the oldest\nframes.\n\nNOTE: The special value of zero will disable all backlog checks.");
        }
    }
}
