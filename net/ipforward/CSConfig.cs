using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Ipforward;

internal sealed class IpforwardMenu : Menu
{
    public Config<bool> NetIpforward { get; private set; } = null!;
    public Config<bool> NetIpforwardBroadcast { get; private set; } = null!;
    public Config<int> NetIpforwardNstruct { get; private set; } = null!;
    public Config<int> NetIpforwardAllocStruct { get; private set; } = null!;

    internal IpforwardMenu()
    {
        NetIpforward = this.Config<bool>("NET_IPFORWARD")
            .Prompt("Enable L2 forwarding")
            .Default(false)
            .Help("Enable forwarding of packets.  Packets received with IP addresses\nthat are not supported by this platform will be forwarded to the\nappropriate network device.  Routing table support may be required.");

        if (NetIpforward.Value)
        {
            NetIpforwardBroadcast = this.Config<bool>("NET_IPFORWARD_BROADCAST")
                .Prompt("Forward broadcast/multicast packets")
                .Default(false)
                .Help("If selected, broadcast packets received on one network device will\nbe forwarded though other network devices.");
        }

        if (NetIpforward.Value)
        {
            NetIpforwardNstruct = this.Config<int>("NET_IPFORWARD_NSTRUCT")
                .Prompt("Number of pre-allocated forwarding structures")
                .Default(4)
                .Help("When packets are forwarded from on device to another, a structure\nmust be allocated to hold the state of forwarding across several\nasynchronous events.  Those structures are pre-allocated for\nminimal, deterministic performance and to prevent hogging of memory\n(of course, that means that this value must be carefully selected\nfor your application).  This setting defines the number of such pre-\nallocated structures.\n\nNOTE: This setting effectively puts a maximum on the number of\npackets that may be waiting to be forwarded from one network device\nto another.  CONFIG_IOB_NBUFFERS also limits the forward because the\npayload of the packet (up to the MSS) is retain in IOBs.\n\nWARNING: DO NOT set this setting to a value greater than or equal to\nCONFIG_IOB_NBUFFERS, otherwise it may consume all the IOB and let\nnetdev fail to work.");
        }

        NetIpforwardAllocStruct = this.Config<int>("NET_IPFORWARD_ALLOC_STRUCT")
            .Prompt("Dynamic forwarding structures allocation")
            .Default(1)
            .Help("When set to 0 all dynamic allocations are disabled\n\nWhen set to 1 a new forwarding structure will be allocated every\ntime, and it will be free'd when no longer needed.\n\nSetting this to 2 or more will allocate the forwarding structures\nin batches (with batch size equal to this config). When a I/O buffer\nchain head is no longer needed, it will be returned to the free\nforwarding structures pool, and it will never be deallocated!\n\nNote: maximum number of allocated forwarding structures is limited\nto CONFIG_IOB_NBUFFERS - CONFIG_IOB_THROTTLE to avoid consuming all\nthe IOBs.");
    }
}
