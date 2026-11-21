using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32h5.NucleoH563zi;

internal sealed class NucleoH563ziMenu : Menu
{
    public Config<bool> Stm32UseHse { get; private set; } = null!;

    internal NucleoH563ziMenu()
    {
        if (Symbols.ArchBoardNucleoH563zi.Value)
        {
            Stm32UseHse = this.Config<bool>("STM32_USE_HSE")
                .Prompt("Use on-board HSE")
                .Default(false)
                .Help("Use the supplied on-board 25 MHz HSE. If selected, board.h must supply\nappropriate clock setup. Requires board modification:\n        - SB3 and SB4 ON\n        - SB49 OFF\n        - SB48 and SB50 OFF (Default)\n        - C69 and C70 ON, 5.6 pF (Default)");
        }
    }
}
