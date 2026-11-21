using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Esp32WroverKit;

internal sealed class Esp32WroverKitMenu : Menu
{

    internal Esp32WroverKitMenu()
    {
        if (Symbols.ArchBoardEsp32Wroverkit.Value)
        {
        }
    }
}
