using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.Mbed;

internal sealed class MbedMenu : Menu
{

    internal MbedMenu()
    {
        if (Symbols.ArchBoardMbed.Value)
        {
        }
    }
}
