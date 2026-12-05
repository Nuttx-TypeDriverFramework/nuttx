using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Gpio;

internal sealed class GpioMenu : Menu
{
    public Config<bool> OsGpio { get; private set; } = null!;

    internal GpioMenu()
    {
        OsGpio = this.Config<bool>("OS_GPIO")
            .Default(false);
    }
}
