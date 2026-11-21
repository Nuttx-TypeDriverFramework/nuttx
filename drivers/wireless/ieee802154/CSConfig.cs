using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Ieee802154;

internal sealed class Ieee802154Menu : Menu
{
    public Config<bool> Ieee802154Mrf24j40 { get; private set; } = null!;
    public Config<bool> Ieee802154At86rf233 { get; private set; } = null!;
    public Config<bool> Ieee802154Xbee { get; private set; } = null!;

    internal Ieee802154Menu()
    {
        if (Symbols.DriversIeee802154.Value)
        {
            Ieee802154Mrf24j40 = this.Config<bool>("IEEE802154_MRF24J40")
                .Prompt("Microchip MRF24J40 IEEE 802.15.4 transceiver")
                .Default(false)
                .Help("This selection enables support for the Microchip MRF24J40 device.");

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Ieee802154.Mrf24j40.Mrf24j40Menu>();

            if (Symbols.Experimental.Value)
            {
                Ieee802154At86rf233 = this.Config<bool>("IEEE802154_AT86RF233")
                    .Prompt("ATMEL RF233 IEEE 802.15.4 transceiver")
                    .Default(false)
                    .Help("This selection enables support for the Atmel RF233 device.");
            }

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Ieee802154.At86rf23x.At86rf23xMenu>();

            Ieee802154Xbee = this.Config<bool>("IEEE802154_XBEE")
                .Prompt("XBee IEEE 802.15.4 Radio (w/ MAC)")
                .Default(false)
                .Help("This selection enables support for the XBee Radio device.");

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Ieee802154.Xbee.XbeeMenu>();
        }
    }
}
