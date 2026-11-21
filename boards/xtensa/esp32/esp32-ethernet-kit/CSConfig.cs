using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Esp32EthernetKit;

internal sealed class Esp32EthernetKitMenu : Menu
{

    internal Esp32EthernetKitMenu()
    {
        if (Symbols.ArchBoardEsp32Ethernetkit.Value)
        {
        }
    }
}
