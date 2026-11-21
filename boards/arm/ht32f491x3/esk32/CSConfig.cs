using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Ht32f491x3.Esk32;

internal sealed class Esk32Menu : Menu
{

    internal Esk32Menu()
    {
        if (Symbols.ArchBoardEsk32.Value)
        {
            this.Comment("ESK32 note: USART1 is routed on the board, and PWM is exposed as /dev/pwm0 through TMR3.");
        }
    }
}
