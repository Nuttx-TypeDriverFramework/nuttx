using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm3240gEval;

internal sealed class Stm3240gEvalMenu : Menu
{
    public Config<bool> Stm3240gLcd { get; private set; } = null!;
    public Config<int> Stm3240gLcdRdshift { get; private set; } = null!;
    public Config<bool> Stm3240gIli9320Disable { get; private set; } = null!;
    public Config<bool> Stm3240gIli9325Disable { get; private set; } = null!;
    public Config<int> Stm3240gBoardinitPrio { get; private set; } = null!;
    public Config<int> Stm3240gBoardinitStack { get; private set; } = null!;

    internal Stm3240gEvalMenu()
    {
        if (Symbols.ArchBoardStm3240gEval.Value)
        {
            if (Symbols.Lcd.Value && Symbols.Stm32Fsmc.Value)
            {
                Stm3240gLcd = this.Config<bool>("STM3240G_LCD")
                    .Prompt("Support STM3240G-EVAL LCD")
                    .Default(true)
                    .Help("Enable support for the LCD on the STM3240G-EVAL board.  See additional,\nLCD-common settings in the drivers/lcd/CSConfig.cs.");
            }

            if (Stm3240gLcd.Value)
            {
                Stm3240gLcdRdshift = this.Config<int>("STM3240G_LCD_RDSHIFT")
                    .Prompt("LCD data shift")
                    .Default(5)
                    .Help("When reading 16-bit gram data, there appears to be a shift in the returned\ndata.  This value fixes the offset.  Default 5.");

                Stm3240gIli9320Disable = this.Config<bool>("STM3240G_ILI9320_DISABLE")
                    .Prompt("Disable LCD_ILI9320 (and LCD_ILI9321) support")
                    .Default(false)
                    .Help("The LCD driver dynamically selects the LCD based on the reported LCD\nID value.  However, code size can be reduced by suppressing support for\nindividual LCDs using this option.");

                Stm3240gIli9325Disable = this.Config<bool>("STM3240G_ILI9325_DISABLE")
                    .Prompt("Disable LCD_ILI9325 support")
                    .Default(false)
                    .Help("The LCD driver dynamically selects the LCD based on the reported LCD\nID value.  However, code size can be reduced by suppressing support for\nindividual LCDs using this option");
            }

            if (Symbols.BoardLateInitialize.Value)
            {
                Stm3240gBoardinitPrio = this.Config<int>("STM3240G_BOARDINIT_PRIO")
                    .Prompt("Board initialization thread priority")
                    .Default(196)
                    .Help("If BOARD_LATE_INITIALIZE initialize is defined, then the function\nboard_late_initialize() will be called to perform board-specific\ninitialization. board_late_initialize() runs on the IDLE thread.\nDepending on the features that are enabled, this  board\ninitialization logic may need to start a kernel thread that has\nmore capability than the IDLE thread.  This setting then provides\nthe priority of the board initialization thread.\n\nNOTE:  STM3240G_BOARDINIT_PRIO should have a relatively high\npriority to assure that board level initialization completes\nbefore the application requires the initialized board services.\nDefault: 196");

                Stm3240gBoardinitStack = this.Config<int>("STM3240G_BOARDINIT_STACK")
                    .Prompt("Board initialization thread Size")
                    .Default(static () => Symbols.DefaultTaskStacksize.Raw)
                    .Help("If BOARD_LATE_INITIALIZE initialize is defined, then the function\nboard_late_initialize() will be called to perform board-specific\ninitialization. board_late_initialize() runs on the IDLE thread.\nDepending on the features that are enabled, this  board\ninitialization logic may need to start a kernel thread that has\nmore capability than the IDLE thread.  This setting then provides\nthe size of the stack to use with the initialization kernel thread.");
            }
        }
    }
}
