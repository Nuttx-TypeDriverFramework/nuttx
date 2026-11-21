using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Cxd56xx.Drivers;

internal sealed class DriversMenu : Menu
{

    internal DriversMenu()
    {
        if (Symbols.SpecificDrivers.Value)
        {
            this.Mount(ConfigMount.PlatformAudio);

            this.Mount(ConfigMount.PlatformSensors);
        }
    }
}
