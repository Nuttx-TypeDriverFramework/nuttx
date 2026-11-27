using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Spi;

internal sealed class SpiMenu : Menu
{
    public Config<bool> OsSpi { get; private set; } = null!;

    internal SpiMenu()
    {
        OsSpi = this.Config<bool>("OS_SPI")
            .Default(false);
    }
}
