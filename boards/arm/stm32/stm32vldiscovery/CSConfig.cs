using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32vldiscovery;

internal sealed class Stm32vldiscoveryMenu : Menu
{

    internal Stm32vldiscoveryMenu()
    {
        if (Symbols.ArchBoardStm32vlDiscovery.Value)
        {
            this.Comment("STM32VL-Discovery Hardware Configuration");
        }
    }
}
