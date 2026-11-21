using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Socket;

internal sealed class SocketMenu : Menu
{
    public SocketSupportMenu Support { get; private set; } = null!;

    internal SocketMenu()
    {
        Support = this.Add(new SocketSupportMenu());
    }
}

internal sealed class SocketSupportMenu : Menu
{
    public Config<int> NetPreallocDevifCallbacks { get; private set; } = null!;
    public Config<int> NetAllocDevifCallbacks { get; private set; } = null!;
    public Config<bool> NetSockopts { get; private set; } = null!;
    public Config<bool> NetTcpprotoOptions { get; private set; } = null!;
    public Config<bool> NetUdpprotoOptions { get; private set; } = null!;
    public Config<bool> NetCanprotoOptions { get; private set; } = null!;
    public Config<bool> NetPktprotoOptions { get; private set; } = null!;
    public Config<bool> NetSolinger { get; private set; } = null!;
    public Config<bool> NetTimestamp { get; private set; } = null!;
    public Config<bool> NetBindtodevice { get; private set; } = null!;

    internal SocketSupportMenu() : base("Socket Support")
    {
        NetPreallocDevifCallbacks = this.Config<int>("NET_PREALLOC_DEVIF_CALLBACKS")
            .Prompt("Preallocated socket callbacks")
            .Default(16, when: static () => !Symbols.DefaultSmall.Value)
            .Default(4, when: static () => Symbols.DefaultSmall.Value)
            .Help("Number of preallocated socket callbacks (all tasks).\n\nThis number of callbacks will be pre-allocated during system boot.\nIf dynamic callbacks allocation is enabled, more callbacks may be\nallocated at a later time, as the system needs them. Else this\nwill be the maximum number of callbacks available to the system\nat all times.\n\nSet to 0 to disable (and rely only on dynamic allocations).");

        NetAllocDevifCallbacks = this.Config<int>("NET_ALLOC_DEVIF_CALLBACKS")
            .Prompt("Dynamic socket callbacks allocation")
            .Default(0)
            .Help("Dynamic memory allocations for socket callbacks.\n\nWhen set to 0 all dynamic allocations are disabled.\n\nWhen set to 1 a new callback will be allocated every time, and\nit will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the callbacks in batches\n(with batch size equal to this config). When a callback is no\nlonger needed, it will be returned to the free callbacks pool,\nand it will never be deallocated!");

        NetSockopts = this.Config<bool>("NET_SOCKOPTS")
            .Prompt("Socket options")
            .Default(false)
            .Help("Enable or disable support for socket options");

        NetTcpprotoOptions = this.Config<bool>("NET_TCPPROTO_OPTIONS")
            .Prompt("TCP proto socket options")
            .Default(false)
            .Help("Enable or disable support for TCP protocol level socket options.");

        NetUdpprotoOptions = this.Config<bool>("NET_UDPPROTO_OPTIONS")
            .Default(false)
            .Help("Enable or disable support for UDP protocol level socket options.");

        NetCanprotoOptions = this.Config<bool>("NET_CANPROTO_OPTIONS")
            .Default(false)
            .Help("Enable or disable support for CAN protocol level socket option");

        NetPktprotoOptions = this.Config<bool>("NET_PKTPROTO_OPTIONS")
            .Prompt("PACKET proto socket options")
            .Default(false)
            .Help("Enable or disable support for PKT protocol level socket option");

        if (NetSockopts.Value)
        {
            if (Symbols.NetTcpWriteBuffers.Value || Symbols.NetUdpWriteBuffers.Value)
            {
                NetSolinger = this.Config<bool>("NET_SOLINGER")
                    .Prompt("SO_LINGER socket option")
                    .Default(false)
                    .Help("Enable or disable support for the SO_LINGER socket option.  Requires\nwrite buffer support.");
                if (Symbols.NetSolinger.Value)
                {
                    if (Symbols.NetUdp.Value && !Symbols.NetUdpNoStack.Value)
                    {
                        Symbols.NetUdpNotifier.Value = true;
                    }
                }
            }

            if (Symbols.NetCan.Value || Symbols.NetEthernet.Value)
            {
                NetTimestamp = this.Config<bool>("NET_TIMESTAMP")
                    .Prompt("SO_TIMESTAMP socket option")
                    .Default(false)
                    .Help("Enable or disable support for the SO_TIMESTAMP socket option.\nSupported on SocketCAN and Ethernet/UDP.");
            }

            NetBindtodevice = this.Config<bool>("NET_BINDTODEVICE")
                .Prompt("SO_BINDTODEVICE socket option Bind-to-device support")
                .Default(false)
                .Help("Enable support for the NET_BINDTODEVICE socket option.\nLinux has SO_BINDTODEVICE but in NuttX this option is instead\nspecific to the UDP protocol.");
            if (Symbols.NetBindtodevice.Value)
            {
                Symbols.NetdevIfindex.Value = true;
            }
        }
    }
}
