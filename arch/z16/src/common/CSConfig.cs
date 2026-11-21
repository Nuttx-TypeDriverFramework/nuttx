using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Z16.Src.Common;

internal sealed class CommonMenu : Menu
{

    internal CommonMenu()
    {
        if (Symbols.ArchZ16.Value)
        {
            this.Comment("Common Configuration Options");
        }
    }
}
