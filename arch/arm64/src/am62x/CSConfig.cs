using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Am62x;

internal sealed class Am62xMenu : Menu
{

    internal Am62xMenu()
    {
        if (Symbols.ArchChipAm62x.Value)
        {
            this.Comment("AM62x peripheral selection is provided by board defconfig for now.");
        }
    }
}
