using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Ieee802154.Mrf24j40;

internal sealed class Mrf24j40Menu : Menu
{
    public Config<int> Ieee802154Mrf24j40Frequency { get; private set; } = null!;

    internal Mrf24j40Menu()
    {
        if (Symbols.Ieee802154Mrf24j40.Value)
        {
            Ieee802154Mrf24j40Frequency = this.Config<int>("IEEE802154_MRF24J40_FREQUENCY")
                .Prompt("SPI Frequency for MRF24J40")
                .Default(8000000)
                .Help("SPI SLCK frequency in Hz");
        }
    }
}
