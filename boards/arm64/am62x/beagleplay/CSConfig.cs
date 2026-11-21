using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.Am62x.Beagleplay;

internal sealed class BeagleplayMenu : Menu
{

    internal BeagleplayMenu()
    {
        if (Symbols.ArchBoardBeagleplay.Value)
        {
            this.Comment("BeaglePlay Configuration");
        }
    }
}
