using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32Tiny;

internal sealed class Stm32TinyMenu : Menu
{

    internal Stm32TinyMenu()
    {
        if (Symbols.ArchBoardStm32Tiny.Value)
        {
        }
    }
}
