using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Utils;

internal sealed class UtilsMenu : Menu
{
    public Config<bool> NetArchIncr32 { get; private set; } = null!;
    public Config<bool> NetArchChksum { get; private set; } = null!;
    public Config<int> NetSnoopBufsize { get; private set; } = null!;
    public Config<bool> NetRecvPack { get; private set; } = null!;

    internal UtilsMenu()
    {
        NetArchIncr32 = this.Config<bool>("NET_ARCH_INCR32")
            .Prompt("Architecture-specific net_incr32()")
            .Default(false)
            .Help("Define if you architecture provided an optimized version of\nnet_incr32() with prototype:\n\n        void net_incr32(FAR uint8_t *op32, uint16_t op16)");

        NetArchChksum = this.Config<bool>("NET_ARCH_CHKSUM")
            .Prompt("Architecture-specific net_chksum()")
            .Default(false)
            .Help("Define if you architecture provided an optimized version of\nfunctions with the following prototypes:\n\n        uint16_t chksum(uint16_t sum, FAR const uint8_t *data, uint16_t len)\n        uint16_t net_chksum(FAR uint16_t *data, uint16_t len)\n        uint16_t ipv4_chksum(FAR struct ipv4_hdr_s *ipv4)\n        uint16_t ipv4_upperlayer_chksum(FAR struct net_driver_s *dev, uint8_t proto)\n        uint16_t ipv6_upperlayer_chksum(FAR struct net_driver_s *dev, uint8_t proto, unsigned int iplen)");

        NetSnoopBufsize = this.Config<int>("NET_SNOOP_BUFSIZE")
            .Prompt("Snoop buffer size for interrupt")
            .Default(4096);

        NetRecvPack = this.Config<bool>("NET_RECV_PACK")
            .Prompt("Enable TCP/IP receive data in a continuous poll")
            .Default(true)
            .Help("This option will enable TCP/IP receive data into a continuous iob chain.\nFragmentation of network data will intensify iob consumption, if\nthe device receives a message storm of fragmented packets, the iob\ncache will not be effectively used, this is not allowed on iot devices\nsince the resources of such devices are limited. Of course, this\nalso takes some disadvantages: data needs to be copied.\nThis option will brings some balance on resource-constrained devices,\nenable this config to reduce the consumption of iob, the received iob\nbuffers will be merged into the contiguous iob chain.");
    }
}
