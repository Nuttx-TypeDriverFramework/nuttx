using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.Am62x.Pocketbeagle2;

internal sealed class Pocketbeagle2Menu : Menu
{

    internal Pocketbeagle2Menu()
    {
        if (Symbols.ArchBoardPocketbeagle2.Value)
        {
            this.Comment("PocketBeagle 2 Configuration");
        }
    }
}
