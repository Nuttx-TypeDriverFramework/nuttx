using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Udp;

internal sealed class UdpMenu : Menu
{
    public UdpNetworkingMenu Networking { get; private set; } = null!;

    internal UdpMenu()
    {
        Networking = this.Add(new UdpNetworkingMenu());
    }
}

internal sealed class UdpNetworkingMenu : Menu
{
    public Config<bool> NetUdp { get; private set; } = null!;
    public Config<bool> NetUdpNoStack { get; private set; } = null!;
    public Config<bool> NetBroadcast { get; private set; } = null!;
    public Config<bool> NetUdpChecksums { get; private set; } = null!;
    public Config<int> NetUdpPreallocConns { get; private set; } = null!;
    public Config<int> NetUdpAllocConns { get; private set; } = null!;
    public Config<int> NetUdpMaxConns { get; private set; } = null!;
    public Config<int> NetUdpNpollwaiters { get; private set; } = null!;
    public Config<bool> NetUdpWriteBuffers { get; private set; } = null!;
    public Config<int> NetUdpNwrbchains { get; private set; } = null!;
    public Config<int> NetUdpAllocWrbchains { get; private set; } = null!;
    public Config<bool> NetUdpWrbufferDebug { get; private set; } = null!;
    public Config<bool> NetUdpWrbufferDump { get; private set; } = null!;
    public Config<bool> NetUdpNotifier { get; private set; } = null!;

