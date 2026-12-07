using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Dac;

internal sealed class DacMenu : Menu
{
    public Config<bool> OsDac { get; private set; } = null!;

    internal DacMenu()
    {
        OsDac = this.Config<bool>("OS_DAC")
            .Default(false);
    }
}
