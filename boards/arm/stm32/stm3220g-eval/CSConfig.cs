using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm3220gEval;

internal sealed class Stm3220gEvalMenu : Menu
{
    public Config<bool> Stm3220gLcd { get; private set; } = null!;
    public Config<int> LcdRdshift { get; private set; } = null!;
    public Config<bool> Stm32Ili9320Disable { get; private set; } = null!;
    public Config<bool> Stm32Ili9325Disable { get; private set; } = null!;

    internal Stm3220gEvalMenu()
    {
        if (Symbols.ArchBoardStm3220gEval.Value)
        {
            if (Symbols.Lcd.Value && Symbols.Stm32Fsmc.Value)
            {
                Stm3220gLcd = this.Config<bool>("STM3220G_LCD")
                    .Prompt("Select support for the STM3210E-EVAL LCD")
                    .Default(true)
                    .Help("Enable support for the LCD on the STM3220G-EVAL board.  See additional,\nLCD-common settings in the drivers/lcd/CSConfig.cs.");
            }

            if (Stm3220gLcd.Value)
            {
                LcdRdshift = this.Config<int>("LCD_RDSHIFT")
                    .Prompt("LCD data shift")
                    .Default(5)
                    .Help("When reading 16-bit gram data, there appears to be a shift in the returned\ndata.  This value fixes the offset.  Default 5.");
            }

            if (Stm3220gLcd.Value)
            {
                Stm32Ili9320Disable = this.Config<bool>("STM32_ILI9320_DISABLE")
                    .Prompt("Disable LCD_ILI9320 (and LCD_ILI9321) support")
                    .Default(false)
                    .Help("The LCD driver dynamically selects the LCD based on the reported LCD\nID value.  However, code size can be reduced by suppressing support for\nindividual LCDs using this option.");
            }

            if (Stm3220gLcd.Value)
            {
                Stm32Ili9325Disable = this.Config<bool>("STM32_ILI9325_DISABLE")
                    .Prompt("Disable LCD_ILI9325 support")
                    .Default(false)
                    .Help("The LCD driver dynamically selects the LCD based on the reported LCD\nID value.  However, code size can be reduced by suppressing support for\nindividual LCDs using this option");
            }
        }
    }
}
