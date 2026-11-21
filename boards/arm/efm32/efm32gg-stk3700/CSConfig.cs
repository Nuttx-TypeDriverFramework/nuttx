using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Efm32.Efm32ggStk3700;

internal sealed class Efm32ggStk3700Menu : Menu
{
    public Config<bool> Efm32ggStk3700Bcen { get; private set; } = null!;

    internal Efm32ggStk3700Menu()
    {
        if (Symbols.ArchBoardEfm32ggStk3700.Value)
        {
            this.Comment("EFM32GG-STK3700 Hardware Configuration");

            Efm32ggStk3700Bcen = this.Config<bool>("EFM32GG_STK3700_BCEN")
                .Prompt("Enable BC_EN")
                .Default(false)
                .Help("The kit contains a board controller that is responsible for\nperforming various board level tasks, such as handling the debugger\nand the Advanced Energy Monitor. An interface is provided between\nthe EFM32 and the board controller in the form of a UART connection.\nThe connection is enabled by setting the EFM_BC_EN (PF7) line high,\nand using the lines EFM_BC_TX (PE0) and EFM_BC_RX (PE1) for\ncommunicating.");
        }
    }
}
