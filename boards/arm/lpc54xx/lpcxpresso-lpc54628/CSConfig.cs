using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc54xx.LpcxpressoLpc54628;

internal sealed class LpcxpressoLpc54628Menu : Menu
{
    public Config<bool> ArchBoardLpcxpressoLpc54628TouchscreenSwapxy { get; private set; } = null!;

    internal LpcxpressoLpc54628Menu()
    {
        if (Symbols.ArchBoardLpcxpressoLpc54628.Value)
        {
            if (Symbols.InputTouchscreen.Value)
            {
                ArchBoardLpcxpressoLpc54628TouchscreenSwapxy = this.Config<bool>("ARCH_BOARD_LPCXPRESSO_LPC54628_TOUCHSCREEN_SWAPXY")
                    .Prompt("LPCXPRESSO LPC54628 Touchscreen sway X/Y");
            }
        }
    }
}
