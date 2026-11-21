using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Ieee80211;

internal sealed class Ieee80211Menu : Menu
{

    internal Ieee80211Menu()
    {
        if (Symbols.DriversIeee80211.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Ieee80211.Bcm43xxx.Bcm43xxxMenu>();
        }
    }
}
