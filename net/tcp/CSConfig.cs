using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Tcp;

internal sealed class TcpMenu : Menu
{
    public TcpIpNetworkingMenu IpNetworking { get; private set; } = null!;

    internal TcpMenu()
    {
        IpNetworking = this.Add(new TcpIpNetworkingMenu());
    }
}

internal sealed class TcpIpNetworkingMenu : Menu
{
    public Config<bool> NetTcp { get; private set; } = null!;
    public Config<bool> NetTcpNoStack { get; private set; } = null!;
    public Config<bool> NetTcpDelayedAck { get; private set; } = null!;
    public Config<bool> NetTcpKeepalive { get; private set; } = null!;
    public Config<bool> NetTcpurgdata { get; private set; } = null!;
    public Config<bool> NetTcpChecksums { get; private set; } = null!;
    public Config<int> NetTcpPreallocConns { get; private set; } = null!;
    public Config<int> NetTcpAllocConns { get; private set; } = null!;
    public Config<int> NetTcpMaxConns { get; private set; } = null!;
    public Config<int> NetTcpNpollwaiters { get; private set; } = null!;
    public Config<int> NetTcpRto { get; private set; } = null!;
    public Config<bool> NetTcpFixedRto { get; private set; } = null!;
    public Config<int> NetTcpMaxrtx { get; private set; } = null!;
    public Config<int> NetTcpMaxsynrtx { get; private set; } = null!;
    public Config<int> NetTcpWaitTimeout { get; private set; } = null!;
    public Config<int> NetMaxListenports { get; private set; } = null!;
    public Config<bool> NetTcpFastRetransmit { get; private set; } = null!;
    public Config<bool> NetTcpCcNewreno { get; private set; } = null!;
    public Config<bool> NetTcpIsnRfc6528 { get; private set; } = null!;
    public Config<bool> NetTcpWindowScale { get; private set; } = null!;
    public Config<int> NetTcpWindowScaleFactor { get; private set; } = null!;
    public Config<bool> NetTcpOutOfOrder { get; private set; } = null!;
    public Config<int> NetTcpOutOfOrderBufsize { get; private set; } = null!;
    public Config<bool> NetTcpSelectiveAck { get; private set; } = null!;
    public Config<bool> NetTcpNotifier { get; private set; } = null!;
    public Config<bool> NetTcpWriteBuffers { get; private set; } = null!;
    public Config<int> NetTcpNwrbchains { get; private set; } = null!;
    public Config<int> NetTcpAllocWrbchains { get; private set; } = null!;
    public Config<bool> NetTcpWrbufferDebug { get; private set; } = null!;
    public Config<bool> NetTcpWrbufferDump { get; private set; } = null!;
    public Config<bool> NetTcpbacklog { get; private set; } = null!;
    public Config<int> NetTcpbacklogConns { get; private set; } = null!;
    public Config<bool> NetSendfile { get; private set; } = null!;
    public Config<bool> NetTcpDebugDropRecv { get; private set; } = null!;
    public Config<int> NetTcpDebugDropRecvProbability { get; private set; } = null!;
    public Config<bool> NetTcpDebugDropSend { get; private set; } = null!;
    public Config<int> NetTcpDebugDropSendProbability { get; private set; } = null!;

