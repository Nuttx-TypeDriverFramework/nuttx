using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Ics;

internal sealed class IcsMenu : Menu
{
    public Config<bool> GetUniqueid { get; private set; } = null!;

    internal IcsMenu()
    {
        GetUniqueid = this.Config<bool>("GET_UNIQUEID")
            .Prompt("unique ID")
            .Default(false);
    }
}
