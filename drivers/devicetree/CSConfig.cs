using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Devicetree;

internal sealed class DevicetreeMenu : Menu
{
    public Config<bool> DeviceTree { get; private set; } = null!;

    internal DevicetreeMenu()
    {
        DeviceTree = this.Config<bool>("DEVICE_TREE", isMenu: true)
            .Prompt("Device Tree Support")
            .Default(false)
            .Help("Interface for interacting with devicetree.");
        if (Symbols.DeviceTree.Value)
        {
            Symbols.LibcFdt.Value = true;
        }
    }
}
