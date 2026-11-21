using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.X86.Src.I486;

internal sealed class I486Menu : Menu
{

    internal I486Menu()
    {
        if (Symbols.ArchI486.Value)
        {
            this.Comment("i486 Configuration Options");
        }
    }
}
