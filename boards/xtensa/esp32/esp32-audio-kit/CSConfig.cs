using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Esp32AudioKit;

internal sealed class Esp32AudioKitMenu : Menu
{

    internal Esp32AudioKitMenu()
    {
        if (Symbols.ArchBoardEsp32AudioKit.Value)
        {
        }
    }
}
