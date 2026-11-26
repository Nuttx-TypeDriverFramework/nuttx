using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Usrsock;

internal sealed class UsrsockMenu : Menu
{
    public UsrsockDriverSupportMenu DriverSupport { get; private set; } = null!;

    internal UsrsockMenu()
    {
        if (Symbols.NetUsrsock.Value)
        {
            DriverSupport = this.Add(new UsrsockDriverSupportMenu());
        }
    }
}

internal sealed class UsrsockDriverSupportMenu : Menu
{
    public enum SelectUsrsockDeviceInterface { Device, Custom }
    public Choice<SelectUsrsockDeviceInterface> SelectedSelectUsrsockDeviceInterface { get; private set; } = null!;

    internal UsrsockDriverSupportMenu() : base("Usrsock Driver Support")
    {
        SelectedSelectUsrsockDeviceInterface = this.Choice<SelectUsrsockDeviceInterface>(choice =>
        {
            choice.Prompt("Select usrsock device interface");
            choice.Default(SelectUsrsockDeviceInterface.Device);

            choice.Option(SelectUsrsockDeviceInterface.Device, "NET_USRSOCK_DEVICE", "/dev/usrsock")
                .Help("Will export /dev/usrsock device node for usrsock request/response operations");

            choice.Option(SelectUsrsockDeviceInterface.Custom, "NET_USRSOCK_CUSTOM", "Customerized interface")
                .Help("Will send usrsock request or receive usrsock response via other kind of interface");
        });
    }
}
