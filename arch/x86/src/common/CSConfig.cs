using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.X86.Src.Common;

internal sealed class CommonMenu : Menu
{

    internal CommonMenu()
    {
        if (Symbols.ArchX86.Value)
        {
            this.Comment("Common Configuration Options");
        }
    }
}