    internal TcpIpNetworkingMenu() : base("TCP/IP Networking")
    {
        NetTcp = this.Config<bool>("NET_TCP")
            .Prompt("TCP/IP Networking")
            .Default(false)
            .Help("Enable or disable TCP networking support.");
        if (Symbols.NetTcp.Value)
        {
            if (!Symbols.NetTcpNoStack.Value)
            {
                Symbols.NetReadahead.Value = true;
            }
        }

        NetTcpNoStack = this.Config<bool>("NET_TCP_NO_STACK")
            .Prompt("Disable TCP/IP Stack")
            .Default(static () => Symbols.NetUsrsockTcp.Value, when: static () => Symbols.NetUsrsock.Value)
            .Help("Build without TCP/IP stack even if TCP networking support enabled.");
        if (Symbols.NetTcpNoStack.Value)
        {
            Symbols.NetTcp.Value = true;
        }

        if (NetTcp.Value && !NetTcpNoStack.Value)
        {
            NetTcpDelayedAck = this.Config<bool>("NET_TCP_DELAYED_ACK")
                .Prompt("TCP/IP Delayed ACK")
                .Default(false)
                .Help("RFC 1122:  A host that is receiving a stream of TCP data segments\ncan increase efficiency in both the Internet and the hosts\nby sending fewer than one ACK (acknowledgment) segment per data\nsegment received; this is known as a \"delayed ACK\".\n\nTCP should implement a delayed ACK, but an ACK should not be\nexcessively delayed; in particular, the delay MUST be less than\n0.5 seconds, and in a stream of full-sized segments there should\nbe an ACK for at least every second segments.");

            NetTcpKeepalive = this.Config<bool>("NET_TCP_KEEPALIVE")
                .Prompt("TCP/IP Keep-alive support")
                .Default(false)
                .Help("Enable support for the SO_KEEPALIVE socket option");
            if (Symbols.NetTcpKeepalive.Value)
            {
                Symbols.NetTcpprotoOptions.Value = true;
            }

            NetTcpurgdata = this.Config<bool>("NET_TCPURGDATA")
                .Prompt("Urgent data")
                .Default(false)
                .Help("Determines if support for TCP urgent data notification should be\ncompiled in. Urgent data (out-of-band data) is a rarely used TCP feature\nthat is very seldom would be required.");

            NetTcpChecksums = this.Config<bool>("NET_TCP_CHECKSUMS")
                .Prompt("TCP checksums")
                .Default(true)
                .Help("Enable/disable TCP checksum support.");

            NetTcpPreallocConns = this.Config<int>("NET_TCP_PREALLOC_CONNS")
                .Prompt("Preallocated TCP/IP connections")
                .Default(8)
                .Help("Number of TCP/IP connections (all tasks).\n\nThis number of connections will be pre-allocated during system boot.\nIf dynamic connections allocation is enabled, more connections may\nbe allocated at a later time, as the system needs them. Else this\nwill be the maximum number of connections available to the system\nat all times.\n\nSet to 0 to disable (and rely only on dynamic allocations).");

            NetTcpAllocConns = this.Config<int>("NET_TCP_ALLOC_CONNS")
                .Prompt("Dynamic TCP/IP connections allocation")
                .Default(0)
                .Help("Dynamic memory allocations for TCP/IP.\n\nWhen set to 0 all dynamic allocations are disabled.\n\nWhen set to 1 a new connection will be allocated every time,\nand it will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the connections in\nbatches (with batch size equal to this config). When a\nconnection is no longer needed, it will be returned to the\nfree connections pool, and it will never be deallocated!");

            if (Symbols.NetTcpAllocConns.Raw > RuleValue.From("0"))
            {
                NetTcpMaxConns = this.Config<int>("NET_TCP_MAX_CONNS")
                    .Prompt("Maximum number of TCP/IP connections")
                    .Default(0)
                    .Help("If dynamic connections allocation is selected (NET_TCP_ALLOC_CONNS > 0)\nthis will limit the number of connections that can be allocated.\n\nThis is useful in case the system is under very heavy load (or\nunder attack), ensuring that the heap will not be exhausted.");
            }

            NetTcpNpollwaiters = this.Config<int>("NET_TCP_NPOLLWAITERS")
                .Prompt("Number of TCP poll waiters")
                .Default(2);

            NetTcpRto = this.Config<int>("NET_TCP_RTO")
                .Prompt("RTO of TCP/IP connections")
                .Default(3)
                .Help("Default retransmission timeout (RTO) of TCP/IP connections (all tasks).\nIn units of half seconds. When the same data packet is retransmitted\nmultiple times due to timeout, the RTO will be doubled. but the maximum\nRTO is NET_TCP_RTO * 16. When this packet is ACKed, the RTO will be\nreset to this value. This algorithm helps to reduce network congestion\nto some extent.");

            NetTcpFixedRto = this.Config<bool>("NET_TCP_FIXED_RTO")
                .Prompt("Use fixed RTO")
                .Default(false)
                .Help("Use fixed RTO for TCP/IP connections (all tasks), i.e. do not use\nthe RTO exponentially increasing algorithm. This is useful for projects\nthat require a fixed RTO value or have restrictions on the maximum\nretransmission time.");

            NetTcpMaxrtx = this.Config<int>("NET_TCP_MAXRTX")
                .Prompt("Maximum retransmitted number of TCP/IP data packet")
                .Default(8);

            NetTcpMaxsynrtx = this.Config<int>("NET_TCP_MAXSYNRTX")
                .Prompt("Maximum retransmitted number of TCP/IP SYN packet")
                .Default(5);

            NetTcpWaitTimeout = this.Config<int>("NET_TCP_WAIT_TIMEOUT")
                .Prompt("TIME_WAIT Length of TCP/IP connections")
                .Default(120)
                .Help("TIME_WAIT Length of TCP/IP connections (all tasks).  In units\nof seconds.");

            NetMaxListenports = this.Config<int>("NET_MAX_LISTENPORTS")
                .Prompt("Number of listening ports")
                .Default(20)
                .Help("Maximum number of listening TCP/IP ports (all tasks).  Default: 20");

            NetTcpFastRetransmit = this.Config<bool>("NET_TCP_FAST_RETRANSMIT")
                .Prompt("Enable the Fast Retransmit algorithm")
                .Default(true)
                .Help("RFC2001:\n3.  Fast Retransmit\n        Modifications to the congestion avoidance algorithm were proposed in\n        1990 [3].  Before describing the change, realize that TCP may\n        generate an immediate acknowledgment (a duplicate ACK) when an out-\n        of-order segment is received (Section 4.2.2.21 of [1], with a note\n        that one reason for doing so was for the experimental fast-\n        retransmit algorithm).  This duplicate ACK should not be delayed.\n        The purpose of this duplicate ACK is to let the other end know that a\n        segment was received out of order, and to tell it what sequence\n        number is expected.\n\n        Since TCP does not know whether a duplicate ACK is caused by a lost\n        segment or just a reordering of segments, it waits for a small number\n        of duplicate ACKs to be received.  It is assumed that if there is\n        just a reordering of the segments, there will be only one or two\n        duplicate ACKs before the reordered segment is processed, which will\n        then generate a new ACK.  If three or more duplicate ACKs are\n        received in a row, it is a strong indication that a segment has been\n        lost.  TCP then performs a retransmission of what appears to be the\n        missing segment, without waiting for a retransmission timer to\n        expire.");

            NetTcpCcNewreno = this.Config<bool>("NET_TCP_CC_NEWRENO")
                .Prompt("Enable the NewReno Congestion Control algorithm")
                .Default(false)
                .Help("RFC5681:\n        The TCP Congestion Control defines four congestion control algorithms,\n        slow start, congestion avoidance, fast retransmit, and fast recovery.");
            if (Symbols.NetTcpCcNewreno.Value)
            {
                Symbols.NetTcpFastRetransmit.Value = true;
            }

            if (Symbols.Crypto.Value)
            {
                NetTcpIsnRfc6528 = this.Config<bool>("NET_TCP_ISN_RFC6528")
                    .Prompt("Use Initial Sequence Number Algorithm from RFC 6528")
                    .Default(false)
                    .Help("Initial Sequence Number Generation Algorithm from RFC 6528:\n        ISN = M + F(localip, localport, remoteip, remoteport, secretkey)\n\n        M is the 4 microsecond timer, and F() is a pseudorandom\n        function (PRF) which is MD5 (suggested by RFC 6528).");
            }

            NetTcpWindowScale = this.Config<bool>("NET_TCP_WINDOW_SCALE")
                .Prompt("Enable TCP/IP Window Scale Option")
                .Default(false)
                .Help("RFC1323:\n2. TCP WINDOW SCALE OPTION\n        The window scale extension expands the definition of the TCP\n        window to 32 bits and then uses a scale factor to carry this 32-\n        bit value in the 16-bit Window field of the TCP header (SEG.WND in\n        RFC-793).");

            if (NetTcpWindowScale.Value)
            {
                NetTcpWindowScaleFactor = this.Config<int>("NET_TCP_WINDOW_SCALE_FACTOR")
                    .Prompt("TCP/IP Window Scale Factor")
                    .Default(0)
                    .Help("This is the default value for window scale factor.");
            }

            NetTcpOutOfOrder = this.Config<bool>("NET_TCP_OUT_OF_ORDER")
                .Prompt("Enable TCP/IP Out Of Order segments")
                .Default(false)
                .Help("TCP will queue segments that arrive out of order.");

            if (NetTcpOutOfOrder.Value)
            {
                NetTcpOutOfOrderBufsize = this.Config<int>("NET_TCP_OUT_OF_ORDER_BUFSIZE")
                    .Prompt("TCP/IP Out Of Order buffer size")
                    .Default(16384)
                    .Help("This is the default value for out-of-order buffer size.");
            }

            NetTcpSelectiveAck = this.Config<bool>("NET_TCP_SELECTIVE_ACK")
                .Prompt("Enable TCP/IP Selective Acknowledgment Options")
                .Default(false)
                .Help("Enable RFC2018(TCP Selective Acknowledgment Options):\n        Selective Acknowledgment (SACK) is a strategy which corrects this\n        behavior in the face of multiple dropped segments.  With selective\n        acknowledgments, the data receiver can inform the sender about all\n        segments that have arrived successfully, so the sender need\n        retransmit only the segments that have actually been lost.");
            if (Symbols.NetTcpSelectiveAck.Value)
            {
                Symbols.NetTcpOutOfOrder.Value = true;
            }

            if (Symbols.SchedWorkqueue.Value)
            {
                NetTcpNotifier = this.Config<bool>("NET_TCP_NOTIFIER")
                    .Prompt("Support TCP notifications")
                    .Default(false)
                    .Help("Enable building of TCP notifier logic that will execute a worker\nfunction on the low priority work queue when read-ahead data\nis available or when a TCP connection is lost.  This is is a general\npurpose notifier, but was developed specifically to support poll()\nlogic where the poll must wait for these events.");
                if (Symbols.NetTcpNotifier.Value)
                {
                    Symbols.WqueueNotifier.Value = true;
                }
            }

            NetTcpWriteBuffers = this.Config<bool>("NET_TCP_WRITE_BUFFERS")
                .Prompt("Enable TCP/IP write buffering")
                .Default(false)
                .Help("Write buffers allows buffering of ongoing TCP/IP packets, providing\nfor higher performance, streamed output.\n\nYou might want to disable TCP/IP write buffering on a highly memory\nmemory constrained system where there are no performance issues.");
            if (Symbols.NetTcpWriteBuffers.Value)
            {
                Symbols.NetWriteBuffers.Value = true;
            }

            if (NetTcpWriteBuffers.Value)
            {
                NetTcpNwrbchains = this.Config<int>("NET_TCP_NWRBCHAINS")
                    .Prompt("Number of pre-allocated I/O buffer chain heads")
                    .Default(8)
                    .Help("These tiny nodes are used as \"containers\" to support queuing of\nTCP write buffers.  This setting will limit the number of TCP write\noperations that can be \"in-flight\" at any give time.  So a good\nchoice for this value would be the same as the maximum number of\nTCP connections.");

                NetTcpAllocWrbchains = this.Config<int>("NET_TCP_ALLOC_WRBCHAINS")
                    .Prompt("Dynamic I/O buffer chain heads allocation")
                    .Default(1)
                    .Help("When set to 0 all dynamic allocations are disabled\n\nWhen set to 1 a new I/O buffer chain head will be allocated every\ntime, and it will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the I/O buffer chain heads\nin batches (with batch size equal to this config). When a I/O buffer\nchain head is no longer needed, it will be returned to the free\nI/O buffer chain heads pool, and it will never be deallocated!");

                if (Symbols.DebugFeatures.Value)
                {
                    NetTcpWrbufferDebug = this.Config<bool>("NET_TCP_WRBUFFER_DEBUG")
                        .Prompt("Force write buffer debug")
                        .Default(false)
                        .Help("This option will force debug output from TCP write buffer logic,\neven without network debug output.  This is not normally something\nthat would want to do but is convenient if you are debugging the\nwrite buffer logic and do not want to get overloaded with other\nnetwork-related debug output.");
                    if (Symbols.NetTcpWrbufferDebug.Value)
                    {
                        Symbols.IobDebug.Value = true;
                    }
                }

                if (Symbols.DebugNet.Value || NetTcpWrbufferDebug.Value)
                {
                    NetTcpWrbufferDump = this.Config<bool>("NET_TCP_WRBUFFER_DUMP")
                        .Prompt("Force write buffer dump")
                        .Default(false)
                        .Help("Dump the contents of the write buffers.  You do not want to do this\nunless you really want to analyze the write buffer transfers in\ndetail.");
                    if (Symbols.NetTcpWrbufferDump.Value)
                    {
                        Symbols.IobDebug.Value = true;
                    }
                }
            }

            NetTcpbacklog = this.Config<bool>("NET_TCPBACKLOG")
                .Prompt("TCP/IP backlog support")
                .Default(true)
                .Help("Incoming connections pend in a backlog until accept() is called.\nThe size of the backlog is selected when listen() is called.");

            if (NetTcpbacklog.Value)
            {
                NetTcpbacklogConns = this.Config<int>("NET_TCPBACKLOG_CONNS")
                    .Prompt("TCP backlog conns threshold")
                    .Default(8)
                    .Help("Maximum number of TCP backlog connections (all tasks).");
            }

            NetSendfile = this.Config<bool>("NET_SENDFILE")
                .Prompt("Optimized network sendfile()")
                .Default(false)
                .Help("Support larger, higher performance sendfile() for transferring\nfiles out a TCP connection.");
        }

        if (Symbols.NetStatistics.Value)
        {
            NetTcpDebugDropRecv = this.Config<bool>("NET_TCP_DEBUG_DROP_RECV")
                .Prompt("TCP/IP debug feature to drop receive packet")
                .Default(false)
                .Help("This is the debug feature to drop TCP/IP received packet");

            if (NetTcpDebugDropRecv.Value)
            {
                NetTcpDebugDropRecvProbability = this.Config<int>("NET_TCP_DEBUG_DROP_RECV_PROBABILITY")
                    .Prompt("TCP/IP drop probability of received packet")
                    .Range(static () => RuleValue.From("50"), static () => RuleValue.From("10000"))
                    .Default(50)
                    .Help("This is the drop probability of received packet, Default: 1/50");
            }

            NetTcpDebugDropSend = this.Config<bool>("NET_TCP_DEBUG_DROP_SEND")
                .Prompt("TCP/IP debug feature to drop send packet")
                .Default(false)
                .Help("This is the debug feature to drop TCP/IP send packet");

            if (NetTcpDebugDropSend.Value)
            {
                NetTcpDebugDropSendProbability = this.Config<int>("NET_TCP_DEBUG_DROP_SEND_PROBABILITY")
                    .Prompt("TCP/IP drop probability of send packet")
                    .Range(static () => RuleValue.From("50"), static () => RuleValue.From("10000"))
                    .Default(50)
                    .Help("This is the drop probability of send packet, Default: 1/50");
            }
        }
    }
}
