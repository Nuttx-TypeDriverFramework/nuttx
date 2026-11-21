using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Mips.Pic32mx.Mirtoo;

internal sealed class MirtooMenu : Menu
{
    public Config<int> MirtooRelease { get; private set; } = null!;

    internal MirtooMenu()
    {
        if (Symbols.ArchBoardMirtoo.Value)
        {
            MirtooRelease = this.Config<int>("MIRTOO_RELEASE")
                .Prompt("Mirtoo release number")
                .Default(2)
                .Help("Select the Mirtoo release number.  For example, 1 for release R1.");
        }
    }
}
