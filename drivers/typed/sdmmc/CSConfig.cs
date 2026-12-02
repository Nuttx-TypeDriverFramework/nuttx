using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Sdmmc;

internal sealed class SdmmcMenu : Menu
{
    public Config<bool> OsSdmmc { get; private set; } = null!;

    internal SdmmcMenu()
    {
        OsSdmmc = this.Config<bool>("OS_SDMMC")
            .Default(false);
    }
}
