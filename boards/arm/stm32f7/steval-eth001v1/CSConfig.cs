using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.StevalEth001v1;

internal sealed class StevalEth001v1Menu : Menu
{
    public Config<bool> BoardStm32f7Stevaleth001v1FocVbus { get; private set; } = null!;

    internal StevalEth001v1Menu()
    {
        if (Symbols.ArchBoardStevalEth001v1.Value)
        {
            if (Symbols.Stm32Foc.Value)
            {
                BoardStm32f7Stevaleth001v1FocVbus = this.Config<bool>("BOARD_STM32F7_STEVALETH001V1_FOC_VBUS")
                    .Prompt("STEVAL-ETH001V1 board VBUS sense")
                    .Default(false);
            }
        }
    }
}
