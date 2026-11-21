using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Usrsock;

internal sealed class UsrsockMenu : Menu
{
    public UsrsockDriverSupportMenu DriverSupport { get; private set; } = null!;
    public Config<bool> NetUsrsockRpmsgServer { get; private set; } = null!;
    public Config<int> NetUsrsockRpmsgServerNsocks { get; private set; } = null!;
    public Config<int> NetUsrsockRpmsgServerNiovec { get; private set; } = null!;

    internal UsrsockMenu()
    {
        if (Symbols.NetUsrsock.Value)
        {
            DriverSupport = this.Add(new UsrsockDriverSupportMenu());
        }

        if (Symbols.Net.Value && Symbols.Rpmsg.Value)
        {
            NetUsrsockRpmsgServer = this.Config<bool>("NET_USRSOCK_RPMSG_SERVER")
                .Prompt("RPMSG usrsock")
                .Default(false)
                .Help("Enable usrsock through RPMSG channel.");
        }

        if (NetUsrsockRpmsgServer.Value)
        {
            NetUsrsockRpmsgServerNsocks = this.Config<int>("NET_USRSOCK_RPMSG_SERVER_NSOCKS")
                .Prompt("The maximum number of socket descriptors for usrsock monitoring")
                .Default(64)
                .Help("The maximum number of socket description for usrsosck monitoring.");

            NetUsrsockRpmsgServerNiovec = this.Config<int>("NET_USRSOCK_RPMSG_SERVER_NIOVEC")
                .Prompt("The maximum number of I/O vector for reassemble buffer")
                .Default(8)
                .Help("The maximum number of I/O vector for reassemble buffer.");
        }
    }
}

internal sealed class UsrsockDriverSupportMenu : Menu
{
    public enum SelectUsrsockDeviceInterface { Device, Rpmsg, Custom }
    public Choice<SelectUsrsockDeviceInterface> SelectedSelectUsrsockDeviceInterface { get; private set; } = null!;
    public Config<string> NetUsrsockRpmsgCpuname { get; private set; } = null!;

    internal UsrsockDriverSupportMenu() : base("Usrsock Driver Support")
    {
        SelectedSelectUsrsockDeviceInterface = this.Choice<SelectUsrsockDeviceInterface>(choice =>
        {
            choice.Prompt("Select usrsock device interface");
            choice.Default(SelectUsrsockDeviceInterface.Device);

            choice.Option(SelectUsrsockDeviceInterface.Device, "NET_USRSOCK_DEVICE", "/dev/usrsock")
                .Help("Will export /dev/usrsock device node for usrsock request/response operations");

            choice.Option(SelectUsrsockDeviceInterface.Rpmsg, "NET_USRSOCK_RPMSG", "RPMSG transport")
                .Help("Will send usrsock request or receive usrsock response via RPMSG channel directly");

            choice.Option(SelectUsrsockDeviceInterface.Custom, "NET_USRSOCK_CUSTOM", "Customerized interface")
                .Help("Will send usrsock request or receive usrsock response via other kind of interface");
        });

        if (SelectedSelectUsrsockDeviceInterface.Is(SelectUsrsockDeviceInterface.Rpmsg))
        {
            NetUsrsockRpmsgCpuname = this.Config<string>("NET_USRSOCK_RPMSG_CPUNAME")
                .Prompt("The cpuname on which the RPMSG server runs");
        }
    }
}
