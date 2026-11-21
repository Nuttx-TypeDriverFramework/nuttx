using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Lpwan;

internal sealed class LpwanMenu : Menu
{
    public Config<bool> LpwanRn2xx3 { get; private set; } = null!;
    public Config<bool> LpwanSx126x { get; private set; } = null!;
    public Config<bool> LpwanSx127x { get; private set; } = null!;

    internal LpwanMenu()
    {
        if (Symbols.DriversLpwan.Value)
        {
            if (Symbols.Serial.Value)
            {
                LpwanRn2xx3 = this.Config<bool>("LPWAN_RN2XX3")
                    .Prompt("Microchip RN2xx3 driver support")
                    .Default(false)
                    .Help("Enable driver support for the RN2xx3 LoRa radio transceiver family.");
            }

            LpwanSx126x = this.Config<bool>("LPWAN_SX126X")
                .Prompt("SX126X Low Power Long Range transceiver support")
                .Default(false)
                .Help("This options adds driver support for the Samtech SX126X chip.");
            if (Symbols.LpwanSx126x.Value)
            {
                Symbols.Spi.Value = true;
            }

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Lpwan.Sx126x.Sx126xMenu>();

            LpwanSx127x = this.Config<bool>("LPWAN_SX127X")
                .Prompt("SX127X Low Power Long Range transceiver support")
                .Default(false)
                .Help("This options adds driver support for the Samtech SX127X chip.");
            if (Symbols.LpwanSx127x.Value)
            {
                Symbols.Spi.Value = true;
            }

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Lpwan.Sx127x.Sx127xMenu>();
        }
    }
}
