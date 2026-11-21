using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Power;

internal sealed class PowerMenu : Menu
{

    internal PowerMenu()
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Power.Pm.PmMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Power.Battery.BatteryMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Power.Supply.SupplyMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Power.Relay.RelayMenu>();
    }
}