    internal UdpNetworkingMenu() : base("UDP Networking")
    {
        if (Symbols.Net.Value)
        {
            NetUdp = this.Config<bool>("NET_UDP")
                .Prompt("UDP Networking")
                .Default(false)
                .Help("Enable or disable UDP networking support.");
            if (Symbols.NetUdp.Value)
            {
                if (!Symbols.NetUdpNoStack.Value)
                {
                    Symbols.NetReadahead.Value = true;
                }
            }
        }

        NetUdpNoStack = this.Config<bool>("NET_UDP_NO_STACK")
            .Prompt("Disable UDP/IP Stack")
            .Default(static () => Symbols.NetUsrsockUdp.Value, when: static () => Symbols.NetUsrsock.Value)
            .Help("Build without UDP/IP stack even if UDP networking support enabled.");
        if (Symbols.NetUdpNoStack.Value)
        {
            Symbols.NetUdp.Value = true;
        }

        if (NetUdp.Value && !NetUdpNoStack.Value)
        {
            NetBroadcast = this.Config<bool>("NET_BROADCAST")
                .Prompt("UDP broadcast Rx support")
                .Default(false)
                .Help("Incoming UDP broadcast support");

            NetUdpChecksums = this.Config<bool>("NET_UDP_CHECKSUMS")
                .Prompt("UDP checksums")
                .Default(static () => Symbols.NetIpv6.Value)
                .Help("Enable/disable UDP checksum support.  UDP checksum support is\nREQUIRED for IPv6.");

            NetUdpPreallocConns = this.Config<int>("NET_UDP_PREALLOC_CONNS")
                .Prompt("Preallocated UDP sockets")
                .Default(8)
                .Help("Number of UDP connections (all tasks).\n\nThis number of connections will be pre-allocated during system boot.\nIf dynamic connections allocation is enabled, more connections may\nbe allocated at a later time, as the system needs them. Else this\nwill be the maximum number of connections available to the system\nat all times.\n\nSet to 0 to disable (and rely only on dynamic allocations).");

            NetUdpAllocConns = this.Config<int>("NET_UDP_ALLOC_CONNS")
                .Prompt("Dynamic UDP connections allocation")
                .Default(0)
                .Help("Dynamic memory allocations for UDP.\n\nWhen set to 0 all dynamic allocations are disabled.\n\nWhen set to 1 a new connection will be allocated every time,\nand it will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the connections in\nbatches (with batch size equal to this config). When a\nconnection is no longer needed, it will be returned to the\nfree connections pool, and it will never be deallocated!");

            if (Symbols.NetUdpAllocConns.Raw > RuleValue.From("0"))
            {
                NetUdpMaxConns = this.Config<int>("NET_UDP_MAX_CONNS")
                    .Prompt("Maximum number of UDP connections")
                    .Default(0)
                    .Help("If dynamic connections allocation is selected (NET_UDP_ALLOC_CONNS > 0)\nthis will limit the number of connections that can be allocated.\n\nThis is useful in case the system is under very heavy load (or\nunder attack), ensuring that the heap will not be exhausted.");
            }

            NetUdpNpollwaiters = this.Config<int>("NET_UDP_NPOLLWAITERS")
                .Prompt("Number of UDP poll waiters")
                .Default(1);

            NetUdpWriteBuffers = this.Config<bool>("NET_UDP_WRITE_BUFFERS")
                .Prompt("Enable UDP/IP write buffering")
                .Default(false)
                .Help("Write buffers allows buffering of ongoing UDP/IP packets, providing\nfor higher performance, streamed output.\n\nYou might want to disable UDP/IP write buffering on a highly memory\nmemory constrained system where there are no performance issues.");
            if (Symbols.NetUdpWriteBuffers.Value)
            {
                Symbols.NetWriteBuffers.Value = true;
            }

            if (NetUdpWriteBuffers.Value)
            {
                NetUdpNwrbchains = this.Config<int>("NET_UDP_NWRBCHAINS")
                    .Prompt("Number of pre-allocated I/O buffer chain heads")
                    .Default(8)
                    .Help("These tiny nodes are used as \"containers\" to support queuing of\nUDP write buffers.  This setting will limit the number of UDP write\noperations that can be \"in-flight\" at any give time.  So a good\nchoice for this value would be the same as the maximum number of\nUDP connections.");

                NetUdpAllocWrbchains = this.Config<int>("NET_UDP_ALLOC_WRBCHAINS")
                    .Prompt("Dynamic I/O buffer chain heads allocation")
                    .Default(1)
                    .Help("When set to 0 all dynamic allocations are disabled.\n\nWhen set to 1 a new I/O buffer chain head will be allocated every\ntime, and it will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the I/O buffer chain heads\nin batches (with batch size equal to this config). When a I/O buffer\nchain head is no longer needed, it will be returned to the free\nI/O buffer chain heads pool, and it will never be deallocated!");

                if (Symbols.DebugFeatures.Value)
                {
                    NetUdpWrbufferDebug = this.Config<bool>("NET_UDP_WRBUFFER_DEBUG")
                        .Prompt("Force write buffer debug")
                        .Default(false)
                        .Help("This option will force debug output from UDP write buffer logic,\neven without network debug output.  This is not normally something\nthat would want to do but is convenient if you are debugging the\nwrite buffer logic and do not want to get overloaded with other\nnetwork-related debug output.");
                    if (Symbols.NetUdpWrbufferDebug.Value)
                    {
                        Symbols.IobDebug.Value = true;
                    }
                }

                if (Symbols.DebugNet.Value || NetUdpWrbufferDebug.Value)
                {
                    NetUdpWrbufferDump = this.Config<bool>("NET_UDP_WRBUFFER_DUMP")
                        .Prompt("Force write buffer dump")
                        .Default(false)
                        .Help("Dump the contents of the write buffers.  You do not want to do this\nunless you really want to analyze the write buffer transfers in\ndetail.");
                    if (Symbols.NetUdpWrbufferDump.Value)
                    {
                        Symbols.IobDebug.Value = true;
                    }
                }
            }

            if (Symbols.SchedWorkqueue.Value)
            {
                NetUdpNotifier = this.Config<bool>("NET_UDP_NOTIFIER")
                    .Prompt("Support UDP read-ahead notifications")
                    .Default(false)
                    .Help("Enable building of UDP read-ahead notifier logic that will execute a\nworker function on the low priority work queue when read-ahead data\nis available.  This is a general purpose notifier, but was\ndeveloped specifically to support poll() logic where the poll must\nwait for read-ahead data to become available.");
                if (Symbols.NetUdpNotifier.Value)
                {
                    Symbols.WqueueNotifier.Value = true;
                }
            }
        }
    }
}
