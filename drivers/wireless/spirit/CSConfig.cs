using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Spirit;

internal sealed class SpiritMenu : Menu
{
    public Config<bool> WlSpirit { get; private set; } = null!;
    public Config<int> WlSpiritSpifrequency { get; private set; } = null!;
    public Config<bool> WlSpiritRegdebug { get; private set; } = null!;
    public Config<bool> WlSpiritFifodump { get; private set; } = null!;

    internal SpiritMenu()
    {
        if (Symbols.AllowBsdComponents.Value)
        {
            WlSpirit = this.Config<bool>("WL_SPIRIT")
                .Prompt("STMicro Spirit Radio Library")
                .Default(false)
                .Help("Enable support for the STMicro Spirit Radio Library");
            if (Symbols.WlSpirit.Value)
            {
                Symbols.Spi.Value = true;
            }
        }

        if (WlSpirit.Value)
        {
            WlSpiritSpifrequency = this.Config<int>("WL_SPIRIT_SPIFREQUENCY")
                .Prompt("Spirit SPI frequency")
                .Default(10000000)
                .Help("Frequency at which to operate the SPI interface to the Spirit part.\nThe default is the absolute maximum and you may likely have to\nreduce this for your board.");

            if (Symbols.DebugWirelessInfo.Value)
            {
                WlSpiritRegdebug = this.Config<bool>("WL_SPIRIT_REGDEBUG")
                    .Prompt("Enable register level debug")
                    .Default(false)
                    .Help("Enable logic to dump each value read from and written to the Spirit\nregisters.");
            }

            if (Symbols.DebugWirelessInfo.Value)
            {
                WlSpiritFifodump = this.Config<bool>("WL_SPIRIT_FIFODUMP")
                    .Prompt("Enable debug FIFO dump")
                    .Default(false)
                    .Help("Enable logic to dump data written to and read from the linear FIFO.");
            }
        }

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Spirit.Drivers.DriversMenu>();
    }
}
