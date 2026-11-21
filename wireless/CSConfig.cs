using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Wireless;

internal sealed class WirelessMenu : Menu
{
    public Config<bool> Wireless { get; private set; } = null!;

    internal WirelessMenu()
    {
        Wireless = this.Config<bool>("WIRELESS")
            .Prompt("Wireless Support")
            .Default(false)
            .Help("Enables overall support for Wireless library.");

        if (Wireless.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Wireless.Bluetooth.BluetoothMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Wireless.Ieee802154.Ieee802154Menu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Wireless.Pktradio.PktradioMenu>();
        }
    }
}
