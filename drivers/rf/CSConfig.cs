using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Rf;

internal sealed class RfMenu : Menu
{
    public Config<bool> DriversRf { get; private set; } = null!;
    public Config<bool> RfDat31r5sp { get; private set; } = null!;

    internal RfMenu()
    {
        DriversRf = this.Config<bool>("DRIVERS_RF", isMenu: true)
            .Prompt("RF Device Support")
            .Default(false)
            .Help("Drivers for various RF devices");

        if (DriversRf.Value)
        {
            RfDat31r5sp = this.Config<bool>("RF_DAT31R5SP")
                .Prompt("Mini-Circuits DAT-31R5-SP digital attenuator support")
                .Default(false)
                .Help("Enable driver support for the Mini-Circuits DAT-31R5-SP digital\nattenuator.");
            if (Symbols.RfDat31r5sp.Value)
            {
                Symbols.Spi.Value = true;
            }
        }
    }
}
