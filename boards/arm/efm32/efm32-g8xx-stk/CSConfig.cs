using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Efm32.Efm32G8xxStk;

internal sealed class Efm32G8xxStkMenu : Menu
{
    public Config<bool> Efm32g8stkBcen { get; private set; } = null!;

    internal Efm32G8xxStkMenu()
    {
        if (Symbols.ArchBoardEfm32g8xxstk.Value)
        {
            this.Comment("EFM32 G8XX STK Hardware Configuration");

            Efm32g8stkBcen = this.Config<bool>("EFM32G8STK_BCEN")
                .Prompt("Enable BC_EN")
                .Default(false)
                .Help("The control MCU acts as a board controller (BC). There is a UART\nconnection between the EFM and the BC. The connection is made by\nsetting the EFM_BC_EN (PD13) line high. The EFM can then use the\nBSP to send commands to the BC. When EFM_BC_EN is low, EFM_BC_TX\nand EFM_BC_RX can be used by other applications.");
        }
    }
}
