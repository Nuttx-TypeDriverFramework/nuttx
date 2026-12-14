using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Sdmmc;

internal sealed class SdmmcMenu : Menu
{
    public Config<bool> OsSdmmc { get; private set; } = null!;

    internal SdmmcMenu()
    {
        if (Symbols.OsBlock.Value)
        {
            OsSdmmc = this.Config<bool>("OS_SDMMC")
                .Default(false);
        }
    }
}
