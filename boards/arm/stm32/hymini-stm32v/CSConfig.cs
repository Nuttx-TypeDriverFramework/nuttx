using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.HyminiStm32v;

internal sealed class HyminiStm32vMenu : Menu
{
    public Config<bool> LcdR61505u { get; private set; } = null!;

    internal HyminiStm32vMenu()
    {
        if (Symbols.ArchBoardHyminiStm32v.Value)
        {
            if (Symbols.NxLcddriver.Value && !Symbols.LcdSsd1289.Value)
            {
                LcdR61505u = this.Config<bool>("LCD_R61505U")
                    .Prompt("LCD Based on R61505U LCD Controller")
                    .Default(false)
                    .Help("Enables HY-Mini STM32v support for any LCD based on the R61505U,\nLCD Controller.");
            }
        }
    }
}
