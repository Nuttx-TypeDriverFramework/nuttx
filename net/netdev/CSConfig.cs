using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Netdev;

internal sealed class NetdevMenu : Menu
{
    public NetdevNetworkDeviceOperationsMenu NetworkDeviceOperations { get; private set; } = null!;

    internal NetdevMenu()
    {
        NetworkDeviceOperations = this.Add(new NetdevNetworkDeviceOperationsMenu());
    }
}

internal sealed class NetdevNetworkDeviceOperationsMenu : Menu
{
    public Config<bool> NetdevIoctl { get; private set; } = null!;
    public Config<bool> NetdevPhyIoctl { get; private set; } = null!;
    public Config<bool> NetdevCanBitrateIoctl { get; private set; } = null!;
    public Config<bool> NetdevCanFilterIoctl { get; private set; } = null!;
    public Config<bool> NetdevCanStateIoctl { get; private set; } = null!;
    public Config<bool> NetdevWirelessIoctl { get; private set; } = null!;
    public Config<bool> NetdevModemLteIoctl { get; private set; } = null!;
    public Config<bool> NetdevIfindex { get; private set; } = null!;
    public Config<bool> NetdevMultipleIPv6 { get; private set; } = null!;
    public Config<int> NetdevMaxIPv6Addr { get; private set; } = null!;
    public Config<bool> NetdownNotifier { get; private set; } = null!;

    internal NetdevNetworkDeviceOperationsMenu() : base("Network Device Operations")
    {
        NetdevIoctl = this.Config<bool>("NETDEV_IOCTL")
            .Default(false);

        NetdevPhyIoctl = this.Config<bool>("NETDEV_PHY_IOCTL")
            .Prompt("Enable PHY ioctl()")
            .Default(false)
            .Help("Enable support for ioctl() commands to access PHY registers");
        if (Symbols.NetdevPhyIoctl.Value)
        {
            Symbols.NetdevIoctl.Value = true;
        }

        if (Symbols.NetCan.Value)
        {
            NetdevCanBitrateIoctl = this.Config<bool>("NETDEV_CAN_BITRATE_IOCTL")
                .Prompt("Enable CAN bitrate ioctl()")
                .Default(false)
                .Help("Enable support for ioctl() commands to change CAN bitrate");
            if (Symbols.NetdevCanBitrateIoctl.Value)
            {
                Symbols.NetdevIoctl.Value = true;
            }
        }

        if (Symbols.NetCan.Value)
        {
            NetdevCanFilterIoctl = this.Config<bool>("NETDEV_CAN_FILTER_IOCTL")
                .Prompt("Enable CAN filter ioctl()")
                .Default(false)
                .Help("Enable support for ioctl() commands to add/remove CAN hardware-level\nfilters (NOTE: Not supported by all drivers)");
            if (Symbols.NetdevCanFilterIoctl.Value)
            {
                Symbols.NetdevIoctl.Value = true;
            }
        }

        if (Symbols.NetCan.Value)
        {
            NetdevCanStateIoctl = this.Config<bool>("NETDEV_CAN_STATE_IOCTL")
                .Prompt("Enable CAN state ioctl()")
                .Default(false)
                .Help("Enable support for ioctl() commands to set/see CAN or LIN controller-state\n(NOTE: Not supported by all drivers)");
            if (Symbols.NetdevCanStateIoctl.Value)
            {
                Symbols.NetdevIoctl.Value = true;
            }
        }

        if (Symbols.DriversWireless.Value)
        {
            NetdevWirelessIoctl = this.Config<bool>("NETDEV_WIRELESS_IOCTL")
                .Prompt("Enable Wireless ioctl()")
                .Default(false)
                .Help("Enable support for wireless device ioctl() commands");
            if (Symbols.NetdevWirelessIoctl.Value)
            {
                Symbols.NetdevIoctl.Value = true;
            }
        }

        if (Symbols.Modem.Value)
        {
            NetdevModemLteIoctl = this.Config<bool>("NETDEV_MODEM_LTE_IOCTL")
                .Prompt("Enable LTE ioctl()")
                .Default(false)
                .Help("Enable support for modem device ioctl() commands");
            if (Symbols.NetdevModemLteIoctl.Value)
            {
                Symbols.NetdevIoctl.Value = true;
            }
        }

        NetdevIfindex = this.Config<bool>("NETDEV_IFINDEX")
            .Prompt("Enable IF index support")
            .Default(false)
            .Help("Enable support for references devices by an interface index.\n\nThis feature is automatically enabled when raw, PACKET sockets\nare enabled.\n\nWhen enabled, these option also enables the user interfaces:\nif_nametoindex() and if_indextoname().");

        if (Symbols.NetIpv6.Value)
        {
            NetdevMultipleIPv6 = this.Config<bool>("NETDEV_MULTIPLE_IPv6")
                .Prompt("Enable multiple IPv6 addresses support")
                .Default(false)
                .Help("Enable support for multiple IPv6 addresses per network device.");
            if (Symbols.NetdevMultipleIpv6.Value)
            {
                Symbols.NetdevIfindex.Value = true;
            }
        }

        if (NetdevMultipleIPv6.Value)
        {
            NetdevMaxIPv6Addr = this.Config<int>("NETDEV_MAX_IPv6_ADDR")
                .Prompt("Maximum number of IPv6 addresses per network device")
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("255"))
                .Default(2)
                .Help("Maximum number of IPv6 addresses that can be assigned to a single\nnetwork device. Normally a link-local address and a global address\nare needed.");
        }

        if (Symbols.SchedWorkqueue.Value)
        {
            NetdownNotifier = this.Config<bool>("NETDOWN_NOTIFIER")
                .Prompt("Support network down notifications")
                .Default(false)
                .Help("Enable building of logic that will execute on the low priority work\nthread when the network is taken down.  This is is a general purpose\nnotifier, but was developed specifically to support SIGHUP poll()\nlogic.");
            if (Symbols.NetdownNotifier.Value)
            {
                Symbols.WqueueNotifier.Value = true;
            }
        }
    }
}
